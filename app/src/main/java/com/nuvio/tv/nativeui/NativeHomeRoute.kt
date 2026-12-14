package com.nuvio.tv.nativeui

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.toArgb
import com.nuvio.tv.ui.theme.NuvioTheme
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.viewinterop.AndroidView
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleEventObserver
import androidx.lifecycle.compose.LocalLifecycleOwner
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import androidx.tv.material3.Button
import androidx.tv.material3.ExperimentalTvMaterial3Api
import androidx.tv.material3.Text
import com.nuvio.tv.LocalContentFocusRequester
import com.nuvio.tv.LocalNativeHomeNavigate
import com.nuvio.tv.LocalNativeHomeMenuMask
import com.nuvio.tv.LocalNativeHomeProfile
import com.nuvio.tv.LocalSidebarExpanded
import com.nuvio.tv.domain.model.MetaPreview
import com.nuvio.tv.data.local.PlayerSettings
import com.nuvio.tv.data.local.StreamAutoPlayMode
import com.nuvio.tv.ui.components.NuvioDialog
import com.nuvio.tv.ui.screens.home.*
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.flow.conflate
import kotlinx.coroutines.flow.combine
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import kotlinx.coroutines.flow.collect
import kotlinx.coroutines.launch
import kotlinx.coroutines.delay

/** The only Home content route. Loading/error, navigation, dialogs and
 * account state remain owned by the existing application. The catalogue
 * surface is native; none of the old Compose row/hero renderers are mounted. */
