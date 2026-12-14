package com.nuvio.tv.nativeui

import com.nuvio.tv.domain.model.*
import com.nuvio.tv.ui.screens.home.*
import kotlin.math.roundToInt

internal sealed interface NativeTarget {
    data class Title(val item: MetaPreview, val addonBaseUrl: String) : NativeTarget
    data class Continue(val item: ContinueWatchingItem) : NativeTarget
    data class Folder(val collectionId: String,val folderId: String) : NativeTarget
}
internal sealed interface NativeRowTarget {
    data class Catalog(val row: CatalogRow): NativeRowTarget
    data class Loading(val key: String): NativeRowTarget
    data class Collection(val id: String): NativeRowTarget
    data object History: NativeRowTarget
}

internal fun projectNativeHome(state: HomeUiState,epoch: Long,revision: Long,
    styles: Map<String,NativeStyle> = emptyMap(), sortMode:ContinueWatchingSortMode=ContinueWatchingSortMode.DEFAULT,extras:NativeHomeExtras=NativeHomeExtras()): NativeSnapshot<NativeTarget,NativeRowTarget> {
    val art=NativeArtworkTokens(epoch)
    fun flags(item:MetaPreview):Int {
        val key=homeItemStatusKey(item.id,item.apiType)
        var f=0
        if(state.posterLibraryMembership[key]==true)f=f or 1
        if(state.posterLibraryMembership.containsKey(key))f=f or 2
        if(state.movieWatchedStatus[key]==true)f=f or 4
        if(state.librarySourceMode!=LibrarySourceMode.LOCAL)f=f or 8
        if(key in state.posterLibraryPending)f=f or 16
        if(key in state.movieWatchedPending)f=f or 32
        return f
    }
    fun wide(url:String?)=url?.takeIf { it.isNotBlank() }?.let { NativeArtworkChoice(it,true) }
    fun any(url:String?)=url?.takeIf { it.isNotBlank() }?.let { NativeArtworkChoice(it) }
    fun metahub(id:String,imdbId:String?=null,kind:String="background"):String? {
        val imdb=sequenceOf(imdbId,id).filterNotNull().map { it.substringBefore(':') }.firstOrNull { it.matches(Regex("tt[0-9]+")) }
        return imdb?.let { "https://images.metahub.space/$kind/medium/$it/img" }
    }
    fun backdrop(item:MetaPreview,hero:Boolean,repair:Boolean=false):String {
        // Legacy arte_por_formato: reject decoded portrait art in wide slots,
        // use a title background before the last-resort portrait. The hero
        // retains the clean original backdrop instead of a rating-poster variant.
        val customWide=!hero&&state.customPosterUrlPattern.isNotBlank()&&
            com.nuvio.tv.core.poster.CustomPosterScreen.HOME in state.customPosterEnabledScreens
        val sources=if(customWide)listOf(item.landscapePoster,item.background) else listOf(item.background,item.landscapePoster)
        val portrait=item.rawPosterUrl?:item.poster
        val clean=sources.filter { !it.isNullOrBlank()&&it!=item.poster&&it!=portrait }.mapNotNull(::wide)
        val fallback=listOfNotNull(wide(metahub(item.id,item.imdbId)))
        return art.registerChoices((if(repair)fallback+clean else clean+fallback)+listOfNotNull(any(item.poster),any(portrait)))
    }
    fun title(item: MetaPreview,base: String, occurrence: Int = 0,hero:Boolean=false,repair:Boolean=false) = NativeCard<NativeTarget>(
        opaque("title|${item.apiType}|${item.id}|$occurrence"),item.apiType,item.name,
        NativeTarget.Title(item,item.sourceAddonBaseUrl ?: base),art.registerChoices(if(repair)listOfNotNull(any(metahub(item.id,item.imdbId,"poster")),any(item.rawPosterUrl),any(item.poster),any(item.background)) else listOfNotNull(any(item.poster),any(item.rawPosterUrl),any(item.background))),
        backdrop(item,hero,repair),if(repair)art.registerChoices(listOfNotNull(any(metahub(item.id,item.imdbId,"logo")),any(item.logo))) else art.register(item.logo),
        listOfNotNull(item.releaseInfo,item.runtime,item.imdbRating?.let { "IMDb $it" },item.genres.takeIf { it.isNotEmpty() }?.joinToString(", "),item.ageRating).joinToString(" · "),item.description.orEmpty(),ratingTenths=(item.imdbRating?.takeIf { it.isFinite()&&it>0 }?.times(10)?.roundToInt()?:0).coerceIn(0,100),titleFlags=flags(item))
    fun cwArt(id:String,thumbnail:String?,landscape:String?,background:String?,poster:String?):String =
        art.registerChoices(listOfNotNull(wide(if(state.useEpisodeThumbnailsInCw)thumbnail else null),
            wide(landscape),wide(background?.takeUnless { it==poster }),wide(metahub(id)),any(poster)))
    fun rating(value:Float?):Int=(value?.takeIf { it.isFinite()&&it>0 }?.times(10)?.roundToInt()?:0).coerceIn(0,100)
    fun history(item: ContinueWatchingItem): NativeCard<NativeTarget> = when(item) {
        is ContinueWatchingItem.InProgress -> item.progress.let { p ->
            NativeCard(opaque("cw|${p.contentType}|${p.contentId}|${p.videoId}|${p.season}|${p.episode}"),p.contentType,p.name,
                NativeTarget.Continue(item),art.registerChoices(listOfNotNull(any(p.poster),any(item.originalPoster))),
                cwArt(p.contentId,item.episodeThumbnail,item.customLandscapePoster,p.backdrop,item.originalPoster?:p.poster),art.register(p.logo),
                p.episodeTitle.orEmpty(),item.episodeDescription.orEmpty(),
                (p.progressPercentage.takeIf { it.isFinite() }?:0f).times(100).roundToInt(),p.season?:0,p.episode?:0,
                remainingMinutes=if(p.duration>0) ((p.remainingTime/60000).coerceIn(0,100000)).toInt() else 0,
                ratingTenths=rating(item.episodeImdbRating))
        }
        is ContinueWatchingItem.NextUp -> item.info.let { p ->
            NativeCard(opaque("cw|${p.contentType}|${p.contentId}|${p.videoId}|${p.season}|${p.episode}"),p.contentType,p.name,
                NativeTarget.Continue(item),art.registerChoices(listOfNotNull(any(p.poster),any(item.originalPoster))),
                cwArt(p.contentId,p.thumbnail,item.customLandscapePoster,p.backdrop,item.originalPoster?:p.poster),art.register(p.logo),
                p.episodeTitle.orEmpty(),p.episodeDescription.orEmpty(),0,p.season,p.episode,
                ratingTenths=rating(p.imdbRating),nextUp=true,airLabel=if(!p.hasAired)p.airDateLabel.orEmpty() else "")
        }
    }
    val rows=mutableListOf<NativeRow<NativeTarget,NativeRowTarget>>()
    var remaining=MAX_NATIVE_ITEMS
    var streaming:List<NativeCard<NativeTarget>> = emptyList()
    fun append(key: String,name: String,catalogId: String,kind: NativeRowKind,target: NativeRowTarget,
        cards: List<NativeCard<NativeTarget>>,shape: Int=0,viewAll: Boolean=false) {
        if(rows.size>=MAX_NATIVE_ROWS || rows.any { it.key==key })return
        val bounded=cards.take(remaining);remaining-=bounded.size
        rows+=NativeRow(key,name,catalogId,kind,target,bounded,styles[key]?:NativeStyle(),shape,viewAll)
    }
    val historyItems=mergeNativeReturnProgress(state.continueWatchingItems,extras.resumeProgress)
    if(state.continueWatchingEnabled&&historyItems.isNotEmpty())
        append("continue_watching","Continue Watching","",NativeRowKind.CONTINUE,NativeRowTarget.History,
            orderedNativeHistory(historyItems,sortMode).take(remaining).map(::history))
    if(state.upcomingItems.isNotEmpty())
        append("upcoming_section","Upcoming","",NativeRowKind.UPCOMING,NativeRowTarget.History,
            state.upcomingItems.take(remaining).map(::history))
    for(row in state.homeRows.ifEmpty { state.catalogRows.map { HomeRow.Catalog(it) } }) {
        if(rows.size>=MAX_NATIVE_ROWS)break
        when(row) {
            is HomeRow.Catalog -> {
                val c=row.row;val seen=HashMap<String,Int>()
                val real=c.items.filterNot { it.id.startsWith("__placeholder_")||it.id.isBlank() }
                val fake=c.items.firstOrNull { it.id.startsWith("__placeholder_") }
                if(real.isEmpty()&&fake!=null){
                    val key=fake.id.removePrefix("__placeholder_").substringBeforeLast('_')
                    append(opaque(c.stableKey()),c.catalogName,"",NativeRowKind.LOADING,NativeRowTarget.Loading(key),emptyList())
                    continue
                }
                val repair=c.catalogName.trim().replace(Regex("\\s*[-–—]\\s*")," ").replace(Regex("\\s+")," ").let { name ->
                    listOf("Latest Malayalam","Latest Indian","Latest Malayalam Movies","Latest Indian Movies").any { name.equals(it,true) }
                }
                val cards=real.take(remaining).map { item ->
                    val key="${item.apiType}|${item.id}"
                    val n=seen.getOrDefault(key,0);seen[key]=n+1;title(item,c.addonBaseUrl,n,repair=repair)
                }
                append(opaque(c.stableKey()),c.catalogName,c.catalogId.takeIf { it.matches(Regex("[A-Za-z0-9_. -]{1,128}")) }.orEmpty(),
                    NativeRowKind.CATALOG,NativeRowTarget.Catalog(c),cards,viewAll=c.hasMore)
            }
            is HomeRow.PlaceholderCatalog -> append(opaque(row.stableCatalogKey),row.displayTitle,"",
                NativeRowKind.LOADING,NativeRowTarget.Loading(row.catalogKey),emptyList())
            is HomeRow.CollectionRow -> {
                val c=row.collection
                val cards=c.folders.take(remaining).map { f ->
                    NativeCard<NativeTarget>(opaque("folder|${c.id}|${f.id}"),"folder",f.title,
                        NativeTarget.Folder(c.id,f.id),art.register(f.coverImageUrl?.takeIf { it.isNotBlank() }?:c.backdropImageUrl),
                        art.register(f.heroBackdropUrl?.takeIf { it.isNotBlank() }?:f.coverImageUrl?.takeIf { it.isNotBlank() }?:c.backdropImageUrl),art.register(f.titleLogoUrl))
                }
                val shape=when(c.folders.firstOrNull()?.tileShape) { PosterShape.SQUARE->1;PosterShape.POSTER->2;else->0 }
                if(c.title.equals("Streaming",ignoreCase=true)&&streaming.isEmpty()){
                    streaming=cards;remaining-=cards.size
                }else append(opaque("collection_${c.id}"),c.title,"",NativeRowKind.FOLDER,NativeRowTarget.Collection(c.id),cards,shape)
            }
        }
    }
    val heroes=if(state.heroSectionEnabled) state.heroItems.filterNot { it.id.startsWith("__placeholder_")||it.id.isBlank() }.distinctBy { it.apiType to it.id }.take(6).map { title(it,"",hero=true) } else emptyList()
    val guide=extras.channels.take(384).map { c ->
        title(c.item,c.base).let { it.copy(id=opaque("guide|"+c.base+"|"+c.item.id),type="channel",meta=c.source) }
    }
    // Only offer a real, recently persisted unfinished playback matching this return.
    val notice=extras.resume
    val rr=if(notice!=null)rows.indexOfFirst { it.kind==NativeRowKind.CONTINUE } else -1
    val rc=if(rr>=0&&notice!=null)rows[rr].cards.indexOfFirst { card ->
        val p=((card.target as? NativeTarget.Continue)?.item as? ContinueWatchingItem.InProgress)?.progress
        p!=null&&p.contentId==notice.id&&p.contentType.equals(notice.type,true)&&
            p.lastWatched>=notice.started-5000&&p.lastWatched<=notice.returned+120000&&
            card.progress in 1..98
    }else -1
    return NativeSnapshot(epoch,revision,rows,heroes,art,streaming=streaming,guideState=extras.guideState,guide=guide,stats=extras.stats,
        resumeRow=if(rc>=0)rr else -1,resumeCol=rc)
}

