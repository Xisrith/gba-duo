package com.khumam.gbaduo.gen3.party

import com.khumam.gbaduo.gen3.Gen3Battle
import com.khumam.gbaduo.gen3.Gen3Game
import com.khumam.gbaduo.gen3.Reference
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test
import java.io.File
import java.nio.ByteBuffer

/**
 * The party menu rebuilt from the game's ROM and RAM against the game's own frames, from snapshots taken in a headless
 * mGBA with the 6-member research states (gba-duo-research partyui/snap.py: party_<game>_<name>.snap in the snapshot
 * slot layout, party_<game>_<name>.png the game's frame). Needs the ROMs and the captures (GEN3_ROMS, GEN3_CAPTURES);
 * with PARTY_MOCKS set, writes each rebuilt screen there as the bottom screen shows it (1280x960, scale 6).
 */
class PartyScreenRomTest {

    private val roms = File(System.getenv("GEN3_ROMS") ?: "missing")
    private val captures = File(System.getenv("GEN3_CAPTURES") ?: "missing")
    private val mocks = System.getenv("PARTY_MOCKS")?.let { File(it) }

    private class Setup(val reader: PartyReader, val builder: PartyScreenBuilder, val art: PartyArt)

    private fun setup(file: String, code: String, revision: Int): Setup? {
        val bytes = File(roms, file).takeIf { it.isFile }?.readBytes() ?: return null
        val game = Gen3Game.detect(code, revision) ?: return null
        val rom: (Long, Int) -> ByteArray? = { address, length ->
            val off = (address - 0x08000000L).toInt()
            if (off < 0 || off + length > bytes.size) null else bytes.copyOfRange(off, off + length)
        }
        val battle = Gen3Battle.load(game, { a -> rom(a, 1)?.get(0)?.toInt()?.and(0xFF) ?: 0 }, rom)
        val release = PartyRelease.of(game.name) ?: return null
        val ui = game.ui ?: return null
        val art = PartyArt.load(release, ui, battle.assets ?: return null, rom)
        assertNotNull("${game.name}: party art", art)
        return Setup(PartyReader(release, art!!, game, ui.saveBlock2Ptr), PartyScreenBuilder(art), art)
    }

    private fun snapshot(name: String): ByteBuffer? = File(captures, "$name.snap").takeIf { it.isFile }?.let { ByteBuffer.wrap(it.readBytes()) }

    // The game's frame as the research scripts write it (240x160 RGB, unfiltered rows): 0xRRGGBB per pixel.
    private fun frame(name: String): IntArray? = File(captures, "$name.png").takeIf { it.isFile }?.let { Png.read(it) }

    private fun writeMock(name: String, pixels: IntArray) {
        writeMockTo(mocks ?: return, name, pixels)
    }

    private fun writeMockTo(dir: File, name: String, pixels: IntArray) {
        dir.mkdirs()
        val scale = 6
        val out = IntArray(1280 * 960)
        val edge = pixels[0]
        for (y in 0 until 960) for (x in 0 until 1280) {
            val gx = (x - 1) / scale
            val inside = x >= 1 && gx < PartyScreenBuilder.WIDTH
            out[y * 1280 + x] = if (inside) pixels[(y / scale) * PartyScreenBuilder.WIDTH + gx] else edge
        }
        File(dir, "$name.png").also { it.parentFile?.mkdirs() }.let { Png.write(it, out, 1280, 960) }
    }

    /**
     * Pixels of the rebuilt screen that differ from the game's frame where the layout keeps the game's: the left
     * column (moved by [PartyScreenBuilder.LEFT_DX]) and the right column up to its HP label (moved by RIGHT_DX), above the
     * message box.
     */
    private fun mismatches(ours: IntArray, game: IntArray): Int {
        var bad = 0
        for (y in 0 until 128) {
            for (gx in 2 until 86) bad += diff(ours[y * PartyScreenBuilder.WIDTH + gx + PartyScreenBuilder.LEFT_DX], game[y * 240 + gx])
            for (gx in 88 until 168) bad += diff(ours[y * PartyScreenBuilder.WIDTH + gx + PartyScreenBuilder.RIGHT_DX], game[y * 240 + gx])
        }
        return bad
    }

