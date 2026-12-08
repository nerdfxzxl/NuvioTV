package com.nuvio.tv.nativeui

import android.content.Context
import android.graphics.Bitmap
import coil3.SingletonImageLoader
import coil3.request.ImageRequest
import coil3.request.SuccessResult
import coil3.request.allowHardware
import coil3.toBitmap
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeoutOrNull
import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer

/** Invoked only by Legacy's artwork network worker through the host Activity.
 * Uses official Coil configuration (including custom artwork handling).
 * Never performs arbitrary Legacy HTTP requests or transfers credentials into C. */
internal class NativeHomeArtwork(
    context: Context,
    private val registry: NativeHomeArtworkRegistry
) {
    private val app = context.applicationContext

    fun fetch(method: String, request: String, timeoutMs: Int): ByteArray {
        val url = registry.resolve(request)
        if (method != "GET" || url == null) return response(404)
        return try {
            runBlocking(Dispatchers.IO) {
                withTimeoutOrNull(timeoutMs.coerceIn(1000,20000).toLong()) {
                    val result = SingletonImageLoader.get(app).execute(
                        ImageRequest.Builder(app).data(url).size(1280,1280)
                            .allowHardware(false).build()
                    )
                    if (result !is SuccessResult) return@withTimeoutOrNull response(404)
                    val bitmap = result.image.toBitmap()
                    if (bitmap.width.toLong() * bitmap.height > 2L * 1024 * 1024)
                        return@withTimeoutOrNull response(413)
                    val data = ByteArrayOutputStream()
                    val format = if (bitmap.hasAlpha()) Bitmap.CompressFormat.PNG else Bitmap.CompressFormat.JPEG
                    if (!bitmap.compress(format, 90, data) || data.size() > 8 * 1024 * 1024)
                        return@withTimeoutOrNull response(413)
                    // Reject a completed download after profile/session invalidation.
                    if (registry.resolve(request) != url) return@withTimeoutOrNull response(404)
                    response(200,data.toByteArray())
                } ?: response(0)
            }
        } catch (_: Exception) { response(0) }
          catch (_: OutOfMemoryError) { response(0) }
    }

    companion object {
        private fun response(status: Int, body: ByteArray = byteArrayOf()): ByteArray =
            ByteBuffer.allocate(8 + body.size).putInt(status).putInt(0).put(body).array()
    }
}
