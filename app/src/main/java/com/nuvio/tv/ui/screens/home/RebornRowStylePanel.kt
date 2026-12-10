package com.nuvio.tv.ui.screens.home

import android.content.Context
import com.nuvio.tv.ui.util.phoneTap
import android.view.KeyEvent as AndroidKeyEvent
import androidx.activity.compose.BackHandler
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.focusable
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.gestures.detectHorizontalDragGestures
import androidx.compose.foundation.focusGroup
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.ExperimentalComposeUiApi
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.focus.focusProperties
import androidx.compose.ui.focus.onFocusChanged
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.input.key.onPreviewKeyEvent
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.unit.dp
import androidx.tv.material3.Button
import androidx.tv.material3.ButtonDefaults
import androidx.tv.material3.ExperimentalTvMaterial3Api
import androidx.tv.material3.MaterialTheme
import androidx.tv.material3.Text
import com.nuvio.tv.ui.theme.NuvioTheme

internal class RebornRowStyleStore(context: Context) {
    private val prefs = context.getSharedPreferences("reborn_classic_row_styles", Context.MODE_PRIVATE)
    fun read(key: String): RebornRowStyle = RebornRowStyle.decode(prefs.getString(key, null))
    fun readOverride(key: String): RebornRowStyle? = if (prefs.contains(key)) read(key) else null
    fun write(key: String, value: RebornRowStyle) {
        prefs.edit().putString(key, value.encode()).apply()
    }
}

internal data class RebornRowStyleTarget(
    val key: String,
    val title: String,
    val initialStyle: RebornRowStyle = RebornRowStyle(),
    val supportsPosterExpansion: Boolean = false,
    val actions: (() -> Unit)? = null,
    val actionsLabel: String = "Poster actions"
)

@OptIn(ExperimentalTvMaterial3Api::class, ExperimentalComposeUiApi::class)
@Composable
internal fun RebornRowStylePanel(
    target: RebornRowStyleTarget,
    style: RebornRowStyle,
    onChange: (RebornRowStyle) -> Unit,
    onDismiss: () -> Unit,
    onPosterActions: (() -> Unit)?,
    modifier: Modifier = Modifier
) {
    val first = remember { FocusRequester() }
    var keyReady by remember(target.key) { mutableStateOf(false) }
    BackHandler(onBack = onDismiss)
    LaunchedEffect(target.key) { first.requestFocus() }

    // Keep this overlay in the activity window so phone gestures still reach the D-pad dispatcher.
    Box(Modifier.fillMaxSize().background(Color.Black.copy(alpha = 0.55f))
        .pointerInput(Unit) { detectTapGestures { } }) {
        Column(
            modifier = modifier
                .padding(24.dp)
                .widthIn(max = 440.dp)
                .fillMaxWidth()
                .background(Color(0xFF141414), RoundedCornerShape(18.dp))
                .padding(20.dp)
                .verticalScroll(rememberScrollState())
                .focusProperties { onExit = { cancelFocusChange() } }
                .focusGroup()
                .onPreviewKeyEvent { event ->
                    val native = event.nativeKeyEvent
                    val select = native.keyCode == AndroidKeyEvent.KEYCODE_DPAD_CENTER ||
                        native.keyCode == AndroidKeyEvent.KEYCODE_ENTER ||
                        native.keyCode == AndroidKeyEvent.KEYCODE_NUMPAD_ENTER
                    if (select && native.action == AndroidKeyEvent.ACTION_DOWN && native.repeatCount == 0) keyReady = true
                    select && !keyReady
                },
            verticalArrangement = Arrangement.spacedBy(12.dp)
        ) {
            Text("Row style", style = MaterialTheme.typography.titleLarge)
            Text(target.title, style = MaterialTheme.typography.bodyMedium, color = Color.LightGray)
            RebornRowMode.entries.forEachIndexed { index, mode ->
                val label = when (mode) {
                    RebornRowMode.PORTRAIT -> "Portrait"
                    RebornRowMode.LANDSCAPE -> "Landscape"
                    RebornRowMode.LARGE -> "Large"
                }
                Button(
                    onClick = { onChange(style.copy(mode = mode)) },
                    modifier = Modifier.phoneTap { onChange(style.copy(mode = mode)) }.fillMaxWidth().then(if (index == 0) Modifier.focusRequester(first) else Modifier),
                    colors = ButtonDefaults.colors(
                        containerColor = if (style.mode == mode) Color(0xFF454545) else Color(0xFF252525),
                        contentColor = Color.White
                    )
                ) { Text(if (style.mode == mode) "$label  ✓" else label) }
            }
            Text("Size  ${style.size}%", style = MaterialTheme.typography.titleMedium)
            RebornRowSizeSlider(style.size, onValue = { onChange(style.withSize(it)) })
            if (target.supportsPosterExpansion) {
            Button(
                onClick = { onChange(style.copy(pushNeighbors = !style.pushNeighbors)) },
                modifier = Modifier.phoneTap { onChange(style.copy(pushNeighbors = !style.pushNeighbors)) }.fillMaxWidth()
            ) { Text("Push neighbors: " + if (style.pushNeighbors) "On" else "Off") }
            Button(
                onClick = { onChange(style.copy(instantExpansion = !style.instantExpansion)) },
                modifier = Modifier.phoneTap { onChange(style.copy(instantExpansion = !style.instantExpansion)) }.fillMaxWidth()
            ) { Text("Instant enlargement: " + if (style.instantExpansion) "On" else "Off") }
            }
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Button(onClick = { onChange(style.withSize(100)) }, modifier = Modifier.phoneTap { onChange(style.withSize(100)) }) { Text("Reset") }
                Button(onClick = onDismiss, modifier = Modifier.phoneTap(onClick = onDismiss)) { Text("Done") }
            }
            if (onPosterActions != null) {
                Button(onClick = onPosterActions, modifier = Modifier.phoneTap(onClick = onPosterActions).fillMaxWidth()) { Text(target.actionsLabel) }
            }
        }
    }
}

