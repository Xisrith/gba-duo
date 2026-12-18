package com.khumam.gbaduo.gen3

import com.khumam.gbaduo.screens.GbaSize
import com.khumam.gbaduo.screens.ScreenInfo
import com.khumam.gbaduo.screens.ScreenProfile
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

/** The bottom screen's battle layout, in GBA pixels at the top screen's size (6 bottom pixels each). */
class Gen3BattleLayoutTest {

    @Test
    fun theLayoutIsTheRetroidsBottomCanvas() {
        // the Retroid Pocket Duo Lite: 1080 top rows and 960 bottom rows are the same height, 160 GBA rows on top
        val profile = ScreenProfile(ScreenInfo(0, 1920, 1080, 320f, 320f, 60f), ScreenInfo(2, 1280, 960, 320f, 320f, 60f))
        assertEquals(6, profile.bottomScale)
        assertEquals(GbaSize(Gen3BattleLayout.WIDTH, Gen3BattleLayout.HEIGHT), profile.bottomCanvas)
    }

    @Test
    fun commandsAreTheMessageOverTheMenu() {
        val draws = Gen3BattleLayout.layout(BattleMode.ACTION, BattleWindows.FRLG)
        assertEquals(listOf(BattleWindows.FRLG.messageBeside, BattleWindows.FRLG.actions), draws.map { it.source })
        val (message, menu) = draws
        assertEquals(listOf(WindowContent.TOP_TEXT, WindowContent.COMMANDS), draws.map { it.content })
        // the game's own text box height: two lines of its font inside
        assertEquals(BandWindow.BAND_ROWS, message.bottom - message.top)
        assertTrue(message.insideBottom - message.insideTop >= 32)
        assertTrue("the menu is below the message", menu.top > message.bottom)
        assertEquals(Gen3BattleLayout.HEIGHT - Gen3BattleLayout.MARGIN, menu.bottom)
    }

    @Test
    fun movesPutTheirDescriptionOnTop() {
        val draws = Gen3BattleLayout.layout(BattleMode.MOVES, BattleWindows.EMERALD)
        assertEquals(listOf(BattleWindows.EMERALD.moveInfo, BattleWindows.EMERALD.moves), draws.map { it.source })
        assertEquals(listOf(WindowContent.TOP_TEXT, WindowContent.MOVES), draws.map { it.content })
        // the description box is a line (16 pixels) taller than the message box, the moves' box that much shorter
        val commands = Gen3BattleLayout.layout(BattleMode.ACTION, BattleWindows.EMERALD)
        assertEquals(listOf(commands[0].left, commands[0].top, commands[0].right, commands[0].bottom + 16),
            listOf(draws[0].left, draws[0].top, draws[0].right, draws[0].bottom))
        assertEquals(listOf(commands[1].left, commands[1].top + 16, commands[1].right, commands[1].bottom),
            listOf(draws[1].left, draws[1].top, draws[1].right, draws[1].bottom))
        // three lines of the game's font inside, two rows of two-line moves below
        assertTrue(draws[0].insideBottom - draws[0].insideTop >= 3 * 16)
        assertTrue(draws[1].insideBottom - draws[1].insideTop >= 2 * 2 * 16)
    }

    @Test
    fun theLevelUpStatsTakeTheCommandsPlace() {
        val draws = Gen3BattleLayout.layout(BattleMode.LEVEL_UP, BattleWindows.FRLG)
        assertEquals(listOf(WindowContent.TOP_TEXT, WindowContent.LEVEL_UP), draws.map { it.content })
        val message = Gen3BattleLayout.layout(BattleMode.MESSAGE, BattleWindows.FRLG)
        assertEquals(message[0], draws[0])
        assertEquals(message[1].copy(dimmed = false, content = WindowContent.LEVEL_UP), draws[1])
        assertTrue(draws[1].fromCommands)
    }

    @Test
    fun messagesKeepTheCommandsBelowDimmed() {
        val draws = Gen3BattleLayout.layout(BattleMode.MESSAGE, BattleWindows.EMERALD)
        assertEquals(listOf(false, true), draws.map { it.dimmed })
        val commands = Gen3BattleLayout.layout(BattleMode.ACTION, BattleWindows.EMERALD)[1]
        assertEquals(commands.copy(fromCommands = true, dimmed = true), draws[1])
    }

    @Test
    fun everythingIsOnTheCanvas() {
        for (windows in listOf(BattleWindows.FRLG, BattleWindows.EMERALD, BattleWindows.RS)) {
            for (mode in BattleMode.values()) {
                for (d in Gen3BattleLayout.layout(mode, windows)) {
                    assertTrue(d.left >= 0 && d.top >= 0 && d.right <= Gen3BattleLayout.WIDTH && d.bottom <= Gen3BattleLayout.HEIGHT)
                    assertTrue(d.insideRight - d.insideLeft >= 16 && d.insideBottom - d.insideTop >= 16)
                }
            }
        }
    }

    @Test
    fun theCommandCellsAreWhereTheGamePutsItsCursor() {
        assertEquals(listOf(128, 8, 184, 24), BattleBandBuilder.commandCell(0).toList())
        assertEquals(listOf(184, 24, 234, 40), BattleBandBuilder.commandCell(3).toList())
    }
}
