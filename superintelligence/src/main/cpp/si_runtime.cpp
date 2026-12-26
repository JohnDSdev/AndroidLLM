#include <jni.h>
#include <atomic>
#include <chrono>
#include <android/log.h>
#include <algorithm>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>
#include "llama.h"
#include "chat.h"

static llama_model *model = nullptr;
static common_chat_templates_ptr templates;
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
        std::call_once(init, []{ llama_backend_init(); __android_log_print(ANDROID_LOG_INFO,"AndroidLLM-SI","%s",llama_print_system_info()); });
        auto p = llama_model_default_params(); p.n_gpu_layers=0; p.use_extra_bufts=true;
        auto *next=llama_model_load_from_file(string_arg(e,path).c_str(),p);
        if (!next) throw std::runtime_error("GGUF load failed; use the Superintelligence-1 GGUF from plasmova.");
        char arch[128]{};
        llama_model_meta_val_str(next,"general.architecture",arch,sizeof(arch));
        if (std::string(arch).find("superintelligence") == std::string::npos) {
            llama_model_free(next); throw std::runtime_error("This edition only accepts Superintelligence GGUF models.");
        }
        common_chat_templates_ptr next_templates;
        try { next_templates=common_chat_templates_init(next,""); }
        catch (...) { llama_model_free(next); throw; }
        templates.reset(); if (model) llama_model_free(model); model=next; templates=std::move(next_templates);
    } catch (const std::exception &ex) { fail(e,ex.what()); }
}
extern "C" JNIEXPORT void JNICALL Java_com_johndsdev_androidllm_superintelligence_NativeRuntime_close(JNIEnv *, jobject) {
    std::lock_guard<std::mutex> guard(lock); templates.reset(); if (model) llama_model_free(model); model=nullptr;
}
extern "C" JNIEXPORT void JNICALL Java_com_johndsdev_androidllm_superintelligence_NativeRuntime_stop(JNIEnv *, jobject) { stopped=true; }
static std::vector<llama_token> tokens(const llama_vocab *v, const std::string &s, bool special) {
    if(s.empty()) return {};
    int n=llama_tokenize(v,s.data(),s.size(),nullptr,0,false,special);
    if(n == 0) return {};
    if(n > 0) throw std::runtime_error("Tokenizer length failed");
    std::vector<llama_token> out(-n);
    n=llama_tokenize(v,s.data(),s.size(),out.data(),out.size(),false,special);
    if(n<0) throw std::runtime_error("Tokenization failed"); out.resize(n); return out;
}
using clock_type=std::chrono::steady_clock;
static int64_t now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(clock_type::now().time_since_epoch()).count();
}
struct DecodeDeadline {
    std::atomic<int64_t> started{0};
    std::atomic_bool timed_out{false};
};
static bool abort_decode(void *data) {
    auto *deadline=static_cast<DecodeDeadline*>(data);
    if(stopped.load()) return true;
    if(now_ms()-deadline->started.load()>45000) { deadline->timed_out=true; return true; }
    return false;
}
static bool report(JNIEnv *e,jobject listener,jmethodID method,int stage,int completed,int total,const std::string &result) {
    auto bytes=e->NewByteArray(result.size());
    if(!bytes) { stopped=true; return false; }
    if(!result.empty())e->SetByteArrayRegion(bytes,0,result.size(),reinterpret_cast<const jbyte*>(result.data()));
    bool keep=e->CallBooleanMethod(listener,method,stage,completed,total,bytes);
    e->DeleteLocalRef(bytes);
    if(e->ExceptionCheck() || !keep) stopped=true;
    return !stopped.load();
}
static jbyteArray result_bytes(JNIEnv *e,const std::string &result) {
    if(e->ExceptionCheck())return nullptr;
    auto out=e->NewByteArray(result.size());
    if(out && !result.empty())e->SetByteArrayRegion(out,0,result.size(),reinterpret_cast<const jbyte*>(result.data()));
    return out;
}
extern "C" JNIEXPORT jbyteArray JNICALL Java_com_johndsdev_androidllm_superintelligence_NativeRuntime_generateNative(JNIEnv *e,jobject,jobjectArray roles,jobjectArray messages,jint maxTokens,jint threads,jboolean thinking,jobject listener) {
    std::lock_guard<std::mutex> guard(lock);
    try {
        if(!model || !templates) throw std::runtime_error("No model loaded"); stopped=false;
        auto cls=e->GetObjectClass(listener); auto method=e->GetMethodID(cls,"onProgress","(III[B)Z"); e->DeleteLocalRef(cls);
        if(!method)return nullptr;
        const int max_tokens=std::clamp<int>(maxTokens,1,512);
        std::string result;
        if(!report(e,listener,method,0,0,0,result))return result_bytes(e,result);
        __android_log_print(ANDROID_LOG_INFO,"AndroidLLM-SI","Preparing chat template; threads=%d, max_tokens=%d",threads,max_tokens);
        common_chat_templates_inputs inputs; inputs.enable_thinking=thinking; inputs.add_generation_prompt=true;
        // Only render the native chat template: tool calls are handled in Kotlin, so no costly automatic parser is needed.
        inputs.force_pure_content=true;
        for(jsize i=0;i<e->GetArrayLength(roles);i++) {
            auto role=(jstring)e->GetObjectArrayElement(roles,i); auto msg=(jbyteArray)e->GetObjectArrayElement(messages,i);
            common_chat_msg m; m.role=string_arg(e,role); m.content.resize(e->GetArrayLength(msg));
            e->GetByteArrayRegion(msg,0,m.content.size(),reinterpret_cast<jbyte*>(m.content.data()));
            inputs.messages.push_back(std::move(m)); e->DeleteLocalRef(role);e->DeleteLocalRef(msg);
        }
        const auto *v=llama_model_get_vocab(model);
        const int max_ctx=std::min(2048,llama_model_n_ctx_train(model));
        const int capacity=max_ctx-max_tokens-8;
        std::vector<llama_token> prompt;
        std::vector<std::string> stop_strings;
        bool reasoning_prefilled=false;
        while(true) {
            auto formatted=common_chat_templates_apply(templates.get(),inputs);
            prompt.clear();
            for(auto &part:formatted.prompt.parts) {
                auto t=tokens(v,part.text,!part.is_input()); prompt.insert(prompt.end(),t.begin(),t.end());
            }
            if(llama_vocab_get_add_bos(v) && (prompt.empty() || prompt.front()!=llama_vocab_bos(v))) prompt.insert(prompt.begin(),llama_vocab_bos(v));
            if((int)prompt.size()<=capacity) {
                stop_strings=formatted.additional_stops;
                // Some templates prefill <think>. Carry that tag into the snapshot for correct UI parsing.
                const auto &generation=formatted.generation_prompt;
                auto start=generation.rfind("<think>"); auto end=generation.rfind("</think>");
                reasoning_prefilled=start!=std::string::npos && (end==std::string::npos || end<start);
                break;
            }
            if(inputs.messages.size()<=3) throw std::runtime_error("Prompt too long for the 2048-token context. Shorten your message or tool results.");
            inputs.messages.erase(inputs.messages.begin()+1,inputs.messages.begin()+3);
        }
        if(prompt.empty())throw std::runtime_error("Chat template produced an empty prompt");
        if(reasoning_prefilled) result="<think>";
        const int ctxSize=std::min(max_ctx,std::max(1024,((int)prompt.size()+max_tokens+39)/32*32));
        if(!report(e,listener,method,1,0,ctxSize,result)) return result_bytes(e,result);
        auto cp=llama_context_default_params(); cp.n_ctx=ctxSize;cp.n_batch=128;cp.n_ubatch=128;cp.n_threads=std::clamp<int>(threads,1,8);cp.n_threads_batch=cp.n_threads;cp.offload_kqv=false;cp.op_offload=false;cp.flash_attn_type=LLAMA_FLASH_ATTN_TYPE_AUTO;
        DecodeDeadline deadline; deadline.started=now_ms(); cp.abort_callback=abort_decode; cp.abort_callback_data=&deadline;
        std::unique_ptr<llama_context,decltype(&llama_free)> ctx(llama_init_from_model(model,cp),llama_free);
        if(!ctx) throw std::runtime_error("Context creation failed");
        std::unique_ptr<llama_sampler,decltype(&llama_sampler_free)> sampler(llama_sampler_chain_init(llama_sampler_chain_default_params()),llama_sampler_free);
        llama_sampler_chain_add(sampler.get(),llama_sampler_init_top_k(40));
        llama_sampler_chain_add(sampler.get(),llama_sampler_init_top_p(0.95f,1));
        llama_sampler_chain_add(sampler.get(),llama_sampler_init_penalties(llama_vocab_n_tokens(v),64,1.08f,0.0f,0.0f));
        llama_sampler_chain_add(sampler.get(),llama_sampler_init_temp(0.7f));llama_sampler_chain_add(sampler.get(),llama_sampler_init_dist(LLAMA_DEFAULT_SEED));
        auto decode=[&](llama_token *data,int n,const char *stage) {
            deadline.started=now_ms();
            int rc=llama_decode(ctx.get(),llama_batch_get_one(data,n));
            if(deadline.timed_out)throw std::runtime_error(std::string(stage)+" timed out after 45s without completing a decode. Try 1 CPU thread or a different quantization.");
            if(stopped.load())return false;
            if(rc!=0)throw std::runtime_error(std::string(stage)+" failed (llama_decode "+std::to_string(rc)+")");
            return true;
        };
        if(!report(e,listener,method,2,0,prompt.size(),result))return result_bytes(e,result);
        for(size_t i=0;i<prompt.size()&&!stopped;i+=128) {
            int n=std::min<size_t>(128,prompt.size()-i);
            if(!decode(prompt.data()+i,n,"Prompt evaluation"))break;
            if(!report(e,listener,method,2,i+n,prompt.size(),result))break;
        }
        int count=0;
        int64_t last_report=0;
        if(!stopped)report(e,listener,method,3,0,max_tokens,result);
        for(int i=0;i<max_tokens && !stopped && (int)prompt.size()+i<ctxSize-1;i++) {
            auto token=llama_sampler_sample(sampler.get(),ctx.get(),-1);
            if(llama_vocab_is_eog(v,token)) break;
            char piece[512];int n=llama_token_to_piece(v,token,piece,sizeof(piece),0,true);
            if(n>0) result.append(piece,n);
            else if(n<0) {std::string buf(-n,'\0'); n=llama_token_to_piece(v,token,buf.data(),buf.size(),0,true); if(n>0)result.append(buf.data(),n);}
            count++;
            bool stop_text=false;
            for(auto &stop:stop_strings) {
                if(!stop.empty() && result.size()>=stop.size() && result.compare(result.size()-stop.size(),stop.size(),stop)==0) {result.resize(result.size()-stop.size()); stop_text=true; break;}
            }
            const auto now=now_ms();
            if(count==1 || now-last_report>=100 || stop_text || i==max_tokens-1) {
                last_report=now;
                if(!report(e,listener,method,3,count,max_tokens,result))break;
            }
            if(stop_text || !decode(&token,1,"Token generation"))break;
        }
        __android_log_print(ANDROID_LOG_INFO,"AndroidLLM-SI","Generation finished: %d tokens, stopped=%d",count,int(stopped.load()));
        if(!e->ExceptionCheck())report(e,listener,method,4,count,max_tokens,result);
        if(e->ExceptionCheck())return nullptr;
        return result_bytes(e,result);
    } catch(const std::exception &ex) { if(!e->ExceptionCheck())fail(e,ex.what()); return nullptr; }
}
