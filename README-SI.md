# AndroidLLM SI (experimental)

An isolated AndroidLLM edition for the 72.9M-parameter Superintelligence-1 model. Its package ID is `com.johndsdev.androidllm.superintelligence`, so it installs alongside the stable AndroidLLM app; chats and models are kept separately. The standard app's source and release are not changed on main.

- CPU-only native GGUF inference via CyberTofue's custom llama.cpp fork, pinned at `05b0251a47c0bfb660ed71246c789eb80cdaadfa`.
- Download the recommended FP16 (F16) GGUF from `plasmova/Superintelligence-1-GGUF`, or import a compatible GGUF. No model is bundled. Existing quantized models remain selectable; there is no automatic substitution for FP16.
- 2,048-token context, model weights remain resident, oldest complete turns dropped to fit. Reasoning effort: none/low/medium/high. Responses stream as they are generated. Generation status shows the inference stage and token count; CPU threads are adjustable (default seven on an eight-core phone; up to eight, bounded by available processors). None reasoning effort is the default for direct chat. The modern ARM64 build enables ARMv8.2 FP16/dotprod kernels, KleidiAI, CPU weight repacking and automatic flash attention. Actual speed depends on hardware and Android scheduling; modern ARM64 hardware is required.
- **Tools off** defaults to offline chat. Enable Auto to let the tiny model suggest a single tool call; `/search query` and `/math expression` force a tool, and plain numeric expressions are routed automatically. The separate Search and Math modes force the selected tool. Auto routing is experimental, not a trained native function-calling capability.
- Calculator uses a bounded local parser, exponentiation, common scientific functions, and radians. It returns exact computed values without executing code. No Python or arbitrary commands are available.
- Web search uses DuckDuckGo's HTML result page with strict Safe Search requested; only the query is sent. Results are visible with links and snippets, then summarized locally. The provider can throttle/block requests, and filtering is not guaranteed by the app; errors are shown rather than inventing sources. No arbitrary web-page fetches or search-key credentials.
- Compact OLED-black UI with icon actions, slim tool/model controls, live chat, saved current chat, one tap new chat, stop generation, and model import/download.

## Build

This branch's Gradle configuration builds only the separate SI app. The main branch remains the standard project. Clone the pinned fork to `vendor/llama-si`; install API 36, NDK 29.0.14206865, CMake 3.31.6, JDK 17 and Gradle 8.14.3, then run `gradle :superintelligence:assembleDebug`. Use `-PnativeAbi=arm64-v8a,x86_64` for a universal ARM64 + x86_64 APK.

The dedicated `AndroidLLM SI experimental` workflow builds both ABIs, runs JVM tests, installs and launches on an x86_64 emulator, stages the real FP16 model, and checks native load/generation before publishing the separate `si-experimental` prerelease. It does not touch `dev-build`. A separate ARM64 Android emulator job tests native ARM generation as well; the release is not blocked on software emulator availability. Physical phone performance and automatic tool routing quality are not yet benchmarked.
