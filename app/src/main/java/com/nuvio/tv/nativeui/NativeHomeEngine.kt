package com.nuvio.tv.nativeui

import androidx.annotation.Keep

/** The existing destination will own a single engine on its GL thread.
 * This is a library bridge, not an Activity or a second navigation owner.
 * All public engine calls must be on the creating thread. The artwork
 * callback runs on the native decoder thread; action delivery is on GL. */
@Keep
internal class NativeHomeEngine(
    config: NativeEngineConfig,
    private val artwork: NativeHomeArtwork,
    private val onAction: (NativeAction) -> Unit
) : AutoCloseable {
    private val owner = Thread.currentThread()
    private var handle: Long
    init {
        System.loadLibrary("reborn_home")
        handle = nativeCreate(config.values(), config.flags)
        check(handle != 0L) { "Native Home initialization failed" }
        nativeDepth(handle,config.depthMask,config.depthEdge,config.depthSheen,config.depthCoverage)
    }
    private fun live(): Long {
        check(Thread.currentThread() === owner) { "Native Home thread ownership violation" }
        check(handle != 0L) { "Native Home is closed" }
        return handle
    }
    fun configure(config: NativeEngineConfig):Boolean {
        val h=live();val ok=nativeConfigure(h,config.values(),config.flags)
        if(ok)nativeDepth(h,config.depthMask,config.depthEdge,config.depthSheen,config.depthCoverage)
        return ok
    }
    private external fun nativeDepth(handle:Long,mask:Int,edge:Int,sheen:Int,coverage:Int)
    fun attach(fonts: Array<String?>, gpuBytes: Long, cpuBytes: Long): Boolean {
        require(fonts.size == 6)
        return nativeAttach(live(), fonts, gpuBytes, cpuBytes)
    }
    fun detach() = nativeDetach(live())
    fun begin(epoch: Long) = nativeBegin(live(), epoch)
    fun submit(wire: ByteArray) = nativeSubmit(live(), wire)
    fun frame(width: Int, height: Int, nowMs: Long, dt: Float): Pair<Long, Long>? =
        nativeFrame(live(), width, height, nowMs, dt)?.let { it[0] to it[1] }
    fun key(key: Int, down: Boolean, repeat: Int, menuTop: Boolean) =
        nativeKey(live(), key, down, repeat, menuTop)
    fun activate(longPress: Boolean) = nativeActivate(live(), longPress)
    fun touch(mode: Boolean, event: Int, finger: Long, x: Float, y: Float, now: Long) = nativeTouch(live(), mode, event, finger, x, y, now)
    fun cancelInput() = nativeCancelInput(live())
    fun top() = nativeTop(live())
    fun menuMask(mask:Int)=nativeMenuMask(live(),mask)
    fun sidebarMode(selected:Int,backdrop:Int)=nativeSidebarMode(live(),selected,backdrop)
    fun sidebarPillBounds()=nativeSidebarPillBounds(live())
    private external fun nativeSidebarPillBounds(handle:Long):FloatArray?
    private external fun nativeSidebarMode(handle:Long,selected:Int,backdrop:Int)
    fun profile(name:String,avatar:String,color:Int,accent:Int=0xffffff)=nativeProfile(live(),name,avatar,color,accent)
    fun hold(down:Boolean,now:Long,channel:Boolean=false)=nativeHold(live(),down,now,channel)
    fun openAux(mode:Int)=nativeOpenAux(live(),mode)
    fun clockState(flags:Int,state:Int)=nativeClockState(live(),flags,state)
    fun clockCommand(held:Boolean)=nativeClockCommand(live(),held)
    private external fun nativeClockState(handle:Long,flags:Int,state:Int)
    private external fun nativeClockCommand(handle:Long,held:Boolean)
    private external fun nativeProfile(handle:Long,name:String,avatar:String,color:Int,accent:Int)
    private external fun nativeHold(handle:Long,down:Boolean,now:Long,channel:Boolean)
    private external fun nativeOpenAux(handle:Long,mode:Int)
    private external fun nativeMenuMask(handle:Long,mask:Int)
    fun videoFrame(token:String?,texture:Int,matrix:FloatArray?,aspect:Float,ready:Boolean)=nativeVideoFrame(live(),token,texture,matrix,aspect,ready)
    fun request(kind: NativeActionKind, row: Int, col: Int) =
        nativeRequest(live(), kind.wire, row, col)
    override fun close() {
        check(Thread.currentThread() === owner)
        if (handle != 0L) {
            val old = handle
            handle = 0
            nativeDestroy(old)
        }
    }
    @Keep private fun decodeArtwork(epoch: Long, revision: Long, key: String, limit: Int): ByteArray? =
        artwork.decode(epoch, revision, key, limit)
    @Keep private fun deliverAction(epoch: Long, revision: Long, kind: Int, row: Int, col: Int) {
        val type = NativeActionKind.entries.firstOrNull { it.wire == kind } ?: return
        onAction(NativeAction(epoch, revision, type, row, col))
    }
    private external fun nativeCreate(values: FloatArray, flags: Int): Long
    private external fun nativeConfigure(handle: Long, values: FloatArray, flags: Int): Boolean
    private external fun nativeAttach(handle: Long, fonts: Array<String?>, gpuBytes: Long, cpuBytes: Long): Boolean
    private external fun nativeDetach(handle: Long)
    private external fun nativeDestroy(handle: Long)
    private external fun nativeBegin(handle: Long, epoch: Long): Boolean
    private external fun nativeSubmit(handle: Long, wire: ByteArray): Boolean
    private external fun nativeFrame(handle: Long, width: Int, height: Int, now: Long, dt: Float): LongArray?
    private external fun nativeKey(handle: Long, key: Int, down: Boolean, repeat: Int, menuTop: Boolean): Int
    private external fun nativeActivate(handle: Long, longPress: Boolean): Boolean
    private external fun nativeRequest(handle: Long, kind: Int, row: Int, col: Int): Boolean
    private external fun nativeTouch(handle: Long, mode: Boolean, event: Int, finger: Long, x: Float, y: Float, now: Long)
    private external fun nativeCancelInput(handle: Long)
    private external fun nativeTop(handle: Long)
    private external fun nativeVideoFrame(handle:Long,token:String?,texture:Int,matrix:FloatArray?,aspect:Float,ready:Boolean)
}

internal data class NativeEngineConfig(
    val width: Float = 1920f, val height: Float = 1080f,
    val left: Float = 198f, val right: Float = 1816f,
    val posterScale: Float = 1f, val titleGap: Float = 1f,
    val rowGap: Float = 1f, val anchor: Float = 1f,
    val landscape: Boolean = false, val labels: Boolean = true,
    val focusBorder: Boolean = false, val hero: Boolean = true,
    val mobile: Boolean = false, val expand: Boolean = false,
    val instant: Boolean = false, val reduced: Boolean = false, val presentation:Int=13,
    val depthMask:Int=0,val depthEdge:Int=0,val depthSheen:Int=0,val depthCoverage:Int=0
) {
    fun values() = floatArrayOf(width,height,left,right,posterScale,titleGap,rowGap,anchor)
    val flags: Int get() = listOf(landscape,labels,focusBorder,hero,mobile,expand,instant,reduced)
         .foldIndexed(0) { index, mask, enabled -> if (enabled) mask or (1 shl index) else mask } or ((presentation and 31) shl 8)
}
