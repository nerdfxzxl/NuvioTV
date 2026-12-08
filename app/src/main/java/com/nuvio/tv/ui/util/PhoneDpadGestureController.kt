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

/** Recognizes one gesture per touch sequence. A single tap never selects an item. */
internal class PhoneDpadGestureController(
    context: Context,
    private val emitKey: (code: Int, longPress: Boolean) -> Unit
) {
    private val configuration = ViewConfiguration.get(context)
    private val handler = Handler(Looper.getMainLooper())
    private val swipeThreshold = max(configuration.scaledTouchSlop * 2f, 32f * context.resources.displayMetrics.density)
    private val tapSlop = configuration.scaledTouchSlop.toFloat()
    private val doubleTapSlop = configuration.scaledDoubleTapSlop.toFloat()
    private val doubleTapTimeout = ViewConfiguration.getDoubleTapTimeout().toLong()
    private val longPressTimeout = ViewConfiguration.getLongPressTimeout().toLong()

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

    fun handle(event: MotionEvent) {
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                handler.removeCallbacks(hold)
                startX = event.x
                startY = event.y
                startTime = event.eventTime
                secondTap = lastTapTime?.let {
                    event.eventTime - it in 0L..doubleTapTimeout &&
                        abs(event.x - lastTapX) <= doubleTapSlop &&
                        abs(event.y - lastTapY) <= doubleTapSlop
                } == true
                lastTapTime = null
                active = true
                moved = false
                fired = false
                if (secondTap) handler.postDelayed(hold, longPressTimeout)
            }
            MotionEvent.ACTION_MOVE -> {
                if (event.pointerCount != 1) {
                    cancel()
                    return
                }
                updateMovement(event)
            }
            MotionEvent.ACTION_UP -> {
                handler.removeCallbacks(hold)
                if (!active) return
                updateMovement(event)
                if (!fired && !moved) {
                    val elapsed = event.eventTime - startTime
                    if (secondTap) {
                        fired = true
                        emitKey(KeyEvent.KEYCODE_DPAD_CENTER, elapsed >= longPressTimeout)
                    } else if (elapsed < longPressTimeout) {
                        lastTapTime = event.eventTime
                        lastTapX = event.x
                        lastTapY = event.y
                    }
                }
                active = false
            }
            MotionEvent.ACTION_POINTER_DOWN, MotionEvent.ACTION_CANCEL -> cancel()
        }
    }

    private fun updateMovement(event: MotionEvent) {
        if (!active || fired) return
        val dx = event.x - startX
        val dy = event.y - startY
        if (max(abs(dx), abs(dy)) > tapSlop) {
            moved = true
            handler.removeCallbacks(hold)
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

    fun cancel() {
        handler.removeCallbacks(hold)
        active = false
        secondTap = false
        moved = false
        fired = false
        lastTapTime = null
    }
}
