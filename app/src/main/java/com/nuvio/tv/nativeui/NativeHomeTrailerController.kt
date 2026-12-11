package com.nuvio.tv.nativeui

import android.view.Surface
import androidx.media3.common.MediaItem
import androidx.media3.common.PlaybackException
import androidx.media3.common.Player
import androidx.media3.common.VideoSize
import androidx.media3.exoplayer.ExoPlayer
import androidx.media3.exoplayer.source.DefaultMediaSourceFactory
import androidx.media3.exoplayer.source.MergingMediaSource
import com.nuvio.tv.core.player.TrailerPlayerPool
import com.nuvio.tv.data.trailer.YoutubeChunkedDataSourceFactory
import com.nuvio.tv.domain.model.MetaPreview

internal data class NativeFocusedTitle(val token:String,val item:MetaPreview,val hero:Boolean)
internal data class NativeTrailerRequest(val token:String,val url:String,val audio:String?,val muted:Boolean)

/** Main-thread adapter to the existing, application-owned preview player.
 * No new decoder pool and no movie/player source modifications. The GL
 * surface owns the SurfaceTexture; this class owns only player attachment. */
@androidx.annotation.OptIn(androidx.media3.common.util.UnstableApi::class)
internal class NativeHomeTrailerController(
    private val pool:TrailerPlayerPool,
    private val aspect:(Surface,Float)->Unit,
    private val ended:(Surface)->Unit
) {
    private val owner=Any()
    private var player:ExoPlayer?=null
    private var target:Surface?=null
    private var listener:Player.Listener?=null
    fun owns(surface:Surface)=target===surface

    fun attach(request:NativeTrailerRequest,surface:Surface){
        detach()
        val p=pool.acquire()?:return
        player=p;target=surface
        val l=object:Player.Listener {
            override fun onVideoSizeChanged(videoSize:VideoSize){
                if(owns(surface)&&videoSize.width>0&&videoSize.height>0)
                    aspect(surface,videoSize.width*videoSize.pixelWidthHeightRatio/videoSize.height)
            }
            override fun onPlaybackStateChanged(playbackState:Int){
                if(playbackState==Player.STATE_ENDED&&owns(surface))ended(surface)
            }
            override fun onPlayerError(error:PlaybackException){
                if(owns(surface))ended(surface)
            }
        }
        listener=l
        try{
            p.addListener(l);p.setVideoSurface(surface)
            p.volume=if(request.muted)0f else 1f
            if(request.audio.isNullOrBlank())p.setMediaItem(MediaItem.fromUri(request.url))
            else{
                val factory=DefaultMediaSourceFactory(YoutubeChunkedDataSourceFactory())
                p.setMediaSource(MergingMediaSource(factory.createMediaSource(MediaItem.fromUri(request.url)),
                    factory.createMediaSource(MediaItem.fromUri(request.audio))))
            }
            pool.onMediaLoaded(owner,request.url)
            p.prepare();p.playWhenReady=true
        }catch(t:Throwable){
            android.util.Log.w("RebornHome","Preview playback failed",t)
            ended(surface)
        }
    }
    fun detach(expected:Surface?=null){
        val old=target
        if(expected!=null&&old!==expected)return
        val p=player;val l=listener
        target=null;player=null;listener=null
        if(p!=null){
            if(l!=null)runCatching { p.removeListener(l) }
            if(old!=null)runCatching { p.clearVideoSurface(old) }
            pool.stopIfOwner(owner)
        }
    }
}
