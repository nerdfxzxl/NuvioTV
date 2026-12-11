package com.nuvio.tv.nativeui

import com.nuvio.tv.ui.screens.home.HomeViewModel

/** One surface-lifetime adapter; no repository, account, or renderer of its own.
 * Surface calls on main thread. Native worker artwork access is synchronized by owner.
 * Profile readiness/transition must be signalled by the surface's existing lifecycle. */
internal class NativeHomeService(private val viewModel: HomeViewModel) {
    private val owner=NativeSnapshotOwner<NativeTarget,NativeRowTarget>()
    private var epoch=0L
    private var revision=0L
    private var profile:Int?=null
    fun begin(profileId:Int):Long {
        require(viewModel.profileManager.activeProfileId.value==profileId)
        profile=profileId;revision=0;owner.begin(++epoch);return epoch
    }
    fun revoke():Long {
        profile=null;revision=0;owner.begin(++epoch);return epoch
    }
    fun offer(profileId:Int,styles:Map<String,NativeStyle>):ByteArray? {
        if(profile!=profileId||viewModel.profileManager.activeProfileId.value!=profileId)return null
        val snapshot=projectNativeHome(viewModel.uiState.value,epoch,++revision,styles)
        val encoded=snapshot.encode()
        return if(owner.offer(snapshot))encoded else null
    }
    fun acknowledge(e:Long,r:Long):Boolean =
        profile==viewModel.profileManager.activeProfileId.value&&owner.acknowledge(e,r)
    fun dispatch(a:NativeAction,actions:NativeHomeActions):Boolean {
        if(profile!=viewModel.profileManager.activeProfileId.value)return false
        val target=owner.resolve(a)?:return false
        return actions.dispatch(a,target)
    }
    fun artwork(e:Long,r:Long,key:String):String? = owner.artwork(e,r,key)
}
