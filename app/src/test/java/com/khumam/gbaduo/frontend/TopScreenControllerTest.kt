package com.khumam.gbaduo.frontend

import com.khumam.gbaduo.emu.AspectRatio
import com.khumam.gbaduo.emu.SplitGate
import com.khumam.gbaduo.gen3.BattleTop
import com.khumam.gbaduo.gen3.Gen3Frontend
import com.khumam.gbaduo.gen3.MenuMirror
import com.khumam.gbaduo.gen3.Reference
import org.junit.Assert.assertEquals
import org.junit.Test
import kotlin.random.Random

/**
 * The order of the core calls that keeps the top screen's changes free of a flash: a fake core (behaving as core.c does)
 * records every call, loop by loop, while a Gen III game's state goes through a battle and its menus.
 */
class TopScreenControllerTest {

    /** What one loop of the game shows, as the Gen III frontend reads it from game memory. */
    private data class Loop(
        val scene: Boolean = false,
        val menu: Boolean = false,
        val opening: Boolean = false,
        val home: Boolean = true,
        val settled: Boolean = true,
        val popup: Boolean = false,
    )

    /** core.c's split, mirror and hold, as far as the calls' answers go. */
    private class FakeCore(private val log: MutableList<String>) : TopScreenCore, TopScreenView {
        private var period = 0
        private var splitY = 0
        private var widened = false
        private var mirror = false
        private var hold = false

        override fun setBattleTop(period: Int, dx: Int, dy: Int) {
            this.period = period
            log += "battleTop($period,$dx,$dy)"
        }

        override fun setSplit(y: Int, h: Int) {
            log += "split($y,$h)"
            if (mirror || hold) return
            if (y > 0) {
                if (splitY == 0) widened = period > 0 && y == 112
                splitY = y
            } else {
                splitY = 0
                widened = false
            }
        }

        override fun splitOn(): Boolean = splitY > 0

        override fun setMirror(on: Boolean) {
            mirror = on
            log += "mirror($on)"
        }

        override fun holdTop(on: Boolean) {
            hold = on
            log += "hold($on)"
        }

        override fun keepTop() {
            log += "keep"
        }

        override fun videoWidth(): Int = if (widened) 284 else 240
        override fun videoHeight(): Int = if (widened) 160 else if (splitY > 0) splitY else 160

        override fun setVideoSize(width: Int, height: Int) {
            log += "size(${width}x$height)"
        }

        override fun setAspectOverride(aspect: AspectRatio?) {
            log += "aspect($aspect)"
        }
    }

    private val log = mutableListOf<String>()
    private val core = FakeCore(log)
    private val controller = TopScreenController(core, core)
    private val menus = MenuMirror()
    private val requests = Gen3Frontend.TopRequests(BattleTop.FRLG)

    /** One loop as EmuThread runs it: apply, the frames, then the frontend's request. Its calls, in order. */
    private fun run(loop: Loop): String {
        log.clear()
        controller.apply()
        menus.step(loop.menu, loop.opening, loop.home, loop.settled, loop.popup)
        controller.step(requests.of(loop.scene, menus))
        return log.joinToString(" ")
    }

    private fun runAll(vararg loops: Pair<Loop, Int>): List<String> = loops.flatMap { (loop, times) -> List(times) { run(loop) } }

    private val overworld = Loop()
    private val battle = Loop(scene = true)
    private val battleFading = Loop(scene = true, settled = false)
    private val splitOn = "battleTop(4,108,-46) split(112,48) size(284x160) aspect(ORIGINAL)"
    private val splitOff = "battleTop(0,0,0) split(0,0) size(240x160) aspect(null)"

    private fun inBattle() {
        runAll(overworld to 3, battleFading to 3, battle to 4)
    }

    @Test
    fun enteringABattle() {
        assertEquals(
            listOf(
                "", "keep", "keep", // the overworld, steady: its picture kept for a later hold
                "", "", splitOn, // the battle's scene for 2 loops, then split (widened) from the next loop on
                "", "keep", "keep", "keep", // its fade in done: the scene kept
            ),
            runAll(overworld to 3, battleFading to 3, battle to 4),
        )
    }

    @Test
    fun leavingABattle() {
        inBattle()
        val leaving = Loop(scene = false, home = false, settled = false)
        assertEquals(
            listOf("", "", "", splitOff, "", "", "keep", "keep", "keep"),
            runAll(battleFading to 1, leaving to 4, Loop(settled = false) to 1, overworld to 4).drop(1),
        )
    }

    @Test
    fun aLevelUpHoldsTheTopUntilTheWindowIsGone() {
        inBattle()
        assertEquals(
            listOf(
                "", "hold(true)", "", "", "", "", // the popup coming: the top holds, the split as it is
                "keep", "hold(false) keep", "keep", "keep", // gone 3 loops: kept (refused: still held), then let go
            ),
            runAll(Loop(scene = true, popup = true) to 4, battle to 6),
        )
    }

    @Test
    fun theBagFromABattleAndBack() {
        inBattle()
        val bag = Loop(menu = true, home = false)
        assertEquals(
            listOf(
                "", "hold(true)", "", // the command fades out to the Bag: the top holds from the next loop on
                "", "", "", "mirror(true)", "", "", // the Bag's screen for 2 loops: mirrored
                "", "", "", "mirror(false)", // home for 3 loops: the mirror ends; the hold until the fade is done
                "", "", "keep", "hold(false) keep", "keep",
            ),
            runAll(
                Loop(scene = true, opening = true, settled = false) to 3,
                Loop(home = false, settled = false) to 1, bag.copy(settled = false) to 2, bag to 3,
                battleFading to 4, battle to 5,
            ),
        )
        // The split stayed on through it all: no call put the picture back whole.
        assertEquals(false, log.contains(splitOff))
    }

