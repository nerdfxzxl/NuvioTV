package com.nuvio.tv.ui.screens.home

import org.junit.Test

class RebornHeroSelectionTest {
    @Test fun sixSlotsFromOneCatalog() = RebornHeroSelectionCases.sixSlotsFromOneCatalog()
    @Test fun alternatesBetweenCatalogs() = RebornHeroSelectionCases.alternatesBetweenCatalogs()
    @Test fun redistributesEmptyShortAndDuplicateCatalogs() = RebornHeroSelectionCases.redistributesEmptyShortAndDuplicateCatalogs()
    @Test fun acceptsMoreThanSixCatalogsWithoutExceedingSixTitles() = RebornHeroSelectionCases.acceptsMoreThanSixCatalogsWithoutExceedingSixTitles()
    @Test fun retainsSurvivingOrderWithoutDuplicates() = RebornHeroSelectionCases.retainsSurvivingOrderWithoutDuplicates()
    @Test fun handlesEmptyInput() = RebornHeroSelectionCases.handlesEmptyInput()
}
