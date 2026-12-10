package com.nuvio.tv.ui.screens.home

import android.content.Context
import com.nuvio.tv.ui.util.phoneTap
import android.view.KeyEvent as AndroidKeyEvent
import androidx.activity.compose.BackHandler
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.focusable
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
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
import androidx.compose.ui.focus.onFocusChanged
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.input.key.onPreviewKeyEvent
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.Dp
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.offset
import androidx.compose.ui.unit.sp
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.withFrameNanos
import androidx.tv.material3.ExperimentalTvMaterial3Api
import androidx.tv.material3.Text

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
    anchor: Pair<Dp, Dp>?
) {
    val requester = remember { FocusRequester() }
    var armed by remember(target.key) { mutableStateOf(false) }
    var cursor by remember(target.key) { mutableIntStateOf(style.mode.ordinal) }
    var original by remember(target.key) { mutableStateOf<RebornRowStyle?>(null) }
    var reset by remember { mutableStateOf(false) }
    var direction by remember { mutableIntStateOf(0) }
    val live by rememberUpdatedState(style)
    val update by rememberUpdatedState(onChange)
    val labels = buildList {
        addAll(listOf("Portrait", "Landscape", "Large", "Adjust size"))
        if (target.supportsPosterExpansion) addAll(listOf("Push neighbors", "Instant enlargement"))
        if (onPosterActions != null) add(target.actionsLabel)
        add("Done")
    }
    fun back() {
        direction = 0
        val previous = original
        if (previous == null) onDismiss() else {
            onChange(previous)
            original = null
        }
    }
    fun activate(i: Int) {
        cursor = i
        when {
            i < 3 -> onChange(style.copy(mode = RebornRowMode.entries[i]))
            i == 3 -> { original = style; reset = false }
            i == labels.lastIndex -> onDismiss()
            target.supportsPosterExpansion && i == 4 -> onChange(style.copy(pushNeighbors = !style.pushNeighbors))
            target.supportsPosterExpansion && i == 5 -> onChange(style.copy(instantExpansion = !style.instantExpansion))
            else -> onPosterActions?.invoke()
        }
    }
    BackHandler { back() }
    LaunchedEffect(target.key) { requester.requestFocus() }
    LaunchedEffect(direction) {
        val sign = direction
        if (sign == 0) return@LaunchedEffect
        kotlinx.coroutines.delay(350)
        val start = withFrameNanos { it }
        var last = start
        var remainder = 0f
        while (direction == sign) {
            val now = withFrameNanos { it }
            val velocity = 24f + 206f * ((now - start) / 900000000f).coerceIn(0f, 1f)
            remainder += velocity * (now - last).coerceAtMost(50000000L) / 1e9f
            last = now
            val delta = remainder.toInt()
            if (delta > 0) {
                remainder -= delta
                update(live.withSize(live.size + sign * delta))
            }
        }
    }
    val surface = Color(0xF51A1A1C)
    Box(Modifier.fillMaxSize().background(Color.Black.copy(alpha = if (original == null) .28f else .06f))
        .focusRequester(requester)
        .onFocusChanged { if (!it.isFocused) direction = 0 }
        .onPreviewKeyEvent { event ->
            val k = event.nativeKeyEvent
            val code = k.keyCode
            if (code == AndroidKeyEvent.KEYCODE_BACK) return@onPreviewKeyEvent false
            val sign = when (code) {
                AndroidKeyEvent.KEYCODE_DPAD_LEFT -> -1
                AndroidKeyEvent.KEYCODE_DPAD_RIGHT -> 1
                else -> 0
            }
            if (k.action == AndroidKeyEvent.ACTION_UP) {
                if (sign == direction) direction = 0
                if (code == 23 || code == 66 || code == 160) {
                    if (armed) {
                        armed = false
                        direction = 0
                        if (original == null) activate(cursor)
                        else if (reset) { onChange(style.withSize(126)); reset = false }
                        else original = null
                    }
                    return@onPreviewKeyEvent true
                }
                return@onPreviewKeyEvent code in 19..22
            }
            when (code) {
                AndroidKeyEvent.KEYCODE_DPAD_DOWN, AndroidKeyEvent.KEYCODE_DPAD_UP -> {
                    direction = 0
                    val up = code == AndroidKeyEvent.KEYCODE_DPAD_UP
                    if (original != null) reset = up
                    else cursor = (cursor + if (up) -1 else 1).coerceIn(0, labels.lastIndex)
                }
                AndroidKeyEvent.KEYCODE_DPAD_LEFT, AndroidKeyEvent.KEYCODE_DPAD_RIGHT -> {
                    if (k.repeatCount == 0 && original != null && !reset) {
                        onChange(style.withSize(style.size + sign))
                        direction = sign
                    }
                }
                AndroidKeyEvent.KEYCODE_DPAD_CENTER, AndroidKeyEvent.KEYCODE_ENTER, AndroidKeyEvent.KEYCODE_NUMPAD_ENTER -> {
                    if (k.repeatCount == 0) armed = true
                }
                else -> return@onPreviewKeyEvent false
            }
            true
        }.focusable().pointerInput(Unit) { detectTapGestures { } }) {
        if (original == null) {
            val left = if (anchor == null) 756.dp else {
                val right = anchor.first + anchor.second + 9.dp
                (if (right <= 756.dp) right else anchor.first - 189.dp).coerceIn(24.dp, 756.dp)
            }
            Column(Modifier.align(Alignment.CenterStart).offset(x = left).width(180.dp)
                .background(surface, RoundedCornerShape(16.dp)).padding(5.dp),
                verticalArrangement = Arrangement.spacedBy(2.dp)) {
                Text(target.title, Modifier.padding(7.dp), color = Color.LightGray,
                    fontSize = 10.sp, maxLines = 1, overflow = TextOverflow.Ellipsis)
                labels.forEachIndexed { i, label ->
                    val ink = if (cursor == i) Color.Black else Color.White
                    Row(Modifier.fillMaxWidth().height(24.dp)
                        .background(if (cursor == i) Color.White else Color.Transparent, RoundedCornerShape(10.dp))
                        .phoneTap { activate(i) }.padding(horizontal = 7.dp),
                        verticalAlignment = Alignment.CenterVertically) {
                        if (i < 3) Box(Modifier.width(16.dp), contentAlignment = Alignment.CenterStart) {
                            Box(Modifier.size(listOf(7,12,10)[i].dp, listOf(11,7,13)[i].dp)
                                .border(1.dp, ink, RoundedCornerShape(1.dp)))
                        }
                        Text(label, Modifier.weight(1f), fontSize = 10.sp, color = ink, maxLines = 1)
                        val mark = when {
                            i == style.mode.ordinal -> "✓"
                            i == 3 -> "${style.size} dp"
                            target.supportsPosterExpansion && i == 4 && style.pushNeighbors -> "✓"
                            target.supportsPosterExpansion && i == 5 && style.instantExpansion -> "✓"
                            else -> ""
                        }
                        Text(mark, fontSize = 10.sp, color = ink)
                    }
                }
            }
        } else {
            val max = RebornRowStyle.maxSize(style.mode)
            fun fraction(n: Int) = (n - 72f) / (max - 72f)
            Box(Modifier.align(Alignment.BottomCenter).padding(bottom = 16.dp)
                .width(468.dp).height(161.dp).background(surface, RoundedCornerShape(15.dp))) {
                Text("${style.size} dp", Modifier.offset(20.dp, 10.dp), color = Color.White,
                    fontWeight = FontWeight.Medium, fontSize = 65.sp, lineHeight = 78.sp)
                Box(Modifier.align(Alignment.TopEnd).padding(18.dp).size(24.dp)
                    .background(if (reset) Color.White else Color.Transparent, RoundedCornerShape(50))
                    .phoneTap { onChange(style.withSize(126)) }, contentAlignment = Alignment.Center) {
                    Text("↺", color = if (reset) Color.Black else Color.White, fontSize = 16.sp)
                }
                Text("−", Modifier.offset(18.dp, 101.dp), color = Color.White, fontSize = 16.sp)
                Text("+", Modifier.offset(434.dp, 101.dp), color = Color.White, fontSize = 16.sp)
                Box(Modifier.offset(44.dp, 112.dp).width(380.dp).height(4.dp).background(Color(0xFF4D4D4D))) {
                    Box(Modifier.fillMaxWidth(fraction(style.size)).height(4.dp).background(Color(0xFFE8BA6B)))
                    Box(Modifier.offset((380 * fraction(126)).dp, (-1).dp).size(1.dp, 6.dp).background(Color.White))
                }
                Text("72", Modifier.offset(44.dp,124.dp), color = Color.LightGray, fontSize = 9.sp)
                Text("default 126 dp", Modifier.offset((14 + 380 * fraction(126)).dp,124.dp), color = Color.LightGray, fontSize = 9.sp)
                Text("$max", Modifier.offset(406.dp,124.dp), color = Color.LightGray, fontSize = 9.sp)
            }
        }
    }
}
