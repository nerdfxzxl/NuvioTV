package com.nuvio.tv.ui.util

import android.app.UiModeManager
import android.content.Context
import android.content.res.Configuration
import android.os.Handler
import android.os.Looper
import android.view.InputDevice
import android.view.KeyEvent
import android.view.KeyCharacterMap
import android.os.SystemClock
import android.view.MotionEvent
import android.view.accessibility.AccessibilityManager
import kotlin.math.abs

/** Device-local input mode. Touch is the default; TV remotes are never intercepted. */
internal object PhoneNavigationPreferences {
    private const val FILE = "reborn_phone_navigation"
    private const val KEY = "dpad_gestures"

    fun available(context: Context): Boolean =
        context.getSystemService(UiModeManager::class.java)?.currentModeType != Configuration.UI_MODE_TYPE_TELEVISION &&
            context.packageManager.hasSystemFeature(android.content.pm.PackageManager.FEATURE_TOUCHSCREEN)

    fun enabled(context: Context): Boolean =
        context.getSharedPreferences(FILE, Context.MODE_PRIVATE).getBoolean(KEY, false)

    fun setEnabled(context: Context, enabled: Boolean) {
        context.getSharedPreferences(FILE, Context.MODE_PRIVATE).edit().putBoolean(KEY, enabled).apply()
    }

    fun canIntercept(context: Context, event: MotionEvent): Boolean =
        event.isFromSource(InputDevice.SOURCE_TOUCHSCREEN) &&
            available(context) && enabled(context) &&
            context.getSystemService(AccessibilityManager::class.java)?.isTouchExplorationEnabled != true
}

/** One owner of balanced, physical-style key events for non-Home windows.
 * The Home Surface uses the C recognizer; this adapter follows the same pinned
 * Legacy main.c normalized thresholds, repeat cadence and held OK semantics. */
internal class PhoneDpadGestureController(
    private val context: Context,
    private val emitKey: (KeyEvent) -> Unit
) {
    private val handler = Handler(Looper.getMainLooper())
    private var heldCode = -1
    private var downTime = 0L
    private val recognizer = PhoneDpadGestureRecognizer(
        schedule = { runnable, delay -> handler.postDelayed(runnable, delay); Unit },
        remove = { handler.removeCallbacks(it) },
        emit = ::dispatch
    )
    private fun dispatch(key: PhoneGestureKey) {
        val now = SystemClock.uptimeMillis()
        if (key.down && (heldCode != key.code || key.repeat == 0)) {
            heldCode = key.code
            downTime = now
        }
        val flags = when {
            key.canceled -> KeyEvent.FLAG_CANCELED
            key.down && key.code == KeyEvent.KEYCODE_DPAD_CENTER && key.repeat > 0 -> KeyEvent.FLAG_LONG_PRESS
            else -> 0
        }
        val event = KeyEvent(
            if (heldCode == key.code) downTime else now, now,
            if (key.down) KeyEvent.ACTION_DOWN else KeyEvent.ACTION_UP,
            key.code, key.repeat, 0, KeyCharacterMap.VIRTUAL_KEYBOARD, 0, flags,
            InputDevice.SOURCE_DPAD
        )
        if (!key.down && heldCode == key.code) heldCode = -1
        emitKey(event)
    }
    fun handle(event: MotionEvent) {
        val m = context.resources.displayMetrics
        val x = event.x / m.widthPixels.coerceAtLeast(1)
        val y = event.y / m.heightPixels.coerceAtLeast(1)
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> recognizer.down(x, y, event.eventTime)
            MotionEvent.ACTION_MOVE -> {
                if (event.pointerCount != 1) recognizer.cancel()
                else recognizer.move(x, y)
            }
            MotionEvent.ACTION_UP -> recognizer.up(event.eventTime)
            MotionEvent.ACTION_POINTER_DOWN, MotionEvent.ACTION_CANCEL -> recognizer.cancel()
        }
    }
    fun cancel() = recognizer.cancel()
}
internal data class PhoneGestureKey(val code: Int, val down: Boolean, val repeat: Int = 0, val canceled: Boolean = false)

