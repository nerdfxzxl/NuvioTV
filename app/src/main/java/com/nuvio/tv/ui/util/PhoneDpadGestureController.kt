package com.nuvio.tv.ui.util

import android.app.UiModeManager
import android.content.Context
import android.content.res.Configuration
import android.os.Handler
import android.os.Looper
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.ViewConfiguration
import android.view.accessibility.AccessibilityManager
import kotlin.math.abs
import kotlin.math.max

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

/** Android event adapter; recognition itself is independent of Android timing and views. */
internal class PhoneDpadGestureController(
    context: Context,
    emitKey: (code: Int, longPress: Boolean) -> Unit
) {
    private val configuration = ViewConfiguration.get(context)
    private val handler = Handler(Looper.getMainLooper())
    private val recognizer = PhoneDpadGestureRecognizer(
        swipeThreshold = max(configuration.scaledTouchSlop * 2f, 32f * context.resources.displayMetrics.density),
        tapSlop = configuration.scaledTouchSlop.toFloat(),
        doubleTapSlop = configuration.scaledDoubleTapSlop.toFloat(),
        doubleTapTimeout = ViewConfiguration.getDoubleTapTimeout().toLong(),
        longPressTimeout = ViewConfiguration.getLongPressTimeout().toLong(),
        scheduleHold = { runnable, delay -> handler.postDelayed(runnable, delay); Unit },
        removeHold = { handler.removeCallbacks(it) },
        emitKey = emitKey
    )

    fun handle(event: MotionEvent) {
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> recognizer.down(event.x, event.y, event.eventTime)
            MotionEvent.ACTION_MOVE -> {
                if (event.pointerCount != 1) recognizer.cancel()
                else recognizer.move(event.x, event.y)
            }
            MotionEvent.ACTION_UP -> recognizer.up(event.x, event.y, event.eventTime)
            MotionEvent.ACTION_POINTER_DOWN, MotionEvent.ACTION_CANCEL -> recognizer.cancel()
        }
    }

    fun cancel() = recognizer.cancel()
}

/** One gesture per touch sequence. A single tap never selects an item. */
internal class PhoneDpadGestureRecognizer(
    private val swipeThreshold: Float,
    private val tapSlop: Float,
    private val doubleTapSlop: Float,
    private val doubleTapTimeout: Long,
    private val longPressTimeout: Long,
    private val scheduleHold: (Runnable, Long) -> Unit,
    private val removeHold: (Runnable) -> Unit,
    private val emitKey: (code: Int, longPress: Boolean) -> Unit
) {
    private var active = false
    private var secondTap = false
    private var moved = false
    private var fired = false
    private var startX = 0f
    private var startY = 0f
    private var startTime = 0L
    private var lastTapTime: Long? = null
    private var lastTapX = 0f
    private var lastTapY = 0f

    private val hold = Runnable {
        if (active && secondTap && !moved && !fired) {
            fired = true
            lastTapTime = null
            emitKey(KeyEvent.KEYCODE_DPAD_CENTER, true)
        }
    }

    fun down(x: Float, y: Float, time: Long) {
        removeHold(hold)
        startX = x
        startY = y
        startTime = time
        secondTap = lastTapTime?.let {
            time - it in 0L..doubleTapTimeout &&
                abs(x - lastTapX) <= doubleTapSlop &&
                abs(y - lastTapY) <= doubleTapSlop
        } == true
        lastTapTime = null
        active = true
        moved = false
        fired = false
        if (secondTap) scheduleHold(hold, longPressTimeout)
    }

    fun move(x: Float, y: Float) {
        if (!active || fired) return
        val dx = x - startX
        val dy = y - startY
        if (max(abs(dx), abs(dy)) > tapSlop) {
            moved = true
            removeHold(hold)
        }
        if (max(abs(dx), abs(dy)) >= swipeThreshold) {
            fired = true
            lastTapTime = null
            val key = if (abs(dx) > abs(dy)) {
                if (dx > 0) KeyEvent.KEYCODE_DPAD_RIGHT else KeyEvent.KEYCODE_DPAD_LEFT
            } else {
                if (dy > 0) KeyEvent.KEYCODE_DPAD_DOWN else KeyEvent.KEYCODE_DPAD_UP
            }
            emitKey(key, false)
        }
    }

    fun up(x: Float, y: Float, time: Long) {
        removeHold(hold)
        if (!active) return
        move(x, y)
        if (!fired && !moved) {
            val elapsed = time - startTime
            if (secondTap) {
                fired = true
                emitKey(KeyEvent.KEYCODE_DPAD_CENTER, elapsed >= longPressTimeout)
            } else if (elapsed < longPressTimeout) {
                lastTapTime = time
                lastTapX = x
                lastTapY = y
            }
        }
        active = false
    }

    fun cancel() {
        removeHold(hold)
        active = false
        secondTap = false
        moved = false
        fired = false
        lastTapTime = null
    }
}
