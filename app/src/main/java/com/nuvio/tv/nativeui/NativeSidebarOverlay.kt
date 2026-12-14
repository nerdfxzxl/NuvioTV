package com.nuvio.tv.nativeui

import android.app.Activity
import android.content.Context
import android.content.ContextWrapper
import android.graphics.Bitmap
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.view.PixelCopy
import android.opengl.EGL14
import android.opengl.EGLConfig
import android.opengl.GLES20
import android.opengl.GLUtils
import androidx.compose.foundation.Image
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.size
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.focus.focusProperties
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import java.nio.ByteBuffer
import kotlin.math.ceil
import kotlin.math.floor
import kotlin.math.abs
import androidx.activity.compose.BackHandler
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.viewinterop.AndroidView
import kotlinx.coroutines.suspendCancellableCoroutine
import kotlin.coroutines.resume

internal data class NativeSidebarScene(val selected:Int,val bitmap:Bitmap)
internal data class NativeSidebarFolder(val route:String,val title:String,val artwork:String?)

private fun activity(context:Context):Activity? {
    var current=context
    while(current is ContextWrapper){
        if(current is Activity)return current
        val next=current.baseContext
        if(next===current)return null
        current=next
    }
    return current as? Activity
}

/** Capture only this app's current visible page before mounting the native
 * surface. No filesystem persistence, network or device-wide capture. */
private suspend fun captureSidebarPage(context:Context):Bitmap? {
    if(Build.VERSION.SDK_INT<26)return null
    val window=activity(context)?.window?:return null
    val view=window.decorView
    if(view.width<=0||view.height<=0)return null
    val scale=minOf(1f,1280f/maxOf(view.width,view.height))
    val bitmap=try{Bitmap.createBitmap((view.width*scale).toInt().coerceAtLeast(1),(view.height*scale).toInt().coerceAtLeast(1),Bitmap.Config.ARGB_8888)}
        catch(_:OutOfMemoryError){return null}
    return suspendCancellableCoroutine { continuation ->
        try {
            PixelCopy.request(window,bitmap,{ result ->
                if(result==PixelCopy.SUCCESS&&continuation.isActive)continuation.resume(bitmap)
                else {bitmap.recycle();if(continuation.isActive)continuation.resume(null)}
            },Handler(Looper.getMainLooper()))
        }catch(_:Exception){bitmap.recycle();if(continuation.isActive)continuation.resume(null)}
    }
}

@Composable
internal fun NativeSidebarOverlay(
    selected:Int,mask:Int,profile:NativeHomeProfile,accent:Int,streaming:List<NativeSidebarFolder>,
    onFailure:()->Unit,onDismiss:()->Unit,onSelect:(Int,String?)->Unit
){
    val context=LocalContext.current
    val failed by rememberUpdatedState(onFailure)
    val dismiss by rememberUpdatedState(onDismiss)
    val select by rememberUpdatedState(onSelect)
    var capture by remember {mutableStateOf<Bitmap?>(null)}
    var surface by remember {mutableStateOf<NativeHomeSurface?>(null)}
    // The collapsed trigger has already been removed by the host. Wait for
    // its composited removal before sampling the underlying page.
    LaunchedEffect(Unit){
        repeat(2){withFrameNanos{}}
        val bitmap=captureSidebarPage(context)
        if(bitmap==null)failed() else capture=bitmap
    }
    BackHandler {surface?.dispatchBack()?:dismiss()}
    val bitmap=capture?:return
    val entries=remember {streaming.toList()}
    val tokens=remember {NativeArtworkTokens(1)}
    val snapshot=remember {
        val cards=entries.map { f ->NativeCard(opaque(f.route),"folder",f.title,f.route,poster=tokens.register(f.artwork)) }
        NativeSnapshot<String,String>(1,1,emptyList(),emptyList(),tokens,streaming=cards)
    }
    val native=remember(bitmap){
        val art=NativeHomeArtwork(context){e,r,key->if(e==1L&&r==1L)tokens.choices(key) else null}
        NativeHomeSurface(context,art,null,
            acknowledge={_,_->},
            onAction={a->
                if(a.epoch==1L&&a.revision==1L){
                    when {
                        a.kind==NativeActionKind.HOST&&a.col==119 -> dismiss()
                        a.kind==NativeActionKind.HOST -> select(a.col,null)
                        a.kind==NativeActionKind.FOLDER&&a.row==-2 -> entries.getOrNull(a.col)?.let {select(0,it.route)}
                    }
                }
            },
            onPresented={},
            onFailure={failed()},
            sidebarScene=NativeSidebarScene(selected,bitmap)
        ).apply {
            configure(NativeEngineConfig(hero=false))
            begin(1);submit(snapshot.encode());menuMask(mask);profile(profile,accent);setForeground(true)
        }
    }
    SideEffect{surface=native;native.menuMask(mask);native.profile(profile,accent)}
    DisposableEffect(native){
        val host=activity(context) as? com.nuvio.tv.MainActivity
        host?.activeNativeSidebar=native
        onDispose{if(host!=null&&host.activeNativeSidebar===native)host.activeNativeSidebar=null;native.close()}
    }
    AndroidView(factory={native},modifier=Modifier.fillMaxSize(),update={it.requestFocus()})
}