/** Keep host sort policy (including split/unreleased items), but resolve
 * duplicate revisions of a paused title by lastWatched before projection.
 * Stable timestamp ties preserve the existing source order. */
internal fun orderedNativeHistory(items:List<ContinueWatchingItem>,mode:ContinueWatchingSortMode):List<ContinueWatchingItem>{
    fun key(item:ContinueWatchingItem)=when(item){
        is ContinueWatchingItem.InProgress -> item.progress.contentType to item.progress.contentId
        is ContinueWatchingItem.NextUp -> item.info.contentType to item.info.contentId
    }
    fun time(item:ContinueWatchingItem)=when(item){
        is ContinueWatchingItem.InProgress -> item.progress.lastWatched
        is ContinueWatchingItem.NextUp -> item.info.lastWatched
    }
    val latest=linkedMapOf<Pair<String,String>,ContinueWatchingItem>()
    for(item in items){
        val k=key(item);val previous=latest[k]
        if(previous==null||time(item)>time(previous))latest[k]=item
    }
    return sortContinueWatchingItems(latest.values.toList(),mode)
}

/** Bridge only a real confirmed recent repository position while Home's
 * metadata pipeline catches up. A newer canonical item always wins. */
internal fun mergeNativeReturnProgress(items:List<ContinueWatchingItem>,p:WatchProgress?):List<ContinueWatchingItem>{
    if(p==null||!p.isInProgress())return items
    val same=items.filter { item -> when(item){
        is ContinueWatchingItem.InProgress -> item.progress.contentId==p.contentId&&item.progress.contentType.equals(p.contentType,true)
        is ContinueWatchingItem.NextUp -> item.info.contentId==p.contentId&&item.info.contentType.equals(p.contentType,true)
    } }
    if(same.any { it.shufflePlayback||when(it){
        is ContinueWatchingItem.InProgress -> it.progress.lastWatched>=p.lastWatched
        is ContinueWatchingItem.NextUp -> it.info.lastWatched>=p.lastWatched
    } })return items
    val old=same.filterIsInstance<ContinueWatchingItem.InProgress>().firstOrNull {
        it.progress.season==p.season&&it.progress.episode==p.episode&&it.progress.videoId==p.videoId
    }
    val patch=old?.copy(progress=p)?:ContinueWatchingItem.InProgress(p)
    return listOf(patch)+items.filterNot { it in same }
}
