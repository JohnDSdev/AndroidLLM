package com.johndsdev.androidllm.superintelligence

object NativeRuntime {
    init { System.loadLibrary("si_runtime") }
    external fun load(path: String)
    external fun close()
    external fun stop()
    // Each request uses a fresh context; weights remain resident.
    private external fun generateNative(roles: Array<String>, messages: Array<ByteArray>, maxTokens: Int, threads: Int, thinking: Boolean): ByteArray
    fun generate(messages: List<Pair<String, String>>, maxTokens: Int = 384, thinking: Boolean = true): String {
        return generateNative(messages.map { it.first }.toTypedArray(), messages.map { it.second.toByteArray(Charsets.UTF_8) }.toTypedArray(), maxTokens, Runtime.getRuntime().availableProcessors().coerceIn(1, 6), thinking).toString(Charsets.UTF_8)
    }
}
