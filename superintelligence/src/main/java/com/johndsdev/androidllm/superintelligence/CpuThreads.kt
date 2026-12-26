package com.johndsdev.androidllm.superintelligence

object CpuThreads {
    private fun limit(available: Int): Int = available.coerceIn(1, 8)
    fun preferred(available: Int = Runtime.getRuntime().availableProcessors()): Int = minOf(7, limit(available))
    fun clamp(requested: Int, available: Int = Runtime.getRuntime().availableProcessors()): Int = requested.coerceIn(1, limit(available))
    fun options(available: Int = Runtime.getRuntime().availableProcessors()): List<Int> = (1..limit(available)).toList()
}
