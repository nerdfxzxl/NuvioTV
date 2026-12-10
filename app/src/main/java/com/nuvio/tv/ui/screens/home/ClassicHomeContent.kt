package com.nuvio.tv.ui.screens.home

import com.nuvio.tv.ui.theme.NuvioTheme

import androidx.activity.compose.BackHandler
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.runtime.mutableStateMapOf
import com.nuvio.tv.LocalContentFocusRequester
import androidx.compose.animation.core.AnimationSpec
import androidx.compose.foundation.background
import androidx.compose.foundation.ExperimentalFoundationApi
import androidx.compose.foundation.gestures.BringIntoViewSpec
import androidx.compose.foundation.gestures.LocalBringIntoViewSpec
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyListPrefetchStrategy
import androidx.compose.foundation.lazy.LazyListState
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.runtime.derivedStateOf
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.runtime.snapshotFlow
import kotlinx.coroutines.flow.collectLatest
import androidx.compose.runtime.withFrameNanos
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch

import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.draw.drawWithContent
import androidx.compose.ui.focus.FocusDirection
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.input.key.onPreviewKeyEvent
import androidx.compose.ui.focus.focusProperties
import androidx.compose.ui.focus.focusRestorer
import androidx.compose.ui.focus.onFocusChanged
import androidx.compose.ui.platform.LocalDensity
import com.nuvio.tv.ui.util.dpadVerticalFastScroll
import com.nuvio.tv.ui.util.asStable
import androidx.compose.ui.unit.dp
import androidx.tv.material3.ExperimentalTvMaterial3Api
import com.nuvio.tv.domain.model.MetaPreview
import com.nuvio.tv.domain.model.Collection
import com.nuvio.tv.domain.model.CollectionFolder
import com.nuvio.tv.domain.model.legacyKey
import com.nuvio.tv.domain.model.stableItemKeys
import com.nuvio.tv.domain.model.stableKey
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.ui.Alignment
import androidx.compose.ui.graphics.Color
import com.nuvio.tv.ui.components.CatalogRowSection
import com.nuvio.tv.ui.components.CollectionRowSection
import com.nuvio.tv.ui.components.ContinueWatchingSection
import com.nuvio.tv.ui.components.LocalLandscapePosterMode
import com.nuvio.tv.core.poster.withCustomPosterUrls
import com.nuvio.tv.domain.model.ContinueWatchingCardStyle
import com.nuvio.tv.domain.model.PosterShape
import com.nuvio.tv.ui.components.HeroCarousel
import com.nuvio.tv.ui.components.HeroCarouselBackdrop
import com.nuvio.tv.ui.components.LoadingIndicator
import com.nuvio.tv.ui.components.LocalStartupSplashEnabled
import com.nuvio.tv.ui.components.PosterCardStyle
import androidx.compose.ui.res.stringResource
import androidx.tv.material3.MaterialTheme
import com.nuvio.tv.R

private class FocusSnapshot(
    var rowIndex: Int,
    var itemIndex: Int,
    var rowKey: String? = null
)

// Legacy logical 1920 x 1080 units map to 960 x 540 dp.
private val LEGACY_POSTER_WIDTH = 106.dp
private val LEGACY_POSTER_HEIGHT = 161.dp
private val CLASSIC_ROW_HEADER_FOCUS_INSET = 85.dp
private val CLASSIC_IMMERSIVE_FADE_DISTANCE = 280.dp

