package com.khumam.gbaduo.gen3.bag

import com.khumam.gbaduo.gen3.bag.BagReader.Phase
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

/** When the rebuilt Bag shows and when the mirror takes over. */
class BagShowingTest {

    @Test
    fun aScreenTheBagOpensThroughItsExitFadeGoesToTheMirror() {
        // FR / LG TM Case: the item menu's OPEN, the Bag's exit fade, then the TM Case's own screen (a mirrored one).
        val s = BagShowing()
        s.step(Phase.LIST, onBagScreen = true, mirrored = true)
        s.step(Phase.POPUP, onBagScreen = true, mirrored = true)
        s.step(Phase.KEEP, onBagScreen = true, mirrored = true)
        assertTrue("the Bag's fade: what shows stays", s.showing)
        s.step(Phase.OTHER, onBagScreen = false, mirrored = true)
        assertFalse("the TM Case: the mirror", s.showing)
        s.step(Phase.LIST, onBagScreen = true, mirrored = true)
        assertTrue("back on the Bag", s.showing)
    }

    @Test
    fun theWayHomeKeepsWhatShows() {
        val s = BagShowing()
        s.step(Phase.LIST, onBagScreen = true, mirrored = true)
        s.step(Phase.KEEP, onBagScreen = true, mirrored = true)
        s.step(Phase.OTHER, onBagScreen = false, mirrored = false) // the battle or the field coming back
        assertTrue(s.showing)
    }
}
