package com.khumam.gbaduo.gen3.bag

import com.khumam.gbaduo.gen3.Gen3Game
import com.khumam.gbaduo.gen3.Snapshot
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * The rebuilt Bag against the games themselves: RAM dumps and frames captured in a headless mGBA with the Bag open
 * from the start menu and from a battle (gba-duo-research/tools/bagui: mk.py fills every pocket, cap.py opens the Bag,
 * scrolls, switches pockets, opens the item menu and closes it). Needs the player's ROMs and the captures (environment:
 * GEN3_ROMS, GEN3_CAPTURES), skipped where they aren't. With GEN3_MOCKUPS set to a folder it also writes the bottom
 * screen's picture for each capture there (1280 x 960, the game's frame beside it in research/).
 */
class BagScreenRomTest {

    private val roms = File(System.getenv("GEN3_ROMS") ?: "missing")
    private val captures = File(System.getenv("GEN3_CAPTURES") ?: "missing")

    private class Release(val file: String, val code: String, val revision: Int, val tag: String)

    private val releases = listOf(
        Release("Pokemon - FireRed Version (USA, Europe) (Rev 1).gba", "BPRE", 1, "firered"),
        Release("Pokemon - LeafGreen Version (USA, Europe) (Rev 1).gba", "BPGE", 1, "leafgreen"),
        Release("Pokemon - Emerald Version (USA, Europe).gba", "BPEE", 0, "emerald"),
    )

    private class Loaded(val game: Gen3Game, val art: BagArt, val reader: BagReader)

    private fun load(r: Release): Loaded? {
        val bytes = File(roms, r.file).takeIf { it.isFile }?.readBytes() ?: return null
        val read: (Long, Int) -> ByteArray? = { address, length ->
            val off = (address - 0x08000000L).toInt()
            if (off < 0 || off >= bytes.size) null else bytes.copyOfRange(off, minOf(bytes.size, off + length))
        }
        val game = Gen3Game.detect(r.code, r.revision)!!
        val release = BagRelease.of(game.name)!!
        val art = BagArt.load(release, game.ui!!, read)!!
        val menus = game.menus!!
        return Loaded(game, art, BagReader(release, game.gMain, setOf(game.battleMainCb2, menus.overworldCb2), menus.paletteFade))
    }

    private fun snapshot(name: String): ByteBuffer? {
        val dump = File(captures, "$name.ram").takeIf { it.isFile }?.readBytes() ?: return null
        val b = ByteBuffer.allocate(Snapshot.BYTES).order(ByteOrder.LITTLE_ENDIAN)
        b.position(Snapshot.OFF_IWRAM)
        b.put(dump)
        b.position(0)
        return b
    }

    private val listShots = listOf("open", "d3", "d9", "end", "end_up", "switching", "pocket1", "pocket2", "battle_open", "battle_d7", "battle_pocket1", "pocket3", "pocket4", "pocket0_wrap", "pocket2_again", "pocket0_back")

    @Test
    fun theBagIsReadAsTheGameHasIt() {
        var checked = 0
        for (r in releases) {
            val l = load(r) ?: continue
            fun view(n: String) = snapshot("bag_${r.tag}_$n")?.let { l.reader.view(it) }
            val open = view("open") ?: continue
            assertEquals(0, open.pocket)
            assertEquals(0, open.selected)
            assertEquals(listOf(BagRow(13, 5), BagRow(22, 3), BagRow(14, 2)), open.rows.take(3))
            assertEquals(3, view("d3")!!.selected)
            assertEquals(9, view("d9")!!.selected)
            val end = view("end")!!
            assertEquals(end.rows.size, end.selected) // CANCEL / CLOSE BAG
            // A pocket switch shows the pocket it goes to.
            assertEquals(1, view("switching")!!.pocket)
            assertEquals(1, view("pocket1")!!.pocket)
            assertEquals(2, view("pocket2")!!.pocket)
            assertEquals(if (r.tag == "emerald") 1 else 5, view("battle_open")!!.location)
            // The item menu is the game's own (the mirror); closing keeps what shows.
            val context = snapshot("bag_${r.tag}_context")!!
            assertNull(l.reader.view(context))
            assertEquals(BagReader.Phase.OTHER, l.reader.phase(context))
            assertEquals(BagReader.Phase.KEEP, l.reader.phase(snapshot("bag_${r.tag}_closing")!!))
            assertEquals(BagReader.Phase.LIST, l.reader.phase(snapshot("bag_${r.tag}_d3")!!))
            assertEquals(BagReader.Phase.OTHER, l.reader.phase(snapshot("bag_${r.tag}_closed")!!))
            checked++
        }
        assumeTrue("ROMs or captures not here", checked > 0)
    }

