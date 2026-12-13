package com.nuvio.tv.nativeui

import com.nuvio.tv.domain.model.MetaPreview
import com.nuvio.tv.domain.model.stableKey
import com.nuvio.tv.domain.model.isSeriesLikeType
import com.nuvio.tv.ui.screens.home.*

/** Only existing HomeViewModel and navigation callbacks perform actions.
 * The surface owner supplies the same callbacks as HomeScreen. */
internal class NativeHomeActions(
    private val viewModel: HomeViewModel,
    private val detail: (String,String,String)->Unit,
    private val resume: (ContinueWatchingItem)->Unit,
    private val folder: (String,String)->Unit,
    private val seeAll: (String,String,String)->Unit,
    private val longPress: (NativeTarget)->Unit
) {
    fun dispatch(a: NativeAction, target: NativeResolved<NativeTarget,NativeRowTarget>): Boolean {
        when(target) {
            is NativeResolved.Card -> when(val t=target.target) {
                is NativeTarget.Title -> {
                    if(t.item.id.isBlank()||t.item.id.startsWith("__placeholder_"))return false
                    when(a.kind) {
                    NativeActionKind.FOCUS -> viewModel.onItemFocus(t.item)
                    NativeActionKind.LONG -> longPress(t)
                    NativeActionKind.TITLE_REFRESH -> viewModel.refreshPosterLibraryStatus(t.item)
                    NativeActionKind.TITLE_LIBRARY -> viewModel.openPosterListPicker(t.item,t.addonBaseUrl)
                    NativeActionKind.TITLE_WATCHED -> {
                        if(isSeriesLikeType(t.item.apiType))viewModel.togglePosterSeriesWatched(t.item)
                        else viewModel.togglePosterMovieWatched(t.item)
                    }
                    NativeActionKind.OPEN,NativeActionKind.HERO -> {
                        viewModel.beginTrailerHandoff(t.item.id);detail(t.item.id,t.item.apiType,t.addonBaseUrl)
                    }
                    else -> return false
                    }
                }
                is NativeTarget.Continue -> when(a.kind) {
                    NativeActionKind.OPEN,NativeActionKind.CONTINUE -> {
                        if(viewModel.uiState.value.continueWatchingClickAction.opensDetails(t.item)) {
                            when(val item=t.item) {
                                is ContinueWatchingItem.InProgress -> detail(item.progress.contentId,item.progress.contentType,"")
                                is ContinueWatchingItem.NextUp -> detail(item.info.contentId,item.info.contentType,"")
                            }
                        } else resume(t.item)
                    }
                    NativeActionKind.LONG -> longPress(t)
                    else -> return false
                }
                is NativeTarget.Folder -> when(a.kind) {
                    NativeActionKind.OPEN,NativeActionKind.FOLDER -> folder(t.collectionId,t.folderId)
                    NativeActionKind.LONG -> longPress(t)
                    else -> return false
                }
            }
            is NativeResolved.Row -> when(val t=target.target) {
                is NativeRowTarget.Loading -> if(a.kind==NativeActionKind.LOAD)viewModel.requestLazyCatalogLoad(t.key) else return false
                is NativeRowTarget.Catalog -> when(a.kind) {
                    NativeActionKind.MORE -> viewModel.onEvent(HomeEvent.OnLoadMoreCatalog(t.row.catalogId,t.row.addonId,t.row.apiType))
                    NativeActionKind.SEE_ALL -> seeAll(t.row.catalogId,t.row.addonId,t.row.apiType)
                    else -> return false
                }
                else -> return false
            }
        }
        return true
    }
}
