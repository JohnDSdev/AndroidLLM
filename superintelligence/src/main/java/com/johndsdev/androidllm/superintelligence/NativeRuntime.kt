package com.johndsdev.androidllm.superintelligence

object NativeRuntime {
    init { System.loadLibrary("si_runtime") }
    external fun load(path: String)
    external fun close()
    external fun stop()

    enum class Stage { FORMAT, CONTEXT, PROMPT, GENERATE, DONE }
    data class Progress(val stage: Stage, val completed: Int, val total: Int, val text: String)
    fun interface ProgressListener {
        /** False requests cancellation. Snapshots are complete UTF-8 prefixes, not individual token fragments. */
        fun onProgress(stage: Int, completed: Int, total: Int, snapshot: ByteArray): Boolean
    }
    private external fun generateNative(roles: Array<String>, messages: Array<ByteArray>, maxTokens: Int, threads: Int, thinking: Boolean, listener: ProgressListener): ByteArray
    fun generate(
        messages: List<Pair<String, String>>, maxTokens: Int = 128, thinking: Boolean = false,
        threads: Int = CpuThreads.preferred(), onProgress: (Progress) -> Boolean = { true }
    ): String {
        val listener = ProgressListener { stage, completed, total, snapshot ->
            onProgress(Progress(Stage.entries[stage], completed, total, snapshot.toString(Charsets.UTF_8)))
        }
        return generateNative(messages.map { it.first }.toTypedArray(), messages.map { it.second.toByteArray(Charsets.UTF_8) }.toTypedArray(), maxTokens.coerceIn(1,512), CpuThreads.clamp(threads), thinking, listener).toString(Charsets.UTF_8)
    }
}
