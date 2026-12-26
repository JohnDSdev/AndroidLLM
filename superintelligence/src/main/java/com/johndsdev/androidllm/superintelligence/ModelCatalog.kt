package com.johndsdev.androidllm.superintelligence

import org.json.JSONObject
import java.net.URL

object ModelCatalog {
    const val REPO = "plasmova/Superintelligence-1-GGUF"
    fun recommended(): String {
        val raw = URL("https://huggingface.co/api/models/$REPO").openConnection().apply { connectTimeout = 15000; readTimeout = 15000 }.getInputStream().bufferedReader().use { it.readText() }
        val files = JSONObject(raw).getJSONArray("siblings")
        val names = (0 until files.length()).map { files.getJSONObject(it).getString("rfilename") }
        val selected = names.firstOrNull { it.endsWith(".gguf", true) && it.contains("q4_k_m", true) }
            ?: names.firstOrNull { it.endsWith(".gguf", true) && it.contains("q8_0", true) }
            ?: error("No compatible quantized GGUF found in $REPO")
        val escaped = selected.split('/').joinToString("/") { java.net.URLEncoder.encode(it, "UTF-8").replace("+", "%20") }
        return "https://huggingface.co/$REPO/resolve/main/$escaped"
    }
}
