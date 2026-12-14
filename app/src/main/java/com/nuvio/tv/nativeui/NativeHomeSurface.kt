package com.nuvio.tv.nativeui

import android.content.Context
import android.app.ActivityManager
import android.graphics.Rect
import android.graphics.SurfaceTexture
import android.opengl.GLES11Ext
import android.opengl.GLES20
import com.nuvio.tv.core.player.TrailerPlayerPool
import android.opengl.EGL14
import android.opengl.EGLConfig
import android.opengl.EGLContext
import android.opengl.EGLDisplay
import android.opengl.EGLSurface
import android.os.Handler
import android.os.HandlerThread
import android.os.Looper
import android.os.SystemClock
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.Surface
import android.view.SurfaceHolder
import android.view.SurfaceView
import com.nuvio.tv.ui.util.PhoneNavigationPreferences
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicBoolean
import kotlin.math.abs

/** One SurfaceView in the existing Home destination, not an Activity.
 * UI sends commands; all EGL, JNI, cache and frame calls are serialized on
 * one HandlerThread. Context may survive a window loss via a pbuffer.
 * Surface destruction waits only for EGL window release, never artwork I/O. */
internal class NativeHomeSurface(
    context: Context,
    artwork: NativeHomeArtwork,
    trailerPool:TrailerPlayerPool?,
    private val acknowledge: (Long,Long)->Unit,
    private val onAction: (NativeAction)->Unit,
    private val onPresented: ()->Unit,
    private val onFailure: (String)->Unit,
    private val sidebarScene:NativeSidebarScene?=null
) : SurfaceView(context), SurfaceHolder.Callback, AutoCloseable {
    private val main=Handler(Looper.getMainLooper())
    private val closed=AtomicBoolean(false)
    private val thread=HandlerThread("RebornHomeGL").apply { start() }
    private val gl=Handler(thread.looper)
    private val renderer=Renderer(artwork)
    private var trailerRequest:NativeTrailerRequest?=null
    private val trailerController:NativeHomeTrailerController?=trailerPool?.let { NativeHomeTrailerController(it,
        aspect={ target,value -> post { it.videoAspect(target,value) } },
        ended={ target -> if(trailerControllerSurfaceIs(target))setTrailer(null) }) }
    private fun trailerControllerSurfaceIs(target:Surface):Boolean=trailerController?.owns(target)==true
    private val art=artwork
    private var foreground=false
    private var gesture=false
    private var pointer=-1
    private var armed=false
    private var longFired=false
    private var channelArmed=false
    private var channelFired=false
    private val channelHold=Runnable {
        if(channelArmed&&!channelFired&&hasWindowFocus()&&hasFocus()){
            channelFired=true;post { it.engine?.clockCommand(true) }
        }
    }
    private val hold=Runnable {
        if(armed&&!longFired&&hasWindowFocus()&&hasFocus()){
            longFired=true // Arm only; ACTION_UP owns the long-press activation.
        }
    }
    init {
        isFocusable=true;isFocusableInTouchMode=true
        if(sidebarScene!=null)setZOrderOnTop(true)
        holder.addCallback(this)
    }
    private fun post(f:(Renderer)->Unit) {
        if(!closed.get())gl.post { if(!closed.get())try { f(renderer) } catch(t:Throwable){renderer.fail(t)} }
    }
    fun setForeground(active:Boolean) {
        if(foreground==active)return
        foreground=active
        if(!active){cancelInput();setTrailer(null)}
        post { it.running=active; if(active)it.start() else it.stopWindow() }
    }
    fun setTrailer(request:NativeTrailerRequest?){
        val next=request.takeIf { foreground&&!closed.get() }
        if(trailerRequest==next)return
        trailerController?.detach()
        trailerRequest=next
        post { it.setVideo(next) }
    }
    private var lastConfig:NativeEngineConfig?=null
    fun configure(config:NativeEngineConfig){
        if(lastConfig==config)return
        lastConfig=config;post { it.config=config;it.applyConfig() }
    }
    fun begin(epoch:Long)=post {
        it.epoch=epoch;it.pending=null;it.actions.clear()
        it.engine?.let { e->check(e.begin(epoch));e.clockState(it.clockFlags,it.clockState) }
    }
    fun submit(wire:ByteArray)=post {
        val e=it.engine
        if(e==null)it.pending=wire else check(e.submit(wire))
    }
    fun top()=post { it.engine?.top() }
    fun openAux(mode:Int)=post { it.engine?.openAux(mode) }
    fun menuMask(mask:Int)=post { it.menuMask=mask;it.engine?.menuMask(mask) }
    private var lastClockState:Pair<Int,Int>?=null
    fun clockState(flags:Int,state:Int){
        val v=flags to state;if(lastClockState==v)return;lastClockState=v
        post { it.clockFlags=flags;it.clockState=state;it.engine?.clockState(flags,state) }
    }
    private var lastProfile:Pair<NativeHomeProfile,Int>?=null
    fun profile(info:NativeHomeProfile,accent:Int=0xffffff){
        if(lastProfile==(info to accent))return
        lastProfile=info to accent;val token=art.setProfile(info.avatarUrl)
        val color=runCatching { android.graphics.Color.parseColor(info.color) }.getOrDefault(0x1e88e5)
        post { it.profileName=info.name;it.profileAvatar=token;it.profileColor=color;it.accentColor=accent;it.engine?.profile(info.name,token,color,accent) }
    }
    override fun surfaceCreated(holder:SurfaceHolder) {
        val s=holder.surface
        post { it.window=s;it.start() }
    }
    override fun surfaceChanged(holder:SurfaceHolder,format:Int,width:Int,height:Int) {
        val s=holder.surface
        post { it.window=s;it.width=width;it.height=height;it.applyConfig();it.start() }
    }
    override fun surfaceDestroyed(holder:SurfaceHolder) {
        cancelInput();setTrailer(null)
        if(closed.get())return
        val latch=CountDownLatch(1)
        gl.post {
            try { renderer.window=null;renderer.stopWindow() }
            finally { latch.countDown() }
        }
        // Android owns the native window only until this callback returns.
        // No worker join is done here.
        if(!latch.await(2,TimeUnit.SECONDS))android.util.Log.e("RebornHome","EGL window release timed out")
    }
    fun dispatchBack()=post { it.engine?.key(4,true,0,false);it.engine?.key(4,false,0,false) }
    private fun cancelInput(){
        main.removeCallbacks(hold);main.removeCallbacks(channelHold);armed=false;longFired=false;channelArmed=false;channelFired=false;pointer=-1
        post { it.engine?.cancelInput() }
    }
    override fun onFocusChanged(gainFocus:Boolean,direction:Int,previouslyFocusedRect:Rect?) {
        super.onFocusChanged(gainFocus,direction,previouslyFocusedRect)
        if(!gainFocus)cancelInput()
    }
    override fun onWindowFocusChanged(hasWindowFocus:Boolean) {
        super.onWindowFocusChanged(hasWindowFocus)
        if(!hasWindowFocus)cancelInput()
    }
    override fun dispatchKeyEvent(event:KeyEvent):Boolean {
        val key=when(event.keyCode){
            KeyEvent.KEYCODE_DPAD_LEFT->0;KeyEvent.KEYCODE_DPAD_RIGHT->1
            KeyEvent.KEYCODE_DPAD_UP->2;KeyEvent.KEYCODE_DPAD_DOWN->3
            else->-1
        }
        if(key>=0){
            val action=event.action;val repeat=event.repeatCount
            if(action==KeyEvent.ACTION_DOWN||action==KeyEvent.ACTION_UP)
                post { it.engine?.key(key,action==KeyEvent.ACTION_DOWN,repeat,false) }
            return true
        }
        if(event.keyCode==KeyEvent.KEYCODE_CHANNEL_UP){
            if(event.action==KeyEvent.ACTION_DOWN&&event.repeatCount==0){
                channelArmed=true;channelFired=false;val now=event.eventTime
                post { it.engine?.hold(true,now,true) };main.postDelayed(channelHold,600L)
            }else if(event.action==KeyEvent.ACTION_UP){
                main.removeCallbacks(channelHold);val now=event.eventTime
                post { it.engine?.hold(false,now) }
                if(channelArmed&&!channelFired&&!event.isCanceled)post { it.engine?.clockCommand(false) }
                channelArmed=false;channelFired=false
            }
            return true
        }
        if(event.keyCode in listOf(KeyEvent.KEYCODE_DPAD_CENTER,KeyEvent.KEYCODE_ENTER,KeyEvent.KEYCODE_NUMPAD_ENTER)){
            if(sidebarScene!=null){if(event.action==KeyEvent.ACTION_UP&&!event.isCanceled)post { it.engine?.activate(false) };return true}
            if(event.action==KeyEvent.ACTION_DOWN){
                if(event.repeatCount==0){armed=true;longFired=false;val now=event.eventTime;post { it.engine?.hold(true,now) };main.postDelayed(hold,700L)}
            }else if(event.action==KeyEvent.ACTION_UP){
                main.removeCallbacks(hold)
                val now=event.eventTime;post { it.engine?.hold(false,now) }
                if(armed&&!event.isCanceled){
                    val elapsed=event.eventTime-event.downTime
                    if(elapsed>=700L)post { it.engine?.activate(true) }
                    else if(elapsed<200L)post { it.engine?.activate(false) }
                }
                armed=false;longFired=false
            }
            return true
        }
        if(event.keyCode==KeyEvent.KEYCODE_MENU){
            if(event.action==KeyEvent.ACTION_UP)post { it.engine?.activate(true) }
            return true
        }
        return super.dispatchKeyEvent(event)
    }
    /** The Activity's global phone recognizer must not emit duplicate events
     * for a touch on this focused native surface. */
    fun ownsTouch(event:MotionEvent):Boolean {
        val rect=Rect()
        return isShown&&hasFocus()&&getGlobalVisibleRect(rect)&&rect.contains(event.rawX.toInt(),event.rawY.toInt())
    }
    override fun onTouchEvent(event:MotionEvent):Boolean {
        if(width<=0||height<=0||closed.get())return false
        val action=event.actionMasked
        if(action==MotionEvent.ACTION_DOWN){
            requestFocusFromTouch()
            parent?.requestDisallowInterceptTouchEvent(true)
            gesture=PhoneNavigationPreferences.canIntercept(context,event);pointer=event.getPointerId(0)
        }
        if(action==MotionEvent.ACTION_POINTER_DOWN||action==MotionEvent.ACTION_CANCEL){
            cancelInput();return true
        }
        val index=event.findPointerIndex(pointer)
        if(index<0)return true
        val kind=when(action){MotionEvent.ACTION_DOWN->0;MotionEvent.ACTION_MOVE->1;MotionEvent.ACTION_UP->2;else->return true}
        val id=pointer.toLong();val x=(event.getX(index)/width).coerceIn(0f,1f);val y=(event.getY(index)/height).coerceIn(0f,1f)
        val mode=gesture;val now=event.eventTime
        post { it.engine?.touch(mode,kind,id,x,y,now) }
        if(action==MotionEvent.ACTION_UP){pointer=-1;parent?.requestDisallowInterceptTouchEvent(false);performClick()}
        return true
    }
    override fun performClick():Boolean { super.performClick();return true }
    override fun close(){
        if(!closed.compareAndSet(false,true))return
        main.removeCallbacks(hold);holder.removeCallback(this);trailerRequest=null;trailerController?.detach();art.close()
        gl.post { try { renderer.release() } finally { thread.quitSafely() } }
    }

    private class VideoBuffer(val texture:Int,val source:SurfaceTexture,val surface:Surface){
        val matrix=FloatArray(16);var framePending=false;var ready=false;var aspect=16f/9f
    }
    private inner class Renderer(private val artwork:NativeHomeArtwork) {
        var engine:NativeHomeEngine?=null
        var config=NativeEngineConfig()
        var menuMask=63
        var profileName="";var profileAvatar="";var profileColor=0x1e88e5;var accentColor=0xffffff
        var clockFlags=0;var clockState=0
        var epoch=0L
        var pending:ByteArray?=null
        val actions=ArrayList<NativeAction>()
        var running=false
        var window:Surface?=null
        var width=0;var height=0
        private var display:EGLDisplay=EGL14.EGL_NO_DISPLAY
        private var context:EGLContext=EGL14.EGL_NO_CONTEXT
        private var eglConfig:EGLConfig?=null
        private var buffer:EGLSurface=EGL14.EGL_NO_SURFACE
        private var screen:EGLSurface=EGL14.EGL_NO_SURFACE
        private var last=0L
        private var presented=false
        private var recoveries=0
        private var failed=false
        private var videoRequest:NativeTrailerRequest?=null
        private var video:VideoBuffer?=null
        private var sidebarTexture=0
        fun videoAspect(target:Surface,value:Float){video?.takeIf { it.surface===target }?.aspect=value.coerceIn(.2f,5f)}
        fun setVideo(request:NativeTrailerRequest?){
            if(videoRequest==request&&video!=null)return
            releaseVideo(EGL14.eglGetCurrentContext()==context&&context!=EGL14.EGL_NO_CONTEXT)
            videoRequest=request
            createVideo()
        }
        private fun createVideo(){
            val request=videoRequest?:return
            if(video!=null||context==EGL14.EGL_NO_CONTEXT||EGL14.eglGetCurrentContext()!=context)return
            val names=IntArray(1);var source:SurfaceTexture?=null
            try{
                GLES20.glGenTextures(1,names,0)
                check(names[0]!=0)
                val target=GLES11Ext.GL_TEXTURE_EXTERNAL_OES
                GLES20.glBindTexture(target,names[0])
                GLES20.glTexParameteri(target,GLES20.GL_TEXTURE_MIN_FILTER,GLES20.GL_LINEAR)
                GLES20.glTexParameteri(target,GLES20.GL_TEXTURE_MAG_FILTER,GLES20.GL_LINEAR)
                GLES20.glTexParameteri(target,GLES20.GL_TEXTURE_WRAP_S,GLES20.GL_CLAMP_TO_EDGE)
                GLES20.glTexParameteri(target,GLES20.GL_TEXTURE_WRAP_T,GLES20.GL_CLAMP_TO_EDGE)
                GLES20.glBindTexture(target,0)
                check(GLES20.glGetError()==GLES20.GL_NO_ERROR)
                val st=SurfaceTexture(names[0]);source=st
                val b=VideoBuffer(names[0],st,Surface(st));video=b
                st.setOnFrameAvailableListener({ b.framePending=true },gl)
                main.post {
                    if(!closed.get()&&foreground&&trailerRequest==request){
                        trailerController?.attach(request,b.surface)
                    }
                }
            }catch(t:Throwable){
                source?.release()
                if(names[0]!=0)GLES20.glDeleteTextures(1,names,0)
                video=null;videoRequest=null
                android.util.Log.w("RebornHome","Trailer texture unavailable; keeping artwork",t)
            }
        }
        private fun releaseVideo(valid:Boolean){
            engine?.videoFrame(null,0,null,0f,false)
            val b=video?:return;video=null
            b.source.setOnFrameAvailableListener(null)
            b.source.release()
            if(valid)GLES20.glDeleteTextures(1,intArrayOf(b.texture),0)
            main.post { trailerController?.detach(b.surface);b.surface.release() }
        }
        private fun updateVideo(){
            val b=video?:return;val request=videoRequest?:return
            try{
                if(b.framePending){b.framePending=false;b.source.updateTexImage();b.source.getTransformMatrix(b.matrix);b.ready=true}
                engine?.videoFrame(request.token,b.texture,b.matrix,b.aspect,b.ready)
            }catch(t:Throwable){
                android.util.Log.w("RebornHome","Trailer frame unavailable; keeping artwork",t)
                releaseVideo(true);videoRequest=null
                main.post { if(trailerRequest==request)setTrailer(null) }
            }
        }
        private val tick=Runnable { if(!closed.get())try{frame()}catch(t:Throwable){fail(t)} }
        fun applyConfig(){
            // Original Legacy layout.c: mobile canvas uses actual dimensions
            // divided by the short edge, including landscape phones.
            val mobile=PhoneNavigationPreferences.available(this@NativeHomeSurface.context)
            val c=if(mobile&&width>0&&height>0){
                val shortEdge=minOf(width,height).toFloat()
                val lw=1080f*width/shortEdge
                val lh=1080f*height/shortEdge
                val portrait=height>width
                config.copy(width=lw,height=lh,left=if(portrait)48f else 54f,
                    right=lw-(if(portrait)48f else 104f),mobile=true)
            }else config.copy(width=1920f,height=1080f,left=54f,right=1816f,mobile=false)
            engine?.let { check(it.configure(c)) }
        }
        private fun initEgl(){
            if(display!=EGL14.EGL_NO_DISPLAY)return
            display=EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY)
            check(display!=EGL14.EGL_NO_DISPLAY)
            check(EGL14.eglInitialize(display,IntArray(1),0,IntArray(1),0))
            val attrs=intArrayOf(EGL14.EGL_SURFACE_TYPE,EGL14.EGL_WINDOW_BIT or EGL14.EGL_PBUFFER_BIT,
                EGL14.EGL_RENDERABLE_TYPE,EGL14.EGL_OPENGL_ES2_BIT,EGL14.EGL_RED_SIZE,8,EGL14.EGL_GREEN_SIZE,8,
                EGL14.EGL_BLUE_SIZE,8,EGL14.EGL_ALPHA_SIZE,8,EGL14.EGL_NONE)
            val choices=arrayOfNulls<EGLConfig>(1);val count=IntArray(1)
            check(EGL14.eglChooseConfig(display,attrs,0,choices,0,1,count,0)&&count[0]>0)
            eglConfig=checkNotNull(choices[0])
            context=EGL14.eglCreateContext(display,eglConfig,EGL14.EGL_NO_CONTEXT,
                intArrayOf(EGL14.EGL_CONTEXT_CLIENT_VERSION,2,EGL14.EGL_NONE),0)
            check(context!=EGL14.EGL_NO_CONTEXT)
            buffer=EGL14.eglCreatePbufferSurface(display,eglConfig,intArrayOf(EGL14.EGL_WIDTH,1,EGL14.EGL_HEIGHT,1,EGL14.EGL_NONE),0)
            check(buffer!=EGL14.EGL_NO_SURFACE&&EGL14.eglMakeCurrent(display,buffer,buffer,context))
            if(engine==null){
                engine=NativeHomeEngine(config,artwork){a->if(actions.size<128)actions.add(a)}
                applyConfig();engine!!.menuMask(menuMask);engine!!.profile(profileName,profileAvatar,profileColor,accentColor)
                if(epoch>0)check(engine!!.begin(epoch))
                engine!!.clockState(clockFlags,clockState)
                pending?.let { check(engine!!.submit(it));pending=null }
            }
            // Legacy perfiltv.c Android GPU budget tiers. Keep the combined
            // Coil/JNI decode budget conservative because Java buffers coexist
            // with native RGBA; four workers only on higher-memory devices.
            val memory=ActivityManager.MemoryInfo().also {
                this@NativeHomeSurface.context.getSystemService(ActivityManager::class.java)?.getMemoryInfo(it)
            }
            val mb=memory.totalMem/(1024L*1024L)
            val gpuMb=when { mb<1500->32L;mb<2000->96L;mb<3000->160L;mb<4000->192L;else->256L }
            val cpuMb=if(mb>=2000&&!memory.lowMemory)48L else 24L
            check(engine!!.attach(NativeHomeFonts.load(this@NativeHomeSurface.context),if(sidebarScene==null)gpuMb*1024*1024 else 16L*1024*1024,if(sidebarScene==null)cpuMb*1024*1024 else 8L*1024*1024))
            if(sidebarScene!=null){
                val names=IntArray(1);GLES20.glGenTextures(1,names,0);sidebarTexture=names[0]
                check(sidebarTexture!=0)
                GLES20.glBindTexture(GLES20.GL_TEXTURE_2D,sidebarTexture)
                GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,GLES20.GL_TEXTURE_MIN_FILTER,GLES20.GL_LINEAR)
                GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,GLES20.GL_TEXTURE_MAG_FILTER,GLES20.GL_LINEAR)
                GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,GLES20.GL_TEXTURE_WRAP_S,GLES20.GL_CLAMP_TO_EDGE)
                GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,GLES20.GL_TEXTURE_WRAP_T,GLES20.GL_CLAMP_TO_EDGE)
                android.opengl.GLUtils.texImage2D(GLES20.GL_TEXTURE_2D,0,sidebarScene.bitmap,0)
                check(GLES20.glGetError()==GLES20.GL_NO_ERROR)
                engine!!.sidebarMode(sidebarScene.selected,sidebarTexture)
            }else createVideo()
        }
        fun start(){
            if(!running||failed||closed.get()||width<=0||height<=0)return
            val s=window?:return;if(!s.isValid)return
            initEgl()
            if(screen==EGL14.EGL_NO_SURFACE){
                screen=EGL14.eglCreateWindowSurface(display,eglConfig,s,intArrayOf(EGL14.EGL_NONE),0)
                check(screen!=EGL14.EGL_NO_SURFACE)
                check(EGL14.eglMakeCurrent(display,screen,screen,context))
                EGL14.eglSwapInterval(display,1);last=0;presented=false
            }
            gl.removeCallbacks(tick);gl.post(tick)
        }
        private fun frame(){
            if(!running||screen==EGL14.EGL_NO_SURFACE||window?.isValid!=true||failed)return
            val now=SystemClock.uptimeMillis()
            val dt=if(last==0L)1f/60 else ((now-last)/1000f).coerceIn(0f,.05f);last=now
            updateVideo()
            val ack=engine!!.frame(width,height,now,dt)
            val emitted=actions.toList();actions.clear()
            if(ack!=null||emitted.isNotEmpty())main.post {
                if(!closed.get()){
                    ack?.let { acknowledge(it.first,it.second) }
                    emitted.forEach(onAction)
                }
            }
            if(!EGL14.eglSwapBuffers(display,screen)){
                val error=EGL14.eglGetError()
                stopWindow()
                if(error==EGL14.EGL_CONTEXT_LOST&&recoveries++==0){destroyEgl(false);start();return}
                if(window?.isValid==true&&running&&recoveries++==0){start();return}
                if(window?.isValid==true)error("EGL swap failed: $error")
                return
            }
            recoveries=0
            if(!presented){presented=true;main.post { if(!closed.get())onPresented() }}
            gl.postDelayed(tick,1)
        }
        fun stopWindow(){
            gl.removeCallbacks(tick);engine?.cancelInput();actions.clear();last=0;presented=false
            if(screen!=EGL14.EGL_NO_SURFACE){
                EGL14.eglMakeCurrent(display,buffer,buffer,context)
                EGL14.eglDestroySurface(display,screen);screen=EGL14.EGL_NO_SURFACE
            }
        }
        private fun destroyEgl(valid:Boolean){
            stopWindow()
            releaseVideo(valid&&EGL14.eglGetCurrentContext()==context)
            if(display!=EGL14.EGL_NO_DISPLAY){
                if(!valid)EGL14.eglMakeCurrent(display,EGL14.EGL_NO_SURFACE,EGL14.EGL_NO_SURFACE,EGL14.EGL_NO_CONTEXT)
                if(valid&&sidebarTexture!=0)GLES20.glDeleteTextures(1,intArrayOf(sidebarTexture),0)
                sidebarTexture=0
                engine?.detach()
                EGL14.eglMakeCurrent(display,EGL14.EGL_NO_SURFACE,EGL14.EGL_NO_SURFACE,EGL14.EGL_NO_CONTEXT)
                if(buffer!=EGL14.EGL_NO_SURFACE)EGL14.eglDestroySurface(display,buffer)
                if(context!=EGL14.EGL_NO_CONTEXT)EGL14.eglDestroyContext(display,context)
                EGL14.eglTerminate(display)
            }
            screen=EGL14.EGL_NO_SURFACE;buffer=EGL14.EGL_NO_SURFACE;context=EGL14.EGL_NO_CONTEXT;display=EGL14.EGL_NO_DISPLAY
        }
        fun release(){running=false;try{destroyEgl(true);engine?.close();engine=null}finally{sidebarScene?.bitmap?.recycle()}}
        fun fail(t:Throwable){
            if(failed)return;failed=true;running=false
            android.util.Log.e("RebornHome","Native Home renderer failed",t)
            try { stopWindow() } catch(_:Throwable){}
            main.post { if(!closed.get())onFailure(t.message ?: "Native Home initialization failed") }
        }
    }
}
