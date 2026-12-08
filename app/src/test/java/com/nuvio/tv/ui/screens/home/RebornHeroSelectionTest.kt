package com.nuvio.tv.ui.screens.home

import org.junit.Assert.assertEquals
import org.junit.Test

class RebornHeroSelectionTest {
    @Test fun sixSlotsFromOneCatalog() {
        assertEquals((1..6).map { it.toString() }, selectRebornHeroItems(
            listOf((1..12).map { it.toString() }), { it }
        ))
    }
    @Test fun alternatesBetweenCatalogs() {
        assertEquals(listOf("a", "x", "b", "y", "c", "z"), selectRebornHeroItems(
            listOf(listOf("a", "b", "c", "d"), listOf("x", "y", "z")), { it }
        ))
    }
    @Test fun redistributesEmptyShortAndDuplicateCatalogs() {
        assertEquals(listOf("a", "b", "c", "d", "e", "f"), selectRebornHeroItems(
            listOf(emptyList(), listOf("a"), listOf("a", "b", "c", "d", "e", "f")), { it }
        ))
    }
    @Test fun acceptsMoreThanSixCatalogsWithoutExceedingSixTitles() {
        assertEquals((1..6).map { it.toString() }, selectRebornHeroItems(
            (1..12).map { listOf(it.toString()) }, { it }
        ))
    }
    @Test fun retainsSurvivingOrderWithoutDuplicates() {
        assertEquals(listOf("c", "a", "b"), selectRebornHeroItems(
            listOf(listOf("a", "b", "c")), { it }, listOf("c", "missing", "a", "c")
        ))
    }
    @Test fun handlesEmptyInput() {
        assertEquals(emptyList<String>(), selectRebornHeroItems(emptyList(), { it }))
    }
}
