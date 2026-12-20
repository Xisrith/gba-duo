package com.khumam.gbaduo.gen3.bag

import com.khumam.gbaduo.gen3.Gen3Game
import com.khumam.gbaduo.gen3.Reference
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
        return Loaded(game, art, BagReader(release, game.gMain, game.menus!!.paletteFade))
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
            // The item menu over the list: a popup (gen3/popup draws it), the list under it as the player left it;
            // closing keeps what shows.
            val context = snapshot("bag_${r.tag}_context")!!
            assertEquals(true, l.reader.view(context)?.popup)
            assertEquals(BagReader.Phase.POPUP, l.reader.phase(context))
            assertEquals(BagReader.Phase.KEEP, l.reader.phase(snapshot("bag_${r.tag}_closing")!!))
            assertEquals(BagReader.Phase.LIST, l.reader.phase(snapshot("bag_${r.tag}_d3")!!))
            assertEquals(BagReader.Phase.OTHER, l.reader.phase(snapshot("bag_${r.tag}_closed")!!))
            checked++
        }
        assumeTrue("ROMs or captures not here", checked > 0)
    }

    @Test
    fun aPocketSwitchShowsThePocketItGoesToThroughout() {
        var checked = 0
        for (r in releases) {
            val l = load(r) ?: continue
            // Items (scrolled) to the next pocket: early in the switch (the game's index still on Items) and late (the
            // game's index already moved, its switch task still running).
            for (n in listOf("switch_early", "switch_late")) {
                val v = snapshot("bag_${r.tag}_$n")?.let { l.reader.view(it) } ?: continue
                assertEquals("${r.tag} $n", 1, v.pocket)
                assertEquals("${r.tag} $n", 0, v.selected)
                checked++
            }
        }
        assumeTrue("ROMs or captures not here", checked > 0)
    }

    @Test
    fun theFadeIsTheGames() {
        var checked = 0
        for (r in releases) {
            val l = load(r) ?: continue
            val closing = snapshot("bag_${r.tag}_closing") ?: continue
            val d3 = snapshot("bag_${r.tag}_d3") ?: continue
            assertEquals(0, com.khumam.gbaduo.gen3.MenuFade.amount(l.reader.fade(d3)))
            val amount = com.khumam.gbaduo.gen3.MenuFade.amount(l.reader.fade(closing))
            assertTrue("${r.tag} closing: $amount", amount in 1..16)
            checked++
        }
        assumeTrue("ROMs or captures not here", checked > 0)
        val px = intArrayOf(0xFFFFFFFF.toInt(), 0xFF7B7B7B.toInt())
        val out = IntArray(2)
        com.khumam.gbaduo.gen3.MenuFade.apply(px, 16, 0, out)
        Reference.picture("BagScreenRomTest/theFadeIsTheGames/any/amount_16", out, 2, 1)
        assertEquals(0xFF000000.toInt(), out[0])
        com.khumam.gbaduo.gen3.MenuFade.apply(px, 8, 0, out)
        Reference.picture("BagScreenRomTest/theFadeIsTheGames/any/amount_8", out, 2, 1)
        assertEquals(0xFF7B7B7B.toInt(), out[0]) // 31 -> 31 - 15 = 16: half way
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
                return showing.step(l.reader.phase(s), l.reader.onBagScreen(s), cb2 in callbacks)
            }
            if (step("open") != true) continue // drawn as it comes
            assertTrue(showing.showing)
            step("d3")
            assertTrue(showing.showing)
            step("context") // the item menu: the list with the popup over it
            assertTrue(showing.showing)
            step("context_back") // back on the list
            assertTrue(showing.showing)
            step("closing") // fading out: stays
            assertTrue(showing.showing)
            step("closed") // home again (the mirror ends after a few loops): stays meanwhile
            assertTrue(showing.showing)
            if (r.tag == "firered") {
                step("open")
                step("tmcase_menu") // its OPEN menu: a popup over the list
                assertTrue(showing.showing)
                step("tmcase_open") // the TM Case itself: the mirror
                assertFalse(showing.showing)
            }
            checked++
        }
        assumeTrue("ROMs or captures not here", checked > 0)
    }

    /**
     * Rectangles of the game's screen the rebuild draws exactly as the game ({x0, y0, x1, y1, how far left the rebuild
     * has them}): the pocket name and the list's first rows (when the rows shown start where the game's do).
     */
    private val exact = mapOf(
        "firered" to listOf(intArrayOf(0, 0, 80, 26, 0), intArrayOf(84, 16, 170, 96, 0), intArrayOf(196, 16, 232, 96, 24)),
        "emerald" to listOf(intArrayOf(38, 8, 90, 24, 24), intArrayOf(108, 20, 232, 112, 24)),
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
                if (screen.window(v!!).first != v.scroll) continue
                val ours = screen.build(v)
                Reference.picture("BagScreenRomTest/theRebuildMatchesTheGamesPixels/${r.tag}/$name", ours, BagScreen.WIDTH, BagScreen.HEIGHT)
                var bad = 0
                var first = ""
                for (rect in exact.getValue(if (r.tag == "leafgreen") "firered" else r.tag)) {
                    for (y in rect[1] until rect[3]) for (x in rect[0] until rect[2]) {
                        val o = ours[y * BagScreen.WIDTH + x - rect[4]] and 0xFFFFFF
                        val g = frame.pixels[y * frame.width + x] and 0xFFFFFF
                        if (o != g && bad++ == 0) first = "($x, $y) ours %06x game %06x".format(o, g)
                    }
                }
                assertEquals("$name: pixels off the game's own, first at $first", 0, bad)
                checked++
            }
        }
        assumeTrue("ROMs or captures not here", checked > 0)
    }

    @Test
    fun everyDescriptionFits() {
        var checked = 0
        for (r in releases) {
            val l = load(r) ?: continue
            val screen = BagScreen(l.art)
            var most = 0
            var noIcon = 0
            for (item in l.art.items.indices) {
                val (lines, room, withIcon) = screen.descriptionLines(item)
                assertTrue("${r.tag} item $item: $lines lines, room for $room", lines <= room)
                most = maxOf(most, lines)
                if (!withIcon && l.art.items[item].description.isNotEmpty()) noIcon++
            }
            println("${r.tag}: ${l.art.items.size} descriptions, at most $most lines, $noIcon without the icon")
            checked++
        }
        assumeTrue("ROMs not here", checked > 0)
    }

    /** The rows shown follow the game's: its top ones, or those ending at the cursor's row. */
    @Test
    fun theRowsShownKeepTheCursor() {
        val r = releases.first()
        val l = load(r)
        assumeTrue("ROM not here", l != null)
        val screen = BagScreen(l!!.art)
        val rows = List(13) { BagRow(13, 1) }
        for (scroll in 0..8) for (cursor in 0..5) {
            val v = BagView(0, rows, scroll, cursor, 0, false, 0)
            val w = screen.window(v)
            assertEquals(BagScreen.FRLG_ROWS, w.rows)
            assertEquals(v.selected, w.first + w.cursor)
            assertTrue(w.first >= scroll && w.first + w.rows <= scroll + 6)
            assertEquals(scroll, w.first) // FR / LG: the game's own rows
        }
    }

    /** The bottom screen: 6 screen pixels a GBA pixel, centred, the spare column each side its edge colour. */
    private fun mock(pic: IntArray): Png {
        val png = Png(1280, 960)
        val left = (1280 - BagScreen.WIDTH * 6) / 2
        for (y in 0 until 960) for (x in 0 until 1280) {
            val gx = ((x - left) / 6).coerceIn(0, BagScreen.WIDTH - 1).let { if (x < left) 0 else it }
            png.pixels[y * 1280 + x] = pic[(y / 6) * BagScreen.WIDTH + gx]
        }
        return png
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
                val png = mock(Reference.picture("BagScreenRomTest/theBottomScreenMockups/${r.tag}/bag_${r.tag}_$n", screen.build(v), BagScreen.WIDTH, BagScreen.HEIGHT))
                png.write(File(out, "bag_${r.tag}_$n.png"))
            }
            // The Items pocket on the item with the most lines of description.
            val longest = l.art.items.indices.filter { l.art.items[it].description.isNotEmpty() }.maxBy { screen.descriptionLines(it).first }
            val v = BagView(0, listOf(BagRow(longest, 3), BagRow(13, 5), BagRow(22, 3)), 0, 0, 0, false, 0)
            mock(Reference.picture("BagScreenRomTest/theBottomScreenMockups/${r.tag}/longest_description", screen.build(v), BagScreen.WIDTH, BagScreen.HEIGHT))
                .write(File(out, "bag_${r.tag}_longest_description.png"))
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
