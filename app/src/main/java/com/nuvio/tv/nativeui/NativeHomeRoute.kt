package com.nuvio.tv.nativeui

import android.app.Activity
import android.content.Intent
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.runtime.*
import androidx.compose.ui.platform.LocalContext
import com.nuvio.tv.BuildConfig
import com.nuvio.tv.ui.screens.home.ContinueWatchingItem
import com.nuvio.tv.ui.screens.home.HomeViewModel
import com.nuvio.tv.ui.util.PhoneNavigationPreferences

/** Candidate-only. Official Home stays available if native initialization fails
 * or Back exits the native surface. Navigation always uses the existing callbacks. */
@Composable
internal fun NativeHomeRoute(
    viewModel: HomeViewModel,
    ready: Boolean,
    onDetail: (String,String,String)->Unit,
    onContinue: (ContinueWatchingItem)->Unit,
    onMenu: (Int)->Unit
): Boolean {
    if (!BuildConfig.REBORN_NATIVE_HOME) return false
    val context=LocalContext.current
    var attempted by remember { mutableStateOf(false) }
    var active by remember { mutableStateOf(false) }
    var session by remember { mutableStateOf<NativeHomeSession?>(null) }
    val detail by rememberUpdatedState(onDetail)
    val resume by rememberUpdatedState(onContinue)
    val menu by rememberUpdatedState(onMenu)
    val launcher=rememberLauncherForActivityResult(ActivityResultContracts.StartActivityForResult()) { response ->
        val previous=session
        val selected=if(response.resultCode==Activity.RESULT_OK &&
            previous?.profileId==viewModel.profileManager.activeProfileId.value) previous.result else null
        previous?.detach()
        if(NativeHomeSessions.active===previous) NativeHomeSessions.active=null
        session=null
        active=false
        when(selected) {
            is NativeHomeResult.Title -> when(val target=selected.target) {
                is NativeHomeTarget.Title -> detail(target.item.id,target.item.apiType,target.addonBaseUrl)
                is NativeHomeTarget.Continue -> resume(target.item)
            }
            is NativeHomeResult.Menu -> menu(selected.destination)
            null -> Unit
        }
    }
    LaunchedEffect(ready) {
        if (ready && !attempted && NativeHomeSessions.active==null) {
            attempted=true
            val current=NativeHomeSession(context,viewModel.profileManager.activeProfileId.value,
                PhoneNavigationPreferences.enabled(context),viewModel.uiState,viewModel.profileManager.activeProfileId)
            NativeHomeSessions.active=current
            session=current
            try {
                launcher.launch(Intent().setClassName(context,"com.nuvio.tv.nativeui.NativeHomeActivity"))
                active=true
            } catch (_: RuntimeException) {
                current.detach(); NativeHomeSessions.active=null; session=null
            }
        }
    }
    return active
}
