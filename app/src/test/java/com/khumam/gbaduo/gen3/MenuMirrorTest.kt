package com.khumam.gbaduo.gen3

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

/** When a full-screen menu goes to the bottom screen and the top holds its picture. */
class MenuMirrorTest {

    private val m = MenuMirror()

    private fun home(n: Int = 1) = repeat(n) { m.step(menu = false, opening = false, home = true, settled = true) }
    private fun menu(n: Int = 1) = repeat(n) { m.step(menu = true, opening = false, home = false, settled = true) }
    private fun between(n: Int = 1) = repeat(n) { m.step(menu = false, opening = false, home = false, settled = false) }

    private fun scene(n: Int = 1) = repeat(n) { m.step(menu = false, opening = false, home = false, settled = true, scene = true) }

    @Test fun aSceneAMenuLeadsToIsTheTopScreensPictureAndTheMenuAfterItHoldsAgain() {
        home(5)
        menu(5)
        between(10) // the Bag fading out to the item-use animation
        assertTrue(m.mirror && m.hold)
        scene()
        assertTrue("one loop of it is not yet the scene", m.mirror && m.hold)
        scene()
        assertFalse(m.mirror)
        assertFalse(m.hold)
        scene(20)
        assertFalse(m.mirror || m.hold || m.keep)
        between(5) // fading back to the Bag
        assertFalse(m.mirror)
        menu(2)
        assertTrue(m.mirror && m.hold)
    }

    @Test fun aMenuMustHoldForTwoLoopsBeforeItIsMirrored() {
        home(5)
        menu()
        assertFalse(m.mirror)
        assertFalse(m.hold)
        menu()
        assertTrue(m.mirror)
        assertTrue(m.hold)
    }

    @Test fun aSingleMenuLoopNeverMirrors() {
        home(3)
        menu()
        home()
        menu()
        home()
        assertFalse(m.mirror)
        assertFalse(m.hold)
    }

    @Test fun theMirrorEndsOnceHomeForThreeLoopsAndTheHoldOnceSettled() {
        menu(2)
        between(10) // the menu's way back: a setup screen, black
        assertTrue(m.mirror)
        val fadingIn = { m.step(menu = false, opening = false, home = true, settled = false) }
        fadingIn()
        fadingIn()
        assertTrue(m.mirror)
        fadingIn()
        assertFalse(m.mirror)
        assertTrue(m.hold)
        repeat(10) { fadingIn() }
        assertTrue(m.hold)
        home(2)
        assertTrue(m.hold)
        home()
        assertFalse(m.mirror)
        assertFalse(m.hold)
    }

    @Test fun aSecondMenuOpenedFromTheFirstStaysMirrored() {
        menu(2)
        between(3)
        menu(5)
        assertTrue(m.mirror)
        home(3)
        assertFalse(m.mirror)
    }

    @Test fun aBattleCommandHoldsTheTopAtOnceButMirrorsNothingYet() {
        home(5)
        m.step(menu = false, opening = true, home = true, settled = true)
        assertTrue(m.hold)
        assertFalse(m.mirror)
        repeat(8) { m.step(menu = false, opening = true, home = true, settled = false) } // the fade to black
        assertTrue(m.hold)
        menu(2)
        assertTrue(m.mirror)
    }

    @Test fun aSettledHomeLoopWhileTheCommandIsPendingDoesNotLetGo() {
        home(5)
        repeat(5) { m.step(menu = false, opening = true, home = true, settled = true) }
        assertTrue(m.hold)
    }

    @Test fun thePictureIsKeptOnlyWhenSteadyAtHomeAndNotHeld() {
        home()
        assertFalse(m.keep)
        home()
        assertTrue(m.keep)
        m.step(menu = false, opening = false, home = true, settled = false)
        assertFalse(m.keep)
        menu(2)
        assertFalse(m.keep)
        home(3)
        assertFalse(m.hold)
        assertTrue(m.keep)
    }

    @Test fun resetLetsGo() {
        menu(2)
        m.reset()
        assertFalse(m.mirror)
        assertFalse(m.hold)
        assertFalse(m.keep)
    }

    @Test fun fadeSettledReadsTheGamesFadeStruct() {
        // u32 at gPaletteFade + 4, as read in FireRed 1.1 and Emerald (bytes 4..7 little-endian)
        assertFalse(Gen3Menus.fadeSettled(0x80008200L)) // fading to black, y = 8
        assertFalse(Gen3Menus.fadeSettled(0x80008400L)) // y = 16, still active
        assertFalse(Gen3Menus.fadeSettled(0x00008400L)) // done, left black
        assertFalse(Gen3Menus.fadeSettled(0x80000000L)) // active, y = 0 (its last step)
        assertTrue(Gen3Menus.fadeSettled(0x00000000L))
        assertTrue(Gen3Menus.fadeSettled(0x40000000L)) // other flags only
    }

