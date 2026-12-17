package com.khumam.gbaduo.gen3.party

import com.khumam.gbaduo.gen3.Gen3Assets
import com.khumam.gbaduo.gen3.Gen3Font
import com.khumam.gbaduo.gen3.Gen3UiAddresses
import com.khumam.gbaduo.gen3.Lz77

/**
 * The party menu's art for one game, read from its ROM (see [PartyRelease]): the background and slot box tiles with
 * their palettes, the Poké Ball, status, held item marks, the strings, the layout tables, and the Pokémon icons (read
 * the first time each species shows, then kept). Fonts and window frames come from the battle UI's [Gen3Assets].
 * Thread-confined to the render thread (the icon cache), immutable otherwise.
 */
class PartyArt private constructor(
    val release: PartyRelease,
    private val rom: (Long, Int) -> ByteArray?,
    val assets: Gen3Assets,
    /** 4bpp tiles of gPartyMenuBg_Gfx (32 bytes each). */
    val bgTiles: ByteArray,
    /** The 11 background palettes as BGR555 (the game's palBuffer: what the slot box colours are picked from). */
    val bgPalette: IntArray,
    /** The background's 32x32 map (BG entries). */
    val bgMap: IntArray,
    val slotMain: IntArray,
    val slotMainNoHp: IntArray,
    val slotWide: IntArray,
    val slotWideNoHp: IntArray,
    val slotWideEmpty: IntArray,
    val cancelMap: IntArray,
    val pokeball: ByteArray,
    val pokeballPalette: IntArray,
    val status: ByteArray,
    val statusPalette: IntArray,
    val heldItem: ByteArray,
    val heldItemPalette: IntArray,
    /** sPartyBoxInfoRects' dimensions: [0] the left column, [1] the right (x, y, w, h of name, level, gender, HP, max HP, bar). */
    val infoRects: List<IntArray>,
    /** sPartyMenuSpriteCoords for the single layout: per slot icon x y, item x y, status x y, ball x y. */
    val spriteCoords: List<IntArray>,
    val eggNickname: List<Int>,
    val levelText: List<Int>,
    val slashText: List<Int>,
    val maleText: List<Int>,
    val femaleText: List<Int>,
    val cancelText: List<Int>,
    /** The party menu's messages by PARTY_MSG_* id. */
    val actionStrings: List<List<Int>>,
    /** The message box: frame tiles (9, 4bpp; null for the player's own frame, from [assets]) and the text palette. */
    val stdFrame: ByteArray?,
    val messagePalette: IntArray,
    val smallFont: Gen3Font,
    val normalFont: Gen3Font,
    val smallSpacing: Int,
    val normalSpacing: Int,
    /** FONT_NORMAL's own colours (fg, bg, shadow): what the message prints in. */
    val normalColors: IntArray,
) {
    private val icons = HashMap<Int, Pair<ByteArray, IntArray>?>()
    private val speciesBytes = HashMap<Int, Pair<List<Int>, Int>>()

    /** A species' icon (2 frames of 32x32, 4bpp) and its palette (BGR555); null if the ROM doesn't have it. */
    fun icon(iconSpecies: Int): Pair<ByteArray, IntArray>? = icons.getOrPut(iconSpecies) {
        val pointer = rom(release.iconTable + iconSpecies * 4L, 4)?.let { u32(it, 0) } ?: return@getOrPut null
        val tiles = rom(pointer, ICON_BYTES) ?: return@getOrPut null
        val index = rom(release.iconPaletteIndices + iconSpecies, 1)?.get(0)?.toInt()?.and(0xFF) ?: return@getOrPut null
        val palPointer = rom(release.iconPaletteTable + index * 8L, 4)?.let { u32(it, 0) } ?: return@getOrPut null
        val palette = rom(palPointer, 32)?.let { colors(it, 16) } ?: return@getOrPut null
        tiles to palette
    }

    /** A species' name (the game's bytes) and its gender ratio (0 male only, 254 female only, 255 genderless). */
    fun species(id: Int): Pair<List<Int>, Int> = speciesBytes.getOrPut(id) {
        val name = rom(release.speciesNames + id * 11L, 11)?.takeWhile { it != 0xFF.toByte() }?.map { it.toInt() and 0xFF } ?: emptyList()
        val ratio = rom(release.speciesInfo + id * 28L + 0x10, 1)?.get(0)?.toInt()?.and(0xFF) ?: 255
        name to ratio
    }

    /** Reads an AnimCmd's image value (the frame) from the ROM: anim table [anims], animation [num], command [cmd]. */
    fun animFrame(anims: Long, num: Int, cmd: Int): Int {
        val table = rom(anims + num * 4L, 4)?.let { u32(it, 0) } ?: return 0
        val word = rom(table + cmd * 4L, 4) ?: return 0
        val value = ((word[0].toInt() and 0xFF) or ((word[1].toInt() and 0xFF) shl 8)).toShort().toInt()
        return if (value < 0) 0 else value
    }

    companion object {
        private const val ICON_BYTES = 0x400

        fun u32(b: ByteArray, at: Int): Long = (b[at].toLong() and 0xFF) or ((b[at + 1].toLong() and 0xFF) shl 8) or
            ((b[at + 2].toLong() and 0xFF) shl 16) or ((b[at + 3].toLong() and 0xFF) shl 24)

        fun colors(b: ByteArray, count: Int) = IntArray(count) { (b[it * 2].toInt() and 0xFF) or ((b[it * 2 + 1].toInt() and 0xFF) shl 8) }

        /** Loads everything but the icons through [rom] (bus address, length); null if any piece is missing or bad. */
        fun load(release: PartyRelease, ui: Gen3UiAddresses, assets: Gen3Assets, rom: (Long, Int) -> ByteArray?): PartyArt? {
            fun lz(address: Long, maxPacked: Int): ByteArray? = rom(address, maxPacked)?.let { Lz77.decompress(it) }
            fun bytes(address: Long, n: Int): IntArray? = rom(address, n)?.let { b -> IntArray(n) { b[it].toInt() and 0xFF } }
            fun string(address: Long, max: Int = 64): List<Int>? = rom(address, max)?.let { b ->
                val end = b.indexOf(0xFF.toByte()).takeIf { it >= 0 } ?: return null
                b.take(end).map { it.toInt() and 0xFF }
            }

            val bgTiles = lz(release.bgGfx, 0x400) ?: return null
            val bgPalette = lz(release.bgPal, 0x200)?.takeIf { it.size >= 11 * 32 }?.let { colors(it, 11 * 16) } ?: return null
            val bgMap = lz(release.bgTilemap, 0x400)?.takeIf { it.size >= 0x800 }?.let { colors(it, 0x400) } ?: return null
            val pokeball = lz(release.pokeballGfx, 0x400)?.takeIf { it.size >= 0x400 } ?: return null
            val pokeballPal = lz(release.pokeballPal, 0x40)?.let { colors(it, 16) } ?: return null
            val status = lz(release.statusGfx, 0x400)?.takeIf { it.size >= 0x380 } ?: return null
            val statusPal = lz(release.statusPal, 0x40)?.let { colors(it, 16) } ?: return null
            val held = rom(release.heldItemGfx, 0x40) ?: return null
            val heldPal = rom(release.heldItemPal, 0x20)?.let { colors(it, 16) } ?: return null
            val cancel = rom(release.cancelTilemap, 28)?.let { colors(it, 14) } ?: return null
            val rects = bytes(release.infoRects, 64) ?: return null
            val coords = bytes(release.spriteCoords, 6 * 8) ?: return null // PARTY_LAYOUT_SINGLE comes first
            val actions = rom(release.actionStrings, 27 * 4)?.let { p ->
                List(27) { i -> string(u32(p, i * 4), 128) ?: emptyList<Int>() }
            } ?: return null
            val infos = rom(ui.fontInfos, ui.fontInfoCount * 12) ?: return null
            fun spacing(font: Int) = if (release.letterSpacing && font < ui.fontInfoCount) infos[font * 12 + 6].toInt() and 0xFF else 0
            val normal = assets.normalFont
            val colorsByte8 = infos[normal * 12 + 8].toInt() and 0xFF
            val colorsByte9 = infos[normal * 12 + 9].toInt() and 0xFF
            return PartyArt(
                release = release, rom = rom, assets = assets,
                bgTiles = bgTiles, bgPalette = bgPalette, bgMap = bgMap,
                slotMain = bytes(release.slotMain, 70) ?: return null,
                slotMainNoHp = bytes(release.slotMainNoHp, 70) ?: return null,
                slotWide = bytes(release.slotWide, 54) ?: return null,
                slotWideNoHp = bytes(release.slotWideNoHp, 54) ?: return null,
                slotWideEmpty = bytes(release.slotWideEmpty, 54) ?: return null,
                cancelMap = cancel,
                pokeball = pokeball, pokeballPalette = pokeballPal,
                status = status, statusPalette = statusPal,
                heldItem = held, heldItemPalette = heldPal,
                infoRects = listOf(rects.copyOfRange(4, 32), rects.copyOfRange(36, 64)),
                spriteCoords = List(6) { coords.copyOfRange(it * 8, it * 8 + 8) },
                eggNickname = string(release.eggNickname) ?: return null,
                levelText = string(release.levelText) ?: return null,
                slashText = string(release.slashText) ?: return null,
                maleText = string(release.maleText) ?: return null,
                femaleText = string(release.femaleText) ?: return null,
                cancelText = string(release.cancelText) ?: return null,
                actionStrings = actions,
                stdFrame = release.stdFrameGfx?.let { rom(it, 0x120) ?: return null },
                messagePalette = rom(release.messagePalette, 32)?.let { colors(it, 16) } ?: return null,
                smallFont = assets.fonts[0] ?: return null,
                normalFont = assets.fonts[normal] ?: return null,
                smallSpacing = spacing(0),
                normalSpacing = spacing(normal),
                normalColors = intArrayOf(colorsByte8 shr 4, colorsByte9 and 0xF, colorsByte9 shr 4),
            )
        }
    }
}