    // The game's frame left, ours right (moved back into the game's place), differing pixels magenta; 4x.
    private fun writeDiff(name: String, ours: IntArray, game: IntArray) {
        val dir = mocks ?: return
        val w = 480
        val out = IntArray(w * 4 * 160 * 4)
        for (y in 0 until 160) for (x in 0 until 240) {
            val ox = if (x < 87) x + PartyScreenBuilder.LEFT_DX else if (x < 200) x + PartyScreenBuilder.RIGHT_DX else x + PartyScreenBuilder.RIGHT_END_DX
            val o = ours[y * PartyScreenBuilder.WIDTH + ox.coerceIn(0, PartyScreenBuilder.WIDTH - 1)]
            val g = game[y * 240 + x]
            val mark = y < 128 && x in 2 until 200 && diff(o, g) != 0
            for (k in 0 until 16) {
                val yy = y * 4 + k / 4
                out[yy * w * 4 + x * 4 + k % 4] = g
                out[yy * w * 4 + (240 + x) * 4 + k % 4] = if (mark) 0xFF00FF else o
            }
        }
        Png.write(File(dir, "${name}_diff.png"), out, w * 4, 160 * 4)
    }

    private fun diff(a: Int, b: Int): Int = if ((a and 0xFFFFFF) == (b and 0xFFFFFF)) 0 else 1

    /** What a snapshot should read as: its mode, the cursor, and whether it is a steady frame to compare pixels on. */
    private class Expect(val mode: PartyMode, val cursor: Int? = null, val compare: Boolean = false, val inMenu: Boolean = true)

    private fun check(prefix: String, s: Setup, atLeast: Int = 10) {
        var checked = 0
        for ((name, e) in expected) {
            val snap = snapshot("${prefix}_$name") ?: continue
            checked++
            assertEquals("$prefix $name", e.mode, s.reader.mode(snap))
            assertEquals("$prefix $name in the menu", e.inMenu, s.reader.inMenu(snap))
            if (e.mode != PartyMode.SHOW) continue
            val view = s.reader.read(snap)!!
            e.cursor?.let { assertEquals("$prefix $name cursor", it, view.cursor) }
            val px = s.builder.build(view).copyOf()
            Reference.picture("PartyScreenRomTest/check/${prefix.removePrefix("party_")}/$name", px, PartyScreenBuilder.WIDTH, PartyScreenBuilder.HEIGHT)
            writeMock("${prefix}_$name", px)
            // Steady frames (the menu up, faded in): the kept parts are the game's own pixels.
            if (e.compare) {
                val game = frame("${prefix}_$name") ?: continue
                val bad = mismatches(px, game)
                if (bad > 0) writeDiff("${prefix}_$name", px, game)
                assertTrue("$prefix $name: $bad pixels differ from the game's frame", bad == 0)
            }
        }
        assertTrue("$prefix: snapshots", checked >= atLeast)
    }

    private val expected = linkedMapOf(
        // From the battle's POKéMON command: the setup (black), the menu, the cursor on every slot and CANCEL, closing.
        "b_open02" to Expect(PartyMode.SHOW, 0),
        "b_open22" to Expect(PartyMode.SHOW, 0),
        "b_slot0" to Expect(PartyMode.SHOW, 0, compare = true),
        "b_slot1" to Expect(PartyMode.SHOW, 1, compare = true),
        "b_slot2" to Expect(PartyMode.SHOW, 2, compare = true),
        "b_slot3" to Expect(PartyMode.SHOW, 3, compare = true),
        "b_slot4" to Expect(PartyMode.SHOW, 4, compare = true),
        "b_slot5" to Expect(PartyMode.SHOW, 5, compare = true),
        "b_cancel" to Expect(PartyMode.SHOW, 7, compare = true),
        "b_select" to Expect(PartyMode.POPUP), // the action list: the game's popup over the menu
        "b_close1" to Expect(PartyMode.KEEP),
        "b_close6" to Expect(PartyMode.KEEP),
        // From the start menu: choosing, the action list, SWITCH's "Move to where?", back.
        "o_slot0" to Expect(PartyMode.SHOW, 0, compare = true),
        "o_slot1" to Expect(PartyMode.SHOW, 1, compare = true),
        "o_select" to Expect(PartyMode.POPUP),
        "o_switch1" to Expect(PartyMode.SHOW, 1, compare = true),
        "o_switch2" to Expect(PartyMode.SHOW, 2, compare = true),
        "o_back" to Expect(PartyMode.SHOW),
        "o_slot0b" to Expect(PartyMode.SHOW, 1, compare = true), // B kept the cursor on slot 2; Up
        // One Pokémon (the research state as it is): "Choose a POKéMON or CANCEL." (wider in FR), five empty slots.
        "one_slot0" to Expect(PartyMode.SHOW, 0, compare = true),
        "one_cancel" to Expect(PartyMode.SHOW, 7, compare = true),
    )

