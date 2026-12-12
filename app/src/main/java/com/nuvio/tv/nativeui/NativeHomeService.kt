package com.nuvio.tv.nativeui

import com.nuvio.tv.ui.screens.home.HomeViewModel
import com.nuvio.tv.ui.screens.home.HomeUiState
import com.nuvio.tv.domain.model.stableKey
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext

/** One surface-lifetime adapter; no repository, account, or renderer of its own.
 * Surface calls on main thread. Native worker artwork access is synchronized by owner.
 * Profile readiness/transition must be signalled by the surface's existing lifecycle. */
internal class NativeHomeService(private val viewModel: HomeViewModel) {
    private val owner=NativeSnapshotOwner<NativeTarget,NativeRowTarget>()
    private var epoch=0L
    private var revision=0L
    @Volatile private var profile:Int?=null
    private var restoration:com.nuvio.tv.ui.screens.home.HomeScreenFocusState?=null
    fun begin(profileId:Int):Long {
        require(viewModel.profileManager.activeProfileId.value==profileId)
        profile=profileId;revision=0
        restoration=viewModel.focusState.value.takeIf { it.hasSavedFocus }
        owner.begin(++epoch);return epoch
    }
    fun revoke():Long {
        profile=null;revision=0;restoration=null;owner.begin(++epoch);return epoch
    }
    fun offer(profileId:Int,styles:Map<String,NativeStyle>):ByteArray? {
        if(profile!=profileId||viewModel.profileManager.activeProfileId.value!=profileId)return null
        val snapshot=projectNativeHome(viewModel.uiState.value,epoch,++revision,styles)
        val encoded=snapshot.encode()
        return if(owner.offer(snapshot))encoded else null
    }
    suspend fun prepare(profileId:Int,state:HomeUiState,styles:Map<String,NativeStyle>,sortMode:com.nuvio.tv.domain.model.ContinueWatchingSortMode=com.nuvio.tv.domain.model.ContinueWatchingSortMode.DEFAULT,extras:NativeHomeExtras=NativeHomeExtras()):ByteArray? {
        if(profile!=profileId||viewModel.profileManager.activeProfileId.value!=profileId)return null
        val e=epoch;val rev=++revision;val saved=restoration
        val (snapshot,wire)=withContext(Dispatchers.Default) {
            val row=saved?.focusedRowKey
            val s=projectNativeHome(state,e,rev,styles,sortMode,extras).restore(row,row?.let { saved?.focusedItemKeyByRow?.get(it) },saved?.focusedItemIndex?:0)
            s to s.encode()
        }
        if(epoch!=e||profile!=profileId||viewModel.profileManager.activeProfileId.value!=profileId)return null
        return if(owner.offer(snapshot)){if(snapshot.restoreRow>=0)restoration=null;wire}else null
    }
    fun row(a:NativeAction):NativeRow<NativeTarget,NativeRowTarget>? =
        if(profile==viewModel.profileManager.activeProfileId.value)owner.activeRow(a) else null
    fun accepts(a:NativeAction):Boolean = profile==viewModel.profileManager.activeProfileId.value&&owner.accepts(a)
    fun preview(a:NativeAction):NativeFocusedTitle? {
        if(!accepts(a)||a.kind!=NativeActionKind.PREVIEW)return null
        val card=owner.activeCard(a)?:return null
        val title=card.target as? NativeTarget.Title?:return null
        return NativeFocusedTitle(card.id,title.item,a.row==-1)
    }
    fun rememberFocus(a:NativeAction) {
        if(a.kind!=NativeActionKind.FOCUS)return
        if(a.row==-1){viewModel.clearFocusState();return}
        val row=row(a)?:return
        val item=row.cards.getOrNull(a.col)?:return
        val prev=viewModel.focusState.value
        viewModel.saveFocusState(a.row,0,row.key,prev.focusedItemKeyByRow+(row.key to item.id),
            prev.catalogRowScrollStates,prev.catalogRowScrollAnchors,a.row,a.col)
        viewModel.setLiveFocusedRowKey(when(val target=row.target){
            is NativeRowTarget.Catalog -> target.row.stableKey()
            else -> row.key
        })
    }
    fun acknowledge(e:Long,r:Long):Boolean =
        profile==viewModel.profileManager.activeProfileId.value&&owner.acknowledge(e,r)
    fun dispatch(a:NativeAction,actions:NativeHomeActions):Boolean {
        if(profile!=viewModel.profileManager.activeProfileId.value)return false
        val target=owner.resolve(a)?:return false
        return actions.dispatch(a,target)
    }
    fun artwork(e:Long,r:Long,key:String):String?=artworkChoices(e,r,key)?.firstOrNull()?.url
    fun artworkChoices(e:Long,r:Long,key:String):List<NativeArtworkChoice>? =
        if(profile==viewModel.profileManager.activeProfileId.value)owner.artworkChoices(e,r,key) else null
}
