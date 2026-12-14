package com.nuvio.tv.nativeui

import android.app.Activity
import android.content.Context
import android.content.ContextWrapper
import android.graphics.Bitmap
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.view.PixelCopy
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
    DisposableEffect(native){onDispose{native.close()}}
    AndroidView(factory={native},modifier=Modifier.fillMaxSize(),update={it.requestFocus()})
}
