package com.khumam.gbaduo.gen3

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

/** Which releases widen the battle's top screen, and with what (battle_top.c draws it). */
class BattleTopTest {

    @Test
    fun fireRedAndLeafGreenRepeatEveryFourRows() {
        assertEquals(BattleTop.FRLG, Gen3Game.detect("BPRE", 1)!!.battleTop)
        assertEquals(BattleTop.FRLG, Gen3Game.detect("BPGE", 1)!!.battleTop)
        assertEquals(4, BattleTop.FRLG.period)
    }

    @Test
    fun emeraldRepeatsEveryEightRows() {
        assertEquals(BattleTop.EMERALD, Gen3Game.detect("BPEE", 0)!!.battleTop)
        assertEquals(8, BattleTop.EMERALD.period)
    }

    @Test
    fun rubyAndSapphireStayAsTheyAre() {
        assertNull(Gen3Game.detect("AXVE", 2)!!.battleTop)
        assertNull(Gen3Game.detect("AXPE", 2)!!.battleTop)
    }

    @Test
    fun theMovedPlatformFitsThePicture() {
        // The foe's platform (map rows 45-79, columns 112-239 in every terrain) moved to the player's place must sit in
        // the 284x160 picture: below the scene there are 36 rows (to row 147), beside it 22 columns.
        for (top in listOf(BattleTop.FRLG, BattleTop.EMERALD)) {
            assertTrue(79 - top.dy <= 147)
            assertTrue(112 - top.dx >= -22)
            assertTrue(239 - top.dx < 240)
            // and it lands where the player's is: its bottom half below row 111, its top above it
            assertTrue(45 - top.dy < 112 && 79 - top.dy > 111)
        }
    }
}
