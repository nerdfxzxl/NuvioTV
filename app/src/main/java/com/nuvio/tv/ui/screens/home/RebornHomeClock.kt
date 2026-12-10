package com.nuvio.tv.ui.screens.home

import android.text.format.DateFormat
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.focusable
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.ExperimentalComposeUiApi
import androidx.compose.ui.Modifier
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.focus.focusProperties
import androidx.compose.ui.focus.onFocusChanged
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.compose.LocalLifecycleOwner
import androidx.lifecycle.repeatOnLifecycle
import androidx.tv.material3.Text
import kotlinx.coroutines.delay
import java.util.Date
import java.util.Locale

/** Resting Legacy clock chrome. Home expansion actions are intentionally not assigned yet. */
@OptIn(ExperimentalComposeUiApi::class)
@Composable
internal fun RebornHomeClock(
    loading: Boolean,
    focusRequester: FocusRequester,
    downFocusRequester: FocusRequester?,
    modifier: Modifier = Modifier
) {
    val context = LocalContext.current
    val lifecycle = LocalLifecycleOwner.current.lifecycle
    fun currentTime(): String = DateFormat.getTimeFormat(context).format(Date()).uppercase(Locale.getDefault())
    var time by remember(context) { mutableStateOf(currentTime()) }
    var focused by remember { mutableStateOf(false) }
    LaunchedEffect(lifecycle, context) {
        lifecycle.repeatOnLifecycle(Lifecycle.State.RESUMED) {
            while (true) {
                time = currentTime()
                delay(60_000L - Math.floorMod(System.currentTimeMillis(), 60_000L))
            }
        }
    }
    val pill = RoundedCornerShape(50)
    Box(
        modifier = modifier
            .focusRequester(focusRequester)
            .focusProperties { if (downFocusRequester != null) down = downFocusRequester }
            .onFocusChanged { focused = it.isFocused }
            .focusable()
            .height(26.dp)
            .background(Color(0x66303030), pill)
            .border(if (focused) 1.5.dp else 0.8.dp, Color.White.copy(alpha = if (focused) 0.9f else 0.18f), pill)
            .padding(horizontal = 11.dp),
        contentAlignment = Alignment.Center
    ) {
        Text(if (loading) "Loading home  ·  $time" else time, color = Color.White, fontSize = 11.sp)
    }
}
