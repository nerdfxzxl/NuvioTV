package com.nuvio.tv.ui.screens.home

internal object RebornRowStyleCases {
    fun sizePerStyle() {
        val portrait = RebornRowStyle().withSize(110)
        val landscape = portrait.copy(mode = RebornRowMode.LANDSCAPE).withSize(85)
        val large = landscape.copy(mode = RebornRowMode.LARGE).withSize(120)
        check(large.copy(mode = RebornRowMode.PORTRAIT).size == 110)
        check(large.copy(mode = RebornRowMode.LANDSCAPE).size == 85)
        check(large.size == 120)
    }
    fun persistRoundTrip() {
        val style = RebornRowStyle(RebornRowMode.LARGE, 80, 90, 125)
        check(RebornRowStyle.decode(style.encode()) == style)
    }
    fun clampAndRecover() {
        check(RebornRowStyle().size == 126)
        check(RebornRowStyle(RebornRowMode.LARGE).withSize(500).size == 340)
        check(RebornRowStyle(RebornRowMode.LANDSCAPE).withSize(500).size == 260)
        check(RebornRowStyle().withSize(500).size == 300)
        check(RebornRowStyle.decode("LANDSCAPE|999|-2|abc").size == 72)
        check(RebornRowStyle.decode("bad") == RebornRowStyle())
    }
    fun expansionPreferences() {
        val previous = RebornRowStyle.decode("PORTRAIT|110|90|120")
        check(!previous.pushNeighbors && !previous.instantExpansion)
        val updated = previous.copy(pushNeighbors = true, instantExpansion = true)
        check(RebornRowStyle.decode(updated.encode()) == updated)
        check(updated.withSize(115).pushNeighbors && updated.withSize(115).instantExpansion)
    }
    fun acceleration() {
        check(RebornRowStyle.step(0) == 1)
        check(RebornRowStyle.step(6) == 3)
        check(RebornRowStyle.step(20) == 5)
    }
}
