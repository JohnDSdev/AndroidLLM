package com.johndsdev.androidllm.superintelligence

import org.json.JSONObject
import java.net.URL

object ModelCatalog {
    const val REPO = "plasmova/Superintelligence-1-GGUF"
    private val f16Pattern = Regex("(?:^|[-_.])(?:fp16|f16)(?:[-_.]|$)", RegexOption.IGNORE_CASE)
    fun isFp16(name: String): Boolean = name.endsWith(".gguf", true) && f16Pattern.containsMatchIn(name.substringAfterLast('/'))
    fun chooseFp16(names: List<String>): String = names.firstOrNull(::isFp16)
        ?: error("No FP16 GGUF found in $REPO. No smaller quant was substituted.")
    fun recommended(): String {
        val raw = URL("https://huggingface.co/api/models/$REPO").openConnection().apply { connectTimeout = 15000; readTimeout = 15000 }.getInputStream().bufferedReader().use { it.readText() }
        val meta = JSONObject(raw)
        val files = meta.getJSONArray("siblings")
        val names = (0 until files.length()).map { files.getJSONObject(it).getString("rfilename") }
        val selected = chooseFp16(names)
        val escaped = selected.split('/').joinToString("/") { java.net.URLEncoder.encode(it, "UTF-8").replace("+", "%20") }
        return "https://huggingface.co/$REPO/resolve/${meta.getString("sha")}/$escaped"
    }
}