@Composable
private fun RebornRowSizeSlider(value: Int, onValue: (Int) -> Unit) {
    val currentValue by rememberUpdatedState(value)
    val currentOnValue by rememberUpdatedState(onValue)
    var focused by remember { mutableStateOf(false) }
    val min = RebornRowStyle.MIN_SIZE
    val max = RebornRowStyle.MAX_SIZE
    val fraction = ((value - min).toFloat() / (max - min)).coerceIn(0f, 1f)
    Box(
        modifier = Modifier.fillMaxWidth().height(42.dp)
            .onFocusChanged { focused = it.isFocused }
            .onPreviewKeyEvent { event ->
                val native = event.nativeKeyEvent
                val direction = when (native.keyCode) {
                    AndroidKeyEvent.KEYCODE_DPAD_LEFT -> -1
                    AndroidKeyEvent.KEYCODE_DPAD_RIGHT -> 1
                    else -> 0
                }
                if (direction == 0) false
                else {
                    if (native.action == AndroidKeyEvent.ACTION_DOWN) {
                        currentOnValue((currentValue + direction * RebornRowStyle.step(native.repeatCount)).coerceIn(min, max))
                    }
                    true
                }
            }
            .pointerInput(Unit) {
                detectTapGestures { offset ->
                    val amount = (offset.x / size.width.coerceAtLeast(1)).coerceIn(0f, 1f)
                    currentOnValue((min + amount * (max - min)).toInt())
                }
            }
            .pointerInput(Unit) {
                fun adjust(x: Float) {
                    val amount = (x / size.width.coerceAtLeast(1)).coerceIn(0f, 1f)
                    currentOnValue((min + amount * (max - min)).toInt())
                }
                detectHorizontalDragGestures(
                    onDragStart = { adjust(it.x) },
                    onHorizontalDrag = { change, _ ->
                        change.consume()
                        adjust(change.position.x)
                    }
                )
            }
            .focusable()
            .border(1.dp, if (focused) Color.White else Color.Transparent, RoundedCornerShape(8.dp))
            .padding(horizontal = 10.dp),
        contentAlignment = Alignment.CenterStart
    ) {
        Box(Modifier.fillMaxWidth().height(3.dp).background(Color.DarkGray, RoundedCornerShape(2.dp)))
        Box(Modifier.fillMaxWidth(fraction).height(3.dp).background(Color.White, RoundedCornerShape(2.dp)))
        Box(Modifier.fillMaxWidth(fraction)) {
            Box(Modifier.align(Alignment.CenterEnd).size(10.dp).background(Color.White, RoundedCornerShape(5.dp)))
        }
    }
}
