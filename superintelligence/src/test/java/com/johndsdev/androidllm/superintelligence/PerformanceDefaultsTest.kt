package com.johndsdev.androidllm.superintelligence

import org.junit.Assert.*
import org.junit.Test

class PerformanceDefaultsTest {
    @Test fun sevenThreadsWhereAvailable() {
        assertEquals(7, CpuThreads.preferred(8))
        assertEquals(6, CpuThreads.preferred(6))
        assertEquals(2, CpuThreads.preferred(2))
        assertEquals(8, CpuThreads.clamp(9,8))
        assertEquals(4, CpuThreads.clamp(7,4))
        assertTrue(CpuThreads.options(8).containsAll(listOf(6,7,8)))
    }
    @Test fun fp16IsExplicitlyPreferred() {
        assertEquals("SI-F16.gguf",ModelCatalog.chooseFp16(listOf("SI-Q4_K_M.gguf","SI-F16.gguf")))
        assertTrue(ModelCatalog.isFp16("models/SI-FP16.GGUF"))
        assertFalse(ModelCatalog.isFp16("SI-Q8_0.gguf"))
        assertThrows(IllegalStateException::class.java) { ModelCatalog.chooseFp16(listOf("SI-Q4_K_M.gguf")) }
    }
}
