package com.nuvio.tv.ui.screens.home

import android.text.format.DateFormat
import androidx.activity.compose.BackHandler
import androidx.compose.animation.animateContentSize
import androidx.compose.animation.core.spring
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.width
import androidx.compose.ui.input.key.onPreviewKeyEvent
import androidx.compose.ui.text.font.FontWeight
import com.nuvio.tv.ui.util.phoneTap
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

/** Home activity island. Its minute timer is suspended off screen. */
@OptIn(ExperimentalComposeUiApi::class)
@Composable
internal fun RebornHomeClock(
    loading: Boolean,
    rowCount: Int,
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
    var expanded by remember { mutableStateOf(false) }
    BackHandler(enabled = expanded) { expanded = false }
    val pill = RoundedCornerShape(if (expanded) 15.dp else 16.dp)
    Box(
        modifier = modifier
            .focusRequester(focusRequester)
            .focusProperties { if (downFocusRequester != null) down = downFocusRequester }
            .onFocusChanged { focused = it.isFocused; if (!focused) expanded = false }
            .onPreviewKeyEvent { event ->
                val key = event.nativeKeyEvent
                if (key.keyCode == 23 || key.keyCode == 66 || key.keyCode == 160) {
                    if (key.action == 0 && key.repeatCount == 0) expanded = !expanded
                    true
                } else false
            }
            .phoneTap { focusRequester.requestFocus(); expanded = !expanded }
            .focusable()
            .background(Color.Black, pill)
            .border(if (focused) 1.5.dp else .5.dp, Color.White.copy(alpha = if (focused) .95f else .22f), pill)
            .animateContentSize(spring(dampingRatio = .86f, stiffness = 420f))
            .width(if (expanded) 320.dp else if (loading) 166.dp else 95.dp)
            .height(if (expanded) 146.dp else if (loading) 32.dp else 30.dp),
        contentAlignment = Alignment.Center
    ) {
        if (expanded) {
            Column(horizontalAlignment = Alignment.CenterHorizontally) {
                Text(time, color = Color.White, fontSize = 25.sp, fontWeight = FontWeight.Medium)
                Text(DateFormat.getLongDateFormat(context).format(Date()), color = Color.LightGray, fontSize = 12.sp)
                Text(if (loading) "Loading Home  ·  $rowCount catalogs" else "$rowCount catalogs",
                    modifier = Modifier.padding(top = 12.dp), color = Color.White, fontSize = 11.sp)
            }
        } else Text(if (loading) "Loading Home  ·  $time" else time, color = Color.White,
            fontSize = 12.sp, fontWeight = FontWeight.SemiBold, maxLines = 1)
    }
}