@OptIn(ExperimentalTvMaterial3Api::class, ExperimentalFoundationApi::class)
@Composable
fun ClassicHomeContent(
    uiState: HomeUiState,
    posterCardStyle: PosterCardStyle,
    focusState: HomeScreenFocusState,
    trailerPreviewUrls: Map<String, String>,
    trailerPreviewAudioUrls: Map<String, String>,
    onNavigateToDetail: (String, String, String) -> Unit,
    onContinueWatchingClick: (ContinueWatchingItem) -> Unit,
    onContinueWatchingStartFromBeginning: (ContinueWatchingItem) -> Unit = {},
    onContinueWatchingPlayManually: (ContinueWatchingItem) -> Unit = {},
    showContinueWatchingManualPlayOption: Boolean = false,
    onNavigateToCatalogSeeAll: (String, String, String) -> Unit,
    onNavigateToFolderDetail: (String, String) -> Unit = { _, _ -> },
    onRemoveContinueWatching: (String, Int?, Int?, Boolean) -> Unit,
    onMarkContinueWatchingWatched: (ContinueWatchingItem) -> Unit = {},
    isCatalogItemWatched: (MetaPreview) -> Boolean = { false },
    onCatalogItemLongPress: (MetaPreview, String) -> Unit = { _, _ -> },
    onRequestTrailerPreview: (MetaPreview) -> Unit,
    onItemFocus: (MetaPreview) -> Unit = {},
    catalogSeeAllLabel: String? = null,
    onSaveFocusState: (Int, Int, String?, Map<String, String>, Map<String, Int>, Map<String, String>, Int, Int) -> Unit,
    onFocusedRowKeyChanged: (String?) -> Unit = {},
    scrollToTopTrigger: Int = 0,
    onRequestLazyCatalogLoad: (String) -> Unit = {}
) {
    val defaultBringIntoViewSpec = LocalBringIntoViewSpec.current
    val density = LocalDensity.current
    val classicCatalogPosterCardStyle = remember(posterCardStyle) {
        posterCardStyle.copy(
            width = LEGACY_POSTER_WIDTH,
            height = LEGACY_POSTER_HEIGHT
        )
    }
    val classicSecondaryPosterCardStyle = remember(posterCardStyle) {
        posterCardStyle.copy(
            width = LEGACY_POSTER_WIDTH,
            height = LEGACY_POSTER_HEIGHT
        )
    }
    val classicLandscapeCatalogWidth = 159.dp
    val classicLandscapeCatalogHeight = 91.45.dp
    val globalLandscape = LocalLandscapePosterMode.current
    val classicContinueWatchingCardWidth = remember(classicCatalogPosterCardStyle, classicSecondaryPosterCardStyle, uiState.continueWatchingCardStyle, globalLandscape) {
        when (uiState.continueWatchingCardStyle) {
            ContinueWatchingCardStyle.POSTER -> if (globalLandscape) classicLandscapeCatalogWidth else classicCatalogPosterCardStyle.width
            ContinueWatchingCardStyle.WIDE -> if (globalLandscape) classicLandscapeCatalogWidth else classicSecondaryPosterCardStyle.width * 2.5f
            ContinueWatchingCardStyle.CARD -> if (globalLandscape) classicLandscapeCatalogWidth else 209.5.dp
        }
    }
    val classicContinueWatchingImageHeight = remember(classicCatalogPosterCardStyle, classicSecondaryPosterCardStyle, uiState.continueWatchingCardStyle, globalLandscape) {
        when (uiState.continueWatchingCardStyle) {
            ContinueWatchingCardStyle.POSTER -> if (globalLandscape) classicLandscapeCatalogHeight else classicCatalogPosterCardStyle.height
            ContinueWatchingCardStyle.WIDE -> if (globalLandscape) classicLandscapeCatalogHeight else classicSecondaryPosterCardStyle.width * 2.5f * 0.4f
            ContinueWatchingCardStyle.CARD -> if (globalLandscape) classicLandscapeCatalogHeight else 118.dp
        }
    }
    // Match catalog poster label style so CW poster titles look the same as catalog ones.
    val classicPosterTitleStyle = if (uiState.continueWatchingCardStyle == ContinueWatchingCardStyle.POSTER) {
        MaterialTheme.typography.titleMedium
    } else {
        null
    }

    // Nested prefetch: when LazyColumn prefetches a row ahead of scrolling,
    // pre-compose one ContentCard per nested row; bound work on low-RAM TVs.
    // This spreads the composition work and prevents frame spikes when a new row scrolls in.
    val nestedPrefetchStrategy = remember { LazyListPrefetchStrategy(nestedPrefetchItemCount = 1) }

    val scope = rememberCoroutineScope()
    val context = LocalContext.current
    val rowStyleStore = remember(context) { RebornRowStyleStore(context.applicationContext) }
    val rowStyleOverrides = remember { mutableStateMapOf<String, RebornRowStyle>() }
    var rowStyleTarget by remember { mutableStateOf<RebornRowStyleTarget?>(null) }
    val clockFocusRequester = remember { FocusRequester() }
    val cwDefaultMode = when (uiState.continueWatchingCardStyle) {
        ContinueWatchingCardStyle.POSTER -> RebornRowMode.PORTRAIT
        ContinueWatchingCardStyle.CARD -> RebornRowMode.LANDSCAPE
        ContinueWatchingCardStyle.WIDE -> RebornRowMode.LARGE
    }
    val cwDefaultStyle = RebornRowStyle(mode = cwDefaultMode)
    val columnListState = rememberLazyListState(
        initialFirstVisibleItemIndex = focusState.verticalScrollIndex,
        initialFirstVisibleItemScrollOffset = focusState.verticalScrollOffset,
        prefetchStrategy = nestedPrefetchStrategy
    )
    val verticalBringIntoViewSpec = remember(density, defaultBringIntoViewSpec, columnListState) {
        val topInsetPx = with(density) { CLASSIC_ROW_HEADER_FOCUS_INSET.toPx() }
        @Suppress("DEPRECATION", "OVERRIDE_DEPRECATION")
        object : BringIntoViewSpec {
            override val scrollAnimationSpec: AnimationSpec<Float> =
                defaultBringIntoViewSpec.scrollAnimationSpec

            override fun calculateScrollDistance(
                offset: Float,
                size: Float,
                containerSize: Float
            ): Float {
                val distance = offset - topInsetPx
                if (kotlin.math.abs(distance) < 1f) return 0f
                if (distance < 0f && !columnListState.canScrollBackward) return 0f
                return distance
            }
        }
    }

    // Scroll to top when triggered from sidebar Home button.
    LaunchedEffect(scrollToTopTrigger) {
        if (scrollToTopTrigger > 0) {
            columnListState.scrollToItem(0, 0)
        }
    }

    LaunchedEffect(focusState.verticalScrollIndex, focusState.verticalScrollOffset) {
        val targetIndex = focusState.verticalScrollIndex
        val targetOffset = focusState.verticalScrollOffset
        if (columnListState.firstVisibleItemIndex == targetIndex &&
            columnListState.firstVisibleItemScrollOffset == targetOffset
        ) {
            return@LaunchedEffect
        }
        if (targetIndex > 0 || targetOffset > 0) {
            columnListState.scrollToItem(
                targetIndex,
                targetOffset
            )
        }
    }

    val currentFocusSnapshot = remember {
        FocusSnapshot(
            rowIndex = focusState.focusedRowIndex,
            itemIndex = focusState.focusedItemIndex,
            rowKey = focusState.focusedRowKey
        )
    }

    // Store scroll state for each row to persist position during recycling
    val rowStates = remember { mutableMapOf<String, LazyListState>() }
    val rowFocusRequesters = remember { mutableMapOf<String, FocusRequester>() }
    val rowFocusedItemIndex = remember { mutableMapOf<String, Int>() }
    val rowFocusedItemKeys = remember { focusState.focusedItemKeyByRow.toMutableMap() }
    // Item keys of each row as they were when its focused index was last recorded, so the index
    // can be relocated when a refresh shifts the row instead of pointing at a new card.
    val previousRowItemKeys = remember { mutableMapOf<String, List<String>>() }
    val cwItemFocusRequesters = remember { mutableMapOf<Int, FocusRequester>() }
    val upcomingItemFocusRequesters = remember { mutableMapOf<Int, FocusRequester>() }
    val cwRowFocusRequester = remember { FocusRequester() }
    val upcomingRowFocusRequester = remember { FocusRequester() }
    // Saveable so the rows come back where they were left after navigating away and
    // returning. The restorer picks the first visible card when the remembered one is
    // off screen, so the scroll has to survive too, not just the index.
    val cwListState = rememberLazyListState()
    val upcomingListState = rememberLazyListState()
    val lastFocusedCwIndex = rememberSaveable { mutableIntStateOf(-1) }
    val lastFocusedUpcomingIndex = rememberSaveable { mutableIntStateOf(-1) }

    // Improved Back navigation: when focused item is not the first in a row,
    // scroll the row to the start and focus the first item instead of opening the sidebar.
    // Disabled when content doesn't have focus (e.g. sidebar is open).
    val contentHasFocus = remember { mutableStateOf(false) }
    val cwFocusedIndex = remember { mutableIntStateOf(-1) }
    // Observable version of currentFocusSnapshot.rowKey so BackHandler recomposes
    // when focus moves between CW/Upcoming and catalog rows.
    val activeRowKeyState = remember { mutableStateOf<String?>(null) }
    val activeItemIndex = remember { mutableIntStateOf(0) }
    var pendingFirstRow by remember { mutableStateOf<String?>(null) }
    LaunchedEffect(pendingFirstRow) {
        if (pendingFirstRow != null) {
            delay(1500)
            pendingFirstRow = null
        }
    }
    val cwPendingScrollToStart = remember { mutableIntStateOf(0) }
    val upcomingPendingScrollToStart = remember { mutableIntStateOf(0) }
    val heroVisibleForBack = uiState.heroSectionEnabled && uiState.heroItems.isNotEmpty()
    val heroFocusRequester = remember { FocusRequester() }
    BackHandler(enabled = rowStyleTarget == null && contentHasFocus.value && run {
        if (activeRowKeyState.value == null) return@run false
        activeItemIndex.intValue > 0 || heroVisibleForBack
    }) {
        val rowKey = activeRowKeyState.value ?: return@BackHandler
        val isCw = rowKey == "continue_watching"
        val isUpcoming = rowKey == "upcoming_section"
        val itemIndex = activeItemIndex.intValue
        if (itemIndex <= 0 && heroVisibleForBack) {
            scope.launch {
                columnListState.scrollToItem(0, 0)
                repeat(8) {
                    withFrameNanos { }
                    if (runCatching { heroFocusRequester.requestFocus(FocusDirection.Enter) }.getOrDefault(false)) return@launch
                }
            }
            return@BackHandler
        }
        if (isCw || isUpcoming) {
            cwFocusedIndex.intValue = 0
            currentFocusSnapshot.itemIndex = 0
            if (isCw) cwPendingScrollToStart.intValue++ else upcomingPendingScrollToStart.intValue++
        } else {
            pendingFirstRow = rowKey
            scope.launch { rowStates[rowKey]?.scrollToItem(0, 0) }
        }
    }

    var restoringFocus by remember { mutableStateOf(focusState.hasSavedFocus) }
    var initialFocusClaimed by remember { mutableStateOf(false) }
    val shouldRequestInitialFocus = !initialFocusClaimed && !focusState.hasSavedFocus &&
        focusState.verticalScrollIndex == 0 && focusState.verticalScrollOffset == 0
    val visibleHomeRows = remember(uiState.homeRows, uiState.catalogRows) {
        if (uiState.homeRows.isNotEmpty()) {
            uiState.homeRows
        } else {
            uiState.catalogRows.filter { it.items.isNotEmpty() }.map { HomeRow.Catalog(it) }
        }
    }
    val visibleRowKeys = remember(visibleHomeRows) {
        visibleHomeRows.mapTo(mutableSetOf()) { row ->
            when (row) {
                is HomeRow.Catalog -> row.row.stableKey()
                is HomeRow.CollectionRow -> "collection_${row.collection.id}"
                is HomeRow.PlaceholderCatalog -> row.stableCatalogKey
            }
        }
    }

    LaunchedEffect(visibleRowKeys) {
        rowStates.keys.retainAll(visibleRowKeys)
        rowFocusRequesters.keys.retainAll(visibleRowKeys)
        rowFocusedItemIndex.keys.retainAll(visibleRowKeys)
        previousRowItemKeys.keys.retainAll(visibleRowKeys)
    }

    DisposableEffect(Unit) {
        onDispose {
            onSaveFocusState(
                columnListState.firstVisibleItemIndex,
                columnListState.firstVisibleItemScrollOffset,
                currentFocusSnapshot.rowKey,
                rowFocusedItemKeys.toMap(),
                focusState.catalogRowScrollStates + rowStates.mapValues { it.value.firstVisibleItemIndex },
                focusState.catalogRowScrollAnchors + rowStates.mapNotNull { (key, state) ->
                    previousRowItemKeys[key]?.getOrNull(state.firstVisibleItemIndex)?.let { key to it }
                }.toMap(),
                currentFocusSnapshot.rowIndex,
                currentFocusSnapshot.itemIndex
            )
        }
    }

    val heroVisible = uiState.heroSectionEnabled && uiState.heroItems.isNotEmpty()

    val heroExpected = uiState.heroSectionEnabled
    val heroResolved = !heroExpected || heroVisible
    var heroDeferTimedOut by remember { mutableStateOf(false) }
    LaunchedEffect(shouldRequestInitialFocus, heroExpected) {
        if (!shouldRequestInitialFocus || !heroExpected) return@LaunchedEffect
        delay(350)
        heroDeferTimedOut = true
    }
    val deferContentFocus = shouldRequestInitialFocus && !heroResolved && !heroDeferTimedOut

    LaunchedEffect(shouldRequestInitialFocus, heroVisible) {
        if (!shouldRequestInitialFocus || !heroVisible) return@LaunchedEffect
        columnListState.scrollToItem(0)
        repeat(8) {
            withFrameNanos { }
            val focused = runCatching { heroFocusRequester.requestFocus(FocusDirection.Enter) }
                .getOrDefault(false)
            if (focused) {
                initialFocusClaimed = true
                return@LaunchedEffect
            }
        }
    }

    val shouldRestoreHeroFocus = restoringFocus && heroVisible &&
        focusState.focusedRowKey == "hero_carousel"
    LaunchedEffect(shouldRestoreHeroFocus) {
        if (!shouldRestoreHeroFocus) return@LaunchedEffect
        columnListState.scrollToItem(0)
        repeat(8) {
            withFrameNanos { }
            val focused = runCatching { heroFocusRequester.requestFocus(FocusDirection.Enter) }
                .getOrDefault(false)
            if (focused) {
                restoringFocus = false
                return@LaunchedEffect
            }
        }
    }

    val contentFocusRequester = LocalContentFocusRequester.current

    // Surfaced from [Modifier.dpadVerticalFastScroll] so cards inside the
    // LazyColumn can hide their focus chrome while the list is being dragged
    // by a held DPAD_UP / DPAD_DOWN (see [LocalFastScrollActive] below).
    val isFastScrollingState = remember { mutableStateOf(false) }
    var isFastScrolling by isFastScrollingState

    // Stabilize map references to avoid recomposing every row when a single trailer URL changes.
    val stableTrailerPreviewUrls = remember { androidx.compose.runtime.mutableStateOf(trailerPreviewUrls) }
        .apply { value = trailerPreviewUrls }
    val stableTrailerPreviewAudioUrls = remember { androidx.compose.runtime.mutableStateOf(trailerPreviewAudioUrls) }
        .apply { value = trailerPreviewAudioUrls }
    var focusedArtwork by remember { mutableStateOf<ClassicFocusArtwork?>(null) }
    var activeHeroItem by remember(uiState.heroItems.firstOrNull()?.id) {
        mutableStateOf(uiState.heroItems.firstOrNull())
    }
    val savedHeroIndex = rememberSaveable { mutableIntStateOf(0) }
    val latestOnItemFocus by rememberUpdatedState(onItemFocus)
    val latestOnRequestTrailerPreview by rememberUpdatedState(onRequestTrailerPreview)

    // Track focused catalog item for trailer preview requests (mirrors ModernHomeContent behavior).
    var focusedCatalogItem by remember { mutableStateOf<MetaPreview?>(null) }
    if (uiState.focusedPosterBackdropTrailerEnabled) {
        LaunchedEffect(focusedCatalogItem) {
            val item = focusedCatalogItem ?: return@LaunchedEffect
            if (trailerPreviewUrls.containsKey(item.id)) return@LaunchedEffect
            delay(150)
            if (focusedCatalogItem?.id != item.id) return@LaunchedEffect
            latestOnRequestTrailerPreview(item)
        }
    }

    val handleMetaFocus: (MetaPreview) -> Unit = remember(uiState.classicFocusGradientEnabled, uiState.focusedPosterBackdropExpandEnabled, uiState.focusedPosterBackdropTrailerEnabled, globalLandscape) {
        { item ->
            if (uiState.classicFocusGradientEnabled) {
                focusedArtwork = item.toClassicFocusArtwork(uiState.focusedPosterBackdropExpandEnabled, useLandscape = globalLandscape)
            }
            if (uiState.focusedPosterBackdropTrailerEnabled) {
                focusedCatalogItem = item
            }
            latestOnItemFocus(item)
        }
    }

    val handleHeroFocus: (MetaPreview) -> Unit = remember(uiState.classicFocusGradientEnabled) {
        { item ->
            initialFocusClaimed = true
            currentFocusSnapshot.rowIndex = -2
            currentFocusSnapshot.itemIndex = 0
            currentFocusSnapshot.rowKey = "hero_carousel"
            activeRowKeyState.value = null
            activeItemIndex.intValue = 0
            if (uiState.classicFocusGradientEnabled) {
                focusedArtwork = null
            }
            latestOnItemFocus(item)
        }
    }

    LaunchedEffect(uiState.classicFocusGradientEnabled) {
        if (!uiState.classicFocusGradientEnabled) {
            focusedArtwork = null
        }
    }

    if (deferContentFocus) {
        // When the startup splash is active it already shows a spinner,
        // so skip the redundant loading indicator underneath.
        if (!LocalStartupSplashEnabled.current) {
            Box(
                modifier = Modifier.fillMaxSize(),
                contentAlignment = Alignment.Center
            ) {
                LoadingIndicator()
            }
        }
        return
    }

    // Lazy catalog loading: trigger load when rows approach visibility
    val latestOnRequestLazyCatalogLoad = rememberUpdatedState(onRequestLazyCatalogLoad)
    val latestVisibleHomeRows = rememberUpdatedState(visibleHomeRows)
    val latestHeroOffset = rememberUpdatedState(if (heroVisible) 1 else 0)
    val latestCwOffset = rememberUpdatedState((if (uiState.continueWatchingEnabled && uiState.continueWatchingItems.isNotEmpty()) 1 else 0) + (if (uiState.continueWatchingEnabled && uiState.upcomingItems.isNotEmpty()) 1 else 0))
    LaunchedEffect(columnListState) {
        val prefetchAhead = 1
        snapshotFlow {
            val info = columnListState.layoutInfo
            val firstVisible = info.visibleItemsInfo.firstOrNull()?.index ?: -1
            val lastVisible = info.visibleItemsInfo.lastOrNull()?.index ?: -1
            firstVisible to lastVisible
        }.collectLatest { (firstVisible, lastVisible) ->
            if (lastVisible < 0) return@collectLatest
            // Do not queue rows passed during a held vertical key.
            if (isFastScrollingState.value) snapshotFlow { isFastScrollingState.value }.first { !it }
            delay(70)
            val rows = latestVisibleHomeRows.value
            // Offset for hero + CW sections that precede homeRows in LazyColumn
            val rowsOffset = latestHeroOffset.value + latestCwOffset.value
            for (idx in firstVisible.coerceAtLeast(0)..(lastVisible + prefetchAhead)) {
                val rowIdx = idx - rowsOffset
                val row = rows.getOrNull(rowIdx) ?: continue
                if (row is HomeRow.Catalog && row.row.isLoading &&
                    row.row.items.firstOrNull()?.id?.startsWith("__placeholder_") == true
                ) {
                    val key = row.row.legacyKey()
                    latestOnRequestLazyCatalogLoad.value(key)
                }
            }
        }
    }

    val isVerticalScrollingState = remember(columnListState) {
        derivedStateOf { columnListState.isScrollInProgress }
    }
    val immersiveFadeDistancePx = remember(density) {
        with(density) { CLASSIC_IMMERSIVE_FADE_DISTANCE.toPx() }
    }
    val immersiveBackdropAlpha = remember(columnListState, immersiveFadeDistancePx) {
        derivedStateOf {
            if (columnListState.firstVisibleItemIndex > 0) {
                0f
            } else {
                val t = ((columnListState.firstVisibleItemScrollOffset / immersiveFadeDistancePx * 7f - 1f) / 6f).coerceIn(0f, 1f)
                1f - t * t * (3f - 2f * t)
            }
        }
    }
    val catalogFocusBackdropVisible = remember(immersiveBackdropAlpha) {
        derivedStateOf { immersiveBackdropAlpha.value <= 0f }
    }
    val immersiveBackdropVisible = remember(immersiveBackdropAlpha) {
        derivedStateOf { immersiveBackdropAlpha.value > 0f }
    }
    val backgroundColor = if (uiState.classicFocusGradientEnabled) NuvioTheme.colors.Background else Color.Black
    CompositionLocalProvider(
        LocalBringIntoViewSpec provides verticalBringIntoViewSpec,
        LocalFastScrollActive provides isFastScrollingState,
        LocalVerticalRowsScrolling provides isVerticalScrollingState
    ) {
    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(backgroundColor)
    ) {
    if (heroVisible) {
        activeHeroItem?.let { item ->
            Box(
                modifier = Modifier
                    .fillMaxSize()
                    .drawWithContent {
                        if (immersiveBackdropVisible.value) {
                            drawContent()
                        }
                    }
            ) {
                HeroCarouselBackdrop(
                    item = item,
                    fullPage = true,
                    rawHomeArt = true,
                    modifier = Modifier.fillMaxSize(),
                    gradientColor = backgroundColor
                )
            }
        }
    }
    Box(
        modifier = Modifier
            .fillMaxSize()
            .drawBehind {
                val coverAlpha = 1f - immersiveBackdropAlpha.value
                if (coverAlpha > 0f && coverAlpha < 1f) {
                    drawRect(color = backgroundColor, alpha = coverAlpha)
                }
            }
    )
    ClassicFocusGradientBackdrop(
        artworkProvider = { focusedArtwork },
        enabled = uiState.classicFocusGradientEnabled,
        visibleProvider = { catalogFocusBackdropVisible.value },
        updatesPausedProvider = { isVerticalScrollingState.value },
        modifier = Modifier.fillMaxSize()
    )
    LazyColumn(
        state = columnListState,
        modifier = Modifier
            .fillMaxSize()
            .onFocusChanged { contentHasFocus.value = it.hasFocus }
            .focusRequester(contentFocusRequester)
            .focusRestorer()
            .dpadVerticalFastScroll(
                scrollableState = columnListState,
                onFastScrollingChanged = { isFastScrolling = it },
                resolveVerticalLanding = { sign ->
                    // Pick the item currently occupying the leading edge of
                    // the viewport, then map its LazyColumn key back to the
                    // matching FocusRequester. Hero has its own requester;
                    // row items carry requesters in [rowFocusRequesters].
                    // Continue Watching is a full-width section with no direct
                    // requester, so if it ends up at the edge we fall through
                    // to the nearest requester-bearing neighbour instead of
                    // dropping focus.
                    val layoutInfo = columnListState.layoutInfo
                    val visibleItems = layoutInfo.visibleItemsInfo
                    val lastIdx = layoutInfo.totalItemsCount - 1
                    val viewportEnd = layoutInfo.viewportEndOffset
                    val lastItemAtBottom = lastIdx >= 0 &&
                        visibleItems.lastOrNull { it.index == lastIdx }?.let {
                            it.offset + it.size <= viewportEnd
                        } == true
                    val upwardTopItem = if (sign < 0) {
                        visibleItems.firstOrNull()?.takeIf {
                            it.offset > -it.size / 2
                        }
                    } else null
                    val target = when {
                        lastItemAtBottom -> visibleItems.lastOrNull { it.index == lastIdx }
                        upwardTopItem != null -> upwardTopItem
                        else ->
                            visibleItems.firstOrNull { it.offset >= 0 }
                                ?: visibleItems.firstOrNull()
                    }
                    fun requesterForKey(k: String?): FocusRequester? = when {
                        k == null -> null
                        k == "hero_carousel" -> heroFocusRequester
                        k == "continue_watching" -> cwRowFocusRequester
                        k == "upcoming_section" -> upcomingRowFocusRequester
                        rowFocusRequesters.containsKey(k) -> rowFocusRequesters[k]
                        else -> {
                            val baseKey = k.substringBeforeLast('_')
                            rowFocusRequesters[baseKey]
                        }
                    }
                    val requester = if (target == null) null
                    else requesterForKey(target.key as? String)
                        ?: visibleItems.firstNotNullOfOrNull { requesterForKey(it.key as? String) }

                    requester?.let { req ->
                        scope.launch {
                            repeat(6) {
                                val ok = runCatching { req.requestFocus(FocusDirection.Enter) }
                                    .getOrDefault(false)
                                if (ok) return@launch
                                withFrameNanos { }
                            }
                        }
                    }
                    null // Classic uses imperative requestFocus
                },
            ),
        contentPadding = PaddingValues(top = if (heroVisible) NuvioTheme.spacing.none else NuvioTheme.spacing.xl, bottom = NuvioTheme.spacing.xl),
        verticalArrangement = Arrangement.spacedBy(40.dp)
    ) {
        if (heroVisible) {
            item(key = "hero_carousel", contentType = "hero") {
                HeroCarousel(
                    items = uiState.heroItems.asStable(),
                    focusRequester = heroFocusRequester,
                    modifier = Modifier.focusProperties { up = clockFocusRequester }
                        .onPreviewKeyEvent { event ->
                            val native = event.nativeKeyEvent
                            if (native.keyCode != android.view.KeyEvent.KEYCODE_DPAD_DOWN) return@onPreviewKeyEvent false
                            if (native.action == 0 && native.repeatCount == 0) {
                                val firstKey = when {
                                    uiState.continueWatchingEnabled && uiState.continueWatchingItems.isNotEmpty() -> "continue_watching"
                                    uiState.continueWatchingEnabled && uiState.upcomingItems.isNotEmpty() -> "upcoming_section"
                                    else -> visibleRowKeys.firstOrNull()
                                }
                                if (firstKey != null && columnListState.layoutInfo.totalItemsCount > 1) scope.launch {
                                    columnListState.animateScrollToItem(1)
                                    repeat(8) {
                                        withFrameNanos { }
                                        val row = when (firstKey) {
                                            "continue_watching" -> cwRowFocusRequester
                                            "upcoming_section" -> upcomingRowFocusRequester
                                            else -> rowFocusRequesters[firstKey]
                                        }
                                        if (runCatching { row?.requestFocus(FocusDirection.Enter) }.getOrNull() == true) return@launch
                                    }
                                }
                            }
                            true
                        },
                    heroHeight = 480.dp,
                    pauseAutoAdvanceWhenUnfocused = true,
                    loopHorizontal = true,
                    legacyPresentation = true,
                    showImdbRatings = uiState.homeImdbRatingsVisibility.showRatings,
                    mdbListShowOnHero = uiState.mdbListShowOnHero,
                    mdbListRatingOrder = uiState.mdbListRatingOrder,
                    descriptionAutoScrollEnabled = uiState.heroDescriptionAutoScrollEnabled,
                    onActiveItemChanged = { item ->
                        activeHeroItem = item
                        val idx = uiState.heroItems.indexOfFirst { it.id == item.id }
                        if (idx >= 0) savedHeroIndex.intValue = idx
                    },
                    showBackdrop = false,
                    onItemFocus = handleHeroFocus,
                    initialActiveIndex = savedHeroIndex.intValue,
                    onItemClick = { item ->
                        onNavigateToDetail(
                            item.id,
                            item.apiType,
                            ""
                        )
                    }
                )
            }
        }

        if (uiState.continueWatchingEnabled && uiState.continueWatchingItems.isNotEmpty()) {
            item(key = "continue_watching", contentType = "continue_watching") {
                LaunchedEffect(cwPendingScrollToStart.intValue) {
                    if (cwPendingScrollToStart.intValue > 0) {
                        cwListState.scrollToItem(0, 0)
                        for (attempt in 0 until 8) {
                            withFrameNanos { }
                            if (runCatching { cwItemFocusRequesters[0]?.requestFocus(FocusDirection.Enter) == true }.getOrDefault(false)) break
                        }
                        cwPendingScrollToStart.intValue = 0
                    }
                }
                val rowKey = "continue_watching"
                val rowTitle = "Continue Watching"
                val stored = remember(rowStyleStore) { rowStyleStore.readOverride(rowKey) }
                val override = rowStyleOverrides[rowKey] ?: stored
                val effectiveStyle = override ?: cwDefaultStyle
                val effectiveCardStyle = if (override == null) uiState.continueWatchingCardStyle else when (effectiveStyle.mode) {
                    RebornRowMode.PORTRAIT -> ContinueWatchingCardStyle.POSTER
                    RebornRowMode.LANDSCAPE -> ContinueWatchingCardStyle.CARD
                    RebornRowMode.LARGE -> ContinueWatchingCardStyle.WIDE
                }
                val sizeScale = effectiveStyle.scale
                val rowWidth = if (override == null) classicContinueWatchingCardWidth else when (effectiveCardStyle) {
                    ContinueWatchingCardStyle.POSTER -> classicCatalogPosterCardStyle.width
                    ContinueWatchingCardStyle.CARD -> 209.5.dp
                    ContinueWatchingCardStyle.WIDE -> classicSecondaryPosterCardStyle.width * 2.5f
                } * sizeScale
                val rowHeight = if (override == null) classicContinueWatchingImageHeight else when (effectiveCardStyle) {
                    ContinueWatchingCardStyle.POSTER -> classicCatalogPosterCardStyle.height
                    ContinueWatchingCardStyle.CARD -> 118.dp
                    ContinueWatchingCardStyle.WIDE -> classicSecondaryPosterCardStyle.width
                } * sizeScale
                ContinueWatchingSection(
                    compactLegacyPresentation = true,
                    onCustomizeRow = { actions -> rowStyleTarget = RebornRowStyleTarget(rowKey, rowTitle, effectiveStyle, actions = actions, actionsLabel = "Continue watching actions") },
                    items = remember(
                        uiState.continueWatchingItems,
                        uiState.customPosterUrlPattern,
                        uiState.customPosterEnabledScreens,
                    ) {
                        uiState.continueWatchingItems.withCustomPosterUrls(
                            com.nuvio.tv.core.poster.patternForScreen(uiState.customPosterUrlPattern, com.nuvio.tv.core.poster.CustomPosterScreen.CONTINUE_WATCHING, uiState.customPosterEnabledScreens)
                        )
                    },
                    onItemClick = { item ->
                        onContinueWatchingClick(item)
                    },
                    onStartFromBeginning = onContinueWatchingStartFromBeginning,
                    showManualPlayOption = showContinueWatchingManualPlayOption,
                    onPlayManually = onContinueWatchingPlayManually,
                    onDetailsClick = { item ->
                        onNavigateToDetail(
                            when (item) {
                                is ContinueWatchingItem.InProgress -> item.progress.contentId
                                is ContinueWatchingItem.NextUp -> item.info.contentId
                            },
                            when (item) {
                                is ContinueWatchingItem.InProgress -> item.progress.contentType
                                is ContinueWatchingItem.NextUp -> item.info.contentType
                            },
                            ""
                        )
                    },
                    onMarkWatched = onMarkContinueWatchingWatched,
                    onRemoveItem = { item ->
                        val contentId = when (item) {
                            is ContinueWatchingItem.InProgress -> item.progress.contentId
                            is ContinueWatchingItem.NextUp -> item.info.contentId
                        }
                        val season = when (item) {
                            is ContinueWatchingItem.InProgress -> item.progress.season
                            is ContinueWatchingItem.NextUp -> item.info.seedSeason
                        }
                        val episode = when (item) {
                            is ContinueWatchingItem.InProgress -> item.progress.episode
                            is ContinueWatchingItem.NextUp -> item.info.seedEpisode
                        }
                        val isNextUp = item is ContinueWatchingItem.NextUp
                        onRemoveContinueWatching(contentId, season, episode, isNextUp)
                    },
                    focusedItemIndex = when {
                        restoringFocus && (focusState.focusedRowKey == "continue_watching" ||
                            (focusState.focusedRowKey == null && focusState.focusedRowIndex == -1)) -> focusState.focusedItemIndex
                        shouldRequestInitialFocus && !heroVisible -> 0
                        else -> -1
                    },
                    onItemFocused = { itemIndex ->
                        initialFocusClaimed = true
                        currentFocusSnapshot.rowIndex = -1
                        currentFocusSnapshot.itemIndex = itemIndex
                        currentFocusSnapshot.rowKey = "continue_watching"
                        if (restoringFocus && focusState.focusedRowKey == "continue_watching") restoringFocus = false
                        activeRowKeyState.value = "continue_watching"
                        cwFocusedIndex.intValue = itemIndex
                        activeItemIndex.intValue = itemIndex
                        onFocusedRowKeyChanged(null)
                        if (uiState.classicFocusGradientEnabled) {
                            focusedArtwork = uiState.continueWatchingItems.getOrNull(itemIndex)
                                ?.toClassicFocusArtwork(uiState.focusedPosterBackdropExpandEnabled)
                        }
                    },
                    blurUnwatchedEpisodes = uiState.blurUnwatchedEpisodes,
                    useEpisodeThumbnails = uiState.useEpisodeThumbnailsInCw,
                    focusRequesters = cwItemFocusRequesters,
                    rowFocusRequester = cwRowFocusRequester,
                    lastFocusedIndexState = lastFocusedCwIndex,
                    cardWidth = rowWidth,
                    imageHeight = rowHeight,
                    cardStyle = effectiveCardStyle,
                    cornerRadius = posterCardStyle.cornerRadius,
                    posterTitleOverride = if (effectiveCardStyle == ContinueWatchingCardStyle.POSTER) MaterialTheme.typography.titleMedium else null,
                    listState = cwListState
                )
            }
        }

        if (uiState.continueWatchingEnabled && uiState.upcomingItems.isNotEmpty()) {
            item(key = "upcoming_section", contentType = "upcoming_section") {
                LaunchedEffect(upcomingPendingScrollToStart.intValue) {
                    if (upcomingPendingScrollToStart.intValue > 0) {
                        upcomingListState.scrollToItem(0, 0)
                        for (attempt in 0 until 8) {
                            withFrameNanos { }
                            if (runCatching { upcomingItemFocusRequesters[0]?.requestFocus(FocusDirection.Enter) == true }.getOrDefault(false)) break
                        }
                        upcomingPendingScrollToStart.intValue = 0
                    }
                }
                val rowKey = "upcoming_section"
                val rowTitle = "Upcoming"
                val stored = remember(rowStyleStore) { rowStyleStore.readOverride(rowKey) }
                val override = rowStyleOverrides[rowKey] ?: stored
                val effectiveStyle = override ?: cwDefaultStyle
                val effectiveCardStyle = if (override == null) uiState.continueWatchingCardStyle else when (effectiveStyle.mode) {
                    RebornRowMode.PORTRAIT -> ContinueWatchingCardStyle.POSTER
                    RebornRowMode.LANDSCAPE -> ContinueWatchingCardStyle.CARD
                    RebornRowMode.LARGE -> ContinueWatchingCardStyle.WIDE
                }
                val sizeScale = effectiveStyle.scale
                val rowWidth = if (override == null) classicContinueWatchingCardWidth else when (effectiveCardStyle) {
                    ContinueWatchingCardStyle.POSTER -> classicCatalogPosterCardStyle.width
                    ContinueWatchingCardStyle.CARD -> 209.5.dp
                    ContinueWatchingCardStyle.WIDE -> classicSecondaryPosterCardStyle.width * 2.5f
                } * sizeScale
                val rowHeight = if (override == null) classicContinueWatchingImageHeight else when (effectiveCardStyle) {
                    ContinueWatchingCardStyle.POSTER -> classicCatalogPosterCardStyle.height
                    ContinueWatchingCardStyle.CARD -> 118.dp
                    ContinueWatchingCardStyle.WIDE -> classicSecondaryPosterCardStyle.width
                } * sizeScale
                ContinueWatchingSection(
                    compactLegacyPresentation = true,
                    onCustomizeRow = { actions -> rowStyleTarget = RebornRowStyleTarget(rowKey, rowTitle, effectiveStyle, actions = actions, actionsLabel = "Continue watching actions") },
                    items = remember(
                        uiState.upcomingItems,
                        uiState.customPosterUrlPattern,
                        uiState.customPosterEnabledScreens,
                    ) {
                        uiState.upcomingItems.withCustomPosterUrls(
                            com.nuvio.tv.core.poster.patternForScreen(uiState.customPosterUrlPattern, com.nuvio.tv.core.poster.CustomPosterScreen.CONTINUE_WATCHING, uiState.customPosterEnabledScreens)
                        )
                    },
                    title = stringResource(R.string.upcoming_section_title),
                    onItemClick = { item ->
                        onContinueWatchingClick(item)
                    },
                    onStartFromBeginning = onContinueWatchingStartFromBeginning,
                    showManualPlayOption = showContinueWatchingManualPlayOption,
                    onPlayManually = onContinueWatchingPlayManually,
                    onDetailsClick = { item ->
                        onNavigateToDetail(
                            when (item) {
                                is ContinueWatchingItem.InProgress -> item.progress.contentId
                                is ContinueWatchingItem.NextUp -> item.info.contentId
                            },
                            when (item) {
                                is ContinueWatchingItem.InProgress -> item.progress.contentType
                                is ContinueWatchingItem.NextUp -> item.info.contentType
                            },
                            ""
                        )
                    },
                    onMarkWatched = onMarkContinueWatchingWatched,
                    onRemoveItem = { item ->
                        val contentId = when (item) {
                            is ContinueWatchingItem.InProgress -> item.progress.contentId
                            is ContinueWatchingItem.NextUp -> item.info.contentId
                        }
                        val season = when (item) {
                            is ContinueWatchingItem.InProgress -> item.progress.season
                            is ContinueWatchingItem.NextUp -> item.info.seedSeason
                        }
                        val episode = when (item) {
                            is ContinueWatchingItem.InProgress -> item.progress.episode
                            is ContinueWatchingItem.NextUp -> item.info.seedEpisode
                        }
                        val isNextUp = item is ContinueWatchingItem.NextUp
                        onRemoveContinueWatching(contentId, season, episode, isNextUp)
                    },
                    blurUnwatchedEpisodes = uiState.blurUnwatchedEpisodes,
                    useEpisodeThumbnails = uiState.useEpisodeThumbnailsInCw,
                    focusRequesters = upcomingItemFocusRequesters,
                    rowFocusRequester = upcomingRowFocusRequester,
                    lastFocusedIndexState = lastFocusedUpcomingIndex,
                    focusedItemIndex = if (restoringFocus && focusState.focusedRowKey == "upcoming_section") focusState.focusedItemIndex else -1,
                    onItemFocused = { itemIndex ->
                        initialFocusClaimed = true
                        currentFocusSnapshot.rowIndex = -1
                        currentFocusSnapshot.itemIndex = itemIndex
                        currentFocusSnapshot.rowKey = "upcoming_section"
                        if (restoringFocus && focusState.focusedRowKey == "upcoming_section") restoringFocus = false
                        activeRowKeyState.value = "upcoming_section"
                        cwFocusedIndex.intValue = itemIndex
                        activeItemIndex.intValue = itemIndex
                        onFocusedRowKeyChanged(null)
                        if (uiState.classicFocusGradientEnabled) {
                            focusedArtwork = uiState.upcomingItems.getOrNull(itemIndex)
                                ?.toClassicFocusArtwork(uiState.focusedPosterBackdropExpandEnabled)
                        }
                    },
                    cardWidth = rowWidth,
                    imageHeight = rowHeight,
                    cardStyle = effectiveCardStyle,
                    cornerRadius = posterCardStyle.cornerRadius,
                    posterTitleOverride = if (effectiveCardStyle == ContinueWatchingCardStyle.POSTER) MaterialTheme.typography.titleMedium else null,
                    listState = upcomingListState
                )
            }
        }

        itemsIndexed(
            items = visibleHomeRows,
            key = { index, item ->
                when (item) {
                    is HomeRow.Catalog -> {
                        val r = item.row
                        r.stableKey()
                    }
                    is HomeRow.CollectionRow -> "collection_${item.collection.id}"
                    is HomeRow.PlaceholderCatalog -> item.stableCatalogKey
                }
            },
            contentType = { _, item ->
                when (item) {
                    is HomeRow.Catalog -> "catalog_row"
                    is HomeRow.CollectionRow -> "collection_row"
                    is HomeRow.PlaceholderCatalog -> "catalog_row"
                }
            }
        ) { index, homeRow ->
            when (homeRow) {
                is HomeRow.Catalog -> {
                    val catalogRow = homeRow.row
                    val catalogKey = catalogRow.stableKey()
                    val currentItemKeys = remember(catalogRow) { catalogRow.stableItemKeys() }
                    rowFocusedItemIndex[catalogKey]?.let { storedIdx ->
                        previousRowItemKeys[catalogKey]
                            ?.getOrNull(storedIdx)
                            ?.let { currentItemKeys.indexOf(it) }
                            ?.takeIf { it >= 0 && it != storedIdx }
                            ?.let { rowFocusedItemIndex[catalogKey] = it }
                    }
                    previousRowItemKeys[catalogKey] = currentItemKeys
                    // Match by saved row key first, fall back to index
                    val shouldRestoreFocus = restoringFocus &&
                        matchesRebornSavedRow(focusState.focusedRowKey, focusState.focusedRowIndex, catalogKey, index)
                    val shouldInitialFocusFirstCatalogRow =
                        shouldRequestInitialFocus &&
                            !heroVisible &&
                            (!uiState.continueWatchingEnabled || uiState.continueWatchingItems.isEmpty()) &&
                            index == 0
                    val focusedItemIndex = when {
                        pendingFirstRow == catalogKey -> 0
                        shouldRestoreFocus -> restoreRebornItemIndex(currentItemKeys, focusState.focusedItemKeyByRow[catalogKey], focusState.focusedItemIndex)
                        shouldInitialFocusFirstCatalogRow -> 0
                        else -> -1
                    }

                    val listState = rowStates.getOrPut(catalogKey) {
                        LazyListState(
                            firstVisibleItemIndex = restoreRebornItemIndex(currentItemKeys, focusState.catalogRowScrollAnchors[catalogKey], focusState.catalogRowScrollStates[catalogKey] ?: 0).coerceAtLeast(0)
                        )
                    }
                    val rowFocusRequester = rowFocusRequesters.getOrPut(catalogKey) { FocusRequester() }

                    val storedRowStyle = remember(catalogKey, rowStyleStore) { rowStyleStore.read(catalogKey) }
                    val rowStyle = rowStyleOverrides[catalogKey] ?: storedRowStyle
                    val rowScale = rowStyle.scale
                    val sizedPosterStyle = remember(classicCatalogPosterCardStyle, rowScale, rowStyle.mode) {
                        val large = rowStyle.mode == RebornRowMode.LARGE
                        val wide = rowStyle.mode == RebornRowMode.LANDSCAPE
                        classicCatalogPosterCardStyle.copy(
                            width = (if (large) 172.5.dp else LEGACY_POSTER_WIDTH) * rowScale,
                            height = (if (large) 230.dp else LEGACY_POSTER_HEIGHT) * rowScale,
                            cornerRadius = (if (large) 9.49.dp else if (wide) 5.dp else 5.83.dp) * rowScale,
                            focusedBorderWidth = 2.dp,
                            focusedScale = if (wide) 1.09f else 1.14f
                        )
                    }
                    CompositionLocalProvider(LocalLandscapePosterMode provides (rowStyle.mode == RebornRowMode.LANDSCAPE)) {
                    CatalogRowSection(
                        catalogRow = catalogRow,
                        posterCardStyle = sizedPosterStyle,
                        sameArtworkFocusExpansion = true,
                        pushFocusNeighbors = rowStyle.pushNeighbors,
                        instantFocusExpansion = rowStyle.instantExpansion,
                        showPosterLabels = uiState.posterLabelsEnabled,
                        showImdbRatings = uiState.homeImdbRatingsVisibility.showRatings,
                        showAddonName = uiState.catalogAddonNameEnabled,
                        showCatalogTypeSuffix = uiState.catalogTypeSuffixEnabled,
                        focusedPosterBackdropExpandEnabled = uiState.focusedPosterBackdropExpandEnabled,
                        focusedPosterBackdropExpandDelaySeconds = uiState.focusedPosterBackdropExpandDelaySeconds,
                        focusedPosterBackdropTrailerEnabled = uiState.focusedPosterBackdropTrailerEnabled,
                        focusedPosterBackdropTrailerMuted = uiState.focusedPosterBackdropTrailerMuted,
                        descriptionAutoScrollEnabled = uiState.heroDescriptionAutoScrollEnabled,
                        trailerPreviewUrls = stableTrailerPreviewUrls.value,
                        trailerPreviewAudioUrls = stableTrailerPreviewAudioUrls.value,
                        onRequestTrailerPreview = onRequestTrailerPreview,
                        onItemFocus = handleMetaFocus,
                        isItemWatched = isCatalogItemWatched,
                        onItemLongPress = { item, addonBaseUrl ->
                            rowStyleTarget = RebornRowStyleTarget(catalogKey, catalogRow.catalogName, rowStyle,
                                supportsPosterExpansion = true, actions = { onCatalogItemLongPress(item, addonBaseUrl) })
                        },
                        seeAllLabel = catalogSeeAllLabel,
                        onItemClick = { id, type, addonBaseUrl ->
                            onNavigateToDetail(id, type, addonBaseUrl)
                        },
                        onSeeAll = {
                            onNavigateToCatalogSeeAll(
                                catalogRow.catalogId,
                                catalogRow.addonId,
                                catalogRow.apiType
                            )
                        },
                        rowFocusRequester = rowFocusRequester,
                        listState = listState,
                        enableRowFocusRestorer = true,
                        focusedItemIndex = focusedItemIndex,
                        restorerFocusedIndex = rowFocusedItemIndex[catalogKey] ?: focusedItemIndex,
                        onItemFocused = { itemIndex ->
                            if (!shouldRestoreFocus || itemIndex == focusedItemIndex) {
                                initialFocusClaimed = true
                                if (restoringFocus) restoringFocus = false
                                currentFocusSnapshot.rowIndex = index
                                currentFocusSnapshot.itemIndex = itemIndex
                                currentFocusSnapshot.rowKey = catalogKey
                                activeRowKeyState.value = catalogKey
                                onFocusedRowKeyChanged(catalogKey)
                                rowFocusedItemIndex[catalogKey] = itemIndex
                                activeItemIndex.intValue = itemIndex
                                if (pendingFirstRow == catalogKey && itemIndex == 0) pendingFirstRow = null
                                currentItemKeys.getOrNull(itemIndex)?.let { rowFocusedItemKeys[catalogKey] = it }
                            }
                        }
                    )
                    }
                }

                is HomeRow.CollectionRow -> {
                    val collectionKey = "collection_${homeRow.collection.id}"
                    // Match by saved row key first, fall back to index
                    val shouldRestoreCollectionFocus = restoringFocus &&
                        matchesRebornSavedRow(focusState.focusedRowKey, focusState.focusedRowIndex, collectionKey, index)
                    val collectionFocusedItemIndex = when {
                        pendingFirstRow == collectionKey -> 0
                        shouldRestoreCollectionFocus -> focusState.focusedItemIndex
                        else -> -1
                    }
                    val listState = rowStates.getOrPut(collectionKey) {
                        LazyListState(
                            firstVisibleItemIndex = focusState.catalogRowScrollStates[collectionKey] ?: 0
                        )
                    }

                    val stored = remember(collectionKey, rowStyleStore) { rowStyleStore.readOverride(collectionKey) }
                    val override = rowStyleOverrides[collectionKey] ?: stored
                    val defaultMode = if (homeRow.collection.folders.firstOrNull()?.tileShape == PosterShape.LANDSCAPE) RebornRowMode.LANDSCAPE else RebornRowMode.PORTRAIT
                    val style = override ?: RebornRowStyle(mode = defaultMode)
                    val sizedStyle = classicSecondaryPosterCardStyle.copy(
                        width = (if (style.mode == RebornRowMode.LARGE) 172.5.dp else classicSecondaryPosterCardStyle.width) * style.scale,
                        height = (if (style.mode == RebornRowMode.LARGE) 230.dp else classicSecondaryPosterCardStyle.height) * style.scale
                    )
                    CollectionRowSection(
                        collection = homeRow.collection,
                        compactLegacyPresentation = true,
                        tileShapeOverride = override?.let { if (it.mode == RebornRowMode.LANDSCAPE) PosterShape.LANDSCAPE else PosterShape.POSTER },
                        onCustomizeRow = { rowStyleTarget = RebornRowStyleTarget(collectionKey, homeRow.collection.title, style) },
                        onFolderClick = onNavigateToFolderDetail,
                        listState = listState,
                        posterCardStyle = sizedStyle,
                        focusedItemIndex = collectionFocusedItemIndex,
                        rowFocusRequester = rowFocusRequesters.getOrPut(collectionKey) { FocusRequester() },
                        onItemFocused = { itemIndex ->
                            initialFocusClaimed = true
                            if (restoringFocus) restoringFocus = false
                            currentFocusSnapshot.rowIndex = index
                            currentFocusSnapshot.itemIndex = itemIndex
                            currentFocusSnapshot.rowKey = collectionKey
                            activeRowKeyState.value = collectionKey
                            onFocusedRowKeyChanged(null)
                            rowFocusedItemIndex[collectionKey] = itemIndex
                            activeItemIndex.intValue = itemIndex
                            if (pendingFirstRow == collectionKey && itemIndex == 0) pendingFirstRow = null
                            if (uiState.classicFocusGradientEnabled) {
                                focusedArtwork = homeRow.collection.folders.getOrNull(itemIndex)
                                    ?.toClassicFocusArtwork(uiState.focusedPosterBackdropExpandEnabled)
                            }
                        }
                    )
                }

                is HomeRow.PlaceholderCatalog -> { }
            }
        }
    }
    if (rowStyleTarget == null) {
        RebornHomeClock(
            loading = uiState.isLoading,
            rowCount = uiState.catalogRows.size,
            focusRequester = clockFocusRequester,
            downFocusRequester = heroFocusRequester.takeIf { heroVisible },
            modifier = Modifier.align(Alignment.TopEnd).padding(top = 16.dp, end = 32.dp)
        )
    }
    rowStyleTarget?.let { target ->
        val style = rowStyleOverrides[target.key] ?: target.initialStyle
        val activeList = when (target.key) {
            "continue_watching" -> cwListState
            "upcoming_section" -> upcomingListState
            else -> rowStates[target.key]
        }
        val anchor = remember(target.key) {
            activeList?.layoutInfo?.visibleItemsInfo?.firstOrNull { it.index == currentFocusSnapshot.itemIndex }
                ?.let { with(density) { it.offset.toDp() to it.size.toDp() } }
        }
        RebornRowStylePanel(
            anchor = anchor,
            target = target,
            style = style,
            onChange = { updated ->
                rowStyleOverrides[target.key] = updated
                // Persist once when the editor closes.
            },
            onDismiss = {
                rowStyleStore.write(target.key, style)
                rowStyleTarget = null
                scope.launch {
                    withFrameNanos { }
                    val requester = when (target.key) {
                        "continue_watching" -> cwRowFocusRequester
                        "upcoming_section" -> upcomingRowFocusRequester
                        else -> rowFocusRequesters[target.key]
                    }
                    requester?.let { runCatching { it.requestFocus(FocusDirection.Enter) } }
                }
            },
            onPosterActions = target.actions?.let { action ->
                { rowStyleStore.write(target.key, style); rowStyleTarget = null; action() }
            },
        )
    }
    }
    } // CompositionLocalProvider
}

