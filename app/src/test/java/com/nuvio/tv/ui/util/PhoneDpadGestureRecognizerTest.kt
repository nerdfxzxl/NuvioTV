package com.nuvio.tv.ui.util

import android.view.KeyEvent
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class PhoneDpadGestureRecognizerTest {
    private class Harness {
        val keys = mutableListOf<Pair<Int, Boolean>>()
        var pending: Runnable? = null
        val gesture = PhoneDpadGestureRecognizer(
            swipeThreshold = 32f,
            tapSlop = 8f,
            doubleTapSlop = 40f,
            doubleTapTimeout = 300L,
            longPressTimeout = 500L,
            scheduleHold = { runnable, _ -> pending = runnable },
            removeHold = { if (pending === it) pending = null },
            emitKey = { code, long -> keys += code to long }
        )
        fun tap(time: Long, x: Float = 100f, y: Float = 100f) {
            gesture.down(x, y, time)
            gesture.up(x, y, time + 40)
        }
    }

    @Test fun allDirectionsAndOnlyOneKeyPerSwipe() {
        val cases = listOf(
            Triple(150f, 100f, KeyEvent.KEYCODE_DPAD_RIGHT),
            Triple(50f, 100f, KeyEvent.KEYCODE_DPAD_LEFT),
            Triple(100f, 150f, KeyEvent.KEYCODE_DPAD_DOWN),
            Triple(100f, 50f, KeyEvent.KEYCODE_DPAD_UP)
        )
        for ((x, y, expected) in cases) {
            val h = Harness()
            h.gesture.down(100f, 100f, 0)
            h.gesture.move(x, y)
            h.gesture.move(200f, 200f)
            h.gesture.up(x, y, 100)
            assertEquals(listOf(expected to false), h.keys)
        }
    }

    @Test fun singleTapDoesNotSelectAndDoubleTapSelectsOnce() {
        val h = Harness()
        h.tap(0)
        assertEquals(emptyList<Pair<Int, Boolean>>(), h.keys)
        h.tap(150)
        assertEquals(listOf(KeyEvent.KEYCODE_DPAD_CENTER to false), h.keys)
        assertNull(h.pending)
    }

    @Test fun doubleTapHoldDoesNotAlsoSendShortClick() {
        val h = Harness()
        h.tap(0)
        h.gesture.down(100f, 100f, 150)
        requireNotNull(h.pending).run()
        h.gesture.up(100f, 100f, 800)
        assertEquals(listOf(KeyEvent.KEYCODE_DPAD_CENTER to true), h.keys)
        assertNull(h.pending)
    }

    @Test fun delayedHoldCallbackStillClassifiesLongRelease() {
        val h = Harness()
        h.tap(0)
        h.gesture.down(100f, 100f, 150)
        h.gesture.up(100f, 100f, 750)
        assertEquals(listOf(KeyEvent.KEYCODE_DPAD_CENTER to true), h.keys)
    }

    @Test fun secondTapBecomingSwipeCancelsHold() {
        val h = Harness()
        h.tap(0)
        h.gesture.down(100f, 100f, 150)
        h.gesture.move(150f, 100f)
        assertNull(h.pending)
        h.gesture.up(150f, 100f, 800)
        assertEquals(listOf(KeyEvent.KEYCODE_DPAD_RIGHT to false), h.keys)
    }

    @Test fun cancelClearsPendingHoldAndTapHistory() {
        val h = Harness()
        h.tap(0)
        h.gesture.down(100f, 100f, 150)
        val staleHold = requireNotNull(h.pending)
        h.gesture.cancel()
        staleHold.run()
        h.gesture.up(100f, 100f, 800)
        h.tap(900)
        assertEquals(emptyList<Pair<Int, Boolean>>(), h.keys)
        assertNull(h.pending)
    }

    @Test fun expiredOrFarApartTapsAreNotDoubleTap() {
        val h = Harness()
        h.tap(0)
        h.tap(500)
        h.tap(650, x = 200f)
        assertEquals(emptyList<Pair<Int, Boolean>>(), h.keys)
    }
}