    @Test
    fun theRebuildShowsOnTheListAndHandsOverToTheMirror() {
        var checked = 0
        for (r in releases) {
            val l = load(r) ?: continue
            val callbacks = l.game.menus!!.screens.callbacks
            val showing = BagShowing()
            fun step(n: String): Boolean? {
                val s = snapshot("bag_${r.tag}_$n") ?: return null
                val cb2 = s.getInt(Snapshot.ramOffset(l.game.gMain + 4)).toLong() and 0xFFFFFFFFL
                return showing.step(l.reader.phase(s), l.reader.onBagScreen(s), cb2 in callbacks, l.reader.elsewhere(s))
            }
            if (step("open") != true) continue // drawn as it comes
            assertTrue(showing.showing)
            step("d3")
            assertTrue(showing.showing)
            step("context") // the item menu: the mirror
            assertFalse(showing.showing)
            assertEquals(true, step("context_back")) // back on the list: drawn again
            assertTrue(showing.showing)
            step("closing") // fading out: stays
            assertTrue(showing.showing)
            step("closed") // home again (the mirror ends after a few loops): stays meanwhile
            assertTrue(showing.showing)
            if (r.tag == "firered") {
                step("open")
                step("tmcase_open") // the TM Case opened from the Bag: the mirror
                assertFalse(showing.showing)
            }
            checked++
        }
        assumeTrue("ROMs or captures not here", checked > 0)
    }

    /**
     * Rectangles of the game's screen the rebuild draws exactly as the game (no moved pieces, no bobbing arrows), and
     * how far left the rebuild has them (Emerald's list panel and name sit 24 pixels left).
     */
    private val exact = mapOf(
        // The pocket tab and its name, the list (names, quantities, cursor), the description.
        "firered" to (0 to listOf(intArrayOf(0, 0, 80, 26), intArrayOf(84, 16, 232, 100), intArrayOf(40, 112, 240, 160))),
        // The pocket name, the list.
        "emerald" to (24 to listOf(intArrayOf(38, 8, 90, 24), intArrayOf(108, 20, 232, 140))),
    )

    @Test
    fun theRebuildMatchesTheGamesPixels() {
        var checked = 0
        for (r in releases) {
            val l = load(r) ?: continue
            val screen = BagScreen(l.art)
            for (n in listShots - "switching") {
                val name = "bag_${r.tag}_$n"
                val snap = snapshot(name) ?: continue
                val frame = Png.read(File(captures, "$name.png"))
                val v = l.reader.view(snap)
                assertNotNull(name, v)
                val (ours, w) = screen.layer(v!!)
                val (dx, rects) = exact.getValue(if (r.tag == "leafgreen") "firered" else r.tag)
                var bad = 0
                var first = ""
                for (rect in rects) for (y in rect[1] until rect[3]) for (x in rect[0] until rect[2]) {
                    val o = ours[y * w + x - dx] and 0xFFFFFF
                    val g = frame.pixels[y * frame.width + x] and 0xFFFFFF
                    if (o != g && bad++ == 0) first = "($x, $y) ours %06x game %06x".format(o, g)
                }
                System.getenv("GEN3_MOCKUPS")?.let { dir ->
                    // ours (before narrowing) above, the game's below, 3x
                    val pair = Png(240 * 3, 160 * 6)
                    for (y in 0 until 160 * 3) for (x in 0 until 240 * 3) {
                        pair.pixels[y * pair.width + x] = if (x / 3 < w) ours[(y / 3) * w + x / 3] else 0
                        pair.pixels[(y + 480) * pair.width + x] = frame.pixels[(y / 3) * frame.width + x / 3]
                    }
                    File(dir, "research").mkdirs()
                    pair.write(File(dir, "research/game_$name.png"))
                }
                assertEquals("$name: pixels off the game's own, first at $first", 0, bad)
                checked++
            }
        }
        assumeTrue("ROMs or captures not here", checked > 0)
    }

