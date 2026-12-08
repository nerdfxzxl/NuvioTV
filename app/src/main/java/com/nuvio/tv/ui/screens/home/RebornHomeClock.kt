package com.nuvio.tv.ui.screens.home

import android.text.format.DateFormat
import com.nuvio.tv.ui.util.phoneTap
import androidx.activity.compose.BackHandler
import androidx.compose.foundation.focusGroup
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.runtime.withFrameNanos
import androidx.compose.ui.ExperimentalComposeUiApi
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.focus.focusProperties
import androidx.tv.material3.Button
import androidx.tv.material3.ButtonDefaults
import androidx.tv.material3.ExperimentalTvMaterial3Api
import androidx.compose.animation.animateContentSize
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.compose.LocalLifecycleOwner
import androidx.lifecycle.repeatOnLifecycle
import androidx.tv.material3.MaterialTheme
import androidx.tv.material3.Text
import kotlinx.coroutines.delay
import java.util.Date

/** Resting Dynamic Clock plus the initial Home loading state; no permanent frame loop. */
@OptIn(ExperimentalTvMaterial3Api::class, ExperimentalComposeUiApi::class)
@Composable
internal fun RebornHomeClock(
    loading: Boolean,
    expanded: Boolean,
    onExpandedChange: (Boolean) -> Unit,
    focusRequester: FocusRequester,
    catalogCount: Int,
    latestItem: ContinueWatchingItem?,
    onContinueWatching: (ContinueWatchingItem) -> Unit,
    modifier: Modifier = Modifier
) {
    val context = LocalContext.current
    val lifecycle = LocalLifecycleOwner.current.lifecycle
    fun currentTime(): String = DateFormat.getTimeFormat(context).format(Date())
    var time by remember(context) { mutableStateOf(currentTime()) }
    LaunchedEffect(lifecycle, context) {
        lifecycle.repeatOnLifecycle(Lifecycle.State.RESUMED) {
            while (true) {
                time = currentTime()
                val now = System.currentTimeMillis()
                delay(60_000L - Math.floorMod(now, 60_000L))
            }
        }
    }
    val pill = RoundedCornerShape(50)
    val closeRequester = remember { FocusRequester() }
    var previouslyExpanded by remember { mutableStateOf(false) }
    BackHandler(enabled = expanded) { onExpandedChange(false) }
    LaunchedEffect(expanded) {
        if (expanded) {
            previouslyExpanded = true
            withFrameNanos { }
            runCatching { closeRequester.requestFocus() }
        } else if (previouslyExpanded) {
            previouslyExpanded = false
            withFrameNanos { }
            runCatching { focusRequester.requestFocus() }
        }
    }
    if (!expanded) {
        Button(
            onClick = { onExpandedChange(true) },
            modifier = modifier.phoneTap { onExpandedChange(true) }.focusRequester(focusRequester).animateContentSize(),
            colors = ButtonDefaults.colors(
                containerColor = Color(0xEB202020),
                contentColor = Color.White
            )
        ) {
            Row(verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(9.dp)) {
                if (loading) {
                    Box(Modifier.size(6.dp).background(Color(0xFF8BC7FF), pill))
                    Text("Loading home", style = MaterialTheme.typography.labelMedium)
                }
                Text(time, style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.SemiBold)
            }
        }
    } else {
        Column(
            modifier = modifier
                .widthIn(max = 340.dp)
                .background(Color(0xF51C1C1C), RoundedCornerShape(18.dp))
                .border(1.dp, Color.White.copy(alpha = 0.12f), RoundedCornerShape(18.dp))
                .padding(18.dp)
                .focusProperties { onExit = { cancelFocusChange() } }
                .focusGroup(),
            verticalArrangement = Arrangement.spacedBy(12.dp)
        ) {
            Text(time, style = MaterialTheme.typography.titleLarge, color = Color.White)
            Text(if (loading) "Loading home" else "$catalogCount catalogs loaded",
                color = Color.LightGray, style = MaterialTheme.typography.bodyMedium)
            val progress = (latestItem as? ContinueWatchingItem.InProgress)?.progress
            if (progress != null) {
                Text(progress.name, color = Color.White, style = MaterialTheme.typography.titleMedium)
                Button(onClick = { latestItem?.let(onContinueWatching) }, modifier = Modifier.phoneTap { latestItem?.let(onContinueWatching) }.fillMaxWidth()) {
                    Text("Continue watching")
                }
            }
            Button(onClick = { onExpandedChange(false) },
                modifier = Modifier.phoneTap { onExpandedChange(false) }.fillMaxWidth().focusRequester(closeRequester)) { Text("Close") }
        }
    }
}
