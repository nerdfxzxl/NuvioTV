package com.nuvio.tv.nativeui

import android.content.Context
import coil3.SingletonImageLoader
import coil3.request.ImageRequest
import coil3.request.SuccessResult
import coil3.request.allowHardware
import coil3.toBitmap
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeoutOrNull
import java.nio.ByteBuffer

/** Called by native artwork workers, never the UI/render thread.
 * Uses the application singleton's existing image pipeline and caches.
 * Wire result: big-endian width, height, then tightly packed straight RGBA8. */
internal class NativeHomeArtwork(
    context: Context,
    private val resolve: (Long,Long,String)->String?
) {
    private val app=context.applicationContext
    private val job=SupervisorJob()
    fun close(){job.cancel()}
    fun decode(epoch: Long,revision: Long,key: String,limit: Int): ByteArray? {
        val url=resolve(epoch,revision,key)?:return null
        if(limit !in 1..1920)return null
        return try {
            runBlocking(Dispatchers.IO + job) {
                withTimeoutOrNull(15000L) {
                    val result=SingletonImageLoader.get(app).execute(
                        ImageRequest.Builder(app).data(url).size(limit,limit).allowHardware(false).build())
                    if(result !is SuccessResult)return@withTimeoutOrNull null
                    val bitmap=result.image.toBitmap()
                    val w=bitmap.width;val h=bitmap.height
                    if(w !in 1..limit || h !in 1..limit || w.toLong()*h>limit.toLong()*limit)return@withTimeoutOrNull null
                    val colors=IntArray(w*h);bitmap.getPixels(colors,0,w,0,0,w,h)
                    if(resolve(epoch,revision,key)!=url)return@withTimeoutOrNull null
                    ByteBuffer.allocate(8+colors.size*4).apply {
                        putInt(w);putInt(h)
                        colors.forEach { p ->
                            put((p ushr 16).toByte());put((p ushr 8).toByte());put(p.toByte());put((p ushr 24).toByte())
                        }
                    }.array()
                }
            }
        } catch (_: Exception) { null } catch (_: OutOfMemoryError) { null }
    }
}