    @Test
    fun theBottomScreenMockups() {
        val out = System.getenv("GEN3_MOCKUPS")?.let(::File)
        assumeTrue("no mockup folder", out != null)
        out!!.mkdirs()
        for (r in releases) {
            val l = load(r) ?: continue
            val screen = BagScreen(l.art)
            for (n in listShots) {
                val snap = snapshot("bag_${r.tag}_$n") ?: continue
                val v = l.reader.view(snap) ?: continue
                val pic = screen.build(v)
                // The bottom screen: 6 screen pixels a GBA pixel, centred, the spare column each side its edge colour.
                val png = Png(1280, 960)
                val left = (1280 - BagScreen.WIDTH * 6) / 2
                for (y in 0 until 960) for (x in 0 until 1280) {
                    val gx = ((x - left) / 6).coerceIn(0, BagScreen.WIDTH - 1).let { if (x < left) 0 else it }
                    png.pixels[y * 1280 + x] = pic[(y / 6) * BagScreen.WIDTH + gx]
                }
                png.write(File(out, "bag_${r.tag}_$n.png"))
            }
        }
    }
}

/** An ARGB picture, read from and written to the plain PNGs the research scripts write (RGB, no filter). */
class Png(val width: Int, val height: Int, val pixels: IntArray = IntArray(width * height)) {
    fun write(file: File) {
        val raw = java.io.ByteArrayOutputStream()
        for (y in 0 until height) {
            raw.write(0)
            for (x in 0 until width) {
                val c = pixels[y * width + x]
                raw.write((c shr 16) and 255); raw.write((c shr 8) and 255); raw.write(c and 255)
            }
        }
        val out = java.io.DataOutputStream(file.outputStream())
        out.write(byteArrayOf(0x89.toByte(), 'P'.code.toByte(), 'N'.code.toByte(), 'G'.code.toByte(), 13, 10, 26, 10))
        fun chunk(type: String, data: ByteArray) {
            out.writeInt(data.size)
            val t = type.toByteArray(Charsets.US_ASCII)
            out.write(t); out.write(data)
            val crc = java.util.zip.CRC32().apply { update(t); update(data) }
            out.writeInt(crc.value.toInt())
        }
        chunk("IHDR", ByteBuffer.allocate(13).putInt(width).putInt(height).put(8).put(2).put(0).put(0).put(0).array())
        val packed = java.io.ByteArrayOutputStream()
        java.util.zip.DeflaterOutputStream(packed).use { it.write(raw.toByteArray()) }
        chunk("IDAT", packed.toByteArray())
        chunk("IEND", ByteArray(0))
        out.close()
    }

    companion object {
        fun read(file: File): Png {
            val d = file.readBytes()
            var i = 8
            var w = 0
            var h = 0
            val idat = java.io.ByteArrayOutputStream()
            fun int(at: Int) = ((d[at].toInt() and 255) shl 24) or ((d[at + 1].toInt() and 255) shl 16) or
                ((d[at + 2].toInt() and 255) shl 8) or (d[at + 3].toInt() and 255)
            while (i < d.size) {
                val n = int(i)
                val type = String(d, i + 4, 4, Charsets.US_ASCII)
                if (type == "IHDR") { w = int(i + 8); h = int(i + 12) }
                if (type == "IDAT") idat.write(d, i + 8, n)
                i += 12 + n
            }
            val rows = java.util.zip.InflaterInputStream(idat.toByteArray().inputStream()).readBytes()
            val img = Png(w, h)
            for (y in 0 until h) for (x in 0 until w) {
                val o = y * (w * 3 + 1) + 1 + x * 3
                img.pixels[y * w + x] = (0xFF shl 24) or ((rows[o].toInt() and 255) shl 16) or
                    ((rows[o + 1].toInt() and 255) shl 8) or (rows[o + 2].toInt() and 255)
            }
            return img
        }
    }
}
