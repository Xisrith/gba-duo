package com.khumam.gbaduo.gen3.bag

import com.khumam.gbaduo.gen3.Gen3Font
import com.khumam.gbaduo.gen3.Gen3UiAddresses
import com.khumam.gbaduo.gen3.Lz77

/** 4bpp tiles (32 bytes each) and 16-colour palettes as BGR555. */
class Tiles(val bytes: ByteArray) {
    /** Colour index 0..15 of pixel ([x], [y]) of tile [tile]; 0 outside the sheet. */
    fun index(tile: Int, x: Int, y: Int): Int {
        val o = tile * 32 + y * 4 + x / 2
        if (o < 0 || o >= bytes.size) return 0
        val b = bytes[o].toInt() and 0xFF
        return if (x and 1 == 0) b and 0xF else b shr 4
    }
}

/** One item as the Bag shows it: its name and description (the game's encoded bytes) and whether it counts. */
class BagItem(val name: List<Int>, val description: List<Int>, val important: Boolean)

/**
 * The Bag's art for one game, read from its ROM once and never again: the background, the bag and arrow sprites, the
 * fonts, the strings and every item's name, description and icon pointers (icons are decoded on first use). Built on
 * the game's thread at load; [icon] may be called from the render thread afterwards (it only caches).
 */
