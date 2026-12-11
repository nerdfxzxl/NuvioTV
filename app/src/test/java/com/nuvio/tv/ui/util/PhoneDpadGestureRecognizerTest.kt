package com.nuvio.tv.ui.util

import android.view.KeyEvent
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class PhoneDpadGestureRecognizerTest {
    private class Harness {
        val keys = mutableListOf<PhoneGestureKey>()
        var pending: Runnable? = null
        var delay: Long? = null
        val gesture = PhoneDpadGestureRecognizer(
            schedule = { runnable, ms -> pending = runnable; delay = ms },
            remove = { if (pending === it) { pending = null; delay = null } },
            emit = { keys += it }
        )
        fun tap(time: Long, x: Float = .5f, y: Float = .5f) {
            gesture.down(x, y, time)
            gesture.up(time + 40)
        }
        fun tick() {
            val r = requireNotNull(pending); pending = null; delay = null; r.run()
        }
    }
    private fun pulse(code: Int, repeat: Int = 0) =
        listOf(PhoneGestureKey(code, true, repeat), PhoneGestureKey(code, false))

    @Test fun directionsAndCadenceMatchLegacy() {
        val cases = listOf(
            Triple(.6f,.5f,KeyEvent.KEYCODE_DPAD_RIGHT),
            Triple(.4f,.5f,KeyEvent.KEYCODE_DPAD_LEFT),
            Triple(.5f,.6f,KeyEvent.KEYCODE_DPAD_DOWN),
            Triple(.5f,.4f,KeyEvent.KEYCODE_DPAD_UP)
        )
        for ((x,y,key) in cases) {
            val h = Harness()
            h.gesture.down(.5f,.5f,0)
            h.gesture.move(.53f,.52f)
            assertEquals(emptyList<PhoneGestureKey>(),h.keys)
            h.gesture.move(x,y)
            assertEquals(300L,h.delay)
            h.gesture.move(x,y)
            assertEquals(pulse(key),h.keys)
            h.tick();assertEquals(88L,h.delay);h.tick()
            h.gesture.up(500)
            assertEquals(pulse(key)+pulse(key,1)+pulse(key,1),h.keys)
            assertNull(h.pending)
        }
    }
    @Test fun changeDirectionRetargetsRepeat() {
        val h=Harness()
        h.gesture.down(.5f,.5f,0);h.gesture.move(.6f,.5f);h.tick()
        h.gesture.move(.5f,.4f);assertEquals(300L,h.delay);h.tick();h.gesture.up(900)
        assertEquals(pulse(KeyEvent.KEYCODE_DPAD_RIGHT)+pulse(KeyEvent.KEYCODE_DPAD_RIGHT,1)+
            pulse(KeyEvent.KEYCODE_DPAD_UP)+pulse(KeyEvent.KEYCODE_DPAD_UP,1),h.keys)
    }
    @Test fun doubleTapIsRealHeldOk() {
        val h=Harness();h.tap(0);assertEquals(emptyList<PhoneGestureKey>(),h.keys)
        h.gesture.down(.5f,.5f,400)
        assertEquals(listOf(PhoneGestureKey(KeyEvent.KEYCODE_DPAD_CENTER,true)),h.keys)
        h.gesture.move(.7f,.5f) // second tap remains OK even if moved
        h.gesture.up(440)
        assertEquals(pulse(KeyEvent.KEYCODE_DPAD_CENTER),h.keys);assertNull(h.pending)
    }
    @Test fun doubleTapHoldSendsLongFlagOnceAndRelease() {
        val h=Harness();h.tap(0);h.gesture.down(.5f,.5f,150)
        assertEquals(500L,h.delay);h.tick();h.gesture.up(800)
        assertEquals(listOf(PhoneGestureKey(KeyEvent.KEYCODE_DPAD_CENTER,true),
            PhoneGestureKey(KeyEvent.KEYCODE_DPAD_CENTER,true,1),
            PhoneGestureKey(KeyEvent.KEYCODE_DPAD_CENTER,false)),h.keys)
        assertNull(h.pending)
    }
    @Test fun canceledOkReleasesWithoutClickAndClearsHistory() {
        val h=Harness();h.tap(0);h.gesture.down(.5f,.5f,150)
        val stale=requireNotNull(h.pending);h.gesture.cancel();stale.run()
        h.gesture.up(800);h.tap(900)
        assertEquals(listOf(PhoneGestureKey(KeyEvent.KEYCODE_DPAD_CENTER,true),
            PhoneGestureKey(KeyEvent.KEYCODE_DPAD_CENTER,false,canceled=true)),h.keys)
        assertNull(h.pending)
    }
    @Test fun expiredOrFarApartTapsDoNotSelect() {
        val h=Harness();h.tap(0);h.tap(500);h.tap(650,x=.7f)
        assertEquals(emptyList<PhoneGestureKey>(),h.keys)
    }
}