/** Mirrors native/reborn-home/gesture.c: a swipe can change direction, and
 * holding it continues scrolling. Second tap presses OK until lifted.
 * Cancellation releases held OK with FLAG_CANCELED, not a short click. */
internal class PhoneDpadGestureRecognizer(
    private val schedule: (Runnable, Long) -> Unit,
    private val remove: (Runnable) -> Unit,
    private val emit: (PhoneGestureKey) -> Unit
) {
    companion object {
        const val DIRECTION_THRESHOLD = .048f
        const val DOUBLE_TAP_SLOP = .07f
        const val DOUBLE_TAP_MS = 430L
        const val INITIAL_REPEAT_MS = 300L
        const val REPEAT_MS = 88L
        const val LONG_PRESS_MS = 700L
    }
    private var active = false
    private var secondTap = false
    private var longSent = false
    private var direction = -1
    private var startX = 0f
    private var startY = 0f
    private var startTime = 0L
    private var lastTap: Long? = null
    private var lastTapX = 0f
    private var lastTapY = 0f

    private fun pulse(code: Int, repeat: Int) {
        emit(PhoneGestureKey(code, true, repeat))
        emit(PhoneGestureKey(code, false))
    }
    private val repeatTick = object : Runnable {
        override fun run() {
            if (!active || secondTap || direction < 0) return
            pulse(direction, 1)
            if (active && !secondTap && direction >= 0) schedule(this, REPEAT_MS)
        }
    }
    private val longTick = Runnable {
        if (active && secondTap && !longSent) {
            longSent = true
            emit(PhoneGestureKey(KeyEvent.KEYCODE_DPAD_CENTER, true, 1))
        }
    }

    fun down(x: Float, y: Float, time: Long) {
        if (active) cancel()
        remove(repeatTick); remove(longTick)
        active = true; direction = -1; longSent = false
        startX = x; startY = y; startTime = time
        secondTap = lastTap?.let {
            time - it in 0 until DOUBLE_TAP_MS &&
                abs(x - lastTapX) < DOUBLE_TAP_SLOP && abs(y - lastTapY) < DOUBLE_TAP_SLOP
        } == true
        if (secondTap) {
            lastTap = null
            emit(PhoneGestureKey(KeyEvent.KEYCODE_DPAD_CENTER, true))
            if (active && secondTap) schedule(longTick, LONG_PRESS_MS)
        }
    }

    fun move(x: Float, y: Float) {
        if (!active || secondTap) return
        val dx = x - startX
        val dy = y - startY
        if (abs(dx) <= DIRECTION_THRESHOLD && abs(dy) <= DIRECTION_THRESHOLD) return
        val next = if (abs(dx) > abs(dy)) {
            if (dx > 0) KeyEvent.KEYCODE_DPAD_RIGHT else KeyEvent.KEYCODE_DPAD_LEFT
        } else {
            if (dy > 0) KeyEvent.KEYCODE_DPAD_DOWN else KeyEvent.KEYCODE_DPAD_UP
        }
        if (next == direction) return
        direction = next; lastTap = null
        remove(repeatTick)
        pulse(next, 0)
        if (active && !secondTap && direction == next) schedule(repeatTick, INITIAL_REPEAT_MS)
    }

    fun up(time: Long) {
        remove(repeatTick); remove(longTick)
        if (!active) return
        if (secondTap) {
            if (!longSent && time - startTime >= LONG_PRESS_MS) longTick.run()
            active = false; secondTap = false; lastTap = null
            emit(PhoneGestureKey(KeyEvent.KEYCODE_DPAD_CENTER, false))
        } else {
            if (direction < 0) { lastTap = time; lastTapX = startX; lastTapY = startY }
            active = false
        }
        direction = -1
    }

    fun cancel() {
        remove(repeatTick); remove(longTick)
        val held = active && secondTap
        active = false; secondTap = false; direction = -1; longSent = false; lastTap = null
        if (held) emit(PhoneGestureKey(KeyEvent.KEYCODE_DPAD_CENTER, false, canceled = true))
    }
}