class BagArt private constructor(
    val release: BagRelease,
    private val rom: (Long, Int) -> ByteArray?,
    val bgTiles: Tiles,
    /** 32x32 tilemap entries. */
    val bgMap: IntArray,
    /** The background palettes (male, female), 16 colours each from index 0. */
    val bgPalettes: IntArray,
    val bgPalettesFemale: IntArray,
    val bagMale: Tiles,
    val bagFemale: Tiles,
    val bagPalette: IntArray,
    /** FR / LG: BG palette 15 (the windows' text); Emerald: BG palette 1 of [bgPalettes]. */
    val windowPalette: IntArray,
    val windowPaletteFemale: IntArray,
    val arrows: Tiles,
    val arrowPalette: IntArray,
    val selectIcon: Tiles,
    val fonts: Map<Int, Gen3Font>,
    val items: List<BagItem>,
    val pocketNames: List<List<Int>>,
    val cancelLabel: List<Int>,
    val cancelDescription: List<Int>,
    val times: List<Int>,
    val selector: List<Int>,
    val returnTo: List<Int>,
    val returnToPlaces: List<List<Int>>,
    val tmhmMoves: IntArray,
    val moveNames: List<List<Int>>,
    val tmFormat: List<Int>,
    val hmFormat: List<Int>,
    val hmIcon: Tiles?,
    val ball: Tiles?,
    val ballPalette: IntArray,
    private val iconPointers: LongArray,
) {
    /** An item's icon: 24x24 colour indices and its palette; the return arrow for [itemId] out of range. */
    class Icon(val pixels: IntArray, val palette: IntArray)

    private val icons = HashMap<Int, Icon?>()

    fun icon(itemId: Int): Icon? = synchronized(icons) {
        val id = if (itemId in 1 until release.iconCount - 1) itemId else release.iconCount - 1
        icons.getOrPut(id) {
            val tiles = rom(iconPointers[id * 2], 0x200)?.let { Lz77.decompress(it) }?.let(::Tiles) ?: return@getOrPut null
            val palette = rom(iconPointers[id * 2 + 1], 0x80)?.let { Lz77.decompress(it) }?.let { colors(it, 16) }
                ?: return@getOrPut null
            // 3x3 tiles, row by row.
            Icon(IntArray(24 * 24) { p -> tiles.index((p / 24 / 8) * 3 + (p % 24) / 8, p % 8, (p / 24) % 8) }, palette)
        }
    }

    companion object {
        private fun u32(b: ByteArray, at: Int) = (b[at].toLong() and 0xFF) or ((b[at + 1].toLong() and 0xFF) shl 8) or
            ((b[at + 2].toLong() and 0xFF) shl 16) or ((b[at + 3].toLong() and 0xFF) shl 24)

        private fun colors(b: ByteArray, count: Int) =
            IntArray(count) { if (it * 2 + 1 < b.size) (b[it * 2].toInt() and 0xFF) or ((b[it * 2 + 1].toInt() and 0xFF) shl 8) else 0 }

        /** Reads everything through [rom] (bus address, length); null if any piece is missing or bad. */
        fun load(r: BagRelease, ui: Gen3UiAddresses, rom: (Long, Int) -> ByteArray?): BagArt? {
            fun lz(address: Long, max: Int): ByteArray? = rom(address, max)?.let { Lz77.decompress(it) }
            fun string(address: Long, max: Int = 300): List<Int>? = rom(address, max)?.let { b ->
                val end = b.indexOf(0xFF.toByte()).takeIf { it >= 0 } ?: return null
                b.take(end).map { it.toInt() and 0xFF }
            }
            fun pointers(address: Long, count: Int): List<Long>? = rom(address, count * 4)?.let { b -> List(count) { u32(b, it * 4) } }
            fun fixedString(b: ByteArray, at: Int, size: Int): List<Int> =
                (0 until size).map { b[at + it].toInt() and 0xFF }.takeWhile { it != 0xFF }

            val emerald = r.kind == BagRelease.Kind.EMERALD
            val bgTiles = lz(r.bgTiles, 0x1000)?.let(::Tiles) ?: return null
            val map = lz(r.bgMap, 0x1000)?.takeIf { it.size >= 0x500 }?.let { colors(it, 0x400) } ?: return null
            val paletteCount = if (emerald) 32 else 48
            val bgPal = lz(r.bgPalette, 0x100)?.let { colors(it, paletteCount) } ?: return null
            // FR / LG: the female palette replaces palette 0 only; Emerald: both palettes.
            val bgFemale = lz(r.bgPaletteFemale, 0x100)?.let { f ->
                if (emerald) colors(f, paletteCount) else bgPal.copyOf().also { colors(f, 16).copyInto(it) }
            } ?: return null
            val windowPal = if (emerald) bgPal.copyOfRange(16, 32)
            else rom(r.windowPalette, 32)?.let { colors(it, 16) } ?: return null
            val windowPalFemale = if (emerald) bgFemale.copyOfRange(16, 32) else windowPal
            val heights = rom(ui.fontInfos, ui.fontInfoCount * 12) ?: return null
            val fonts = ui.fonts.associate { f ->
                val glyphs = rom(f.glyphs, f.count * f.glyphBytes) ?: return null
                val widths = rom(f.widths, f.count) ?: return null
                val height = if (f.id < ui.fontInfoCount) heights[f.id * 12 + 5].toInt() and 0xFF else 16
                f.id to Gen3Font(glyphs, widths, f.glyphBytes, height)
            }
            val iconBytes = rom(r.iconTable, r.iconCount * 8) ?: return null
            val itemTable = rom(r.items, (r.iconCount - 1) * ITEM_SIZE) ?: return null
            val itemCount = r.iconCount - 1
            val items = List(itemCount) { i ->
                val at = i * ITEM_SIZE
                if (at + ITEM_SIZE > itemTable.size) return null
                val desc = u32(itemTable, at + 0x14)
                BagItem(
                    name = fixedString(itemTable, at, 14),
                    description = if (desc in 0x08000000L until 0x0A000000L) string(desc) ?: emptyList() else emptyList(),
                    important = itemTable[at + 0x18].toInt() != 0,
                )
            }
            val names = pointers(r.pocketNames, r.pocketCount)?.map { string(it, 32) ?: return null } ?: return null
            return BagArt(
                release = r, rom = rom,
                bgTiles = bgTiles, bgMap = map, bgPalettes = bgPal, bgPalettesFemale = bgFemale,
                bagMale = lz(r.bagMale, 0x1000)?.let(::Tiles) ?: return null,
                bagFemale = lz(r.bagFemale, 0x1000)?.let(::Tiles) ?: return null,
                bagPalette = lz(r.bagPalette, 0x80)?.let { colors(it, 16) } ?: return null,
                windowPalette = windowPal, windowPaletteFemale = windowPalFemale,
                arrows = lz(r.arrowTiles, 0x100)?.let(::Tiles) ?: return null,
                arrowPalette = rom(r.arrowPalette, 32)?.let { colors(it, 16) } ?: return null,
                selectIcon = rom(r.selectIcon, 0xC0)?.let(::Tiles) ?: return null,
                fonts = fonts, items = items, pocketNames = names,
                cancelLabel = string(r.cancelLabel, 32) ?: return null,
                cancelDescription = if (emerald) emptyList() else string(r.cancelDescription, 32) ?: return null,
                times = string(r.times, 16) ?: return null,
                selector = string(r.selector, 8) ?: return null,
                returnTo = if (emerald) string(r.returnTo, 32) ?: return null else emptyList(),
                returnToPlaces = if (emerald) pointers(r.returnToPlaces, RETURN_PLACES)?.map { string(it, 32) ?: return null } ?: return null
                else emptyList(),
                tmhmMoves = if (emerald) rom(r.tmhmMoves, TMHM_COUNT * 2)?.let { colors(it, TMHM_COUNT) } ?: return null else IntArray(0),
                moveNames = if (emerald) rom(r.moveNames, MOVE_COUNT * 13)?.let { b -> List(MOVE_COUNT) { fixedString(b, it * 13, 13) } } ?: return null
                else emptyList(),
                tmFormat = if (emerald) string(r.tmFormat, 32) ?: return null else emptyList(),
                hmFormat = if (emerald) string(r.hmFormat, 32) ?: return null else emptyList(),
                hmIcon = if (emerald) rom(r.hmIcon, 0x80)?.let(::Tiles) ?: return null else null,
                ball = if (emerald) rom(r.ballTiles, 0x80)?.let(::Tiles) ?: return null else null,
                ballPalette = if (emerald) rom(r.ballPalette, 32)?.let { colors(it, 16) } ?: return null else IntArray(16),
                iconPointers = LongArray(r.iconCount * 2) { u32(iconBytes, it * 4) },
            )
        }

        private const val ITEM_SIZE = 0x2C
        private const val RETURN_PLACES = 12
        private const val TMHM_COUNT = 58
        private const val MOVE_COUNT = 355
    }
}
