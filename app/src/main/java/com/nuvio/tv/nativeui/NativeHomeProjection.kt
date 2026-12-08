package com.nuvio.tv.nativeui

import com.nuvio.tv.domain.model.CatalogRow
import com.nuvio.tv.domain.model.MetaPreview
import com.nuvio.tv.domain.model.stableKey
import com.nuvio.tv.ui.screens.home.ContinueWatchingItem
import com.nuvio.tv.ui.screens.home.HomeRow
import com.nuvio.tv.ui.screens.home.HomeUiState
import kotlin.math.roundToInt

/** Preserve full official model identity in Kotlin, even when a native
 * display id must be shortened. Native playback is never the action target.
 */
internal sealed interface NativeHomeTarget {
    data class Title(val item: MetaPreview, val addonBaseUrl: String) : NativeHomeTarget
    data class Continue(val item: ContinueWatchingItem) : NativeHomeTarget
}

internal data class NativeHomeProjection(
    val snapshot: NativeHomeSnapshot<NativeHomeTarget>,
    val heroItems: List<MetaPreview>,
    val deferredCollections: List<HomeRow.CollectionRow>
)

/** This projection is not installed in HomeScreen yet. Artwork resolver is
 * an explicit boundary: it must return a local file token, not a provider URL.
 * Native collection/hero selection APIs are still to be integrated.
 */
internal fun projectNativeHome(
    state: HomeUiState,
    generation: Long,
    sequence: Long,
    artworkKey: (String?) -> String
): NativeHomeProjection {
    fun art(url: String?): String = artworkKey(url).takeIf {
        it.length <= 95 && NativeHomeSnapshot.validKey(it)
    }.orEmpty()
    fun kind(raw: String) = raw.takeIf { it.matches(Regex("[a-zA-Z0-9_-]{1,7}")) } ?: "other"
    fun rating(value: Float?) = value?.takeIf { it.isFinite() }?.let {
        (it.coerceIn(0f,10f) * 10f).roundToInt()
    } ?: 0
    fun meta(vararg values: String?) = values.filterNot { it.isNullOrBlank() }.joinToString(" · ")
    fun card(item: MetaPreview, row: CatalogRow): NativeHomeCard<NativeHomeTarget> =
        NativeHomeCard(
            nativeId = NativeHomeSnapshot.nativeId(item.id),
            type = kind(item.apiType), title = item.name,
            genres = item.genres.joinToString(" · "), meta = meta(item.releaseInfo,item.runtime),
            synopsis = item.description.orEmpty(), posterKey = art(item.poster),
            backdropKey = art(item.backdropUrl), logoKey = art(item.logo),
            rating = rating(item.imdbRating),
            target = NativeHomeTarget.Title(item,item.sourceAddonBaseUrl ?: row.addonBaseUrl)
        )
    fun cw(item: ContinueWatchingItem): NativeHomeCard<NativeHomeTarget> = when(item) {
        is ContinueWatchingItem.InProgress -> item.progress.let { p ->
            NativeHomeCard(
                nativeId = NativeHomeSnapshot.nativeId(p.contentId),
                type = kind(p.contentType), title = p.name, genres = item.genres.joinToString(" · "),
                meta = item.releaseInfo.orEmpty(), synopsis = item.episodeDescription.orEmpty(),
                posterKey = art(item.originalPoster ?: p.poster),
                backdropKey = art(item.episodeThumbnail ?: item.customLandscapePoster ?: p.backdrop),
                logoKey = art(p.logo), episodeTitle = p.episodeTitle.orEmpty(),
                rating = rating(item.episodeImdbRating),
                progress = (p.progressPercentage.takeIf { it.isFinite() } ?: 0f).times(100).roundToInt(),
                season = p.season ?: 0, episode = p.episode ?: 0,
                remainingMinutes = (p.remainingTime / 60000L).coerceIn(0L,100000L).toInt(),
                target = NativeHomeTarget.Continue(item)
            )
        }
        is ContinueWatchingItem.NextUp -> item.info.let { p ->
            NativeHomeCard(
                nativeId = NativeHomeSnapshot.nativeId(p.contentId),
                type = kind(p.contentType), title = p.name,
                genres = p.genres.joinToString(" · "), meta = p.releaseInfo.orEmpty(),
                synopsis = p.episodeDescription.orEmpty(), posterKey = art(item.originalPoster ?: p.poster),
                backdropKey = art(p.thumbnail ?: item.customLandscapePoster ?: p.backdrop),
                logoKey = art(p.logo), episodeTitle = p.episodeTitle.orEmpty(), rating = rating(p.imdbRating),
                season = p.season, episode = p.episode, target = NativeHomeTarget.Continue(item)
            )
        }
    }
    val rows = buildList<NativeHomeRow<NativeHomeTarget>> {
        if (state.continueWatchingEnabled && state.continueWatchingItems.isNotEmpty())
            add(NativeHomeRow("continue_watching","Continue Watching","series",cards=state.continueWatchingItems.map(::cw)))
        if (state.upcomingItems.isNotEmpty())
            add(NativeHomeRow("upcoming_section","Upcoming","series",cards=state.upcomingItems.map(::cw)))
        val ordered = state.homeRows.ifEmpty { state.catalogRows.map { HomeRow.Catalog(it) } }
        ordered.forEach { row ->
            when(row) {
                is HomeRow.Catalog -> row.row.let { c ->
                    add(NativeHomeRow("catalog_" + NativeHomeSnapshot.opaqueKey(c.stableKey()),
                        c.catalogName,c.apiType,explicitlyEmpty = c.items.isEmpty() && !c.isLoading && !c.hasMore,
                        cards=c.items.map { card(it,c) }))
                }
                is HomeRow.PlaceholderCatalog -> add(NativeHomeRow(
                    "catalog_" + NativeHomeSnapshot.opaqueKey(row.stableCatalogKey),
                    row.displayTitle,row.apiType,cards=emptyList()))
                is HomeRow.CollectionRow -> Unit
            }
        }
    }
    return NativeHomeProjection(NativeHomeSnapshot(generation,sequence,rows),
        state.heroItems.toList(), state.homeRows.filterIsInstance<HomeRow.CollectionRow>())
}
