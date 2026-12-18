package com.khumam.gbaduo.gen3

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * The bottom screen's battle picture from the games' own art, at one GBA pixel per 6 bottom pixels. Needs the player's
 * ROMs (and the level-up captures for those screens; environment: GEN3_ROMS, GEN3_CAPTURES), skipped where they aren't.
 * With GEN3_MOCKUPS set to a folder it writes the bottom screen's picture (1280 x 960) for each screen there.
 */
class Gen3BattleScreenRomTest {

    private val roms = File(System.getenv("GEN3_ROMS") ?: "missing")
    private val captures = File(System.getenv("GEN3_CAPTURES") ?: "missing")
    private val mockups = System.getenv("GEN3_MOCKUPS")?.let(::File)

    private class Release(val file: String, val code: String, val revision: Int, val tag: String, val mon: String)

    private val releases = listOf(
        Release("Pokemon - FireRed Version (USA, Europe) (Rev 1).gba", "BPRE", 1, "firered", "BULBASAUR"),
        Release("Pokemon - Emerald Version (USA, Europe).gba", "BPEE", 0, "emerald", "TORCHIC"),
    )

    private fun battle(r: Release): Gen3Battle? {
        val bytes = File(roms, r.file).takeIf { it.isFile }?.readBytes() ?: return null
        val read: (Long, Int) -> ByteArray? = { address, length ->
            val off = (address - 0x08000000L).toInt()
            if (off < 0 || off + length > bytes.size) null else bytes.copyOfRange(off, off + length)
        }
        return Gen3Battle.load(Gen3Game.detect(r.code, r.revision)!!, { a -> read(a, 1)?.get(0)?.toInt()?.and(0xFF) ?: 0 }, read)
    }

    private fun snapshot(name: String): ByteBuffer? {
        val dump = File(captures, "$name.ram").takeIf { it.isFile }?.readBytes() ?: return null
        val b = ByteBuffer.allocate(Snapshot.BYTES).order(ByteOrder.LITTLE_ENDIAN)
        b.position(Snapshot.OFF_IWRAM)
        b.put(dump)
        b.position(0)
        return b
    }

    private fun enc(s: String): List<Int> = s.map { c ->
        when (c) {
            ' ' -> 0x00; '?' -> 0xAC; '!' -> 0xAB
            in 'A'..'Z' -> 0xBB + (c - 'A')
            in 'a'..'z' -> 0xD5 + (c - 'a')
            else -> error("$c")
        }
    }

    /** Gen3Bottom.drawState on a plain picture: the screen at 6x on the 1280 x 960 bottom screen. */
    private fun picture(battle: Gen3Battle, builder: BattleBandBuilder, state: BandState, commands: BandState? = null): TestImage {
        val band = builder.build(state).copyOf()
        val menu = builder.build(commands ?: BandState(BattleMode.ACTION, state.frameType)).copyOf()
        val screen = BattleScreen(battle.game.windows).compose(state.mode, builder.backdrop, band, menu, builder, state)
        val s = 6 // the Retroid Pocket Duo Lite's bottom scale
        val img = TestImage(1280, 960)
        img.pixels.fill(builder.backdrop)
        val x0 = (1280 - Gen3BattleLayout.WIDTH * s) / 2
        val y0 = (960 - Gen3BattleLayout.HEIGHT * s) / 2
        for (y in 0 until Gen3BattleLayout.HEIGHT * s) for (x in 0 until Gen3BattleLayout.WIDTH * s) {
            img.setRGB(x0 + x, y0 + y, screen[(y / s) * Gen3BattleLayout.WIDTH + x / s])
        }
        return img
    }

    private fun write(img: TestImage, name: String) {
        val dir = mockups ?: return
        dir.mkdirs()
        img.write(File(dir, "$name.png"))
    }

    private fun moves(cursor: Int, frame: Int = 0) = BandState(BattleMode.MOVES, frameType = frame,
        moves = listOf(33, 45, 22, 73), moveCursor = cursor,
        pps = listOf(35, 40, 3, 10), maxPps = listOf(35, 40, 10, 10))

    @Test
    fun theScreensAtOnePixelSize() {
        var checked = 0
        for (r in releases) {
            val battle = battle(r) ?: continue
            val builder = battle.newBandBuilder()!!
            val prompt = enc("What will") + 0xFE + enc("${r.mon} do?")
            for (c in 0 until 4) {
                write(picture(battle, builder, BandState(BattleMode.ACTION, 0, text = prompt, actionCursor = c)), "${r.tag}_commands_$c")
            }
            for (c in 0 until 4) write(picture(battle, builder, moves(c)), "${r.tag}_moves_$c")
            val message = enc("Wild POOCHYENA appeared!") + 0xFB + enc("Go! ${r.mon}!")
            write(picture(battle, builder, BandState(BattleMode.MESSAGE, 0, text = message, printed = 24),
                BandState(BattleMode.ACTION, 0, text = prompt, actionCursor = 1)), "${r.tag}_message")
            for (page in 1..2) {
                val snap = snapshot("lvup_${r.tag}_pg$page") ?: continue
                write(picture(battle, builder, battle.bandState(snap)!!), "${r.tag}_levelup_pg$page")
            }
            for (frame in listOf(3, 9)) {
                write(picture(battle, builder, moves(0, frame)), "${r.tag}_frame${frame}_moves")
            }
            checked++
        }
        assumeTrue("ROMs not here", checked > 0)
    }

    @Test
    fun everyMoveDescriptionFitsItsBox() {
        var checked = 0
        for (r in releases) {
            val battle = battle(r) ?: continue
            val builder = battle.newBandBuilder()!!
            val box = Gen3BattleLayout.layout(BattleMode.MOVES, battle.game.windows)[0]
            val width = box.insideRight - box.insideLeft
            val over = (1 until 355).filter { id ->
                builder.topLineCount(BandState(BattleMode.MOVES, 0, moves = listOf(id, 0, 0, 0)), width) > BattleBandBuilder.DESCRIPTION_LINES
            }
            assertEquals("${r.tag}: descriptions over three lines at $width", emptyList<Int>(), over)
            checked++
        }
        assumeTrue("ROMs not here", checked > 0)
    }

    @Test
    fun theMoveGridFitsItsBox() {
        var checked = 0
        for (r in releases) {
            val battle = battle(r) ?: continue
            val builder = battle.newBandBuilder()!!
            val box = Gen3BattleLayout.layout(BattleMode.MOVES, battle.game.windows)[1]
            // the widest names and types the game has, in one grid
            val ids = (1 until 355)
            val state = BandState(BattleMode.MOVES, 0, moves = listOf(ids.maxByOrNull { id ->
                builder.movesSize(BandState(BattleMode.MOVES, 0, moves = listOf(id), pps = listOf(40), maxPps = listOf(40))).first
            }!!, 1, 2, 3), pps = listOf(40, 40, 40, 40), maxPps = listOf(40, 40, 40, 40))
            val (w, h) = builder.movesSize(state)
            assertTrue("${r.tag}: grid $w x $h in ${box.insideRight - box.insideLeft} x ${box.insideBottom - box.insideTop}",
                w <= box.insideRight - box.insideLeft && h <= box.insideBottom - box.insideTop)
            checked++
        }
        assumeTrue("ROMs not here", checked > 0)
    }
}
