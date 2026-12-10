package com.nuvio.tv.ui.screens.home

import org.junit.Test

class RebornRowStyleTest {
    @Test fun sizePerStyle() = RebornRowStyleCases.sizePerStyle()
    @Test fun persistRoundTrip() = RebornRowStyleCases.persistRoundTrip()
    @Test fun clampAndRecover() = RebornRowStyleCases.clampAndRecover()
    @Test fun expansionPreferences() = RebornRowStyleCases.expansionPreferences()
    @Test fun acceleration() = RebornRowStyleCases.acceleration()
}
