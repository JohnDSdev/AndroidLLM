package com.johndsdev.androidllm.superintelligence

import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File

@RunWith(AndroidJUnit4::class)
class RuntimeSmokeTest {
    @Test fun realModelGenerates() {
        val context = InstrumentationRegistry.getInstrumentation().targetContext
        val model = File(context.filesDir, "smoke.gguf")
        assertTrue("CI must stage the real Superintelligence-1 GGUF", model.isFile && model.length() > 1_000_000)
        NativeRuntime.load(model.absolutePath)
        try {
            val output = NativeRuntime.generate(listOf("system" to "Reasoning effort: none", "user" to "What is 2 + 2?"), 96, false)
            assertTrue("Empty model output", output.isNotBlank())
        } finally { NativeRuntime.close() }
    }
}
