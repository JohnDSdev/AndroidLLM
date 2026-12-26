#include <jni.h>
#include <atomic>
#include <algorithm>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>
#include "llama.h"
#include "chat.h"

static llama_model *model = nullptr;
static std::once_flag init;
static std::atomic_bool stopped{false};
static std::mutex lock;
static void fail(JNIEnv *env, const char *s) {
    env->ThrowNew(env->FindClass("java/lang/IllegalStateException"), s);
}
static std::string string_arg(JNIEnv *e, jstring s) {
    const char *p = e->GetStringUTFChars(s, nullptr);
    if (!p) throw std::runtime_error("Invalid string");
    std::string r(p); e->ReleaseStringUTFChars(s,p); return r;
}
extern "C" JNIEXPORT void JNICALL Java_com_johndsdev_androidllm_superintelligence_NativeRuntime_load(JNIEnv *e, jobject, jstring path) {
    std::lock_guard<std::mutex> guard(lock);
    try {
        std::call_once(init, []{ llama_backend_init(); });
        auto p = llama_model_default_params(); p.n_gpu_layers=0;
        auto *next=llama_model_load_from_file(string_arg(e,path).c_str(),p);
        if (!next) throw std::runtime_error("GGUF load failed; use the Superintelligence-1 GGUF from plasmova.");
        char arch[128]{};
        llama_model_meta_val_str(next,"general.architecture",arch,sizeof(arch));
        if (std::string(arch).find("superintelligence") == std::string::npos) {
            llama_model_free(next); throw std::runtime_error("This edition only accepts Superintelligence GGUF models.");
        }
        if (model) llama_model_free(model); model=next;
    } catch (const std::exception &ex) { fail(e,ex.what()); }
}
extern "C" JNIEXPORT void JNICALL Java_com_johndsdev_androidllm_superintelligence_NativeRuntime_close(JNIEnv *, jobject) {
    std::lock_guard<std::mutex> guard(lock); if (model) llama_model_free(model); model=nullptr;
}
extern "C" JNIEXPORT void JNICALL Java_com_johndsdev_androidllm_superintelligence_NativeRuntime_stop(JNIEnv *, jobject) { stopped=true; }
static std::vector<llama_token> tokens(const llama_vocab *v, const std::string &s, bool special) {
    if(s.empty()) return {};
    int n=llama_tokenize(v,s.data(),s.size(),nullptr,0,false,special);
    if(n >= 0) throw std::runtime_error("Tokenizer length failed");
    std::vector<llama_token> out(-n);
    n=llama_tokenize(v,s.data(),s.size(),out.data(),out.size(),false,special);
    if(n<0) throw std::runtime_error("Tokenization failed"); out.resize(n); return out;
}
extern "C" JNIEXPORT jbyteArray JNICALL Java_com_johndsdev_androidllm_superintelligence_NativeRuntime_generateNative(JNIEnv *e,jobject,jobjectArray roles,jobjectArray messages,jint maxTokens,jint threads,jboolean thinking) {
    std::lock_guard<std::mutex> guard(lock);
    try {
        if(!model) throw std::runtime_error("No model loaded"); stopped=false;
        common_chat_templates_inputs inputs; inputs.enable_thinking=thinking; inputs.add_generation_prompt=true;
        for(jsize i=0;i<e->GetArrayLength(roles);i++) {
            auto role=(jstring)e->GetObjectArrayElement(roles,i); auto msg=(jbyteArray)e->GetObjectArrayElement(messages,i);
            common_chat_msg m; m.role=string_arg(e,role); m.content.resize(e->GetArrayLength(msg));
            e->GetByteArrayRegion(msg,0,m.content.size(),reinterpret_cast<jbyte*>(m.content.data()));
            inputs.messages.push_back(std::move(m)); e->DeleteLocalRef(role);e->DeleteLocalRef(msg);
        }
        auto tmpl=common_chat_templates_init(model,"");
        const auto *v=llama_model_get_vocab(model);
        const int ctxSize=std::min(2048, llama_model_n_ctx_train(model));
        const int capacity=ctxSize-std::min<int>(maxTokens,512)-8;
        std::vector<llama_token> prompt;
        // Keep system + most recent user message; remove oldest complete turns when needed.
        while(true) {
            auto formatted=common_chat_templates_apply(tmpl.get(),inputs);
            prompt.clear();
            for(auto &part:formatted.prompt.parts) {
                auto t=tokens(v,part.text,!part.is_input()); prompt.insert(prompt.end(),t.begin(),t.end());
            }
            if(llama_vocab_get_add_bos(v) && (prompt.empty() || prompt.front()!=llama_vocab_bos(v))) prompt.insert(prompt.begin(),llama_vocab_bos(v));
            if((int)prompt.size()<=capacity) break;
            if(inputs.messages.size()<=3) throw std::runtime_error("Prompt too long for the 2048-token context. Shorten your message or tool results.");
            inputs.messages.erase(inputs.messages.begin()+1,inputs.messages.begin()+3);
        }
        auto cp=llama_context_default_params(); cp.n_ctx=ctxSize;cp.n_batch=256;cp.n_ubatch=256;cp.n_threads=threads;cp.n_threads_batch=threads;cp.offload_kqv=false;cp.op_offload=false;
        std::unique_ptr<llama_context,decltype(&llama_free)> ctx(llama_init_from_model(model,cp),llama_free);
        if(!ctx) throw std::runtime_error("Context creation failed");
        std::unique_ptr<llama_sampler,decltype(&llama_sampler_free)> sampler(llama_sampler_chain_init(llama_sampler_chain_default_params()),llama_sampler_free);
        llama_sampler_chain_add(sampler.get(),llama_sampler_init_top_k(40));llama_sampler_chain_add(sampler.get(),llama_sampler_init_top_p(0.95f,1));llama_sampler_chain_add(sampler.get(),llama_sampler_init_temp(0.7f));llama_sampler_chain_add(sampler.get(),llama_sampler_init_dist(LLAMA_DEFAULT_SEED));
        std::string result;
        for(size_t i=0;i<prompt.size()&&!stopped;i+=256) {
            int n=std::min<size_t>(256,prompt.size()-i);
            if(llama_decode(ctx.get(),llama_batch_get_one(prompt.data()+i,n))!=0) throw std::runtime_error("Prompt evaluation failed");
        }
        for(int i=0;i<maxTokens && !stopped && (int)prompt.size()+i<ctxSize-1;i++) {
            auto token=llama_sampler_sample(sampler.get(),ctx.get(),-1);
            if(llama_vocab_is_eog(v,token)) break;
            char piece[512];int n=llama_token_to_piece(v,token,piece,sizeof(piece),0,true);
            if(n>0) result.append(piece,n);
            else if(n<0) {std::string buf(-n,'\0'); n=llama_token_to_piece(v,token,buf.data(),buf.size(),0,true); if(n>0)result.append(buf.data(),n);}
            if(llama_decode(ctx.get(),llama_batch_get_one(&token,1))!=0) throw std::runtime_error("Generation failed");
        }
        auto out=e->NewByteArray(result.size());e->SetByteArrayRegion(out,0,result.size(),reinterpret_cast<const jbyte*>(result.data()));return out;
    } catch(const std::exception &ex) { fail(e,ex.what()); return nullptr; }
}