/** The idle pill is generated by the SAME native menu_draw and glass shader,
 * then composited as a small bitmap. No full-screen GL surface or continuous
 * rendering is kept alive on idle Compose pages. */
private data class SidebarPillImage(val bitmap:Bitmap,val x:Float,val y:Float,val w:Float,val h:Float)

private fun renderSidebarPill(context:Context,page:Bitmap,selected:Int):SidebarPillImage? {
    val w=page.width;val h=page.height
    val mobile=com.nuvio.tv.ui.util.PhoneNavigationPreferences.available(context)
    val edge=minOf(w,h).toFloat()
    val lw=if(mobile)1080f*w/edge else 1920f
    val lh=if(mobile)1080f*h/edge else 1080f
    val display=EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY)
    if(display==EGL14.EGL_NO_DISPLAY)return null
    var ctx=EGL14.EGL_NO_CONTEXT
    var buffer=EGL14.EGL_NO_SURFACE
    var engine:NativeHomeEngine?=null
    var texture=0
    var initialized=false
    val art=NativeHomeArtwork(context){_,_,_->null}
    try {
        check(EGL14.eglInitialize(display,IntArray(1),0,IntArray(1),0));initialized=true
        val attrs=intArrayOf(EGL14.EGL_SURFACE_TYPE,EGL14.EGL_PBUFFER_BIT,EGL14.EGL_RENDERABLE_TYPE,EGL14.EGL_OPENGL_ES2_BIT,
            EGL14.EGL_RED_SIZE,8,EGL14.EGL_GREEN_SIZE,8,EGL14.EGL_BLUE_SIZE,8,EGL14.EGL_ALPHA_SIZE,8,EGL14.EGL_NONE)
        val configs=arrayOfNulls<EGLConfig>(1);val count=IntArray(1)
        check(EGL14.eglChooseConfig(display,attrs,0,configs,0,1,count,0)&&count[0]>0)
        val config=checkNotNull(configs[0])
        ctx=EGL14.eglCreateContext(display,config,EGL14.EGL_NO_CONTEXT,intArrayOf(EGL14.EGL_CONTEXT_CLIENT_VERSION,2,EGL14.EGL_NONE),0)
        check(ctx!=EGL14.EGL_NO_CONTEXT)
        buffer=EGL14.eglCreatePbufferSurface(display,config,intArrayOf(EGL14.EGL_WIDTH,w,EGL14.EGL_HEIGHT,h,EGL14.EGL_NONE),0)
        check(buffer!=EGL14.EGL_NO_SURFACE&&EGL14.eglMakeCurrent(display,buffer,buffer,ctx))
        val native=NativeHomeEngine(NativeEngineConfig(width=lw,height=lh,left=if(lh>lw)48f else 54f,right=lw-(if(lh>lw)48f else 104f),hero=false,mobile=mobile,reduced=true),art){}
        engine=native
        check(native.attach(NativeHomeFonts.load(context),8L*1024*1024,8L*1024*1024))
        check(native.begin(1));check(native.submit(NativeSnapshot<String,String>(1,1,emptyList(),emptyList(),NativeArtworkTokens(1)).encode()))
        val names=IntArray(1);GLES20.glGenTextures(1,names,0);texture=names[0];check(texture!=0)
        GLES20.glBindTexture(GLES20.GL_TEXTURE_2D,texture)
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,GLES20.GL_TEXTURE_MIN_FILTER,GLES20.GL_LINEAR)
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,GLES20.GL_TEXTURE_MAG_FILTER,GLES20.GL_LINEAR)
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,GLES20.GL_TEXTURE_WRAP_S,GLES20.GL_CLAMP_TO_EDGE)
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,GLES20.GL_TEXTURE_WRAP_T,GLES20.GL_CLAMP_TO_EDGE)
        GLUtils.texImage2D(GLES20.GL_TEXTURE_2D,0,page,0)
        native.sidebarMode(selected+16,texture)
        var bounds:FloatArray?=null
        for(i in 0 until 30){
            native.frame(w,h,android.os.SystemClock.uptimeMillis(),.016f)
            bounds=native.sidebarPillBounds()
            if(bounds!=null)break
            Thread.sleep(12)
        }
        val p=bounds?:return null
        val sx=w/lw;val sy=h/lh
        val left=floor(34f*sx).toInt().coerceIn(0,w-1)
        val top=floor((p[1]-3)*sy).toInt().coerceIn(0,h-1)
        val right=ceil((p[0]+p[2]+3)*sx).toInt().coerceIn(left+1,w)
        val bottom=ceil((p[1]+p[3]+3)*sy).toInt().coerceIn(top+1,h)
        val cw=right-left;val ch=bottom-top
        val pixels=ByteBuffer.allocateDirect(cw*ch*4)
        GLES20.glReadPixels(left,h-bottom,cw,ch,GLES20.GL_RGBA,GLES20.GL_UNSIGNED_BYTE,pixels)
        check(GLES20.glGetError()==GLES20.GL_NO_ERROR)
        val colors=IntArray(cw*ch)
        val original=IntArray(cw*ch);page.getPixels(original,0,cw,left,top,cw,ch)
        for(y in 0 until ch)for(x in 0 until cw){
            val j=((ch-1-y)*cw+x)*4
            val r=pixels.get(j).toInt() and 255;val g=pixels.get(j+1).toInt() and 255;val b=pixels.get(j+2).toInt() and 255
            val u=(left+x+.5f)/sx;val v=(top+y+.5f)/sy
            val radius=p[3]*.5f
            val cx=u.coerceIn(p[0]+radius,p[0]+p[2]-radius)
            val inside=(u-cx)*(u-cx)+(v-p[1]-radius)*(v-p[1]-radius)<=radius*radius
            val old=original[y*cw+x]
            val changed=abs(r-(old shr 16 and 255))+abs(g-(old shr 8 and 255))+abs(b-(old and 255))>8
            // Preserve the actual sampled capsule; outside it retain only
            // changed arrow/edge pixels, leaving all other page content live.
            if(inside||changed)colors[y*cw+x]=(255 shl 24) or (r shl 16) or (g shl 8) or b
        }
        return SidebarPillImage(Bitmap.createBitmap(colors,cw,ch,Bitmap.Config.ARGB_8888),left.toFloat()/w,top.toFloat()/h,cw.toFloat()/w,ch.toFloat()/h)
    }catch(t:Throwable){
        android.util.Log.w("RebornSidebar","Native collapsed pill unavailable",t);return null
    }finally{
        art.close()
        runCatching { engine?.close() }
        if(texture!=0&&EGL14.eglGetCurrentContext()==ctx)GLES20.glDeleteTextures(1,intArrayOf(texture),0)
        if(initialized){
            EGL14.eglMakeCurrent(display,EGL14.EGL_NO_SURFACE,EGL14.EGL_NO_SURFACE,EGL14.EGL_NO_CONTEXT)
            if(buffer!=EGL14.EGL_NO_SURFACE)EGL14.eglDestroySurface(display,buffer)
            if(ctx!=EGL14.EGL_NO_CONTEXT)EGL14.eglDestroyContext(display,ctx)
            EGL14.eglReleaseThread()
        }
    }
}

@Composable
internal fun NativeCollapsedSidebarPill(selected:Int,onFailure:()->Unit,onExpand:()->Unit){
    val context=LocalContext.current
    val failed by rememberUpdatedState(onFailure)
    val expand by rememberUpdatedState(onExpand)
    var image by remember(selected){mutableStateOf<SidebarPillImage?>(null)}
    LaunchedEffect(selected){
        repeat(2){withFrameNanos{}}
        val page=captureSidebarPage(context)
        if(page==null){failed();return@LaunchedEffect}
        val result=try{withContext(Dispatchers.Default){renderSidebarPill(context,page,selected)}}finally{page.recycle()}
        if(result==null)failed() else image=result
    }
    val pill=image?:return
    DisposableEffect(pill){onDispose{pill.bitmap.recycle()}}
    BoxWithConstraints(Modifier.fillMaxSize()){
        Image(pill.bitmap.asImageBitmap(),contentDescription="Open sidebar",
            modifier=Modifier.offset(x=maxWidth*pill.x,y=maxHeight*pill.y)
                .size(maxWidth*pill.w,maxHeight*pill.h)
                .focusProperties { canFocus=false }.clickable { expand() })
    }
}
