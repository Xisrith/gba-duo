package com.khumam.gbaduo.gen3.popup

import com.khumam.gbaduo.gen3.Snapshot
import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * Where the game's window engine lives in one release (pret window.c, bg.c, palette.c), from the pret symbol files of
 * the exact releases; each checked in a headless mGBA against the popups of the Bag and the party (gba-duo-research
 * POPUPS.md, tools/popups: the windows, their tilemap buffers and their frames against the game's own frames).
 */
data class WindowRelease(
    /** gWindows: 32 x {WindowTemplate (bg, left, top, width, height, paletteNum, u16 baseBlock), u8 *tileData}. */
    val windows: Long,
    /** sGpuBgConfigs: 4 x {u16 visible:1 .. priority:2 (bits 4-5) .. charBase:2 (bits 8-9), mapBase:5, ..; 2 bytes}. */
    val bgConfigs: Long,
    /** sGpuBgConfigs2: 4 x 16 bytes, baseTile:10 at +0, the BG's tilemap buffer (EWRAM) at +4. */
    val bgConfigs2: Long,
    /** gPlttBufferUnfaded: the palettes as they are when no fade is under way (the bottom screen fades by itself). */
    val unfaded: Long,
) {
    companion object {
        val FRLG = WindowRelease(windows = 0x020204B4, bgConfigs = 0x030008D0, bgConfigs2 = 0x030008E8, unfaded = 0x020371F8)
        val EMERALD = WindowRelease(windows = 0x02020004, bgConfigs = 0x030008E0, bgConfigs2 = 0x030008F8, unfaded = 0x02037714)

        /** By the game's name in [com.khumam.gbaduo.gen3.Gen3Game.name]; null: no popups drawn (the mirror). */
        fun of(gameName: String): WindowRelease? = when (gameName) {
            "FireRed 1.1", "LeafGreen 1.1" -> FRLG
            "Emerald" -> EMERALD
            else -> null
        }
    }
}

/** One of the game's windows: its template (tiles), its id in gWindows and its pixel buffer (EWRAM). */
data class GameWindow(
    val id: Int,
    val bg: Int,
    val left: Int,
    val top: Int,
    val width: Int,
    val height: Int,
    val palette: Int,
    val baseBlock: Int,
    val data: Long,
)

/** A picture in GBA pixels, ARGB, 0 transparent. */
class Pixels(val width: Int, val height: Int, val argb: IntArray = IntArray(width * height)) {
    operator fun get(x: Int, y: Int) = argb[y * width + x]
}

/**
 * The game's windows as one snapshot has them (render thread, cheap): which are on the screen ([shown]), what the
 * game printed in each ([pixels], [usedWidth]) and the frame it drew around it ([frame]), in the game's colours with
 * no fade (gPlttBufferUnfaded). Every popup of the Bag and the party is one of these: the text, the cursor, the digits
 * and YES / NO are pixels in the window's buffer; the frame is 9 tiles in the window's BG tilemap around it.
 */
class GameWindows(private val release: WindowRelease, snapshot: ByteBuffer) {

    private val b = snapshot.duplicate().order(ByteOrder.LITTLE_ENDIAN)

    private fun u8(a: Long): Int = Snapshot.ramOffset(a).let { if (it < 0) 0 else b.get(it).toInt() and 0xFF }
    private fun u16(a: Long): Int = Snapshot.ramOffset(a).let { if (it < 0 || it + 1 >= b.limit()) 0 else b.getShort(it).toInt() and 0xFFFF }
    private fun u32(a: Long): Long = Snapshot.ramOffset(a).let { if (it < 0 || it + 3 >= b.limit()) 0 else b.getInt(it).toLong() and 0xFFFFFFFFL }

    /** The live windows (a free slot has bg 0xFF), in id order. */
    val all: List<GameWindow> = (0 until MAX_WINDOWS).mapNotNull { i ->
        val a = release.windows + i * WINDOW_SIZE
        val bg = u8(a)
        val w = u8(a + 3)
        val h = u8(a + 4)
        if (bg > 3 || w == 0 || h == 0) null
        else GameWindow(i, bg, u8(a + 1), u8(a + 2), w, h, u8(a + 5), u16(a + 6), u32(a + 8))
    }

    /** The windows on the screen: their BG's tilemap holds the window's first tile at its corner (PutWindowTilemap). */
    val shown: List<GameWindow> = all.filter { w ->
        val map = tilemap(w.bg)
        map != 0L && (u16(map + ((w.top * 32 + w.left) * 2)) and 0x3FF) == ((w.baseBlock + baseTile(w.bg)) and 0x3FF)
    }

    /** The BG's priority (0 in front .. 3 behind). */
    fun priority(bg: Int): Int = (u16(release.bgConfigs + bg * 4) shr 4) and 3

    private fun charBase(bg: Int): Int = (u16(release.bgConfigs + bg * 4) shr 8) and 3
    private fun baseTile(bg: Int): Int = (u32(release.bgConfigs2 + bg * 16) and 0x3FF).toInt()
    private fun tilemap(bg: Int): Long = u32(release.bgConfigs2 + bg * 16 + 4)

    /** A palette colour (0..511) as mGBA shows it, ARGB. */
    fun color(index: Int): Int = rgb(u16(release.unfaded + index * 2))

    /** Colour index (0..15) of the window's pixel ([x], [y]): its buffer is width x height 4bpp tiles, row by row. */
    fun index(w: GameWindow, x: Int, y: Int): Int {
        val tile = (y / 8) * w.width + x / 8
        val v = u8(w.data + tile * 32 + (y % 8) * 4 + (x % 8) / 2)
        return if (x % 2 == 0) v and 0xF else v shr 4
    }

    /** What the game printed in [w], in its colours; colour 0 transparent. */
    fun pixels(w: GameWindow): Pixels {
        val out = Pixels(w.width * 8, w.height * 8)
        val pal = IntArray(16) { if (it == 0) 0 else color(w.palette * 16 + it) }
        for (y in 0 until out.height) for (x in 0 until out.width) out.argb[y * out.width + x] = pal[index(w, x, y)]
        return out
    }

    /** The colour index the window is filled with (the one most of its pixels have). */
    fun fill(w: GameWindow): Int {
        val count = IntArray(16)
        for (y in 0 until w.height * 8) for (x in 0 until w.width * 8) count[index(w, x, y)]++
        return count.indices.maxByOrNull { count[it] } ?: 0
    }

    /** How many of [w]'s pixels the game printed in (not its fill). */
    fun printed(w: GameWindow): Int {
        val fill = fill(w)
        var n = 0
        for (y in 0 until w.height * 8) for (x in 0 until w.width * 8) {
            val i = index(w, x, y)
            if (i != fill && i != 0) n++
        }
        return n
    }

    /**
     * The width that holds what the game printed in [w]: its rightmost printed column plus as much room on the right
     * as the text has on the left (whole pixels). The whole width when nothing is printed.
     */
    fun usedWidth(w: GameWindow): Int {
        val fill = fill(w)
        var first = -1
        var last = -1
        for (x in 0 until w.width * 8) {
            var any = false
            for (y in 0 until w.height * 8) if (index(w, x, y) != fill) { any = true; break }
            if (any) {
                if (first < 0) first = x
                last = x
            }
        }
        if (last < 0) return w.width * 8
        return minOf(w.width * 8, last + 1 + first)
    }

    /**
     * The 9-slice frame the game drew around [w] on its BG (one tile out on every side: corners and edges, from the
     * BG's tilemap buffer, tiles from VRAM): [Frame.TL] .. [Frame.BR]; null where there is none (all four corners
     * empty: a window without a frame).
     */
    fun frame(w: GameWindow): Frame? {
        val map = tilemap(w.bg)
        if (map == 0L || w.left == 0 || w.top == 0) return null
        fun entry(tx: Int, ty: Int): Int = if (tx !in 0 until 32 || ty !in 0 until 32) 0 else u16(map + (ty * 32 + tx) * 2)
        val l = w.left - 1
        val t = w.top - 1
        val r = w.left + w.width
        val bt = w.top + w.height
        val entries = intArrayOf(
            entry(l, t), entry(w.left, t), entry(r, t),
            entry(l, w.top), entry(r, w.top),
            entry(l, bt), entry(w.left, bt), entry(r, bt),
        )
        val tiles = entries.map { tile(w.bg, it) }
        if (listOf(0, 2, 5, 7).all { k -> tiles[k].argb.all { it == 0 } }) return null
        return Frame(tiles)
    }

    /**
     * The frame the game drew around [w] row by row, [side] tiles wide at the left and the right (1: the standard and
     * the player's frames; 2: the message box's dialog frame), one tile above and below: for each of its rows (the
     * window's height + 2), the side tiles and, on the top and bottom rows, the edge tile (the one above / below the
     * window's first column). Null where there is none (its top row empty). A frame whose right end would pass the game's
     * 30-tile screen (Emerald's message box: the game draws its right end one tile in, over the window's last column)
     * takes its left end turned over as its right end, the game's frames being symmetric, so it closes cleanly.
     */
    fun strip(w: GameWindow, side: Int): Strip? {
        val map = tilemap(w.bg)
        if (map == 0L) return null
        fun tileAt(tx: Int, ty: Int): Pixels = tile(w.bg, if (tx !in 0 until 32 || ty !in 0 until 32) 0 else u16(map + (ty * 32 + tx) * 2))
        val rows = (w.top - 1..w.top + w.height).map { ty ->
            Strip.Row(
                left = (0 until side).map { k -> tileAt(w.left - side + k, ty) },
                edge = if (ty == w.top - 1 || ty == w.top + w.height) tileAt(w.left, ty) else null,
                right = (0 until side).map { k ->
                    if (w.left + w.width + side > SCREEN_TILES) turned(tileAt(w.left - 1 - k, ty)) else tileAt(w.left + w.width + k, ty)
                },
            )
        }
        val top = rows.first()
        if ((top.left + top.right + listOfNotNull(top.edge)).all { t -> t.argb.all { it == 0 } }) return null
        return Strip(side, rows)
    }

    /** A tile turned over left to right. */
    private fun turned(t: Pixels): Pixels {
        val out = Pixels(t.width, t.height)
        for (y in 0 until t.height) for (x in 0 until t.width) out.argb[y * t.width + x] = t[t.width - 1 - x, y]
        return out
    }

    /** One 8x8 tile of a tilemap entry (tile, flips, palette) on [bg], from VRAM, colour 0 transparent. */
    fun tile(bg: Int, entry: Int): Pixels {
        val out = Pixels(8, 8)
        val tile = entry and 0x3FF
        val hf = entry and 0x400 != 0
        val vf = entry and 0x800 != 0
        val pal = (entry shr 12) and 0xF
        val base = Snapshot.OFF_VRAM + charBase(bg) * 0x4000 + tile * 32
        for (y in 0 until 8) for (x in 0 until 8) {
            val at = base + y * 4 + x / 2
            if (at >= Snapshot.OFF_PALETTE) continue
            val v = b.get(at).toInt() and 0xFF
            val c = if (x % 2 == 0) v and 0xF else v shr 4
            if (c != 0) out.argb[(if (vf) 7 - y else y) * 8 + if (hf) 7 - x else x] = color(pal * 16 + c)
        }
        return out
    }

    /** The visible sprites (OAM, 4bpp, one-dimensional tiles; affine ones as they are), each as the game shows it. */
    fun sprites(): List<Sprite> {
        val out = ArrayList<Sprite>()
        for (i in 0 until 128) {
            val at = Snapshot.OFF_OAM + i * 8
            val a0 = b.getShort(at).toInt() and 0xFFFF
            val a1 = b.getShort(at + 2).toInt() and 0xFFFF
            val a2 = b.getShort(at + 4).toInt() and 0xFFFF
            val affine = a0 shr 8 and 1 != 0
            if (!affine && a0 shr 9 and 1 != 0) continue // hidden
            if (a0 shr 13 and 1 != 0) continue // 8bpp: not used by these screens
            val shape = a0 shr 14
            val size = a1 shr 14
            if (shape == 3) continue
            val w = SIZES[shape * 4 + size] shr 8
            val h = SIZES[shape * 4 + size] and 0xFF
            var x = a1 and 0x1FF
            var y = a0 and 0xFF
            if (x >= 240) x -= 512
            if (y >= 160) y -= 256
            if (x + w <= 0 || y + h <= 0) continue
            val hf = !affine && a1 shr 12 and 1 != 0
            val vf = !affine && a1 shr 13 and 1 != 0
            val tile = a2 and 0x3FF
            val pal = (a2 shr 12) and 0xF
            val pixels = Pixels(w, h)
            for (py in 0 until h) for (px in 0 until w) {
                val t = tile + (py / 8) * (w / 8) + px / 8
                val a = Snapshot.OFF_VRAM + OBJ_TILES + t * 32 + (py % 8) * 4 + (px % 8) / 2
                if (a >= Snapshot.OFF_PALETTE) continue
                val v = b.get(a).toInt() and 0xFF
                val c = if (px % 2 == 0) v and 0xF else v shr 4
                if (c != 0) pixels.argb[(if (vf) h - 1 - py else py) * w + if (hf) w - 1 - px else px] = color(256 + pal * 16 + c)
            }
            out.add(Sprite(x, y, pixels, (a2 shr 10) and 3))
        }
        return out
    }

    companion object {
        const val MAX_WINDOWS = 32
        /** The game's screen in tiles across. */
        private const val SCREEN_TILES = 30
        private const val WINDOW_SIZE = 12
        private const val OBJ_TILES = 0x10000

        /** OAM sizes by shape * 4 + size: width shl 8 or height. */
        private val SIZES = intArrayOf(
            8 shl 8 or 8, 16 shl 8 or 16, 32 shl 8 or 32, 64 shl 8 or 64,
            16 shl 8 or 8, 32 shl 8 or 8, 32 shl 8 or 16, 64 shl 8 or 32,
            8 shl 8 or 16, 8 shl 8 or 32, 16 shl 8 or 32, 32 shl 8 or 64,
        )

        /** BGR555 to ARGB, as mGBA widens it. */
        fun rgb(c: Int): Int {
            fun e(v: Int) = (v shl 3) or (v shr 2)
            return (0xFF shl 24) or (e(c and 31) shl 16) or (e((c shr 5) and 31) shl 8) or e((c shr 10) and 31)
        }
    }
}

/** A sprite as the game shows it: its corner on the screen, its pixels, its priority. */
class Sprite(val x: Int, val y: Int, val pixels: Pixels, val priority: Int)

/** A frame as the game drew it, row by row: [side] tiles at each end of every row, an edge tile on the top and bottom rows. */
class Strip(val side: Int, val rows: List<Row>) {
    class Row(val left: List<Pixels>, val edge: Pixels?, val right: List<Pixels>)
}

/** A window's frame: 8 tiles, top-left, top, top-right, left, right, bottom-left, bottom, bottom-right. */
class Frame(val tiles: List<Pixels>) {
    companion object {
        const val TL = 0
        const val T = 1
        const val TR = 2
        const val L = 3
        const val R = 4
        const val BL = 5
        const val B = 6
        const val BR = 7
    }
}
