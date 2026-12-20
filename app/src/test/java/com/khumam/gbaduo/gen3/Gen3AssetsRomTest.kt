package com.khumam.gbaduo.gen3

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test
import java.io.File

/**
 * The battle strip rebuilt from the game's own ROM art against the game's own frames (captured in a headless mGBA from
 * the research save states). Needs the player's ROMs and the captures, so it is skipped where they aren't
 * (environment: GEN3_ROMS = the folder of the ROMs, GEN3_CAPTURES = the folder of the lv_*.png captures).
 */
class Gen3AssetsRomTest {

    private val roms = File(System.getenv("GEN3_ROMS") ?: "missing")
    private val captures = File(System.getenv("GEN3_CAPTURES") ?: "missing")

    private fun rom(name: String): ByteArray? = File(roms, name).takeIf { it.isFile }?.readBytes()

    private fun reader(rom: ByteArray): (Long, Int) -> ByteArray? = { address, length ->
        val off = (address - 0x08000000L).toInt()
        if (off < 0 || off + length > rom.size) null else rom.copyOfRange(off, off + length)
    }

    private fun battle(file: String, code: String, revision: Int): Gen3Battle? {
        val bytes = rom(file) ?: return null
        val game = Gen3Game.detect(code, revision) ?: return null
        val read = reader(bytes)
        return Gen3Battle.load(game, { a -> read(a, 1)?.get(0)?.toInt()?.and(0xFF) ?: 0 }, read)
    }

    private fun enc(s: String): List<Int> = s.map { c ->
        when (c) {
            ' ' -> 0x00; '?' -> 0xAC
            in 'A'..'Z' -> 0xBB + (c - 'A')
            in 'a'..'z' -> 0xD5 + (c - 'a')
            else -> error("$c")
        }
    }

    /** A capture (RGB, unfiltered rows, as the research scripts write them): its pixel at ([x], [y]) as 0xRRGGBB. */
    private class Capture(file: File) {
        val width: Int
        private val rows: ByteArray

        init {
            val d = file.readBytes()
            var i = 8
            var w = 0
            val idat = java.io.ByteArrayOutputStream()
            while (i < d.size) {
                val n = ((d[i].toInt() and 255) shl 24) or ((d[i + 1].toInt() and 255) shl 16) or
                    ((d[i + 2].toInt() and 255) shl 8) or (d[i + 3].toInt() and 255)
                val type = String(d, i + 4, 4, Charsets.US_ASCII)
                if (type == "IHDR") w = ((d[i + 8].toInt() and 255) shl 24) or ((d[i + 9].toInt() and 255) shl 16) or
                    ((d[i + 10].toInt() and 255) shl 8) or (d[i + 11].toInt() and 255)
                if (type == "IDAT") idat.write(d, i + 8, n)
                i += 12 + n
            }
            width = w
            rows = java.util.zip.InflaterInputStream(idat.toByteArray().inputStream()).readBytes()
        }

        fun rgb(x: Int, y: Int): Int {
            val o = y * (width * 3 + 1) + 1 + x * 3
            return ((rows[o].toInt() and 255) shl 16) or ((rows[o + 1].toInt() and 255) shl 8) or (rows[o + 2].toInt() and 255)
        }
    }

    /** Pixels further than [tolerance] per channel from the capture (4x scaled, 240x48). */
    private fun mismatches(strip: IntArray, capture: String, tolerance: Int = 10): Int {
        val image = Capture(File(captures, capture))
        var bad = 0
        for (y in 1 until 47) for (x in 1 until 239) { // the outermost pixel is the battle background behind the box
            val a = strip[y * 240 + x]
            val b = image.rgb(x * 4 + 1, y * 4 + 1)
            fun ch(v: Int, s: Int) = (v shr s) and 255
            val d = maxOf(kotlin.math.abs(ch(a, 16) - ch(b, 16)), kotlin.math.abs(ch(a, 8) - ch(b, 8)), kotlin.math.abs(ch(a, 0) - ch(b, 0)))
            if (d > tolerance) bad++
        }
        return bad
    }

    /** The band built for a test, for the C translation to match ([Reference]). */
    private fun ref(name: String, strip: IntArray): IntArray =
        Reference.picture("Gen3AssetsRomTest/$name", strip, BattleBandBuilder.WIDTH, BattleBandBuilder.ROWS)

