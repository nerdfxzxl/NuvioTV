package com.nuvio.tv.nativeui

import android.app.Activity
import android.content.Context
import android.content.Intent
import android.os.SystemClock
import com.nuvio.tv.ui.screens.home.HomeUiState
import kotlinx.coroutines.*
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.collectLatest
import java.util.concurrent.atomic.AtomicLong

/** One Activity owns SDL and the renderer. A process-recreated Activity has no
 * session and returns to the official shell. No serialized provider credentials. */
internal object NativeHomeSessions {
    @Volatile var active: NativeHomeSession? = null
    private val generations = AtomicLong(SystemClock.elapsedRealtimeNanos())
    fun nextGeneration(): Long = generations.incrementAndGet()
}

internal sealed interface NativeHomeResult {
    data class Title(val target: NativeHomeTarget) : NativeHomeResult
    data class Menu(val destination: Int) : NativeHomeResult
}

internal class NativeHomeSession(
    context: Context,
    val profileId: Int,
    val gestureMode: Boolean,
    private val state: StateFlow<HomeUiState>,
    private val profile: StateFlow<Int>
) {
    private val generation = NativeHomeSessions.nextGeneration()
    private val registry = NativeHomeArtworkRegistry(generation)
    private val artwork = NativeHomeArtwork(context,registry)
    private val scope = CoroutineScope(SupervisorJob()+Dispatchers.Main.immediate)
    private val snapshots = linkedMapOf<Long,NativeHomeSnapshot<NativeHomeTarget>>()
    private var sequence = 0L
    private var activity: Activity? = null
    private var closed = false
    var result: NativeHomeResult? = null
        private set

    fun attach(host: Activity) {
        if (closed || activity != null || profile.value != profileId) { host.finish(); return }
        activity = host
        try {
            if (!LegacyNativeBridge.nativeBeginCatalog(generation)) { host.finish(); return }
        } catch (_: LinkageError) { host.finish(); return }
        scope.launch {
            state.collectLatest { data ->
                if (profile.value != profileId) { host.finish(); return@collectLatest }
                if (!data.layoutPreferencesReady) return@collectLatest
                val next = ++sequence
                val snapshot = try {
                    withContext(Dispatchers.Default) {
                        projectNativeHome(data,generation,next,registry::register).snapshot
                    }
                } catch (_: IllegalArgumentException) { return@collectLatest }
                val packet = try { withContext(Dispatchers.Default) { snapshot.encode() } }
                    catch (_: IllegalArgumentException) { return@collectLatest }
                if (closed || profile.value != profileId) return@collectLatest
                snapshots[next] = snapshot
                val accepted = withContext(Dispatchers.Default) {
                    LegacyNativeBridge.nativeSubmitCatalog(packet,NativeHomeArtworkRegistry.ROOT)
                }
                if (!accepted) snapshots.remove(next)
            }
        }
        scope.launch {
            val started=SystemClock.elapsedRealtime()
            while (isActive) {
                if (profile.value != profileId) { host.finish(); break }
                val applied = LegacyNativeBridge.nativeAppliedCatalog()
                if (applied.size==2 && applied[0]==generation) {
                    val acknowledged=applied[1]
                    snapshots.keys.removeAll { it < acknowledged }
                    val a=LegacyNativeBridge.nativePollAction()
                    if (a != null && a.size==8 && a[0].toLongOrNull()==generation &&
                        a[1].toLongOrNull()==acknowledged && acknowledged>0) {
                        val kind=a[2].toIntOrNull()
                        val selected=when(kind) {
                            1,2 -> snapshots[acknowledged]?.resolveIdentity(
                                generation,acknowledged,a[3],a[4],a[5],
                                a[6].toIntOrNull()?:-1,a[7].toIntOrNull()?:-1
                            )?.let { NativeHomeResult.Title(it) }
                            3 -> a[6].toIntOrNull()?.let { NativeHomeResult.Menu(it) }
                            else -> null
                        }
                        if(selected!=null && profile.value==profileId) {
                            result=selected
                            host.setResult(Activity.RESULT_OK)
                            host.finish()
                            break
                        }
                    }
                    if (acknowledged==0L && SystemClock.elapsedRealtime()-started>15000L) {
                        host.finish(); break
                    }
                }
                delay(32)
            }
        }
    }
    fun fetchArtwork(method: String, url: String, timeout: Int): ByteArray =
        if (profile.value==profileId) artwork.fetch(method,url,timeout) else ByteArray(8)
    fun detach() {
        if (closed) return
        closed=true; scope.cancel(); registry.clear(); snapshots.clear(); activity=null
    }
}