    @Test
    fun fireRed() {
        val s = setup("Pokemon - FireRed Version (USA, Europe) (Rev 1).gba", "BPRE", 1)
        assumeTrue(s != null && snapshot("party_firered_b_slot0") != null)
        check("party_firered", s!!)
    }

    // LeafGreen: harness only (the device holds the player's own LeafGreen save and is never used for it).
    @Test
    fun leafGreen() {
        val s = setup("Pokemon - LeafGreen Version (USA, Europe) (Rev 1).gba", "BPGE", 1)
        assumeTrue(s != null && snapshot("party_leafgreen_b_slot0") != null)
        check("party_leafgreen", s!!, atLeast = 7)
    }

    @Test
    fun emerald() {
        val s = setup("Pokemon - Emerald Version (USA, Europe).gba", "BPEE", 0)
        assumeTrue(s != null && snapshot("party_emerald_b_slot0") != null)
        check("party_emerald", s!!)
    }

    /** The messages the menu shows while choosing one Pokémon (PARTY_MSG_CHOOSE_MON, _OR_CANCEL, MOVE_TO_WHERE .. GIVE_TO_WHICH_MON, CHOOSE_MON_2) fit the narrower box. */
    private fun promptsFit(s: Setup?, name: String) {
        val art = s?.builder?.let { b -> b.javaClass.getDeclaredField("art").apply { isAccessible = true }.get(b) as PartyArt } ?: return
        for (id in listOf(0, 1, 3, 4, 5, 6, 15)) {
            val text = art.actionStrings[id]
            val w = text.sumOf { art.normalFont.width(it) + art.normalSpacing }
            println("$name message $id: $w px")
            assertTrue("$name message $id is $w px", w <= PartyScreenBuilder.MESSAGE_MAX_WIDTH)
        }
    }

    @Test
    fun promptsFitFireRed() = promptsFit(setup("Pokemon - FireRed Version (USA, Europe) (Rev 1).gba", "BPRE", 1), "FireRed")

    @Test
    fun promptsFitEmerald() = promptsFit(setup("Pokemon - Emerald Version (USA, Europe).gba", "BPEE", 0), "Emerald")

    /** OVERWORLD PARTY: the idle party from overworld snapshots with 1, 3 and 6 members; mocks in PARTY_MOCKS/overworld. */
    private fun idle(prefix: String, s: Setup) {
        var n = 0
        for (k in listOf(1, 3, 6)) {
            val snap = snapshot("${prefix}_ow$k") ?: continue
            n++
            assertTrue("$prefix ow$k idle", s.reader.idle(snap))
            val view = s.reader.readIdle(snap)!!
            assertEquals("$prefix ow$k members", k, view.slots.count { !it.empty })
            assertTrue("$prefix ow$k: no selection", view.slots.none { it.palFlags and PartyReader.PAL_SELECTED != 0 } && view.slots.all { it.ball?.frame ?: 0 == 0 })
            assertTrue("$prefix ow$k: no message", view.idle && view.prompt.isEmpty())
            writeMock("overworld/${prefix}_ow$k", Reference.picture("PartyScreenRomTest/idle/${prefix.removePrefix("party_")}/ow$k",
                s.builder.build(view).copyOf(), PartyScreenBuilder.WIDTH, PartyScreenBuilder.HEIGHT))
        }
        assertTrue("$prefix: overworld snapshots", n == 3)
    }

