package com.khumam.gbaduo.gen3.popup

import com.khumam.gbaduo.gen3.popup.PopupLayout.Box
import com.khumam.gbaduo.gen3.popup.PopupLayout.Placed
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class PopupLayoutTest {

    @Test
    fun aPopupAtTheRightKeepsItsDistanceToTheRightEdge() {
        // FR's YES / NO {23, 15, 6x4}: its frame ends at the game's 240, here at 213.
        assertEquals(listOf(Placed(184 - 27, 48)), PopupLayout.place(listOf(Box(184, 120, 48, 32, 40)), 213))
    }

    @Test
    fun aPopupAtTheLeftKeepsItsPlace() {
        assertEquals(listOf(Placed(48, 112)), PopupLayout.place(listOf(Box(48, 120, 112, 32, 60)), 213))
    }

    @Test
    fun overlappingPopupsAreCutToWhatTheyPrintRightOneFirst() {
        // FR's item menu {22, 11, 7x8} beside "POTION is selected." {6, 15, 14x4}.
        val menu = Box(176, 88, 56, 64, 44)
        val message = Box(48, 120, 112, 32, 60)
        val (m, msg) = PopupLayout.place(listOf(menu, message), 213)
        assertEquals("the menu's right edge stays", 176 + 56 - 27, m.x + m.width)
        assertEquals(44, m.width)
        // the message reaches under the menu: its right frame under the menu's inside, no gap
        assertEquals(Placed(48, m.x - 48, under = true), msg)
    }

    @Test
    fun popupsClearOfEachOtherKeepTheirWidth() {
        val (a, b) = PopupLayout.place(listOf(Box(176, 8, 56, 32, 20), Box(48, 120, 112, 32, 60)), 213)
        assertEquals(56, a.width)
        assertEquals(112, b.width)
    }

    @Test
    fun aWidePopupAtTheLeftIsCutToItsText() {
        // FR's 23-tile "Threw away…" {6, 15}: it keeps its place (the icon beside it), cut to its text.
        assertEquals(listOf(Placed(48, 150)), PopupLayout.place(listOf(Box(48, 120, 184, 32, 150)), 213))
        // Its text too wide even so: moved in.
        val (p) = PopupLayout.place(listOf(Box(48, 120, 184, 32, 180)), 213)
        assertEquals(213, p.x + p.width + 8)
    }

    @Test
    fun theSteadinessWaitsTwoSnapshotsForANewKey() {
        val s = Steady<String>()
        assertFalse(s.step("list"))
        assertTrue(s.step("list"))
        assertTrue(s.step("list"))
        assertFalse("a popup opening: one snapshot keeps the list", s.step("menu"))
        assertTrue(s.step("menu"))
        assertFalse(s.step("list"))
        assertTrue("back to the key shown: at once", s.step("menu"))
    }
}
