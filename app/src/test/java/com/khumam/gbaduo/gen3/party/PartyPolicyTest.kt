package com.khumam.gbaduo.gen3.party

import com.khumam.gbaduo.gen3.party.PartyAction.DRAW
import com.khumam.gbaduo.gen3.party.PartyAction.FILL
import com.khumam.gbaduo.gen3.party.PartyAction.MIRROR
import org.junit.Assert.assertEquals
import org.junit.Test

/** The bottom screen's choice for each step of the ways in and out of the party menu (as traced in the harness). */
class PartyPolicyTest {

    /** One mirror session, snapshot by snapshot, the way PartyScreen keeps its two flags. */
    private class Session {
        var showing = false
        var involved = false

        fun step(mode: PartyMode, scene: PartyScene, fade: Int = 0): PartyAction {
            if (mode != PartyMode.NONE || scene.inMenu) involved = true
            val a = PartyPolicy.decide(mode, scene, showing, involved, fade)
            showing = a == DRAW
            return a
        }
    }

    private val menu = PartyScene(inMenu = true)
    private val elsewhere = PartyScene(inMenu = false)
    private val home = PartyScene(inMenu = false, home = true)

    @Test
    fun fromTheBattleAndBackWithB() {
        val s = Session()
        assertEquals(DRAW, s.step(PartyMode.SHOW, menu, fade = 16)) // the setup, black: drawn faded all the way
        assertEquals(DRAW, s.step(PartyMode.SHOW, menu, fade = 8)) // fading in
        assertEquals(DRAW, s.step(PartyMode.SHOW, menu)) // choosing
        assertEquals(DRAW, s.step(PartyMode.KEEP, menu, fade = 6)) // B: the menu fades out, as it was
        assertEquals(FILL, s.step(PartyMode.NONE, elsewhere, fade = 16)) // the reshow, black
        assertEquals(FILL, s.step(PartyMode.NONE, home, fade = 14)) // the battle fading in: the battle UI takes over
    }

    @Test
    fun theActionListAndShift() {
        val s = Session()
        assertEquals(DRAW, s.step(PartyMode.SHOW, menu))
        assertEquals(MIRROR, s.step(PartyMode.NONE, menu)) // "Do what with this PKMN?"
        assertEquals(DRAW, s.step(PartyMode.SHOW, menu)) // B: choosing again
        assertEquals(MIRROR, s.step(PartyMode.NONE, menu)) // the list again
        // SHIFT: the game's frame fades out with the list on it, then black, then home.
        assertEquals(MIRROR, s.step(PartyMode.KEEP, menu, fade = 8))
        assertEquals(FILL, s.step(PartyMode.KEEP, menu, fade = 16))
        assertEquals(FILL, s.step(PartyMode.NONE, elsewhere, fade = 16))
        assertEquals(FILL, s.step(PartyMode.NONE, home, fade = 12))
    }

    @Test
    fun theSummaryAndBack() {
        val s = Session()
        assertEquals(DRAW, s.step(PartyMode.SHOW, menu))
        assertEquals(MIRROR, s.step(PartyMode.NONE, menu)) // the list
        assertEquals(MIRROR, s.step(PartyMode.KEEP, menu, fade = 8)) // SUMMARY: the game's frame fading out
        assertEquals(FILL, s.step(PartyMode.NONE, elsewhere, fade = 16)) // the summary's setup, black
        assertEquals(MIRROR, s.step(PartyMode.NONE, elsewhere, fade = 10)) // the summary fading in, its own frame
        assertEquals(MIRROR, s.step(PartyMode.NONE, elsewhere))
        assertEquals(FILL, s.step(PartyMode.NONE, elsewhere, fade = 16)) // B: black
        assertEquals(FILL, s.step(PartyMode.NONE, menu, fade = 16)) // back on the menu with the list, its setup
        assertEquals(MIRROR, s.step(PartyMode.NONE, menu, fade = 8)) // the list fading in
        assertEquals(DRAW, s.step(PartyMode.SHOW, menu)) // B: choosing
    }

    @Test
    fun otherMenusAreLeftToTheMirror() {
        val s = Session()
        // The Bag from the start menu: never on the party menu.
        assertEquals(MIRROR, s.step(PartyMode.NONE, elsewhere, fade = 16))
        assertEquals(MIRROR, s.step(PartyMode.NONE, elsewhere))
        assertEquals(MIRROR, s.step(PartyMode.NONE, home))
    }
}
