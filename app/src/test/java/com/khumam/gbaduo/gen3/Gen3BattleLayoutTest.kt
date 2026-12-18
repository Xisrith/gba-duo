package com.khumam.gbaduo.gen3

import com.khumam.gbaduo.screens.GbaSize
import com.khumam.gbaduo.screens.ScreenInfo
import com.khumam.gbaduo.screens.ScreenProfile
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

/** The bottom screen's battle layout, in GBA pixels at the top screen's size (6 bottom pixels each). */
class Gen3BattleLayoutTest {

    private val all = listOf(BattleWindows.FRLG, BattleWindows.EMERALD, BattleWindows.RS)

    @Test
    fun theLayoutIsTheRetroidsBottomCanvas() {
        // the Retroid Pocket Duo Lite: 1080 top rows and 960 bottom rows are the same height, 160 GBA rows on top
        val profile = ScreenProfile(ScreenInfo(0, 1920, 1080, 320f, 320f, 60f), ScreenInfo(2, 1280, 960, 320f, 320f, 60f))
        assertEquals(6, profile.bottomScale)
        assertEquals(GbaSize(Gen3BattleLayout.WIDTH, Gen3BattleLayout.HEIGHT), profile.bottomCanvas)
    }

    @Test
    fun theTextBoxIsTwoLinesInTheGamesFrame() {
        for (w in all) {
            val box = Gen3BattleLayout.topBox(w)
            assertEquals(w.messageAlone.borderTop + 2 * 16 + w.messageAlone.borderBottom, box.height)
            assertEquals(Gen3BattleLayout.WIDTH - 2 * Gen3BattleLayout.MARGIN, box.width)
            assertEquals(Gen3BattleLayout.MARGIN, box.top)
        }
        assertEquals(46, Gen3BattleLayout.topBox(BattleWindows.FRLG).height)
        assertEquals(42, Gen3BattleLayout.topBox(BattleWindows.EMERALD).height)
    }

    @Test
    fun theButtonsShareOneGridInTheGamesCursorOrder() {
        for (w in all) {
            val top = Gen3BattleLayout.topBox(w)
            val (a, b, c, d) = Gen3BattleLayout.cells(w)
            // FIGHT / move 1 top left, BAG / move 2 top right, POKéMON / move 3 bottom left, RUN / move 4 bottom right
            assertTrue(a.left < b.left && a.top == b.top && c.left == a.left && c.top > a.top && d.left == b.left && d.top == c.top)
            for (cell in listOf(a, b, c, d)) assertEquals(a.width to a.height, cell.width to cell.height)
            val g = Gen3BattleLayout.GAP
            val m = Gen3BattleLayout.MARGIN
            assertEquals(top.bottom + g, a.top)
            assertEquals(a.right + g, b.left)
            assertEquals(a.bottom + g, c.top)
            assertEquals(m, a.left)
            assertEquals(Gen3BattleLayout.WIDTH - m, b.right)
            assertEquals(Gen3BattleLayout.HEIGHT - m, d.bottom)
            // two lines of the game's font and the box's frame fit a cell
            assertTrue(a.height >= 2 * 16 + 8 && a.width >= 96)
        }
    }

    @Test
    fun theLevelUpStatsTakeTheWholeGrid() {
        for (w in all) {
            val area = Gen3BattleLayout.lowerArea(w)
            val cells = Gen3BattleLayout.cells(w)
            assertEquals(Box(cells[0].left, cells[0].top, cells[3].right, cells[3].bottom), area)
        }
    }

    @Test
    fun theLiveWindowsAreOnTheCanvas() {
        for (windows in all) {
            for (mode in BattleMode.values()) {
                for (d in Gen3BattleLayout.live(mode, windows)) {
                    assertTrue(d.left >= 0 && d.top >= 0 && d.right <= Gen3BattleLayout.WIDTH && d.bottom <= Gen3BattleLayout.HEIGHT)
                    assertTrue(d.insideRight - d.insideLeft >= 16 && d.insideBottom - d.insideTop >= 16)
                }
            }
        }
        val message = Gen3BattleLayout.live(BattleMode.MESSAGE, BattleWindows.RS)
        assertEquals(listOf(false, true), message.map { it.dimmed })
    }

    @Test
    fun theBlendIsTheGamesPaletteFade() {
        val white = BattleBandBuilder.rgb(0x7FFF)
        val black = BattleBandBuilder.rgb(0)
        assertEquals(white, BattleScreen.blend(white, black, 0))
        assertEquals(black, BattleScreen.blend(white, black, 16))
        // 31 + ((0 - 31) * 8 >> 4) = 15 on each channel
        assertEquals(BattleBandBuilder.rgb(15 or (15 shl 5) or (15 shl 10)), BattleScreen.blend(white, black, 8))
    }
}
