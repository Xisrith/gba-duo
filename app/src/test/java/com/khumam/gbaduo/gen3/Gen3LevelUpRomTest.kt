package com.khumam.gbaduo.gen3

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * The level-up window against the games themselves: RAM dumps and frames captured in a headless mGBA while a Pokémon
 * levelled up from the research battle states (gba-duo-research/tools/trace.py; "_banner": the Pokémon holding the
 * Exp. Share was not in battle, so its banner slid in too). Needs the player's ROMs and the captures (environment:
 * GEN3_ROMS, GEN3_CAPTURES), skipped where they aren't. With GEN3_MOCKUPS set to a folder it also writes the bottom
 * screen's picture for each page there (1280 x 960).
 */
class Gen3LevelUpRomTest {

    private val roms = File(System.getenv("GEN3_ROMS") ?: "missing")
    private val captures = File(System.getenv("GEN3_CAPTURES") ?: "missing")

    private class Release(val file: String, val code: String, val revision: Int, val tag: String)

    private val releases = listOf(
        Release("Pokemon - FireRed Version (USA, Europe) (Rev 1).gba", "BPRE", 1, "firered"),
        Release("Pokemon - LeafGreen Version (USA, Europe) (Rev 1).gba", "BPGE", 1, "leafgreen"),
        Release("Pokemon - Emerald Version (USA, Europe).gba", "BPEE", 0, "emerald"),
    )

    private fun battle(r: Release): Gen3Battle? {
        val bytes = File(roms, r.file).takeIf { it.isFile }?.readBytes() ?: return null
        val read: (Long, Int) -> ByteArray? = { address, length ->
            val off = (address - 0x08000000L).toInt()
            if (off < 0 || off + length > bytes.size) null else bytes.copyOfRange(off, off + length)
        }
        return Gen3Battle.load(Gen3Game.detect(r.code, r.revision)!!, { a -> read(a, 1)?.get(0)?.toInt()?.and(0xFF) ?: 0 }, read)
    }

    /** A harness RAM dump (IWRAM then EWRAM) as a snapshot slot. */
    private fun snapshot(name: String): ByteBuffer? {
        val dump = File(captures, "$name.ram").takeIf { it.isFile }?.readBytes() ?: return null
        val b = ByteBuffer.allocate(Snapshot.BYTES).order(ByteOrder.LITTLE_ENDIAN)
        b.position(Snapshot.OFF_IWRAM)
        b.put(dump)
        b.position(0)
        return b
    }

    private fun read32(s: ByteBuffer): (Long) -> Long = { a -> Snapshot.ramOffset(a).let { if (it < 0) 0L else s.getInt(it).toLong() and 0xFFFFFFFFL } }

    private fun frame(name: String): Image = Image.read(File(captures, "$name.png"))

    /** An ARGB picture, read from and written to the plain PNGs the research scripts write (RGB, no filter). */
    private class Image(val width: Int, val height: Int, val pixels: IntArray = IntArray(width * height)) {
        fun getRGB(x: Int, y: Int): Int = pixels[y * width + x]
        fun setRGB(x: Int, y: Int, c: Int) { pixels[y * width + x] = c }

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
            val header = java.nio.ByteBuffer.allocate(13).putInt(width).putInt(height).put(8).put(2).put(0).put(0).put(0).array()
            chunk("IHDR", header)
            val packed = java.io.ByteArrayOutputStream()
            java.util.zip.DeflaterOutputStream(packed).use { it.write(raw.toByteArray()) }
            chunk("IDAT", packed.toByteArray())
            chunk("IEND", ByteArray(0))
            out.close()
        }