internal fun MetaPreview.toClassicFocusArtwork(useBackdrop: Boolean, useLandscape: Boolean = false): ClassicFocusArtwork {
    return ClassicFocusArtwork(
        imageUrl = if (useLandscape) {
            landscapePoster ?: background ?: poster
        } else if (useBackdrop) {
            background ?: landscapePoster ?: poster
        } else {
            poster ?: landscapePoster ?: background
        },
        seed = "$id|$name|$apiType"
    )
}

private fun ContinueWatchingItem.toClassicFocusArtwork(useBackdrop: Boolean): ClassicFocusArtwork {
    return when (this) {
        is ContinueWatchingItem.InProgress -> ClassicFocusArtwork(
            imageUrl = if (useBackdrop) {
                episodeThumbnail ?: progress.backdrop ?: progress.poster
            } else {
                progress.poster ?: episodeThumbnail ?: progress.backdrop
            },
            seed = "${progress.contentId}|${progress.name}|${progress.contentType}"
        )
        is ContinueWatchingItem.NextUp -> ClassicFocusArtwork(
            imageUrl = if (useBackdrop) {
                info.backdrop ?: info.thumbnail ?: info.poster
            } else {
                info.poster ?: info.thumbnail ?: info.backdrop
            },
            seed = "${info.contentId}|${info.name}|${info.contentType}"
        )
    }
}

private fun CollectionFolder.toClassicFocusArtwork(useBackdrop: Boolean): ClassicFocusArtwork {
    return ClassicFocusArtwork(
        imageUrl = if (useBackdrop) {
            heroBackdropUrl ?: coverImageUrl
        } else {
            coverImageUrl ?: heroBackdropUrl
        },
        seed = "$id|$title"
    )
}
