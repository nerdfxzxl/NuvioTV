package com.nuvio.tv.ui.screens.home
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class RebornHomeGeometryTest {
    @Test fun widePhoneKeepsTvColumns() {
        val v = RebornHomeGeometry.fit(1200f, 540f)!!
        assertEquals(960f, v.width, 0.01f)
        assertEquals(540f, v.height, 0.01f)
        assertEquals(1f, v.scale, 0.001f)
    }
    @Test fun fullHdTvUsesWholeScreen() {
        val v = RebornHomeGeometry.fit(1920f,1080f)!!
        assertEquals(1920f,v.width,0.01f)
        assertEquals(1080f,v.height,0.01f)
        assertEquals(2f,v.scale,0.001f)
    }
    @Test fun narrowerScreenFitsWithoutClipping() {
        val v = RebornHomeGeometry.fit(720f,540f)!!
        assertEquals(720f,v.width,0.01f)
        assertEquals(405f,v.height,0.01f)
    }
    @Test fun invalidBoundsDoNotCreateInvalidDensity() {
        assertNull(RebornHomeGeometry.fit(0f,540f))
        assertNull(RebornHomeGeometry.fit(Float.POSITIVE_INFINITY,540f))
    }
}