        companion object {
            fun read(file: File): Image {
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
                val img = Image(w, h)
                for (y in 0 until h) for (x in 0 until w) {
                    val o = y * (w * 3 + 1) + 1 + x * 3
                    img.pixels[y * w + x] = (0xFF shl 24) or ((rows[o].toInt() and 255) shl 16) or
                        ((rows[o + 1].toInt() and 255) shl 8) or (rows[o + 2].toInt() and 255)
                }
                return img
            }
        }
    }

    /** The game's numbers for each capture: page 1 the gains, page 2 the new stats (window order). */
    private val expected = mapOf(
        "firered_pg1" to listOf(2, 1, 0, 2, 2, 1), "firered_pg2" to listOf(22, 12, 9, 14, 14, 10),
        "leafgreen_pg1" to listOf(2, 1, 2, 2, 1, 2), "leafgreen_pg2" to listOf(23, 12, 13, 14, 14, 13),
        "emerald_pg1" to listOf(2, 1, 1, 1, 1, 1), "emerald_pg2" to listOf(21, 12, 10, 14, 11, 10),
    )

    @Test
    fun theLevelUpWindowMatchesTheGame() {
        var checked = 0
        for (r in releases) {
            val battle = battle(r) ?: continue
            val builder = battle.newBandBuilder()!!
            for (banner in listOf("", "_banner")) for (page in 1..2) {
                val name = "lvup_${r.tag}${banner}_pg$page"
                val snap = snapshot(name) ?: continue
                val state = battle.bandState(snap)!!
                assertEquals(name, BattleMode.LEVEL_UP, state.mode)
                assertEquals(name, page, state.levelUpPage)
                expected["${r.tag}_pg$page"]?.let { assertEquals(name, it, state.levelUpStats) }
                // B_WIN_LEVEL_UP_BOX sits at tiles (19, 8) on the game's screen.
                val window = builder.levelUpWindow(state)
                val image = frame(name)
                var bad = 0
                for (y in 0 until window.height) for (x in 0 until window.width) {
                    if ((window.pixels[y * window.width + x] and 0xFFFFFF) != (image.getRGB(152 + x, 64 + y) and 0xFFFFFF)) bad++
                }
                System.getenv("GEN3_MOCKUPS")?.let { dir ->
                    // ours on the left, the game's on the right, 4x
                    val pair = Image(window.width * 8, window.height * 4)
                    for (y in 0 until pair.height) for (x in 0 until window.width * 4) {
                        pair.setRGB(x, y, window.pixels[(y / 4) * window.width + x / 4])
                        pair.setRGB(x + window.width * 4, y, image.getRGB(152 + x / 4, 64 + y / 4))
                    }
                    File(dir, "research").mkdirs()
                    pair.write(File(dir, "research/window_$name.png"))
                }
                assertEquals("$name: pixels off the game's own window", 0, bad)
                assertTrue(battle.levelUpPopup(read32(snap)))
                checked++
            }
        }
        assumeTrue("ROMs or captures not here", checked > 0)
    }

    @Test
    fun theTopHoldsFromTheLevelUpMessage() {
        var checked = 0
        for (r in releases) {
            val battle = battle(r) ?: continue
            for (banner in listOf("", "_banner")) {
                val snap = snapshot("lvup_${r.tag}${banner}_message") ?: continue
                // "X grew to LV. n!" waiting for A: the top already holds, the bottom still shows the message.
                assertTrue(battle.levelUpPopup(read32(snap)))
                assertEquals(BattleMode.MESSAGE, battle.mode(snap))
                checked++
            }
        }
        assumeTrue("ROMs or captures not here", checked > 0)
    }

    @Test
    fun noHoldInAnOrdinaryBattle() {
        val battle = battle(releases[0])
        val dump = File(captures, "lvup_firered_pg1.ram")
        assumeTrue("ROM or captures not here", battle != null && dump.isFile)
        val snap = snapshot("lvup_firered_pg1")!!
        val game = battle!!.game
        snap.putInt(Snapshot.ramOffset(game.levelUp!!.scriptInstr), (game.levelUp!!.drawBox + 1).toInt())
        assertFalse(battle.levelUpPopup(read32(snap)))
        assertEquals(BattleMode.MESSAGE, battle.mode(snap))
    }

    @Test
    fun theBottomScreenMockups() {
        val out = System.getenv("GEN3_MOCKUPS")?.let(::File)
        assumeTrue("no mockup folder", out != null)
        out!!.mkdirs()
        for (r in releases) {
            val battle = battle(r) ?: continue
            val builder = battle.newBandBuilder()!!
            for (page in 1..2) {
                val snap = snapshot("lvup_${r.tag}_pg$page") ?: continue
                val state = battle.bandState(snap)!!
                Mockup(builder, battle.game.windows).draw(state, 1280, 960).write(File(out, "bottom_${r.tag}_pg$page.png"))
            }
            snapshot("lvup_${r.tag}_message")?.let { snap ->
                val state = battle.bandState(snap)!!
                val commands = BandState(BattleMode.ACTION, state.frameType, text = emptyList())
                Mockup(builder, battle.game.windows).draw(state, 1280, 960, commands).write(File(out, "bottom_${r.tag}_message.png"))
            }
        }
    }

    /** Gen3BattleSurface's drawing (drawState, drawWindow, drawOwnContent) on a plain image, for the mockups. */
    private class Mockup(val builder: BattleBandBuilder, val windows: BattleWindows) {
        lateinit var img: Image

        fun draw(state: BandState, w: Int, h: Int, commands: BandState? = null): Image {
            img = Image(w, h)
            fill(0, 0, w, h, builder.backdrop)
            val band = builder.build(state).copyOf()
            val frameBand = builder.build(BandState(BattleMode.ACTION, state.frameType)).copyOf()
            val menuBand = commands?.let { builder.build(it).copyOf() }
            for (d in Gen3BattleLayout.layout(state.mode, windows, w, h)) {
                when {
                    d.content == WindowContent.LEVEL_UP -> window(frameBand, d, state)
                    !d.dimmedCopy -> window(band, d, state)
                    menuBand != null -> {
                        window(menuBand, d, state)
                        val b = builder.backdrop
                        for (y in d.top until d.bottom) for (x in d.left until d.right) {
                            val c = img.getRGB(x, y)
                            fun mix(s: Int) = (((c shr s) and 255) * (255 - 150) + ((b shr s) and 255) * 150) / 255
                            img.setRGB(x, y, (0xFF shl 24) or (mix(16) shl 16) or (mix(8) shl 8) or mix(0))
                        }
                    }
                }
            }
            return img
        }

        private fun fill(l: Int, t: Int, r: Int, b: Int, c: Int) {
            for (y in t until b) for (x in l until r) img.setRGB(x, y, c)
        }

        private fun blit(src: IntArray, sw: Int, sl: Int, st: Int, sr: Int, sb: Int, dl: Int, dt: Int, dr: Int, db: Int, mirror: Boolean = false) {
            if (sr <= sl || sb <= st || dr <= dl || db <= dt) return
            for (y in dt until db) for (x in dl until dr) {
                var sx = sl + (x - dl) * (sr - sl) / (dr - dl)
                if (mirror) sx = sr - 1 - (sx - sl)
                val sy = st + (y - dt) * (sb - st) / (db - dt)
                img.setRGB(x, y, src[sy * sw + sx])
            }
        }

        private fun window(b: IntArray, d: WindowDraw, state: BandState) {
            val w = d.source
            val fs = d.frameScale
            val bx = w.borderX * fs
            val bt = w.borderTop * fs
            val bb = w.borderBottom * fs
            val rows = BandWindow.BAND_ROWS
            val l = w.left
            val r = w.right
            val sw = BattleBandBuilder.WIDTH
            val edgeX = (w.interiorLeft + w.interiorRight) / 2
            val edgeY = rows / 2
            blit(b, sw, l, 0, l + w.borderX, w.borderTop, d.left, d.top, d.left + bx, d.top + bt)
            blit(b, sw, l, edgeY, l + w.borderX, edgeY + 1, d.left, d.top + bt, d.left + bx, d.bottom - bb)
            blit(b, sw, l, rows - w.borderBottom, l + w.borderX, rows, d.left, d.bottom - bb, d.left + bx, d.bottom)
            val rx = if (w.mirrorRight) l else r - w.borderX
            blit(b, sw, rx, 0, rx + w.borderX, w.borderTop, d.right - bx, d.top, d.right, d.top + bt, w.mirrorRight)
            blit(b, sw, rx, edgeY, rx + w.borderX, edgeY + 1, d.right - bx, d.top + bt, d.right, d.bottom - bb, w.mirrorRight)
            blit(b, sw, rx, rows - w.borderBottom, rx + w.borderX, rows, d.right - bx, d.bottom - bb, d.right, d.bottom, w.mirrorRight)
            blit(b, sw, edgeX, 0, edgeX + 1, w.borderTop, d.left + bx, d.top, d.right - bx, d.top + bt)
            blit(b, sw, edgeX, rows - w.borderBottom, edgeX + 1, rows, d.left + bx, d.bottom - bb, d.right - bx, d.bottom)
            val il = d.left + bx
            val it = d.top + bt
            val ir = d.right - bx
            val ib = d.bottom - bb
            fill(il, it, ir, ib, b[(w.interiorTop + 1) * sw + edgeX])
            val iw = ir - il
            val ih = ib - it
            val (scale, block) = when (d.content) {
                WindowContent.TOP_TEXT -> d.contentScale to builder.topText(state, iw / d.contentScale, ih / d.contentScale)
                WindowContent.LEVEL_UP -> {
                    val (nw, nh) = builder.levelUpSize()
                    val s = minOf(8, iw / nw, ih / nh).coerceAtLeast(1)
                    s to builder.levelUpPanel(state, iw / s, ih / s)
                }
                WindowContent.BAND -> {
                    // the command menu's own text, scaled whole (Gen3BattleSurface trims a 2-pixel rim)
                    val sl = w.interiorLeft + 2
                    val st = w.interiorTop + 2
                    val sr = w.interiorRight - 2
                    val sb = w.interiorBottom - 2
                    val cw = (sr - sl) * d.contentScale
                    val ch = (sb - st) * d.contentScale
                    val cx = il + 2 * d.contentScale
                    val cy = it + (ih - ch) / 2
                    blit(b, sw, sl, st, sr, sb, cx, cy, minOf(cx + cw, ir), cy + ch)
                    return
                }
                WindowContent.MOVES -> return
            }
            val x = il + (iw - block.width * scale) / 2
            val y = it + (ih - block.height * scale) / 2
            blit(block.pixels, block.width, 0, 0, block.width, block.height, x, y, x + block.width * scale, y + block.height * scale)
        }
    }
}
