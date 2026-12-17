package com.khumam.gbaduo.gen3.party

import com.khumam.gbaduo.gen3.party.PartyAction.DRAW
import com.khumam.gbaduo.gen3.party.PartyAction.KEEP
import com.khumam.gbaduo.gen3.party.PartyAction.MIRROR
import org.junit.Assert.assertEquals
import org.junit.Test

/** The bottom screen's choice for each step of the ways in and out of the party menu (as traced in the harness). */
class PartyPolicyTest {

    /** One mirror session, snapshot by snapshot, the way PartyScreen keeps its two flags. */
    private class Session {
        var showing = false
        var involved = false

        fun step(mode: PartyMode, scene: PartyScene): PartyAction {
            if (mode != PartyMode.NONE || scene.inMenu) involved = true
            val a = PartyPolicy.decide(mode, scene, showing, involved)
            when (a) {
                DRAW -> showing = true
                MIRROR -> showing = false
                KEEP -> Unit
            }
            return a
        }
    }

    private val menu = PartyScene(inMenu = true)
    private val menuBlack = PartyScene(inMenu = true, settled = false, dark = true)
    private val menuFadingIn = PartyScene(inMenu = true, settled = false, fadingIn = true)
    private val fadingOut = PartyScene(inMenu = true, settled = false)
    /** A setup with the screen off: the fade is reset (reads as clear), the frame is black. */
    private val setup = PartyScene(inMenu = false, dark = true)
    private val elsewhereFading = PartyScene(inMenu = false, settled = false)
    private val elsewhere = PartyScene(inMenu = false)
    private val homeFading = PartyScene(inMenu = false, settled = false, fadingIn = true, home = true)
    private val home = PartyScene(inMenu = false, home = true)

    @Test
    fun fromTheBattleAndBackWithB() {
        val s = Session()
        assertEquals(DRAW, s.step(PartyMode.SHOW, menuBlack)) // the setup, black: drawn as it comes up
        assertEquals(DRAW, s.step(PartyMode.SHOW, menu)) // choosing
        assertEquals(KEEP, s.step(PartyMode.KEEP, fadingOut)) // B: the menu fades out
        assertEquals(KEEP, s.step(PartyMode.NONE, setup)) // the reshow, black
        assertEquals(KEEP, s.step(PartyMode.NONE, homeFading)) // the battle fading in
        assertEquals(KEEP, s.step(PartyMode.NONE, home)) // the battle, until the mirror ends
    }

    @Test
    fun theActionListAndShift() {
        val s = Session()
        assertEquals(DRAW, s.step(PartyMode.SHOW, menu))
        assertEquals(MIRROR, s.step(PartyMode.NONE, menu)) // "Do what with this PKMN?"
        assertEquals(DRAW, s.step(PartyMode.SHOW, menu)) // B: choosing again
        assertEquals(MIRROR, s.step(PartyMode.NONE, menu)) // the list again
        // SHIFT: the menu fades out, the battle sets up (black), fades in, the switch: the list's frame stays.
        assertEquals(KEEP, s.step(PartyMode.KEEP, fadingOut))
        assertEquals(KEEP, s.step(PartyMode.NONE, setup))
        assertEquals(KEEP, s.step(PartyMode.NONE, homeFading))
        assertEquals(KEEP, s.step(PartyMode.NONE, home))
    }

    @Test
    fun theSummaryAndBack() {
        val s = Session()
        assertEquals(DRAW, s.step(PartyMode.SHOW, menu))
        assertEquals(MIRROR, s.step(PartyMode.NONE, menu)) // the list
        assertEquals(KEEP, s.step(PartyMode.KEEP, fadingOut)) // SUMMARY: the menu fades out
        assertEquals(KEEP, s.step(PartyMode.NONE, setup)) // the summary's setup, black
        assertEquals(KEEP, s.step(PartyMode.NONE, elsewhereFading)) // fading in
        assertEquals(MIRROR, s.step(PartyMode.NONE, elsewhere)) // the summary, up and clear
        assertEquals(KEEP, s.step(PartyMode.NONE, elsewhereFading)) // B: fading out
        assertEquals(KEEP, s.step(PartyMode.NONE, setup)) // black
        // Back on the menu with the action list up: its setup and fade in are held, then the list is mirrored.
        assertEquals(KEEP, s.step(PartyMode.NONE, menuBlack))
        assertEquals(KEEP, s.step(PartyMode.NONE, menuFadingIn))
        assertEquals(MIRROR, s.step(PartyMode.NONE, menu))
        assertEquals(DRAW, s.step(PartyMode.SHOW, menu)) // B: choosing
    }

    @Test
    fun otherMenusAreLeftToTheMirror() {
        val s = Session()
        // The Bag from the start menu: never on the party menu.
        assertEquals(MIRROR, s.step(PartyMode.NONE, setup))
        assertEquals(MIRROR, s.step(PartyMode.NONE, elsewhereFading))
        assertEquals(MIRROR, s.step(PartyMode.NONE, elsewhere))
        assertEquals(MIRROR, s.step(PartyMode.NONE, home))
    }

    @Test
    fun aMenuLeftDimIsMirrored() {
        // FR's first battle: Oak talks over the party menu darkened part way (not black, not fading back in).
        val s = Session()
        assertEquals(DRAW, s.step(PartyMode.SHOW, menuBlack))
        assertEquals(MIRROR, s.step(PartyMode.NONE, PartyScene(inMenu = true, settled = false)))
    }
}