    /**
     * Boot, intro, title, CONTINUE, the field, a soft reset (gba-duo-research partyui/bootsnap.py): the game counts as
     * loaded from the field until the copyright screen of the reset, though FR / LG hold the save's party from boot.
     */
    private fun stages(prefix: String, s: Setup) {
        val loaded = GameLoaded()
        val expect = listOf("boot_copyright" to false, "boot_intro" to false, "boot_title" to false, "boot_menu" to false,
            "boot_field" to true, "reset_copyright" to false, "reset_intro" to false)
        var n = 0
        for ((name, want) in expect) {
            val snap = snapshot("${prefix}_$name") ?: continue
            n++
            loaded.step(s.reader.stage(snap))
            assertEquals("$prefix $name loaded", want, loaded.loaded)
        }
        assertEquals("$prefix boot snapshots", expect.size, n)
    }

    /** The placeholder options for the user (PLACEHOLDER_MOCKS): A the background, B with the Poké Ball, C one colour. */
    private fun placeholders(prefix: String, s: Setup, art: PartyArt) {
        val w = PartyScreenBuilder.WIDTH
        val h = PartyScreenBuilder.HEIGHT
        val plain = s.builder.placeholder(ball = false).copyOf()
        val withBall = s.builder.placeholder(ball = true).copyOf()
        Reference.picture("PartyScreenRomTest/placeholders/$prefix/plain", plain, w, h)
        Reference.picture("PartyScreenRomTest/placeholders/$prefix/with_ball", withBall, w, h)
        // The framed panel: every row the same read left to right as right to left (the left edge mirrored, the
        // stripes even).
        for (y in 0 until h) for (x in 0 until w / 2) {
            assertEquals("$prefix placeholder mirrored at ($x, $y)", plain[y * w + x], plain[y * w + w - 1 - x])
        }
        // The ball's pixels centred in the panel (the part that differs from the plain background) to a pixel.
        val surround = plain[(h / 2) * w]
        val left = (0 until w).first { plain[(h / 2) * w + it] != surround }
        val top = (0 until h).first { plain[it * w + w / 2] != surround }
        val bottom = (h - 1 downTo 0).first { plain[it * w + w / 2] != surround }
        val ball = (0 until w * h).filter { plain[it] != withBall[it] }
        val bx0 = ball.minOf { it % w }
        val bx1 = ball.maxOf { it % w }
        val by0 = ball.minOf { it / w }
        val by1 = ball.maxOf { it / w }
        assertTrue("$prefix ball centred across: ${bx0 - left} vs ${w - 1 - left - bx1}", kotlin.math.abs((bx0 - left) - (w - 1 - left - bx1)) <= 1)
        assertTrue("$prefix ball centred down: ${by0 - top} vs ${bottom - by1}", kotlin.math.abs((by0 - top) - (bottom - by1)) <= 1)
        val dir = System.getenv("PLACEHOLDER_MOCKS") ?: return
        val save = { name: String, px: IntArray -> writeMockTo(File(dir), name, px) }
        save("${prefix}_A_background", plain)
        save("${prefix}_B_background_ball", withBall)
        save("${prefix}_C_colour", IntArray(w * h) { PartyScreenBuilder.rgb(art.bgPalette[PARTY_BASE]) })
    }

    @Test
    fun stagesAndPlaceholderFireRed() {
        val s = setup("Pokemon - FireRed Version (USA, Europe) (Rev 1).gba", "BPRE", 1)
        assumeTrue(s != null && snapshot("party_firered_boot_field") != null)
        stages("party_firered", s!!)
        placeholders("firered", s, s.art)
    }

    @Test
    fun stagesAndPlaceholderEmerald() {
        val s = setup("Pokemon - Emerald Version (USA, Europe).gba", "BPEE", 0)
        assumeTrue(s != null && snapshot("party_emerald_boot_field") != null)
        stages("party_emerald", s!!)
        placeholders("emerald", s, s.art)
    }

    @Test
    fun stagesLeafGreen() {
        val s = setup("Pokemon - LeafGreen Version (USA, Europe) (Rev 1).gba", "BPGE", 1)
        assumeTrue(s != null && snapshot("party_leafgreen_boot_field") != null)
        stages("party_leafgreen", s!!)
    }

    @Test
    fun idleFireRed() {
        val s = setup("Pokemon - FireRed Version (USA, Europe) (Rev 1).gba", "BPRE", 1)
        assumeTrue(s != null && snapshot("party_firered_ow1") != null)
        idle("party_firered", s!!)
    }

