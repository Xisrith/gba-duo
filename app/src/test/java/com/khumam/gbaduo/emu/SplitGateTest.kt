package com.khumam.gbaduo.emu

import org.junit.Assert.assertEquals
import org.junit.Test

/** game.lua's split band: steady on the screens even when a frame or two answers differently. */
class SplitGateTest {

    private val gate = SplitGate()
    private val battle = SplitGate.pack(112, 48)

    @Test
    fun packsYAndRows() {
        assertEquals(112, SplitGate.y(battle))
        assertEquals(48, SplitGate.rows(battle))
    }

    @Test
    fun aBandIsTakenAfterTwoLoopsInARow() {
        gate.step(battle)
        assertEquals(SplitGate.NONE, gate.band)
        gate.step(battle)
        assertEquals(battle, gate.band)
    }

    @Test
    fun aSingleLoopNeverSplits() {
        repeat(5) {
            gate.step(battle)
            gate.step(SplitGate.NONE)
        }
        assertEquals(SplitGate.NONE, gate.band)
    }

    @Test
    fun aBandStaysThroughTwoOddLoopsAndGoesAfterThree() {
        repeat(2) { gate.step(battle) }
        repeat(2) { gate.step(SplitGate.NONE) }
        assertEquals(battle, gate.band)
        gate.step(battle)
        repeat(2) { gate.step(SplitGate.NONE) }
        assertEquals(battle, gate.band) // the streak started over
        gate.step(SplitGate.NONE)
        assertEquals(SplitGate.NONE, gate.band)
    }

    @Test
    fun anotherBandReplacesItAfterThreeLoops() {
        val other = SplitGate.pack(120, 40)
        repeat(2) { gate.step(battle) }
        repeat(3) { gate.step(other) }
        assertEquals(other, gate.band)
    }

    @Test
    fun resetDropsTheBand() {
        repeat(2) { gate.step(battle) }
        gate.reset()
        assertEquals(SplitGate.NONE, gate.band)
    }
}
