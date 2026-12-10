package com.nuvio.tv.ui.screens.home

internal enum class RebornRowMode { PORTRAIT, LANDSCAPE, LARGE }

internal data class RebornRowStyle(
    val mode: RebornRowMode = RebornRowMode.PORTRAIT,
    val portrait: Int = DEFAULT_SIZE,
    val landscape: Int = DEFAULT_SIZE,
    val large: Int = DEFAULT_SIZE,
    val pushNeighbors: Boolean = false,
    val instantExpansion: Boolean = false
) {
    val size: Int get() = when (mode) {
        RebornRowMode.PORTRAIT -> portrait
        RebornRowMode.LANDSCAPE -> landscape
        RebornRowMode.LARGE -> large
    }
    val scale: Float get() = size / DEFAULT_SIZE.toFloat()

    fun withSize(value: Int): RebornRowStyle {
        val clamped = value.coerceIn(MIN_SIZE, maxSize(mode))
        return when (mode) {
            RebornRowMode.PORTRAIT -> copy(portrait = clamped)
            RebornRowMode.LANDSCAPE -> copy(landscape = clamped)
            RebornRowMode.LARGE -> copy(large = clamped)
        }
    }

    fun encode(): String = listOf(mode.name, portrait, landscape, large, pushNeighbors, instantExpansion).joinToString("|")

    companion object {
        const val MIN_SIZE = 72
        const val DEFAULT_SIZE = 126
        fun maxSize(mode: RebornRowMode) = when (mode) {
            RebornRowMode.PORTRAIT -> 300
            RebornRowMode.LANDSCAPE -> 260
            RebornRowMode.LARGE -> 340
        }
        fun decode(raw: String?): RebornRowStyle {
            val parts = raw?.split('|') ?: return RebornRowStyle()
            if (parts.size != 4 && parts.size != 6) return RebornRowStyle()
            val mode = RebornRowMode.entries.firstOrNull { it.name == parts[0] } ?: RebornRowMode.PORTRAIT
            fun size(index: Int) = (parts[index].toIntOrNull() ?: DEFAULT_SIZE).coerceIn(MIN_SIZE, maxSize(RebornRowMode.entries[index - 1]))
            return RebornRowStyle(mode, size(1), size(2), size(3),
                parts.getOrNull(4) == "true", parts.getOrNull(5) == "true")
        }
        fun step(repeatCount: Int): Int = when {
            repeatCount >= 12 -> 5
            repeatCount >= 5 -> 3
            else -> 1
        }
    }
}
