package com.nuvio.tv.ui.screens.home

import org.junit.Assert.*
import org.junit.Test

class RebornFocusRestoreTest {
    @Test fun savedRowKeyWinsOverOldPosition() {
        assertFalse(matchesRebornSavedRow("movies", 0, "series", 0))
        assertTrue(matchesRebornSavedRow("movies", 0, "movies", 2))
        assertTrue(matchesRebornSavedRow(null, 0, "series", 0))
    }
    @Test fun insertedTitlesDoNotChangeSelection() {
        assertEquals(2, restoreRebornItemIndex(listOf("new","a","b"),"b",1))
    }
    @Test fun missingTitleClampsFallback() {
        assertEquals(1, restoreRebornItemIndex(listOf("a","b"),"removed",9))
        assertEquals(-1, restoreRebornItemIndex(emptyList(),"removed",9))
    }
}
