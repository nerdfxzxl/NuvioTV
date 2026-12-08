package com.nuvio.tv.nativeui

/** Provider URLs never cross into the C renderer. Per-generation registry
 * is immutable after publication; stale requests fail rather than reusing
 * another profile's artwork. Hash names are safe for Legacy's disk cache. */
internal class NativeHomeArtworkRegistry(private val generation: Long) {
    private val entries = linkedMapOf<String, String>()
    init { require(generation > 0) }

    @Synchronized fun register(url: String?): String {
        if (url.isNullOrBlank() || url.length > 16384 ||
            !(url.startsWith("https://", true) || url.startsWith("http://", true))) return ""
        val token = NativeHomeSnapshot.opaqueKey("$generation:$url")
        if (entries.size >= 24000 && token !in entries) return ""
        entries[token] = url
        return token
    }

    @Synchronized fun resolve(request: String): String? {
        if (!request.startsWith(PREFIX)) return null
        val key = request.removePrefix(PREFIX)
        if (key.length != 64 || key.any { it !in '0'..'9' && it !in 'a'..'f' }) return null
        return entries[key]
    }

    @Synchronized fun clear() = entries.clear()

    companion object {
        const val PREFIX = "https://reborn.invalid/art/"
        const val ROOT = "https://reborn.invalid/art"
    }
}
