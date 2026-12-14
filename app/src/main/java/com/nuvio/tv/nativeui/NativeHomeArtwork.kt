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
    private val resolve: (Long,Long,String)->List<NativeArtworkChoice>?
) {
    private val app=context.applicationContext
    private val job=SupervisorJob()
    @Volatile private var profileArt:Pair<String,String>?=null
    fun setProfile(url:String?):String {
        val p=url?.takeIf { it.startsWith("https://",true)||it.startsWith("http://",true) }?.let { opaque("profile|$it") to it }
        profileArt=p;return p?.first.orEmpty()
    }
    private val icons=mapOf(
        "8a67d4390ce4dff3c993a7d5fde93fffbb8ecb1c000000000000000000000000" to "file:///android_asset/reborn-home/icons/imdb_supplied.png",
        "abb4ed88a18ebee201dfc2f2c37aeb47b99418ad000000000000000000000000" to "file:///android_asset/reborn-home/icons/menu_home.png",
        "6e8730551d2a431e9d9574da9dd01e3b827584d2000000000000000000000000" to "file:///android_asset/reborn-home/icons/portal.png",
        "9d8d097db1ba9f439e1a6b284b1829e865a8db82000000000000000000000000" to "file:///android_asset/reborn-home/icons/menu_library.png",
        "b3a91a3eab6d703df6238f34dbe47cbd265799e9000000000000000000000000" to "file:///android_asset/reborn-home/icons/menu_agenda.png",
        "800779424ed30db480fb917630f6798fcdf586fa000000000000000000000000" to "file:///android_asset/reborn-home/icons/menu_settings.png",
        "a1a324331f2dfbfd864bb682d0445a44cbf81858000000000000000000000000" to "file:///android_asset/reborn-home/icons/menu_search.png",
        "2e97a2c7e277f19104ec8be2fefb4df23bf9c095000000000000000000000000" to "file:///android_asset/reborn-home/icons/menu_guide.png",
        "a441d6bcd00f9d777adf40c930b4a8c3ddf64bb2000000000000000000000000" to "file:///android_asset/reborn-home/icons/menu_profile.png",
        "598fd4db21e021d3035cbe00484562896d9bea15000000000000000000000000" to "file:///android_asset/reborn-home/icons/pl_chevron-left.png",
        "5b41353a795a966f8e5cbd42e5ba20b1b5fca967000000000000000000000000" to "file:///android_asset/reborn-home/icons/pl_chevron-right.png",
        "d91648e473fde3e03ab89207d830adcf2daada47000000000000000000000000" to "file:///android_asset/reborn-home/icons/aj_info.png",
        "4b9edf7df92529802392be48140baeff2742e910000000000000000000000000" to "file:///android_asset/reborn-home/icons/aj_rows-3.png",
        "5cb8354be8a31d5337badb6a694cccf7a7461ce0000000000000000000000000" to "file:///android_asset/reborn-home/icons/aj_eye.png",
        "b038b9a994c150f225e94a3a6433984d079f6fcb000000000000000000000000" to "file:///android_asset/reborn-home/icons/aj_eye-off.png",
        "d92df7f15abd4422b66856530b533b88e2bace9e000000000000000000000000" to "file:///android_asset/reborn-home/icons/aj_ellipsis.png",
        "b7d6956b27001a240a39cd352059073f44327d78000000000000000000000000" to "file:///android_asset/reborn-home/icons/aj_play.png",
        "64c83784a91abb4a4f1f721d37965a2467f78e54000000000000000000000000" to "file:///android_asset/reborn-home/icons/pl_list.png",
        "a1849f849b5e7461b5656753cde43a5f08511799000000000000000000000000" to "file:///android_asset/reborn-home/icons/pl_rotate-ccw.png",
        "2a94114a13959529abb19fd96350a5aa1f18a354000000000000000000000000" to "file:///android_asset/reborn-home/icons/aj_minus.png",
        "a99b2cbac6dc34ac724ef772407e68a5743e6e5d000000000000000000000000" to "file:///android_asset/reborn-home/icons/aj_plus.png",
        "3ad5817c3320e305ad2bf4cefca97e4552e34e95000000000000000000000000" to "file:///android_asset/reborn-home/icons/aj_rotate-ccw-clock.png"
    )
    private fun resolveChoices(e:Long,r:Long,key:String):List<NativeArtworkChoice>? =
        (icons[key] ?: profileArt?.takeIf { it.first==key }?.second)?.let { listOf(NativeArtworkChoice(it)) } ?: resolve(e,r,key)
    fun close(){job.cancel()}
    fun decode(epoch: Long,revision: Long,key: String,limit: Int): ByteArray? {
        val choices=resolveChoices(epoch,revision,key)?:return null
        if(limit !in 1..1920)return null
        return try {
            runBlocking(Dispatchers.IO + job) {
                withTimeoutOrNull(15000L) {
                    for(choice in choices){
                        if(resolveChoices(epoch,revision,key)!=choices)return@withTimeoutOrNull null
                        val result=withTimeoutOrNull(if(choices.size==1)14000L else 4500L) {
                            SingletonImageLoader.get(app).execute(
                                ImageRequest.Builder(app).data(choice.url).size(limit,limit).allowHardware(false).build())
                        }
                        if(result !is SuccessResult)continue
                        val bitmap=result.image.toBitmap()
                        val w=bitmap.width;val h=bitmap.height
                        if(w !in 1..limit||h !in 1..limit||!choice.accepts(w,h))continue
                        val colors=IntArray(w*h);bitmap.getPixels(colors,0,w,0,0,w,h)
                        if(resolveChoices(epoch,revision,key)!=choices)return@withTimeoutOrNull null
                        return@withTimeoutOrNull ByteBuffer.allocate(8+colors.size*4).apply {
                            putInt(w);putInt(h)
                            colors.forEach { p ->
                                put((p ushr 16).toByte());put((p ushr 8).toByte());put(p.toByte());put((p ushr 24).toByte())
                            }
                        }.array()
                    }
                    null
                }
            }
        } catch (_: Exception) { null } catch (_: OutOfMemoryError) { null }
    }
}