    @Test
    fun fireRedCommandsAndMovesMatchTheGame() {
        val battle = battle("Pokemon - FireRed Version (USA, Europe) (Rev 1).gba", "BPRE", 1)
        assumeTrue("FireRed ROM not here", battle != null)
        assumeTrue("captures not here", File(captures, "lv_firered_act.png").isFile)
        val builder = assertNotNull(battle!!.assets).let { battle.newBandBuilder()!! }
        val commands = BandState(BattleMode.ACTION, frameType = 0, text = enc("What will") + 0xFE + enc("BULBASAUR do?"))
        assertEquals(0, mismatches(ref("fireRedCommandsAndMovesMatchTheGame/firered/commands", builder.build(commands)), "lv_firered_act.png"))
        val moves = BandState(BattleMode.MOVES, frameType = 0, moves = listOf(33, 45, 0, 0), moveCursor = 0, pp = 35, maxPp = 35, moveType = 0)
        assertEquals(0, mismatches(ref("fireRedCommandsAndMovesMatchTheGame/firered/moves", builder.build(moves)), "lv_firered_mov.png"))
    }

    @Test
    fun fireRedTextFillsTheWidth() {
        val battle = battle("Pokemon - FireRed Version (USA, Europe) (Rev 1).gba", "BPRE", 1)
        assumeTrue("FireRed ROM not here", battle != null)
        val builder = battle!!.newBandBuilder()!!
        // The game breaks "What will / BULBASAUR do?" over two lines; across the bottom screen it is one.
        val prompt = BandState(BattleMode.ACTION, frameType = 0, text = enc("What will") + 0xFE + enc("BULBASAUR do?"))
        assertEquals(1, builder.topLineCount(prompt, 193))
        // the battle menu's string, cut into its four commands
        assertEquals(listOf(enc("FIGHT"), enc("BAG"), listOf(0xCA, 0xC9, 0xC5, 0x1B, 0xC7, 0xC9, 0xC8), enc("RUN")),
            builder.buttons.labels)
    }

    @Test
    fun aMessageWaitingForAStaysUp() {
        val battle = battle("Pokemon - FireRed Version (USA, Europe) (Rev 1).gba", "BPRE", 1)
        assumeTrue("FireRed ROM not here", battle != null)
        val builder = battle!!.newBandBuilder()!!
        fun inked(state: BandState): Int {
            val block = builder.topText(state, 240, 38)
            Reference.picture("Gen3AssetsRomTest/aMessageWaitingForAStaysUp/firered/printed_${state.printed}", block.pixels, block.width, block.height)
            return block.pixels.count { it != block.pixels[0] }
        }
        // "Wild RATTATA appeared!" and its paragraph mark printed: the game waits for A, the message stays up.
        val text = enc("Wild RATTATA appeared") + 0xFB + enc("Go")
        val waiting = text.size - 2
        val whole = inked(BandState(BattleMode.MESSAGE, frameType = 0, text = text, printed = waiting - 1))
        assertTrue(whole > 0)
        assertEquals(whole, inked(BandState(BattleMode.MESSAGE, frameType = 0, text = text, printed = waiting)))
        // A pressed: the next paragraph has started, the old one is gone.
        assertTrue(inked(BandState(BattleMode.MESSAGE, frameType = 0, text = text, printed = waiting + 1)) in 1 until whole)
        assertEquals(enc("Wild RATTATA appeared"), BattleBandBuilder.visibleLines(text.take(waiting)))
        assertEquals(enc("G"), BattleBandBuilder.visibleLines(text.take(waiting + 1)))
    }

    @Test
    fun emeraldCommandsMatchTheGame() {
        val battle = battle("Pokemon - Emerald Version (USA, Europe).gba", "BPEE", 0)
        assumeTrue("Emerald ROM not here", battle != null)
        assumeTrue("captures not here", File(captures, "lv_emerald_act.png").isFile)
        val builder = battle!!.newBandBuilder()!!
        val commands = BandState(BattleMode.ACTION, frameType = 0, text = enc("What will") + 0xFE + enc("TORCHIC do?"))
        assertEquals(0, mismatches(ref("emeraldCommandsMatchTheGame/emerald/commands", builder.build(commands)), "lv_emerald_act.png"))
        val moves = BandState(BattleMode.MOVES, frameType = 0, moves = listOf(10, 45, 0, 0), moveCursor = 0, pp = 35, maxPp = 35, moveType = 0)
        assertEquals(0, mismatches(ref("emeraldCommandsMatchTheGame/emerald/moves", builder.build(moves)), "lv_emerald_mov.png"))
    }

    @Test
    fun leafGreenAndEveryFrameTypeLoad() {
        val battle = battle("Pokemon - LeafGreen Version (USA, Europe) (Rev 1).gba", "BPGE", 1)
        assumeTrue("LeafGreen ROM not here", battle != null)
        val builder = battle!!.newBandBuilder()!!
        for (frame in 0 until 10) ref("leafGreenAndEveryFrameTypeLoad/leafgreen/frame_$frame", builder.build(BandState(BattleMode.ACTION, frameType = frame, text = enc("Go"))))
    }
}