    private val screen = 0x08000101L
    private val startMenuBag = 0x0806F495L
    private val game = Gen3Game.detect("BPRE", 1)!!.copy(menus = Gen3Menus(
        paletteFade = 0x02037AB8, overworldCb2 = 0x080565C9, startMenuCallback = 0x020370F0,
        screens = MenuScreens(mapOf(screen to 29), setOf(21), setOf(startMenuBag)),
    ))
    private val battle = Gen3Battle.load(game, { 0 })
    private val ram = HashMap<Long, Long>()
    private val read8: (Long) -> Int = { (ram[it] ?: 0L).toInt() and 0xFF }
    private val read32: (Long) -> Long = { ram[it] ?: 0L }
    private val fade = 0x02037AB8L + 4

    private fun loops(n: Int, mirror: MenuMirror) = repeat(n) { battle.stepMenus(mirror, read8, read32) }

    @Test fun stepMenusFollowsTheBagFromABattle() {
        val mirror = MenuMirror()
        ram[game.gMain + 4] = game.battleMainCb2
        ram[game.gMain + game.inBattleOffset] = 2
        loops(2, mirror)
        assertTrue(mirror.keep)

        ram[game.bufferA] = 21
        ram[game.execFlags] = 1
        ram[fade] = 0x80000000L // BAG chosen: the battle starts fading out
        loops(1, mirror)
        assertTrue(mirror.hold)
        assertFalse(mirror.mirror)

        ram[game.gMain + 4] = screen
        loops(2, mirror)
        assertTrue(mirror.mirror)

        ram[game.gMain + 4] = game.battleMainCb2
        ram[fade] = 0x80000400L // fading back in, CONTROLLER_OPENBAG still busy
        loops(3, mirror)
        assertFalse(mirror.mirror) // the battle's own screen is back on the bottom
        assertTrue(mirror.hold) // the top still holds the scene from before the fade
        ram[game.execFlags] = 0
        ram[fade] = 0L
        loops(3, mirror)
        assertEquals(false, mirror.hold)

        ram[game.execFlags] = 1 // BAG again: the next way in holds again
        ram[fade] = 0x80000000L
        loops(1, mirror)
        assertTrue(mirror.hold)
        assertFalse(mirror.mirror)
    }

    @Test fun aStartMenuChoiceHoldsOnlyWhileItsFadeRuns() {
        val mirror = MenuMirror()
        ram[game.gMain + 4] = game.menus!!.overworldCb2
        ram[game.startMenuCallbackForTest()] = startMenuBag
        loops(5, mirror) // still set once back home and settled (Emerald keeps it a moment): not a way in
        assertFalse(mirror.hold)
        ram[fade] = 0x80000200L
        loops(1, mirror)
        assertTrue(mirror.hold)
    }

    @Test fun theLevelUpWindowHoldsTheTopFromItsMessageUntilGone() {
        val mirror = MenuMirror()
        val lu = game.levelUp!!
        ram[game.gMain + 4] = game.battleMainCb2
        ram[game.gMain + game.inBattleOffset] = 2
        loops(3, mirror)
        assertTrue(mirror.keep)
        ram[lu.scriptInstr] = lu.script + 6 // "X grew to LV. n!" printing, then waiting for A
        loops(1, mirror)
        assertTrue(mirror.hold)
        assertFalse(mirror.keep)
        assertFalse(mirror.mirror)
        ram[lu.scriptInstr] = lu.drawBox // the window and its banner
        loops(40, mirror)
        assertTrue(mirror.hold)
        ram[lu.scriptInstr] = lu.drawBox + 1 // gone: the next command
        loops(2, mirror)
        assertTrue(mirror.hold)
        loops(1, mirror)
        assertFalse(mirror.hold)
        assertTrue(mirror.keep)
    }

    @Test fun aPopupOnlyHoldsWhileItIsThere() {
        home(3)
        m.step(menu = false, opening = false, home = true, settled = true, popup = true)
        assertTrue(m.hold)
        home(2)
        assertTrue(m.hold)
        home()
        assertFalse(m.hold)
        assertFalse(m.mirror)
    }

    private fun Gen3Game.startMenuCallbackForTest() = menus!!.startMenuCallback
}
