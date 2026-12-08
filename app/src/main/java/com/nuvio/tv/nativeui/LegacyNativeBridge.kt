package com.nuvio.tv.nativeui

/**
 * Experimental JNI contract. Not activated in the app or loaded at startup.
 * The original renderer must have a single owning render thread before this
 * becomes the Home implementation. No player, network or account ownership
 * is transferred by this probe.
 */
internal object LegacyNativeBridge {
    fun loadProbe() {
        System.loadLibrary("reborn_legacy_home")
    }
    @JvmStatic external fun nativeRendererLinked(): Boolean
    /** Validation-only: never publishes catalog state from the caller thread. */
    @JvmStatic external fun nativeInspectCatalog(packet: ByteArray): IntArray
    @JvmStatic external fun nativeViewport(width: Int, height: Int, mobile: Boolean): FloatArray
    /** Returns row, column, then the native per-row remembered columns. */
    @JvmStatic external fun nativeMoveFocus(
        counts: IntArray, remembered: IntArray, row: Int, column: Int, dx: Int, dy: Int
    ): IntArray
}
