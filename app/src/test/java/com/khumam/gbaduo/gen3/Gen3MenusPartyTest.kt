package com.khumam.gbaduo.gen3

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

/** The party menu and the summary in each release's mirrored screens (values traced in a headless mGBA). */
class Gen3MenusPartyTest {

    private fun game(code: String, revision: Int) = Gen3Game.detect(code, revision)!!

    /** Party menu running, summary running, and the battle's way back (CB2_ReshowBattleScreenAfterMenu). */
    private data class Release(val code: String, val revision: Int, val party: Long, val summary: Long, val reshow: Long)

    private val releases = listOf(
        Release("BPRE", 1, party = 0x0811EC19, summary = 0x08137F61, reshow = 0x080777FD),
        Release("BPGE", 1, party = 0x0811EBF1, summary = 0x08137F39, reshow = 0x080777FD),
        Release("BPEE", 0, party = 0x081B01B1, summary = 0x081BFAB5, reshow = 0x080A933D),
    )

    @Test fun thePartyMenuAndTheSummaryAreMirrored() = releases.forEach { r ->
        val callbacks = game(r.code, r.revision).menus!!.screens.callbacks
        assertEquals(r.code, 19, callbacks[r.party])
        assertTrue(r.code, r.summary in callbacks)
    }

    @Test fun theBattleSceneAndItsWayBackAreNot() = releases.forEach { r ->
        val g = game(r.code, r.revision)
        val callbacks = g.menus!!.screens.callbacks
        assertFalse(r.code, g.battleMainCb2 in callbacks)
        assertFalse(r.code, g.menus!!.overworldCb2 in callbacks)
        assertFalse(r.code, r.reshow in callbacks)
    }

    @Test fun choosingAPokemonInBattleHoldsTheTop() = releases.forEach { r ->
        assertTrue(r.code, 22 in game(r.code, r.revision).menus!!.screens.battleCommands)
    }

    @Test fun everyPartyStepIsAThumbCallback() = releases.forEach { r ->
        game(r.code, r.revision).menus!!.screens.callbacks.keys.forEach { assertEquals(r.code, 1L, it and 1L) }
    }
}
