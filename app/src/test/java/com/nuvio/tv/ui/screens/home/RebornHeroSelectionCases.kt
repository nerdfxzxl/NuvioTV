package com.nuvio.tv.ui.screens.home

internal object RebornHeroSelectionCases {
    fun sixSlotsFromOneCatalog() {
        assertEquals((1..6).map { it.toString() }, selectRebornHeroItems(
            listOf((1..12).map { it.toString() }), { it }
        ))
    }
    fun alternatesBetweenCatalogs() {
        assertEquals(listOf("a", "x", "b", "y", "c", "z"), selectRebornHeroItems(
            listOf(listOf("a", "b", "c", "d"), listOf("x", "y", "z")), { it }
        ))
    }
    fun redistributesEmptyShortAndDuplicateCatalogs() {
        assertEquals(listOf("a", "b", "c", "d", "e", "f"), selectRebornHeroItems(
            listOf(emptyList(), listOf("a"), listOf("a", "b", "c", "d", "e", "f")), { it }
        ))
    }
    fun acceptsMoreThanSixCatalogsWithoutExceedingSixTitles() {
        assertEquals((1..6).map { it.toString() }, selectRebornHeroItems(
            (1..12).map { listOf(it.toString()) }, { it }
        ))
    }
    fun retainsSurvivingOrderWithoutDuplicates() {
        assertEquals(listOf("c", "a", "b"), selectRebornHeroItems(
            listOf(listOf("a", "b", "c")), { it }, listOf("c", "missing", "a", "c")
        ))
    }
    fun handlesEmptyInput() {
        assertEquals(emptyList<String>(), selectRebornHeroItems<String>(emptyList(), { it }))
    }
}

private fun <T> assertEquals(expected: T, actual: T) {
    check(expected == actual) { "Expected $expected, got $actual" }
}

fun main() {
    RebornHeroSelectionCases.sixSlotsFromOneCatalog()
    RebornHeroSelectionCases.alternatesBetweenCatalogs()
    RebornHeroSelectionCases.redistributesEmptyShortAndDuplicateCatalogs()
    RebornHeroSelectionCases.acceptsMoreThanSixCatalogsWithoutExceedingSixTitles()
    RebornHeroSelectionCases.retainsSurvivingOrderWithoutDuplicates()
    RebornHeroSelectionCases.handlesEmptyInput()
    println("All six hero selection preflight tests passed.")
    RebornRowStyleCases.sizePerStyle()
    RebornRowStyleCases.persistRoundTrip()
    RebornRowStyleCases.clampAndRecover()
    RebornRowStyleCases.acceleration()
    RebornRowStyleCases.expansionPreferences()
    println("All five row style preflight tests passed.")
}
