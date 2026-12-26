package com.johndsdev.androidllm.superintelligence

import android.app.Activity
import android.content.Context
import android.view.View
import android.view.ViewGroup
import android.widget.EditText
import androidx.test.core.app.ActivityScenario
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import org.json.JSONArray
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File

@RunWith(AndroidJUnit4::class)
class RuntimeSmokeTest {
    private val context get()=InstrumentationRegistry.getInstrumentation().targetContext
    private fun find(view: View, predicate:(View)->Boolean):View? {
        if(predicate(view))return view
        if(view is ViewGroup)for(i in 0 until view.childCount) { find(view.getChildAt(i),predicate)?.let { return it } }
        return null
    }
    @Test fun armGreeting() {
        assertEquals("arm64-v8a",android.os.Build.SUPPORTED_ABIS.first())
        val model=File(context.filesDir,"smoke.gguf")
        assertTrue(model.isFile && model.length()>1_000_000)
        NativeRuntime.load(model.absolutePath)
        try {
            var tokens=0
            val output=NativeRuntime.generate(listOf("system" to "Reasoning effort: none","user" to "hi"),32,false,CpuThreads.preferred()) { p ->
                if(p.stage==NativeRuntime.Stage.GENERATE)tokens=maxOf(tokens,p.completed); true
            }
            assertTrue("ARM64 did not generate tokens",tokens>0)
            assertTrue("ARM64 greeting has no visible response",ToolProtocol.finalText(output).isNotBlank())
        } finally { NativeRuntime.close() }
    }
    @Test fun realModelStreamsAndChatUiFinishes() {
        val model=File(context.filesDir,"smoke.gguf")
        assertTrue("CI must stage the real Superintelligence-1 GGUF",model.isFile && model.length()>1_000_000)
        NativeRuntime.load(model.absolutePath)
        try {
            val stages=mutableSetOf<NativeRuntime.Stage>(); var tokens=0
            val output=NativeRuntime.generate(listOf("system" to "Reasoning effort: none","user" to "hi"),64,false,CpuThreads.clamp(7)) { p ->
                stages.add(p.stage); if(p.stage==NativeRuntime.Stage.GENERATE)tokens=maxOf(tokens,p.completed); true
            }
            assertTrue("Missing prompt or streaming callbacks: $stages",stages.containsAll(NativeRuntime.Stage.entries))
            assertTrue("No streamed tokens",tokens>0)
            assertTrue("No model text: $output",ToolProtocol.finalText(output).isNotBlank())
            var lowTokens=0
            NativeRuntime.generate(listOf("system" to "Reasoning effort: low","user" to "hi"),64,true,1) { p ->
                if(p.stage==NativeRuntime.Stage.GENERATE)lowTokens=maxOf(lowTokens,p.completed)
                lowTokens<4
            }
            assertTrue("Low-effort greeting produced no tokens",lowTokens>0)
        } finally { NativeRuntime.close() }
        // Exercise the exact user-facing path, not just a direct JNI call.
        val models=File(context.filesDir,"models").apply { mkdirs() }
        val imported=File(models,"Superintelligence-1-F16.gguf"); model.copyTo(imported,overwrite=true)
        val prefs=context.getSharedPreferences("si",Context.MODE_PRIVATE)
        prefs.edit().clear().putString("model",imported.name).putString("effort","none").putInt("threads_fast",CpuThreads.preferred()).commit()
        ActivityScenario.launch(MainActivity::class.java).use { scenario ->
            scenario.onActivity { activity ->
                val root=activity.window.decorView
                val input=find(root) { it is EditText } as EditText
                input.setText("hi")
                val send=find(root) { it.contentDescription=="Send" } ?: error("Send button missing")
                send.performClick()
            }
            val deadline=System.currentTimeMillis()+150_000
            var answer=""
            while(System.currentTimeMillis()<deadline) {
                val messages=JSONArray(prefs.getString("chat","[]"))
                if(messages.length()>1) {
                    val last=messages.getJSONObject(messages.length()-1)
                    if(last.getString("role")=="tool" && last.getString("text").startsWith("Error:")) error(last.getString("text"))
                    if(last.getString("role")=="assistant") { answer=last.getString("text"); break }
                }
                Thread.sleep(250)
            }
            assertTrue("Chat UI never returned a real answer: $answer",answer.isNotBlank() && !answer.startsWith("Model returned") && !answer.startsWith("The model produced"))
        }
    }
}
