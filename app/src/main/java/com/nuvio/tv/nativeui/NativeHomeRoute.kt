package com.nuvio.tv.nativeui

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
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
import com.nuvio.tv.ui.components.NuvioDialog
import com.nuvio.tv.ui.screens.home.*
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.flow.conflate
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
        val contentFocus=LocalContentFocusRequester.current
        val scope=rememberCoroutineScope()
        val service=remember(viewModel,profile){NativeHomeService(viewModel)}
        val artwork=remember(service){NativeHomeArtwork(context,service::artwork)}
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
        val ready=profileReady&&uiState.layoutPreferencesReady&&rawStyles!=null
        var acknowledged by remember { mutableStateOf(false) }
        var presented by remember { mutableStateOf(false) }
        var failure by remember { mutableStateOf<String?>(null) }
        var styleTarget by remember { mutableStateOf<NativeStyleTarget?>(null) }
        var cwTarget by remember { mutableStateOf<ContinueWatchingItem?>(null) }
        var preview by remember { mutableStateOf<NativeFocusedTitle?>(null) }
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
                    NativeActionKind.HOST -> if(a.col in 100..106)hostCommand(a.col-100) else if(a.col==3)hostCommand(2)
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
                    NativeActionKind.STYLE -> service.row(a)?.let { row ->
                        styleTarget=NativeStyleTarget(row.key,row.title,row.style,row.cards.getOrNull(a.col)?.target)
                    }
                    else -> {service.rememberFocus(a);service.dispatch(a,actions)}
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
        val projection=remember(uiState.homeRows,uiState.catalogRows,uiState.heroItems,
            uiState.continueWatchingItems,uiState.upcomingItems,uiState.heroSectionEnabled,
            uiState.continueWatchingEnabled,cwReady,styles) {
            (if(cwReady)uiState else uiState.copy(continueWatchingItems=emptyList(),upcomingItems=emptyList())) to styles
        }
        val latestProjection by rememberUpdatedState(projection)
        // Expansion is owned exclusively by the expansion preference; trailer autoplay is never a prerequisite.
        val configuration=remember(uiState.posterLabelsEnabled,uiState.heroSectionEnabled,
            uiState.focusedPosterBackdropExpandEnabled,instantFocus){
            NativeEngineConfig(labels=uiState.posterLabelsEnabled,hero=uiState.heroSectionEnabled,
                expand=uiState.focusedPosterBackdropExpandEnabled,instant=instantFocus,
                focusBorder=true)
        }
        SideEffect { surface.configure(configuration);surface.menuMask(menuMask or (if(showContinueWatchingManualPlayOption)128 else 0));surface.profile(profileInfo) }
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
                snapshotFlow { latestProjection }.conflate().collect { (state,preferences) ->
                    val wire=service.prepare(profile,state,preferences)?:return@collect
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
        val modal=styleTarget!=null||cwTarget!=null
        val previewEnabled=ready&&resumed&&!sidebar&&!modal&&uiState.focusedPosterBackdropTrailerEnabled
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
        styleTarget?.let { target ->
            NativeRowStyleDialog(target,styles[target.key]?:target.initial,
                instantFocus=instantFocus,
                onInstantFocus={ value -> scope.launch { viewModel.layoutPreferenceDataStore.setNativeInstantFocus(profile,value) } },
                onChange={ style -> scope.launch { viewModel.layoutPreferenceDataStore.setNativeRowStyle(profile,target.key,style.encode()) } },
                onDismiss={styleTarget=null},
                onOptions={
                    styleTarget=null
                    when(val item=target.item){
                        is NativeTarget.Title -> onCatalogItemLongPress(item.item,item.addonBaseUrl)
                        is NativeTarget.Continue -> cwTarget=item.item
                        is NativeTarget.Folder -> onNavigateToFolderDetail(item.collectionId,item.folderId)
                        null -> Unit
                    }
                })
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

private data class NativeStyleTarget(val key:String,val title:String,val initial:NativeStyle,val item:NativeTarget?)
private val nativeStyles=listOf("Automatic","Portrait poster","Wide feature","Collection","Service",
    "Stacked ranking","4:3 spotlight","Numbered ranking","Banner with title","Medium 4:3 spotlight",
    "Large 4:3 spotlight","Timeline","Poster with details","Stage","Round","Hero","Big poster",
    "Split hero","Smaller big poster","Larger big poster")

@OptIn(ExperimentalTvMaterial3Api::class)
@Composable
private fun NativeRowStyleDialog(target:NativeStyleTarget,persisted:NativeStyle,instantFocus:Boolean,onInstantFocus:(Boolean)->Unit,onChange:(NativeStyle)->Unit,
    onDismiss:()->Unit,onOptions:()->Unit){
    var style by remember(target.key){mutableStateOf(persisted)}
    val requester=remember{FocusRequester()}
    val visibleIds=nativeStyles.indices.filter { it!=9 && it!=10 }
    val list=rememberLazyListState(initialFirstVisibleItemIndex=(visibleIds.indexOf(style.selected)-2).coerceAtLeast(0))
    fun change(next:NativeStyle){style=next;onChange(next)}
    fun resize(delta:Int){
        val sizes=style.sizes.toMutableList()
        sizes[style.selected]=(style.size+delta).coerceIn(500,2500)
        change(style.copy(sizes=sizes))
    }
    NuvioDialog(onDismiss=onDismiss,title=target.title,subtitle="Row style · ${style.size/10}%"){
        Row(horizontalArrangement=Arrangement.spacedBy(8.dp)){
            Button(onClick={resize(-50)},modifier=Modifier.focusRequester(requester)){Text("−")}
            Button(onClick={resize(1000-style.size)}){Text("Reset size")}
            Button(onClick={resize(50)}){Text("+")}
        }
        Button(onClick={onInstantFocus(!instantFocus)},modifier=Modifier.fillMaxWidth()){
            Text(if(instantFocus)"Instant focus: On" else "Instant focus: Off")
        }
        LazyColumn(state=list,modifier=Modifier.heightIn(max=250.dp),verticalArrangement=Arrangement.spacedBy(4.dp)){
            itemsIndexed(visibleIds){_,i->
                val label=nativeStyles[i]
                Button(onClick={change(style.copy(selected=i))},modifier=Modifier.fillMaxWidth()){
                    Text(if(i==style.selected)"✓ $label" else label)
                }
            }
        }
        Row(horizontalArrangement=Arrangement.spacedBy(8.dp)){
            if(target.item!=null)Button(onClick=onOptions){Text("Title options")}
            Button(onClick=onDismiss){Text("Done")}
        }
    }
    LaunchedEffect(target.key){requester.requestFocus()}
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