@Composable
internal fun NativeHomeRoute(
    viewModel: HomeViewModel,
    uiState: HomeUiState,
    onNavigateToDetail: (String,String,String)->Unit,
    onContinueWatchingClick: (ContinueWatchingItem)->Unit,
    onContinueWatchingStartFromBeginning: (ContinueWatchingItem)->Unit,
    onContinueWatchingPlayManually: (ContinueWatchingItem)->Unit,
    showContinueWatchingManualPlayOption:Boolean,
    onNavigateToCatalogSeeAll:(String,String,String)->Unit,
    onNavigateToFolderDetail:(String,String)->Unit,
    onCatalogItemLongPress:(MetaPreview,String)->Unit
) {
    val profile by viewModel.profileManager.activeProfileId.collectAsStateWithLifecycle()
    val profileReady by viewModel.profileManager.activeProfileReady.collectAsStateWithLifecycle()
    val cwReady by viewModel.initialCwResolved.collectAsStateWithLifecycle()
    // A profile transition disposes the previous surface and invalidates its
    // service before this new owner can present a catalogue.
    key(profile) {
        val context=LocalContext.current
        val owner=LocalLifecycleOwner.current
        val sidebar=LocalSidebarExpanded.current
        val nativeNavigate=LocalNativeHomeNavigate.current
        val menuMask=LocalNativeHomeMenuMask.current
        val profileInfo=LocalNativeHomeProfile.current
        val accentColor=NuvioTheme.colors.Secondary.toArgb()
        val contentFocus=LocalContentFocusRequester.current
        val scope=rememberCoroutineScope()
        val service=remember(viewModel,profile){NativeHomeService(viewModel)}
        val artwork=remember(service){NativeHomeArtwork(context,service::artworkChoices)}
        val rawStyles by produceState<Map<String,String>?>(null,profile){
            viewModel.layoutPreferenceDataStore.nativeRowStyles(profile).collect { value=it }
        }
        val styles=remember(rawStyles){rawStyles.orEmpty().mapValues { NativeStyle.decode(it.value) }}
        // Profile-scoped persistence of migrated IDs; preserve all other slots.
        LaunchedEffect(rawStyles,profile) {
            rawStyles.orEmpty().forEach { (key,raw) ->
                val oldId=raw.substringBefore('|').toIntOrNull()
                val migrated=styles[key]
                if(oldId in listOf(9,10)&&migrated?.selected==6)
                    viewModel.layoutPreferenceDataStore.setNativeRowStyle(profile,key,migrated.encode())
            }
        }
        val instantFocus by produceState(false,profile) {
            viewModel.layoutPreferenceDataStore.nativeInstantFocus(profile).collect { value=it }
        }
        val presentation by viewModel.layoutPreferenceDataStore.nativePresentation.collectAsStateWithLifecycle(initialValue=13)
        val controlOrder by produceState(0x358d1,profile){viewModel.layoutPreferenceDataStore.nativeControlOrder(profile).collect { value=it }}
        val playerSettings by viewModel.playerSettingsDataStore.playerSettings.collectAsStateWithLifecycle(initialValue=PlayerSettings())
        val ready=profileReady&&uiState.layoutPreferencesReady&&rawStyles!=null
        var acknowledged by remember { mutableStateOf(false) }
        var presented by remember { mutableStateOf(false) }
        var failure by remember { mutableStateOf<String?>(null) }
        var cwTarget by remember { mutableStateOf<ContinueWatchingItem?>(null) }
        var preview by remember { mutableStateOf<NativeFocusedTitle?>(null) }
        var auxMode by remember { mutableIntStateOf(0) }
        var auxReload by remember { mutableIntStateOf(0) }
        var extras by remember { mutableStateOf(NativeHomeExtras()) }
        val returnNotice by NativePlaybackNotice.notice.collectAsStateWithLifecycle()
        val returnProgress by produceState<com.nuvio.tv.domain.model.WatchProgress?>(null,returnNotice,profile,ready,cwReady,uiState.continueWatchingEnabled){
            value=null
            val n=returnNotice?.takeIf { it.profile==profile }?:return@produceState
            if(!ready||!cwReady||!uiState.continueWatchingEnabled||System.currentTimeMillis()-n.returned>45_000L)return@produceState
            val p=try {
                kotlinx.coroutines.withTimeoutOrNull(15000L){
                    viewModel.watchProgressRepository.getProgress(n.id,profile).first { it!=null&&it.contentType.equals(n.type,true)&&it.lastWatched>=n.started-5000&&it.lastWatched<=n.returned+120000 }
                }
            }catch(cancel:kotlinx.coroutines.CancellationException){throw cancel}
            catch(_:Exception){null}
            if(p!=null&&p.isInProgress()&&!viewModel.watchProgressRepository.isDroppedShow(p.contentId)&&viewModel.profileManager.activeProfileId.value==profile){
                value=p;delay((n.returned+45_000L-System.currentTimeMillis()).coerceAtLeast(0L));value=null
            }
        }
        LaunchedEffect(profile,returnNotice){
            NativePlaybackNotice.clearOther(profile)
            returnNotice?.takeIf { it.profile==profile }?.let { n ->
                delay((n.returned+30*60_000L-System.currentTimeMillis()).coerceAtLeast(0L))
                if(NativePlaybackNotice.notice.value==n)NativePlaybackNotice.dismiss(profile)
            }
        }
        LaunchedEffect(auxMode,auxReload,ready,profile){
            if(!ready||auxMode==0){extras=NativeHomeExtras();return@LaunchedEffect}
            if(auxMode==1){
                extras=NativeHomeExtras(guideState=1)
                extras=try{loadNativeGuide(viewModel)}catch(cancel:kotlinx.coroutines.CancellationException){throw cancel}
                    catch(_:Exception){NativeHomeExtras(guideState=3)}
            }else{
                extras=NativeHomeExtras(stats=NativeStats(state=1))
                try {
                    combine(viewModel.watchProgressRepository.watchedItems,viewModel.watchProgressRepository.observeRemoteProgressLoaded()){items,loaded->items to loaded}
                        .conflate().collect { (items,loaded)->
                            val stats=if(loaded)withContext(Dispatchers.Default){nativeMonthlyStats(items)} else NativeStats(state=1)
                            if(viewModel.profileManager.activeProfileId.value==profile)extras=NativeHomeExtras(stats=stats)
                        }
                }catch(cancel:kotlinx.coroutines.CancellationException){throw cancel}
                catch(_:Exception){extras=NativeHomeExtras(stats=NativeStats(state=3))}
            }
        }
        var resumed by remember { mutableStateOf(owner.lifecycle.currentState.isAtLeast(Lifecycle.State.RESUMED)) }
        val acks=remember { Channel<Pair<Long,Long>>(Channel.CONFLATED) }
        val hostCommand by rememberUpdatedState(nativeNavigate)
        val actions by rememberUpdatedState(NativeHomeActions(
            viewModel,onNavigateToDetail,onContinueWatchingClick,onNavigateToFolderDetail,
            onNavigateToCatalogSeeAll,{ target ->
                when(target){
                    is NativeTarget.Title -> onCatalogItemLongPress(target.item,target.addonBaseUrl)
                    is NativeTarget.Continue -> cwTarget=target.item
                    is NativeTarget.Folder -> onNavigateToFolderDetail(target.collectionId,target.folderId)
                }
            }
        ))
        val actionHandler by rememberUpdatedState<(NativeAction)->Unit>({ a ->
            if(service.accepts(a)){
                when(a.kind){
                    NativeActionKind.HOST -> when {
                        a.col in 100..106 -> hostCommand(a.col-100)
                        a.col==3 -> hostCommand(2)
                        a.col==107||a.col==108 -> { scope.launch { viewModel.layoutPreferenceDataStore.setNativeInstantFocus(profile,a.col==108) }; Unit }
                        a.col==109 -> { scope.launch { viewModel.playerSettingsDataStore.setStreamAutoPlayMode(if(playerSettings.streamAutoPlayMode==StreamAutoPlayMode.MANUAL)StreamAutoPlayMode.FIRST_STREAM else StreamAutoPlayMode.MANUAL) }; Unit }
                        a.col==110 -> { scope.launch { viewModel.layoutPreferenceDataStore.setFocusedPosterBackdropTrailerEnabled(!uiState.focusedPosterBackdropTrailerEnabled) }; Unit }
                        a.col==111 -> { scope.launch { viewModel.layoutPreferenceDataStore.setNativeInstantFocus(profile,!instantFocus) }; Unit }
                        a.col==112 -> { scope.launch { viewModel.layoutPreferenceDataStore.setHeroSectionEnabled(!uiState.heroSectionEnabled) }; Unit }
                        a.col==113 -> { scope.launch { viewModel.layoutPreferenceDataStore.setPosterLabelsEnabled(!uiState.posterLabelsEnabled) }; Unit }
                        a.col==114 -> hostCommand(4)
                        a.col==115||a.col==116 -> {auxMode=a.col-114;auxReload++;preview=null}
                        a.col==117 -> {auxMode=0;extras=NativeHomeExtras()}
                        a.col==118 -> NativePlaybackNotice.dismiss(profile)
                        a.col in 200..205 -> { scope.launch { viewModel.layoutPreferenceDataStore.toggleNativeControlShortcut(profile,a.col-200) }; Unit }
                        else -> Unit
                    }
                    NativeActionKind.PREVIEW -> preview=service.preview(a)
                    NativeActionKind.CW_OPTION -> {
                        val item=(service.row(a)?.cards?.getOrNull(a.col/8)?.target as? NativeTarget.Continue)?.item
                        if(item!=null&&a.col>=0)when(a.col%8){
                            0 -> onContinueWatchingClick(item)
                            1 -> onContinueWatchingStartFromBeginning(item)
                            2 -> when(item){
                                is ContinueWatchingItem.InProgress -> onNavigateToDetail(item.progress.contentId,item.progress.contentType,item.progress.addonBaseUrl.orEmpty())
                                is ContinueWatchingItem.NextUp -> onNavigateToDetail(item.info.contentId,item.info.contentType,"")
                            }
                            3 -> if(showContinueWatchingManualPlayOption)onContinueWatchingPlayManually(item)
                            4 -> viewModel.onEvent(HomeEvent.OnMarkContinueWatchingWatched(item))
                            else -> Unit
                        }
                    }
                    NativeActionKind.STYLE -> Unit
                    NativeActionKind.STYLE_APPLY -> service.row(a)?.let { row ->
                        val id=a.col/10000;val size=a.col%10000
                        if(row.kind in listOf(NativeRowKind.CATALOG,NativeRowKind.FOLDER)&&id in 0..19&&id !in listOf(9,10)&&size in 500..2700){
                            val prior=styles[row.key]?:row.style
                            val sizes=prior.sizes.toMutableList();sizes[id]=size
                            val edited=NativeStyle(id,sizes)
                            scope.launch { viewModel.layoutPreferenceDataStore.setNativeRowStyle(profile,row.key,edited.encode()) }
                        }
                    }
                    else -> {if(a.kind==NativeActionKind.OPEN&&a.row==-3){auxMode=0;extras=NativeHomeExtras()};service.rememberFocus(a);service.dispatch(a,actions)}
                }
            }
        })
        val surface=remember(service){
            NativeHomeSurface(context,artwork,viewModel.trailerPlayerPool,
                acknowledge={ e,r ->
                    if(service.acknowledge(e,r)){acknowledged=true;acks.trySend(e to r)}
                },
                onAction={actionHandler(it)},
                onPresented={presented=true},
                onFailure={failure=it})
        }
        // Keep only the relevant presentation inputs, not every enrichment or
        // focus-state emission. Projection/encoding runs off the UI thread.
        val cwSortMode by viewModel.layoutPreferenceDataStore.continueWatchingSortMode.collectAsStateWithLifecycle(initialValue=com.nuvio.tv.domain.model.ContinueWatchingSortMode.DEFAULT)
        val projection=remember(uiState.homeRows,uiState.catalogRows,uiState.heroItems,
            uiState.continueWatchingItems,uiState.upcomingItems,uiState.heroSectionEnabled,
            uiState.continueWatchingEnabled,uiState.useEpisodeThumbnailsInCw,cwReady,styles,cwSortMode,
            uiState.posterLibraryMembership,uiState.movieWatchedStatus,uiState.posterLibraryPending,
            uiState.movieWatchedPending,uiState.librarySourceMode,uiState.customPosterUrlPattern,uiState.customPosterEnabledScreens) {
            Triple(if(cwReady)uiState else uiState.copy(continueWatchingItems=emptyList(),upcomingItems=emptyList()),styles,cwSortMode)
        }
        val latestProjection by rememberUpdatedState(projection to extras.copy(resume=returnNotice?.takeIf { it.profile==profile },resumeProgress=returnProgress?.takeIf { p -> returnNotice?.let { n -> n.profile==profile&&p.contentId==n.id&&p.contentType.equals(n.type,true)&&p.lastWatched>=n.started-5000&&p.lastWatched<=n.returned+120000 }==true }))
        // Expansion is owned exclusively by the expansion preference; trailer autoplay is never a prerequisite.
        val depth=com.nuvio.tv.ui.components.LocalCardDepthStyle.current
        val depthMask=(if(depth.isEnabledFor(com.nuvio.tv.domain.model.CardDepthSurface.POSTERS))1 else 0) or (if(depth.isEnabledFor(com.nuvio.tv.domain.model.CardDepthSurface.CONTINUE_WATCHING))2 else 0)
        val configuration=remember(uiState.posterLabelsEnabled,uiState.heroSectionEnabled,uiState.modernLandscapePostersEnabled,
            uiState.focusedPosterBackdropExpandEnabled,instantFocus,presentation,depth){
            NativeEngineConfig(landscape=uiState.modernLandscapePostersEnabled,labels=uiState.posterLabelsEnabled,hero=uiState.heroSectionEnabled,
                expand=uiState.focusedPosterBackdropExpandEnabled,instant=instantFocus,
                focusBorder=true,presentation=presentation,depthMask=depthMask,depthEdge=depth.edgeStrength,depthSheen=depth.sheenStrength,depthCoverage=depth.edgeCoverage)
        }
        val clockFlags=(if(playerSettings.streamAutoPlayMode==StreamAutoPlayMode.MANUAL)1 else 0) or
            (if(uiState.focusedPosterBackdropTrailerEnabled)2 else 0) or (if(instantFocus)4 else 0) or
            (if(uiState.heroSectionEnabled)8 else 0) or (if(uiState.posterLabelsEnabled)16 else 0)
        SideEffect { surface.configure(configuration);surface.menuMask(menuMask or 768 or (if(showContinueWatchingManualPlayOption)128 else 0));surface.profile(profileInfo,accentColor)
            surface.clockState(clockFlags or ((controlOrder and 0x3ffff) shl 5) or (1 shl 30),if(uiState.isLoading)1 else if(uiState.error!=null)2 else 0) }
        DisposableEffect(owner,surface){
            fun sync(){resumed=owner.lifecycle.currentState.isAtLeast(Lifecycle.State.RESUMED);surface.setForeground(resumed)}
            val observer=LifecycleEventObserver { _,_->sync() }
            owner.lifecycle.addObserver(observer);sync()
            onDispose { owner.lifecycle.removeObserver(observer);service.revoke();surface.close();acks.close() }
        }
        LaunchedEffect(ready,surface){
            acknowledged=false;preview=null
            if(!ready){surface.begin(service.revoke());return@LaunchedEffect}
            val epoch=service.begin(profile);surface.begin(epoch)
            try {
                snapshotFlow { latestProjection }.conflate().collect { (project,extra) ->
                    val (state,preferences,sortMode)=project
                    val wire=service.prepare(profile,state,preferences,sortMode,extra)?:return@collect
                    surface.submit(wire)
                    // Exactly one unacknowledged publication. Newer UI inputs
                    // are conflated while the GL thread consumes this revision.
                    while(acks.receive().first!=epoch){}
                }
            }catch(cancel:kotlinx.coroutines.CancellationException){throw cancel}
            catch(t:Throwable){failure=t.message ?: "Native catalogue publication failed"}
        }
        val scrollToTop by viewModel.scrollToTopTrigger.collectAsStateWithLifecycle()
        var observedTop by remember { mutableStateOf(scrollToTop) }
        LaunchedEffect(scrollToTop){if(observedTop!=scrollToTop){observedTop=scrollToTop;surface.top()}}
        val destination by NativeHomeDestinationRequest.request.collectAsStateWithLifecycle()
        LaunchedEffect(destination,ready,acknowledged,presented,resumed,profile){
            val d=destination?:return@LaunchedEffect
            if(d.first!=profile){if(NativeHomeDestinationRequest.request.value==d)NativeHomeDestinationRequest.request.value=null;return@LaunchedEffect}
            if(ready&&acknowledged&&presented&&resumed&&NativeHomeDestinationRequest.request.value==d){
                auxMode=d.second;auxReload++;preview=null;surface.openAux(d.second)
                NativeHomeDestinationRequest.request.value=null
            }
        }
        val modal=cwTarget!=null||uiState.showPosterListPicker||uiState.posterListPickerRemovalConfirmations.isNotEmpty()
        val previewEnabled=ready&&resumed&&!sidebar&&!modal&&auxMode==0&&uiState.focusedPosterBackdropTrailerEnabled
        val selected=preview
        var requested by remember(selected?.token){mutableStateOf(false)}
        LaunchedEffect(selected?.token,previewEnabled,uiState.focusedPosterBackdropExpandDelaySeconds){
            requested=false
            if(previewEnabled&&selected!=null){
                delay(uiState.focusedPosterBackdropExpandDelaySeconds.coerceAtLeast(0)*1000L)
                viewModel.requestTrailerPreview(selected.item);requested=true
            }
        }
        val videoUrl=if(previewEnabled&&requested&&selected!=null)viewModel.trailerPreviewUrls[selected.item.id] else null
        val trailer=if(videoUrl!=null&&selected!=null)NativeTrailerRequest(selected.token,videoUrl,
            viewModel.trailerPreviewAudioUrls[selected.item.id],uiState.focusedPosterBackdropTrailerMuted) else null
        LaunchedEffect(surface,trailer){surface.setTrailer(trailer)}
        LaunchedEffect(sidebar,modal,ready){
            if(!sidebar&&!modal&&ready){surface.requestFocus()}
        }
        BackHandler(enabled=!sidebar&&!modal&&ready&&failure==null){surface.dispatchBack()}
        Box(Modifier.fillMaxSize().background(Color.Black)){
            AndroidView(factory={surface},modifier=Modifier.fillMaxSize().focusRequester(contentFocus))
            if(!ready||!acknowledged||!presented||failure!=null)
                Box(Modifier.fillMaxSize().background(Color.Black),contentAlignment=Alignment.Center){
                    failure?.let { Text("Native Home could not start: $it",color=Color.White) }
                }
        }
        cwTarget?.let { item ->
            NativeContinueDialog(item,showContinueWatchingManualPlayOption,
                onDismiss={cwTarget=null},
                onResume={cwTarget=null;onContinueWatchingClick(item)},
                onRestart={cwTarget=null;onContinueWatchingStartFromBeginning(item)},
                onDetails={
                    cwTarget=null
                    when(item){
                        is ContinueWatchingItem.InProgress -> onNavigateToDetail(item.progress.contentId,item.progress.contentType,item.progress.addonBaseUrl.orEmpty())
                        is ContinueWatchingItem.NextUp -> onNavigateToDetail(item.info.contentId,item.info.contentType,"")
                    }
                },
                onManual={cwTarget=null;onContinueWatchingPlayManually(item)},
                onWatched={cwTarget=null;viewModel.onEvent(HomeEvent.OnMarkContinueWatchingWatched(item))})
        }
    }
}