    @Test
    fun idleEmerald() {
        val s = setup("Pokemon - Emerald Version (USA, Europe).gba", "BPEE", 0)
        assumeTrue(s != null && snapshot("party_emerald_ow1") != null)
        idle("party_emerald", s!!)
    }

    @Test
    fun idleLeafGreen() {
        val s = setup("Pokemon - LeafGreen Version (USA, Europe) (Rev 1).gba", "BPGE", 1)
        assumeTrue(s != null && snapshot("party_leafgreen_ow1") != null)
        idle("party_leafgreen", s!!)
    }

    @Test
    fun hpBarMatchesTheGame() {
        assertEquals(4, PartyScreenBuilder.hpBarLevel(20, 20))
        assertEquals(2, PartyScreenBuilder.hpBarLevel(15, 33))
        assertEquals(1, PartyScreenBuilder.hpBarLevel(4, 41))
        assertEquals(0, PartyScreenBuilder.hpBarLevel(0, 96))
        assertEquals(1, PartyScreenBuilder.scaledFraction(1, 300, 24))
        assertEquals(24, PartyScreenBuilder.scaledFraction(297, 297, 24))
    }
}

/** Just enough PNG for the tests: 8-bit RGB, written unfiltered; read back the same way (the research scripts' own). */
/** The party background's base colour (BG colour 19, the mirror's padding for the party menu). */
private const val PARTY_BASE = 19

object Png {
    fun read(file: File): IntArray {
        val d = file.readBytes()
        var i = 8
        var w = 0
        var h = 0
        val idat = java.io.ByteArrayOutputStream()
        while (i < d.size) {
            val n = ((d[i].toInt() and 255) shl 24) or ((d[i + 1].toInt() and 255) shl 16) or ((d[i + 2].toInt() and 255) shl 8) or (d[i + 3].toInt() and 255)
            val type = String(d, i + 4, 4, Charsets.US_ASCII)
            fun be(o: Int) = ((d[o].toInt() and 255) shl 24) or ((d[o + 1].toInt() and 255) shl 16) or ((d[o + 2].toInt() and 255) shl 8) or (d[o + 3].toInt() and 255)
            if (type == "IHDR") { w = be(i + 8); h = be(i + 12) }
            if (type == "IDAT") idat.write(d, i + 8, n)
            i += 12 + n
        }
        val rows = java.util.zip.InflaterInputStream(idat.toByteArray().inputStream()).readBytes()
        return IntArray(w * h) { p ->
            val o = (p / w) * (w * 3 + 1) + 1 + (p % w) * 3
            ((rows[o].toInt() and 255) shl 16) or ((rows[o + 1].toInt() and 255) shl 8) or (rows[o + 2].toInt() and 255)
        }
    }

    fun write(file: File, argb: IntArray, w: Int, h: Int) {
        val raw = java.io.ByteArrayOutputStream()
        for (y in 0 until h) {
            raw.write(0)
            for (x in 0 until w) {
                val c = argb[y * w + x]
                raw.write((c shr 16) and 255); raw.write((c shr 8) and 255); raw.write(c and 255)
            }
        }
        val out = java.io.ByteArrayOutputStream()
        fun chunk(type: String, body: ByteArray) {
            val t = type.toByteArray(Charsets.US_ASCII)
            val crc = java.util.zip.CRC32().apply { update(t); update(body) }.value.toInt()
            fun be(v: Int) = out.write(byteArrayOf((v shr 24).toByte(), (v shr 16).toByte(), (v shr 8).toByte(), v.toByte()))
            be(body.size); out.write(t); out.write(body); be(crc)
        }
        out.write(byteArrayOf(0x89.toByte(), 'P'.code.toByte(), 'N'.code.toByte(), 'G'.code.toByte(), 13, 10, 26, 10))
        val ihdr = java.nio.ByteBuffer.allocate(13).putInt(w).putInt(h).put(8).put(2).put(0).put(0).put(0).array()
        chunk("IHDR", ihdr)
        val z = java.io.ByteArrayOutputStream()
        java.util.zip.DeflaterOutputStream(z).use { it.write(raw.toByteArray()) }
        chunk("IDAT", z.toByteArray())
        chunk("IEND", ByteArray(0))
        file.writeBytes(out.toByteArray())
    }
}
