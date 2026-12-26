package com.johndsdev.androidllm.superintelligence

import org.jsoup.Jsoup
import java.net.URLEncoder
import java.net.URI

object WebSearch {
    data class Hit(val title: String, val url: String, val snippet: String)
    /** Never navigates to arbitrary model URLs. Sends only the query to a fixed search provider. */
    fun search(query: String): List<Hit> {
        require(query.isNotBlank() && query.length <= 256) { "Search query is empty or too long" }
        val encoded = URLEncoder.encode(query, "UTF-8")
        val doc = Jsoup.connect("https://html.duckduckgo.com/html/?q=$encoded&kp=1")
            .userAgent("AndroidLLM-SI/0.1")
            .timeout(15_000).maxBodySize(700_000).get()
        return doc.select(".result").mapNotNull { row ->
            val link = row.selectFirst(".result__a") ?: return@mapNotNull null
            val url = link.absUrl("href")
            val uri = runCatching { URI(url) }.getOrNull() ?: return@mapNotNull null
            if (uri.scheme != "https" || uri.host.isNullOrBlank()) return@mapNotNull null
            Hit(link.text().take(110), url.take(600), row.selectFirst(".result__snippet")?.text().orEmpty().take(200))
        }.take(3).also { if (it.isEmpty()) error("No search results (provider may be blocking automated requests).") }
    }
}