    @Test
    fun thePartyFromABattleAndBack() {
        inBattle()
        val party = Loop(menu = true, home = false)
        val calls = runAll(
            Loop(scene = true, opening = true, settled = false) to 2, party.copy(settled = false) to 3, party to 4,
            battleFading to 4, battle to 5,
        )
        assertEquals(listOf("hold(true)", "mirror(true)", "mirror(false)", "keep", "hold(false) keep"), calls.filter { it.isNotEmpty() }.distinct())
        assertEquals(1, calls.indexOf("hold(true)"))
    }

    @Test
    fun theBagAndThePartyFromTheOverworld() {
        runAll(overworld to 4)
        val menu = Loop(menu = true, home = false)
        val calls = runAll(
            Loop(opening = true, settled = false) to 3, menu.copy(settled = false) to 2, menu to 6,
            Loop(settled = false) to 3, overworld to 5,
        )
        assertEquals(
            listOf(
                "", "hold(true)", "",
                "", "", "mirror(true)", "", "", "", "", "",
                "", "", "", "mirror(false)",
                "", "keep", "hold(false) keep", "keep",
            ),
            calls,
        )
    }

    @Test
    fun bagToPartyToSummaryKeepsTheMirror() {
        runAll(overworld to 4)
        val menu = Loop(menu = true, home = false)
        val between = Loop(home = false, settled = false) // the one-frame steps and setups between the screens
        val calls = runAll(
            Loop(opening = true, settled = false) to 2, menu to 4, between to 2, menu to 4, between to 1, menu to 4,
            Loop(settled = false) to 3, overworld to 5,
        )
        assertEquals(listOf("hold(true)", "mirror(true)", "mirror(false)", "keep", "hold(false) keep"), calls.filter { it.isNotEmpty() }.distinct())
        assertEquals(1, calls.count { it == "mirror(true)" })
    }

    /** The same calls, in the same order, as the loop had before it moved out of EmuThread (kept here verbatim). */
    @Test
    fun anyRunMakesTheCallsTheOldLoopMade() {
        val random = Random(5)
        val oldLog = mutableListOf<String>()
        val oldCore = FakeCore(oldLog)
        val reference = OldLoop(oldCore)
        // The generated run for the C translation ([Reference]): a line per loop, "<scene> <menu> <opening> <home>
        // <settled> <popup>|<its calls>".
        val recorded = StringBuilder()
        repeat(20_000) {
            val loop = Loop(
                scene = random.nextInt(4) != 0, menu = random.nextInt(5) == 0, opening = random.nextInt(6) == 0,
                home = random.nextBoolean(), settled = random.nextInt(3) != 0, popup = random.nextInt(8) == 0,
            )
            // Runs of the same state, as a game has, so the gates open and close.
            repeat(random.nextInt(1, 6)) {
                oldLog.clear()
                reference.loop(loop)
                assertEquals(oldLog.joinToString(" "), run(loop))
                recorded.append(listOf(loop.scene, loop.menu, loop.opening, loop.home, loop.settled, loop.popup).joinToString(" ") { if (it) "1" else "0" })
                    .append('|').append(oldLog.joinToString(" ")).append('\n')
            }
        }
        Reference.text("TopScreenControllerTest/anyRunMakesTheCallsTheOldLoopMade/any/loops", recorded.toString())
    }

    /** EmuThread's applyMirror / applySplit / readSplit before the frontend boundary. */
    private class OldLoop(private val core: FakeCore) {
        private val splitGate = SplitGate()
        private var splitApplied = SplitGate.NONE
        private val menuMirror = MenuMirror()
        private var mirrorApplied = false
        private var holdApplied = false
        private val battleTop = BattleTop.FRLG

        fun loop(loop: Loop) {
            applyMirror()
            applySplit()
            splitGate.step(if (loop.scene) GEN3_BAND else SplitGate.NONE)
            menuMirror.step(loop.menu, loop.opening, loop.home, loop.settled, loop.popup)
            if (menuMirror.keep) core.keepTop()
        }

        private fun applySplit() {
            if (holdApplied) return
            val wanted = splitGate.band
            if (wanted == splitApplied) return
            val top = if (wanted == GEN3_BAND) battleTop else null
            core.setBattleTop(top?.period ?: 0, top?.dx ?: 0, top?.dy ?: 0)
            core.setSplit(SplitGate.y(wanted), SplitGate.rows(wanted))
            splitApplied = if (wanted != SplitGate.NONE && !core.splitOn()) SplitGate.NONE else wanted
            val on = splitApplied != SplitGate.NONE
            core.setVideoSize(core.videoWidth(), core.videoHeight())
            core.setAspectOverride(if (on) AspectRatio.ORIGINAL else null)
        }

        private fun applyMirror() {
            val hold = menuMirror.hold
            val mirror = menuMirror.mirror
            if (hold == holdApplied && mirror == mirrorApplied) return
            if (hold && !holdApplied) core.holdTop(true)
            if (mirror != mirrorApplied) core.setMirror(mirror)
            if (!hold && holdApplied) core.holdTop(false)
            holdApplied = hold
            mirrorApplied = mirror
        }

        companion object {
            val GEN3_BAND = SplitGate.pack(112, 48)
        }
    }
}
