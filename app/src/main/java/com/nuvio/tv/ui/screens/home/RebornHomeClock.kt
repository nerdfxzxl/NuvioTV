package com.nuvio.tv.ui.screens.home

import android.text.format.DateFormat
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
@Composable
internal fun RebornHomeClock(
    loading: Boolean,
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
    Row(
        modifier = modifier
            .background(Color(0xEB202020), pill)
            .border(1.dp, Color.White.copy(alpha = 0.10f), pill)
            .animateContentSize()
            .padding(horizontal = 16.dp, vertical = 8.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(9.dp)
    ) {
        if (loading) {
            Box(Modifier.size(6.dp).background(Color(0xFF8BC7FF), RoundedCornerShape(50)))
            Text("Loading home", style = MaterialTheme.typography.labelMedium, color = Color.LightGray)
        }
        Text(time, style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.SemiBold, color = Color.White)
    }
}
