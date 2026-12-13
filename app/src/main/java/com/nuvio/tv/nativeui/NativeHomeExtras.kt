package com.nuvio.tv.nativeui

import com.nuvio.tv.core.network.NetworkResult
import com.nuvio.tv.domain.model.MetaPreview
import com.nuvio.tv.domain.model.WatchedItem
import com.nuvio.tv.domain.model.isSeriesLikeType
import com.nuvio.tv.ui.screens.home.HomeViewModel
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.async
import kotlinx.coroutines.awaitAll
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.sync.Semaphore
import kotlinx.coroutines.sync.withPermit
import kotlinx.coroutines.withTimeoutOrNull
import java.text.SimpleDateFormat
import java.util.Calendar
import java.util.Locale

internal data class NativeGuideEntry(val item:MetaPreview,val base:String,val source:String)
internal data class NativeHomeExtras(val guideState:Int=0,val channels:List<NativeGuideEntry> = emptyList(),val stats:NativeStats=NativeStats(),val resume:NativePlaybackReturn?=null,val resumeProgress:com.nuvio.tv.domain.model.WatchProgress?=null)

/** Only configured, enabled channel catalogs are queried. No guessed M3U URL
 * or programme schedule. Use the original catalogue service and detail route. */
internal suspend fun loadNativeGuide(viewModel:HomeViewModel):NativeHomeExtras = coroutineScope {
    val installed=withTimeoutOrNull(10000){viewModel.addonRepository.getInstalledAddons().first()}
        ?:return@coroutineScope NativeHomeExtras(guideState=3)
    val sources=installed.filter { it.enabled }.flatMap { addon ->
        addon.catalogs.filter { c ->
            c.apiType.equals("channel",true) && !c.isSearchOnlyCatalog() &&
                c.extraRequired.all { name -> c.extra.any { it.name==name && !it.defaultValue.isNullOrBlank() } } &&
                c.extra.filter { it.isRequired }.all { !it.defaultValue.isNullOrBlank() }
        }.map { addon to it }
    }.take(12)
    val slots=Semaphore(3)
    val loaded=sources.map { (addon,c) ->
        async(Dispatchers.IO){
            slots.withPermit {
                try {
                    val result=withTimeoutOrNull(12000){
                        viewModel.catalogRepository.getCatalog(addon.baseUrl,addon.id,addon.displayName,c.id,c.name,c.apiType,
                            extraArgs=c.extra.mapNotNull { e -> e.defaultValue?.takeIf { it.isNotBlank() }?.let { e.name to it } }.toMap(),
                            supportsSkip=c.extraSupported.contains("skip")||c.extra.any { it.name=="skip" })
                            .first { it !is NetworkResult.Loading }
                    }
                    if(result is NetworkResult.Success)result.data.items.filter { it.apiType.equals("channel",true) }
                        .map { NativeGuideEntry(it,it.sourceAddonBaseUrl?:addon.baseUrl,addon.displayName) }
                    else null
                }catch(e:CancellationException){throw e}
                catch(_:Exception){null}
            }
        }
    }.awaitAll()
    val channels=loaded.filterNotNull().flatten().distinctBy { Triple(it.base,it.item.apiType,it.item.id) }.take(384)
    val state=when { loaded.isNotEmpty()&&loaded.all { it==null } -> 3;loaded.any { it==null } -> 4;else -> 2 }
    NativeHomeExtras(guideState=state,channels=channels)
}

/** Month counts from the active watch-history source. Never estimate watch
 * time from title runtimes or count unfinished items as completed. */
internal fun nativeMonthlyStats(items:List<WatchedItem>,now:Long=System.currentTimeMillis()):NativeStats {
    val month=Calendar.getInstance().apply { timeInMillis=now;set(Calendar.DAY_OF_MONTH,1);set(Calendar.HOUR_OF_DAY,0);set(Calendar.MINUTE,0);set(Calendar.SECOND,0);set(Calendar.MILLISECOND,0) }
    val end=(month.clone() as Calendar).apply { add(Calendar.MONTH,1) }.timeInMillis
    val count=month.getActualMaximum(Calendar.DAY_OF_MONTH)
    val days=MutableList(count){0}
    val valid=items.asSequence().filter { it.watchedAt>=month.timeInMillis&&it.watchedAt<end&&it.watchedAt<=now }
        .sortedByDescending { it.watchedAt }.distinctBy { listOf(it.contentType.lowercase(),it.contentId,it.season,it.episode) }.toList()
    val cursor=Calendar.getInstance()
    valid.forEach { cursor.timeInMillis=it.watchedAt;val day=cursor.get(Calendar.DAY_OF_MONTH)-1;if(day in days.indices)days[day]++ }
    val episodes=valid.filter { isSeriesLikeType(it.contentType)&&it.season!=null&&it.episode!=null }
    val movies=valid.count { it.contentType.equals("movie",true) }
    return NativeStats(2,SimpleDateFormat("MMMM yyyy",Locale.getDefault()).format(month.time),movies,episodes.size,
        episodes.map { it.contentId }.distinct().size,days.count { it>0 },days,
        valid.distinctBy { it.contentType to it.contentId }.take(5).map { it.title })
}

/** Process-local, profile-owned playback return. No player or persistence changes. */
internal data class NativePlaybackReturn(val profile:Int,val id:String,val type:String,val started:Long,val returned:Long)
internal object NativePlaybackNotice {
    private var playing:NativePlaybackReturn?=null
    private val state=kotlinx.coroutines.flow.MutableStateFlow<NativePlaybackReturn?>(null)
    val notice:kotlinx.coroutines.flow.StateFlow<NativePlaybackReturn?> = state
    fun enter(profile:Int,id:String?,type:String?){
        state.value=null
        playing=if(id.isNullOrBlank()||type.isNullOrBlank())null else NativePlaybackReturn(profile,id,type,System.currentTimeMillis(),0)
    }
    fun leave(profile:Int){val p=playing;playing=null;state.value=p?.takeIf { it.profile==profile }?.copy(returned=System.currentTimeMillis())}
    fun dismiss(profile:Int){if(state.value?.profile==profile)state.value=null}
    fun clearOther(profile:Int){if(playing?.profile!=profile)playing=null;if(state.value?.profile!=profile)state.value=null}
}

/** Profile-owned navigation request for a native auxiliary screen from the host drawer. */
internal object NativeHomeDestinationRequest {
    val request=kotlinx.coroutines.flow.MutableStateFlow<Pair<Int,Int>?>(null)
    fun open(profile:Int,mode:Int){if(mode in 1..2)request.value=profile to mode}
}
