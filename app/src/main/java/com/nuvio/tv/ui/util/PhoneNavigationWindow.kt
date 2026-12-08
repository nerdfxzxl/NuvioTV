package com.nuvio.tv.ui.util

import android.os.SystemClock
import android.view.InputDevice
import android.view.KeyCharacterMap
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.ViewConfiguration
import android.view.Window
import android.widget.EditText
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.ui.Modifier
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.window.DialogWindowProvider
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat

/** Touch fallback for TV-material controls on touchscreen devices. */
@Composable
internal fun Modifier.phoneTap(enabled: Boolean = true, onClick: () -> Unit): Modifier {
    val context = LocalContext.current
    val available = remember(context) { PhoneNavigationPreferences.available(context) }
    val currentClick = rememberUpdatedState(onClick)
    return if (enabled && available) pointerInput(Unit) {
        detectTapGestures(onTap = { currentClick.value() })
    } else this
}

/** Compose Dialog has a separate window, outside Activity.dispatchTouchEvent. */
@Composable
internal fun PhoneDpadDialogEffect() {
    val view = LocalView.current
    val context = LocalContext.current
    DisposableEffect(view, context) {
        val window = (view.parent as? DialogWindowProvider)?.window
        val delegate = window?.callback
        if (window == null || delegate == null || !PhoneNavigationPreferences.available(context)) {
            onDispose { }
        } else {
            var intercept = false
            val controller = PhoneDpadGestureController(context) { code, longPress ->
                if (window.decorView.isInTouchMode) {
                    (window.currentFocus ?: window.decorView).requestFocusFromTouch()
                }
                val now = SystemClock.uptimeMillis()
                val down = if (longPress) now - ViewConfiguration.getLongPressTimeout() else now
                fun event(action: Int, time: Long, repeat: Int = 0, flags: Int = 0) =
                    KeyEvent(down, time, action, code, repeat, 0,
                        KeyCharacterMap.VIRTUAL_KEYBOARD, 0, flags, InputDevice.SOURCE_DPAD)
                delegate.dispatchKeyEvent(event(KeyEvent.ACTION_DOWN, down))
                if (longPress) delegate.dispatchKeyEvent(event(KeyEvent.ACTION_DOWN, now, 1, KeyEvent.FLAG_LONG_PRESS))
                delegate.dispatchKeyEvent(event(KeyEvent.ACTION_UP, now))
            }
            val callback = object : Window.Callback by delegate {
                override fun dispatchTouchEvent(event: MotionEvent): Boolean {
                    if (event.actionMasked == MotionEvent.ACTION_DOWN) {
                        val imeVisible = ViewCompat.getRootWindowInsets(window.decorView)
                            ?.isVisible(WindowInsetsCompat.Type.ime()) == true
                        intercept = !imeVisible && window.currentFocus !is EditText &&
                            PhoneNavigationPreferences.canIntercept(context, event)
                        if (!intercept) controller.cancel()
                    }
                    if (!intercept) return delegate.dispatchTouchEvent(event)
                    controller.handle(event)
                    if (event.actionMasked == MotionEvent.ACTION_UP || event.actionMasked == MotionEvent.ACTION_CANCEL) {
                        intercept = false
                    }
                    return true
                }
            }
            window.callback = callback
            onDispose {
                controller.cancel()
                if (window.callback === callback) window.callback = delegate
            }
        }
    }
}
