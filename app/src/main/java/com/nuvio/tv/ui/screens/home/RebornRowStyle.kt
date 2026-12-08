package com.nuvio.tv.ui.screens.home

internal enum class RebornRowMode { PORTRAIT, LANDSCAPE, LARGE }

internal data class RebornRowStyle(
    val mode: RebornRowMode = RebornRowMode.PORTRAIT,
    val portrait: Int = 100,
    val landscape: Int = 100,
    val large: Int = 100,
    val pushNeighbors: Boolean = false,
    val instantExpansion: Boolean = false
) {
    val size: Int get() = when (mode) {
        RebornRowMode.PORTRAIT -> portrait
        RebornRowMode.LANDSCAPE -> landscape
        RebornRowMode.LARGE -> large
    }
    val scale: Float get() = size / 100f * if (mode == RebornRowMode.LARGE) 1.2f else 1f

    fun withSize(value: Int): RebornRowStyle {
        val clamped = value.coerceIn(MIN_SIZE, MAX_SIZE)
        return when (mode) {
            RebornRowMode.PORTRAIT -> copy(portrait = clamped)
            RebornRowMode.LANDSCAPE -> copy(landscape = clamped)
            RebornRowMode.LARGE -> copy(large = clamped)
        }
    }

    fun encode(): String = listOf(mode.name, portrait, landscape, large, pushNeighbors, instantExpansion).joinToString("|")

    companion object {
        const val MIN_SIZE = 75
        const val MAX_SIZE = 130
        fun decode(raw: String?): RebornRowStyle {
            val parts = raw?.split('|') ?: return RebornRowStyle()
            if (parts.size != 4 && parts.size != 6) return RebornRowStyle()
            val mode = RebornRowMode.entries.firstOrNull { it.name == parts[0] } ?: RebornRowMode.PORTRAIT
            fun size(index: Int) = (parts[index].toIntOrNull() ?: 100).coerceIn(MIN_SIZE, MAX_SIZE)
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
