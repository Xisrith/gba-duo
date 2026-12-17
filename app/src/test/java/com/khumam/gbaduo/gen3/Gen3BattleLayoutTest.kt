package com.khumam.gbaduo.gen3

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

/** The bottom screen's battle layout on the Retroid Pocket Duo Lite's 1280x960 lower screen. */
class Gen3BattleLayoutTest {

    @Test
    fun commandsAreTheMessageOverTheMenu() {
        val draws = Gen3BattleLayout.layout(BattleMode.ACTION, BattleWindows.FRLG, 1280, 960)
        assertEquals(listOf(BattleWindows.FRLG.messageBeside, BattleWindows.FRLG.actions), draws.map { it.source })
        val (message, menu) = draws
        assertEquals(5, message.frameScale)
        assertTrue("the menu is below the message", menu.top > message.bottom)
        assertEquals(960 - 20, menu.bottom)
        assertEquals(WindowContent.TOP_TEXT, message.content)
        assertEquals(5, message.contentScale) // the frame's scale
        // two lines tall: the message frame (7 + 7) and two 16-pixel lines with air, at scale 5, under the margin
        assertEquals(20 + (7 + 7 + Gen3BattleLayout.TOP_INSIDE_ROWS) * 5, message.bottom)
        assertEquals(8, menu.contentScale)
    }

    @Test
    fun movesPutTheirInfoOnTop() {
        val draws = Gen3BattleLayout.layout(BattleMode.MOVES, BattleWindows.RS, 1280, 960)
        assertEquals(listOf(BattleWindows.RS.moveInfo, BattleWindows.RS.moves), draws.map { it.source })
        assertEquals(listOf(WindowContent.TOP_TEXT, WindowContent.MOVES), draws.map { it.content })
        // the description box is exactly as tall as the message box
        val message = Gen3BattleLayout.layout(BattleMode.ACTION, BattleWindows.RS, 1280, 960)[0]
        assertEquals(message.bottom, draws[0].bottom)
    }

    @Test
    fun theLevelUpStatsTakeTheCommandsPlace() {
        val draws = Gen3BattleLayout.layout(BattleMode.LEVEL_UP, BattleWindows.FRLG, 1280, 960)
        assertEquals(listOf(BattleWindows.FRLG.messageAlone, BattleWindows.FRLG.actions), draws.map { it.source })
        assertEquals(listOf(WindowContent.TOP_TEXT, WindowContent.LEVEL_UP), draws.map { it.content })
        // the message stays where it was, the stats in the command box's frame and place
        val message = Gen3BattleLayout.layout(BattleMode.MESSAGE, BattleWindows.FRLG, 1280, 960)
        assertEquals(message[0], draws[0])
        assertEquals(message[1].copy(dimmedCopy = false, content = WindowContent.LEVEL_UP), draws[1])
    }

    @Test
    fun messagesKeepTheCommandsBelowDimmed() {
        val draws = Gen3BattleLayout.layout(BattleMode.MESSAGE, BattleWindows.EMERALD, 1280, 960)
        assertEquals(listOf(BattleWindows.EMERALD.messageAlone, BattleWindows.EMERALD.actions), draws.map { it.source })
        assertEquals(listOf(false, true), draws.map { it.dimmedCopy })
        // in the same place as on the command screen, so nothing jumps between turns
        val commands = Gen3BattleLayout.layout(BattleMode.ACTION, BattleWindows.EMERALD, 1280, 960)[1]
        assertEquals(commands.copy(dimmedCopy = true), draws[1])
    }

    @Test
    fun theContentAlwaysFitsInsideItsFrame() {
        for (windows in listOf(BattleWindows.FRLG, BattleWindows.EMERALD, BattleWindows.RS)) {
            for (mode in BattleMode.values()) {
                for (d in Gen3BattleLayout.layout(mode, windows, 1280, 960)) {
                    val w = d.source
                    val insideW = (d.right - d.left) - 2 * w.borderX * d.frameScale
                    val insideH = (d.bottom - d.top) - (w.borderTop + w.borderBottom) * d.frameScale
                    assertTrue("$mode ${w.interiorWidth}x${d.contentScale} in $insideW", w.interiorWidth * d.contentScale <= insideW)
                    assertTrue("$mode ${w.interiorHeight}x${d.contentScale} in $insideH", w.interiorHeight * d.contentScale <= insideH)
                }
            }
        }
    }

    @Test
    fun theMessageBesideTheMenuEndsWhereTheMenuStarts() {
        assertEquals(120, BattleWindows.FRLG.messageBeside.interiorRight)
        assertEquals(136, BattleWindows.RS.messageBeside.interiorRight)
        assertEquals(232, BattleWindows.FRLG.messageAlone.interiorRight)
    }
}
