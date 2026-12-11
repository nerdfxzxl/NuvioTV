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
    styles: Map<String,NativeStyle> = emptyMap()): NativeSnapshot<NativeTarget,NativeRowTarget> {
    val art=NativeArtworkTokens(epoch)
    fun title(item: MetaPreview,base: String, occurrence: Int = 0) = NativeCard<NativeTarget>(
        opaque("title|${item.apiType}|${item.id}|$occurrence"),item.apiType,item.name,
        NativeTarget.Title(item,item.sourceAddonBaseUrl ?: base),art.register(item.poster),
        art.register(item.backdropUrl),art.register(item.logo),
        listOfNotNull(item.releaseInfo,item.runtime,item.imdbRating?.let { "IMDb $it" },item.genres.takeIf { it.isNotEmpty() }?.joinToString(", ")).joinToString(" · "),item.description.orEmpty())
    fun history(item: ContinueWatchingItem): NativeCard<NativeTarget> = when(item) {
        is ContinueWatchingItem.InProgress -> item.progress.let { p ->
            NativeCard(opaque("cw|${p.contentType}|${p.contentId}|${p.videoId}|${p.season}|${p.episode}"),p.contentType,p.name,
                NativeTarget.Continue(item),art.register(item.originalPoster?:p.poster),
                art.register(item.episodeThumbnail?:item.customLandscapePoster?:p.backdrop),art.register(p.logo),
                p.episodeTitle.orEmpty(),item.episodeDescription.orEmpty(),
                (p.progressPercentage.takeIf { it.isFinite() }?:0f).times(100).roundToInt(),p.season?:0,p.episode?:0)
        }
        is ContinueWatchingItem.NextUp -> item.info.let { p ->
            NativeCard(opaque("cw|${p.contentType}|${p.contentId}|${p.videoId}|${p.season}|${p.episode}"),p.contentType,p.name,
                NativeTarget.Continue(item),art.register(item.originalPoster?:p.poster),
                art.register(p.thumbnail?:item.customLandscapePoster?:p.backdrop),art.register(p.logo),
                p.episodeTitle.orEmpty(),p.episodeDescription.orEmpty(),0,p.season,p.episode)
        }
    }
    val rows=mutableListOf<NativeRow<NativeTarget,NativeRowTarget>>()
    var remaining=MAX_NATIVE_ITEMS
    fun append(key: String,name: String,catalogId: String,kind: NativeRowKind,target: NativeRowTarget,
        cards: List<NativeCard<NativeTarget>>,shape: Int=0,viewAll: Boolean=false) {
        if(rows.size>=MAX_NATIVE_ROWS || rows.any { it.key==key })return
        val bounded=cards.take(remaining);remaining-=bounded.size
        rows+=NativeRow(key,name,catalogId,kind,target,bounded,styles[key]?:NativeStyle(),shape,viewAll)
    }
    if(state.continueWatchingEnabled&&state.continueWatchingItems.isNotEmpty())
        append("continue_watching","Continue Watching","",NativeRowKind.CONTINUE,NativeRowTarget.History,
            state.continueWatchingItems.take(remaining).map(::history))
    if(state.upcomingItems.isNotEmpty())
        append("upcoming_section","Upcoming","",NativeRowKind.UPCOMING,NativeRowTarget.History,
            state.upcomingItems.take(remaining).map(::history))
    for(row in state.homeRows.ifEmpty { state.catalogRows.map { HomeRow.Catalog(it) } }) {
        if(rows.size>=MAX_NATIVE_ROWS)break
        when(row) {
            is HomeRow.Catalog -> {
                val c=row.row;val seen=HashMap<String,Int>()
                val cards=c.items.take(remaining).map { item ->
                    val key="${item.apiType}|${item.id}"
                    val n=seen.getOrDefault(key,0);seen[key]=n+1;title(item,c.addonBaseUrl,n)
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
                        NativeTarget.Folder(c.id,f.id),art.register(f.coverImageUrl),art.register(f.heroBackdropUrl),art.register(f.titleLogoUrl))
                }
                val shape=when(c.folders.firstOrNull()?.tileShape) { PosterShape.SQUARE->1;PosterShape.POSTER->2;else->0 }
                append(opaque("collection_${c.id}"),c.title,"",NativeRowKind.FOLDER,NativeRowTarget.Collection(c.id),cards,shape)
            }
        }
    }
    val heroes=if(state.heroSectionEnabled) state.heroItems.distinctBy { it.apiType to it.id }.take(6).map { title(it,"") } else emptyList()
    return NativeSnapshot(epoch,revision,rows,heroes,art)
}
