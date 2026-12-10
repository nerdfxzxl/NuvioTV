package com.nuvio.tv.ui.screens.home

/** Legacy's 1920x1080 canvas mapped to 960x540 Compose logical units. */
internal object RebornHomeGeometry {
    const val WIDTH = 960f
    const val HEIGHT = 540f
    data class Viewport(val scale: Float, val width: Float, val height: Float)
    fun fit(availableWidth: Float, availableHeight: Float): Viewport? {
        if (!availableWidth.isFinite() || !availableHeight.isFinite() ||
            availableWidth <= 0f || availableHeight <= 0f) return null
        val scale = minOf(availableWidth / WIDTH, availableHeight / HEIGHT)
        return Viewport(scale, WIDTH * scale, HEIGHT * scale)
    }
}