@OptIn(ExperimentalTvMaterial3Api::class)
@Composable
private fun NativeContinueDialog(item:ContinueWatchingItem,manual:Boolean,onDismiss:()->Unit,
    onResume:()->Unit,onRestart:()->Unit,onDetails:()->Unit,onManual:()->Unit,onWatched:()->Unit){
    val title=when(item){is ContinueWatchingItem.InProgress->item.progress.name;is ContinueWatchingItem.NextUp->item.info.name}
    val requester=remember{FocusRequester()}
    NuvioDialog(onDismiss=onDismiss,title=title){
        Button(onClick=onResume,modifier=Modifier.fillMaxWidth().focusRequester(requester)){Text("Resume")}
        Button(onClick=onRestart,modifier=Modifier.fillMaxWidth()){Text("Start from beginning")}
        Button(onClick=onDetails,modifier=Modifier.fillMaxWidth()){Text("Go to details")}
        if(manual)Button(onClick=onManual,modifier=Modifier.fillMaxWidth()){Text("Choose stream")}
        Button(onClick=onWatched,modifier=Modifier.fillMaxWidth()){Text("Mark as watched")}
        Button(onClick=onDismiss,modifier=Modifier.fillMaxWidth()){Text("Cancel")}
    }
    LaunchedEffect(item){requester.requestFocus()}
}
