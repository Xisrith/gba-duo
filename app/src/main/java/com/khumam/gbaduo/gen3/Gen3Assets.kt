package com.khumam.gbaduo.gen3

/** A font in the ROM: [glyphBytes] per glyph (64 = 16x16, 32 = 8x16), 2 bits a pixel; one width byte per glyph. */
data class FontAddress(val id: Int, val glyphs: Long, val widths: Long, val glyphBytes: Int, val count: Int = 0x200)

/**
 * Where the battle UI's art lives in one ROM release (pret's symbol files for that exact release, each checked by
 * rebuilding the game's battle windows and comparing them with its own frames in a headless mGBA: identical pixels).
 */
data class Gen3UiAddresses(
    /** gBattleInterface_Textbox_Gfx / _Pal / _Tilemap (LZ77): the battle text box's tiles, 2 palettes, 32x64 map. */
    val textboxTiles: Long,
    val textboxPalette: Long,
    val textboxTilemap: Long,
    /** sStandardBattleWindowTemplates (8 bytes each) and sTextOnWindowsInfo_Normal (12 bytes each). */
    val windowTemplates: Long,
    val windowTexts: Long,
    /** gFontInfos: 12 bytes each, maxLetterHeight at +5. */
    val fontInfos: Long,
    val fontInfoCount: Int,
    val fonts: List<FontAddress>,
    val battleMenuText: Long,
    val ppText: Long,
    val typeText: Long,
    val dynamicColorsText: Long,
    /** gTypeNames: 7 bytes each. */
    val typeNames: Long,
    /** gPPTextPalette: the PP colours by how much is left (4 states x 2 colours). */
    val ppPalette: Long,
    /** The player's window frames (Options > FRAME): {tiles (9 of them), palette} pointers, [userFrameCount] of them. */
    val userFrames: Long,
    val userFrameCount: Int,
    /** gBattleWindowTextPalette (LZ77) for palette 5; null where the game sets it in code (FR/LG: battle_bg.c). */
    val windowTextPalette: Long?,
    /** sTextPrinters (RAM, 0x24 bytes each, indexed by window): the message's printing progress. */
    val textPrinters: Long,
    /** gSaveBlock2Ptr (RAM): the options, with the window frame type, at +0x14. */
    val saveBlock2Ptr: Long,
    /** The window the move's type is printed in (B_WIN_MOVE_TYPE: 8 in FR/LG, 10 in Emerald). */
    val typeWindow: Int,
    /**
     * The level-up window's stat names (FR / LG sLevelUpWindowStatNames, Emerald sLvlUpStatStrings: six pointers in the
     * window's order, MAX. HP .. SPEED) and its plus and minus signs.
     */
    val levelUpStatNames: Long,
    val levelUpPlus: Long,
    val levelUpMinus: Long,
    /** FONT_NORMAL's id: what the level-up window prints in (FR / LG 2, Emerald 1). */
    val normalFont: Int,
    /** FR / LG print a gain as " n" from 12 after the sign (6 for two digits), Emerald as "n" from 18 (12). */
    val levelUpGainSpaced: Boolean,
    /**
     * The battle buttons' art: the party menu's slot boxes (gPartyMenuBg_Gfx / _Pal, LZ77, and sSlotTilemap_WideNoHP,
     * 18x3 tile numbers) and the summary screen's type icons (gMenuInfoElements_Gfx, a 128-pixel-wide sheet of 4bpp
     * tiles; gMenuInfoElements2_Pal; sMenuInfoIcons: width, height and first tile per icon, a type's at type + 1).
     */
    val partyBgTiles: Long,
    val partyBgPalette: Long,
    val slotWideNoHp: Long,
    val menuInfoTiles: Long,
    val menuInfoPalette: Long,
    val menuInfoIcons: Long,
) {
    companion object {
        private fun frlg(fontsAt: Long, menu: Long, typeNames: Long, frames: Long, templates: Long, texts: Long, fontInfos: Long,
                         statNames: Long, plus: Long, partyBg: Long, slots: Long, menuInfo: Long, menuInfoIcons: Long) =
            Gen3UiAddresses(
                textboxTiles = 0x08D00000, textboxPalette = 0x08D004D8, textboxTilemap = 0x08D0051C,
                windowTemplates = templates, windowTexts = texts, fontInfos = fontInfos, fontInfoCount = 8,
                fonts = listOf(
                    FontAddress(0, fontsAt, fontsAt + 0x4000, glyphBytes = 32),            // small
                    FontAddress(1, fontsAt + 0x8200, fontsAt + 0x10200, glyphBytes = 64),  // normal (copy 1)
                    FontAddress(2, fontsAt + 0x14400, fontsAt + 0x1C400, glyphBytes = 64), // normal
                ),
                battleMenuText = menu, ppText = menu + 0x41, typeText = menu + 0x45, dynamicColorsText = menu + 0x4B,
                typeNames = typeNames, ppPalette = 0x08D2FBB4, userFrames = frames, userFrameCount = 10,
                windowTextPalette = null, textPrinters = 0x02020034, saveBlock2Ptr = 0x0300500C, typeWindow = 8,
                levelUpStatNames = statNames, levelUpPlus = plus, levelUpMinus = plus + 9, normalFont = 2, levelUpGainSpaced = true,
                partyBgTiles = partyBg, partyBgPalette = partyBg + 0x2C8, slotWideNoHp = slots,
                menuInfoTiles = menuInfo, menuInfoPalette = menuInfo - 0x20, menuInfoIcons = menuInfoIcons,
            )

        val FIRERED_11 = frlg(0x081EAF70, menu = 0x083FE795, typeNames = 0x0824F210, frames = 0x08471EEC,
            templates = 0x082483A0, texts = 0x083FEBD4, fontInfos = 0x0841F4B4,
            statNames = 0x08459BA8, plus = 0x0841B34C,
            partyBg = 0x08E82700, slots = 0x0845A2A2, menuInfo = 0x08E95DDC, menuInfoIcons = 0x08452CF4)
        val LEAFGREEN_11 = frlg(0x081EAF4C, menu = 0x083FE5D1, typeNames = 0x0824F1EC, frames = 0x084717D8,
            templates = 0x0824837C, texts = 0x083FEA10, fontInfos = 0x0841F2F0,
            statNames = 0x084595D8, plus = 0x0841B188,
            partyBg = 0x08E82780, slots = 0x08459CD2, menuInfo = 0x08E95E5C, menuInfoIcons = 0x08452724)

        val EMERALD = Gen3UiAddresses(
            textboxTiles = 0x08C00000, textboxPalette = 0x08C004E0, textboxTilemap = 0x08C00524,
            windowTemplates = 0x0831AA18, windowTexts = 0x085CD42C, fontInfos = 0x082EA590, fontInfoCount = 10,
            fonts = listOf(
                FontAddress(0, 0x08633CE4, 0x0863BCE4, glyphBytes = 64), // small
                FontAddress(1, 0x0864C2E4, 0x086542E4, glyphBytes = 64), // normal
                FontAddress(7, 0x0863BEE4, 0x08643EE4, glyphBytes = 64), // narrow
            ),
            battleMenuText = 0x085CCA3A, ppText = 0x085CCA6F, typeText = 0x085CCA73, dynamicColorsText = 0x085CCA8A,
            typeNames = 0x0831AE38, ppPalette = 0x08D85620, userFrames = 0x0851021C, userFrameCount = 20,
            windowTextPalette = 0x08D85600, textPrinters = 0x020201B0, saveBlock2Ptr = 0x03005D90, typeWindow = 10,
            levelUpStatNames = 0x08625B54, levelUpPlus = 0x085EEA73, levelUpMinus = 0x085EEA76, normalFont = 1,
            levelUpGainSpaced = false,
            partyBgTiles = 0x08D967EC, partyBgPalette = 0x08D96AB4, slotWideNoHp = 0x08615A4A,
            menuInfoTiles = 0x08DC4378, menuInfoPalette = 0x08DC4338, menuInfoIcons = 0x0860F0D4,
        )
    }
}

data class WindowTemplate(val left: Int, val top: Int, val width: Int, val height: Int, val palette: Int)

data class WindowText(
    val fill: Int, val font: Int, val x: Int, val y: Int, val letterSpacing: Int, val lineSpacing: Int,
    val fg: Int, val bg: Int, val shadow: Int,
)

class Gen3Font(val glyphs: ByteArray, val widths: ByteArray, val glyphBytes: Int, val height: Int) {
    fun width(glyph: Int): Int = if (glyph in widths.indices) widths[glyph].toInt() and 0xFF else 0

    /** 0 empty, 1 the letter, 2 its shadow, 3 the glyph's background; [x] 0..15, [y] 0..15. */
    fun pixel(glyph: Int, x: Int, y: Int): Int {
        val base = glyph * glyphBytes
        val tile = if (glyphBytes == 32) (y / 8) else (y / 8) * 2 + (x / 8)
        if (glyphBytes == 32 && x >= 8) return 0
        val row = base + tile * 16 + (y % 8) * 2
        if (row + 1 >= glyphs.size) return 0
        val word = ((glyphs[row].toInt() and 0xFF) or ((glyphs[row + 1].toInt() and 0xFF) shl 8))
        val half = if (x % 8 < 4) word shr 8 else word and 0xFF
        return (half shr (6 - 2 * (x % 4))) and 3
    }
}

/**
 * The battle UI's art for one game, read from its ROM once at game start and never again: the text box's tiles,
 * palettes and map, the window layouts and text styles, the fonts, the menu strings, type names, PP colours and every
 * window frame the Options menu offers. Immutable, so the bottom screen can build its pictures from it on any thread.
 */
class Gen3Assets private constructor(
    val tiles: ByteArray,
    val textboxPalette: IntArray,
    val tilemap: IntArray,
    val templates: List<WindowTemplate>,
    val texts: List<WindowText>,
    val fonts: Map<Int, Gen3Font>,
    val battleMenu: List<Int>,
    val ppLabel: List<Int>,
    val typeLabel: List<Int>,
    val dynamicColors: List<Int>,
    val typeNames: List<List<Int>>,
    val ppPalette: IntArray,
    val frameTiles: List<ByteArray>,
    val framePalettes: List<IntArray>,
    val windowTextPalette: IntArray,
    val typeWindow: Int,
    /** The level-up window's six stat names in its order (MAX. HP, ATTACK, DEFENSE, SP. ATK, SP. DEF, SPEED), its signs. */
    val levelUpStatNames: List<List<Int>>,
    val levelUpPlus: List<Int>,
    val levelUpMinus: List<Int>,
    val normalFont: Int,
    val levelUpGainSpaced: Boolean,
    /** The party menu's background tiles (4bpp) and its 11 palettes (BGR555): the slot boxes' art and colours. */
    val partyBgTiles: ByteArray,
    val partyBgPalette: IntArray,
    /** The wide slot box without an HP bar: 18 x 3 tile numbers into [partyBgTiles]. */
    val slotWideNoHp: IntArray,
    /** The summary screen's icon sheet (4bpp tiles, 16 a row), its palette, and each icon's width, height and first tile. */
    val menuInfoTiles: ByteArray,
    val menuInfoPalette: IntArray,
    val menuInfoIcons: List<IntArray>,
) {
    companion object {
        private const val TEXTBOX_TILE_BYTES = 0x2000
        private const val FRAME_TILE_BYTES = 0x120
        private const val WINDOWS = 24
        private const val PARTY_PALETTES = 11
        private const val SLOT_TILES = 18 * 3
        private const val MENU_INFO_BYTES = 0x2000
        /** sMenuInfoIcons' first 24 entries: a ball, the 18 types, TYPE, POWER, ACCURACY, PP, EFFECT (FR, LG, Emerald alike). */
        private const val MENU_INFO_ICONS = 24

        /** Reads everything from the ROM through [rom] (bus address, length); null if any piece is missing or bad. */
        fun load(a: Gen3UiAddresses, rom: (Long, Int) -> ByteArray?): Gen3Assets? {
            fun lz(address: Long, maxPacked: Int): ByteArray? = rom(address, maxPacked)?.let { Lz77.decompress(it) }
            fun u32(b: ByteArray, at: Int) = (b[at].toLong() and 0xFF) or ((b[at + 1].toLong() and 0xFF) shl 8) or
                ((b[at + 2].toLong() and 0xFF) shl 16) or ((b[at + 3].toLong() and 0xFF) shl 24)
            fun colors(b: ByteArray, count: Int) = IntArray(count) { (b[it * 2].toInt() and 0xFF) or ((b[it * 2 + 1].toInt() and 0xFF) shl 8) }
            fun string(address: Long, max: Int = 64): List<Int>? = rom(address, max)?.let { b ->
                val end = b.indexOf(0xFF.toByte()).takeIf { it >= 0 } ?: return null
                b.take(end).map { it.toInt() and 0xFF }
            }

            val tiles = lz(a.textboxTiles, 0x1000)?.takeIf { it.size >= TEXTBOX_TILE_BYTES } ?: return null
            val palette = lz(a.textboxPalette, 0x100)?.takeIf { it.size >= 0x40 }?.let { colors(it, 32) } ?: return null
            val map = lz(a.textboxTilemap, 0x1400)?.takeIf { it.size >= 0x1000 }?.let { colors(it, 0x800) } ?: return null
            val templates = rom(a.windowTemplates, WINDOWS * 8)?.let { b ->
                List(WINDOWS) { i -> WindowTemplate(b[i * 8 + 1].toInt() and 0xFF, b[i * 8 + 2].toInt() and 0xFF,
                    b[i * 8 + 3].toInt() and 0xFF, b[i * 8 + 4].toInt() and 0xFF, b[i * 8 + 5].toInt() and 0xFF) }
            } ?: return null
            val texts = rom(a.windowTexts, WINDOWS * 12)?.let { b ->
                List(WINDOWS) { i ->
                    val e = i * 12
                    fun u(k: Int) = b[e + k].toInt() and 0xFF
                    WindowText(u(0), u(1), u(2), u(3), u(4), u(5), u(7), u(8), u(9))
                }
            } ?: return null
            val heights = rom(a.fontInfos, a.fontInfoCount * 12) ?: return null
            val fonts = a.fonts.associate { f ->
                val glyphs = rom(f.glyphs, f.count * f.glyphBytes) ?: return null
                val widths = rom(f.widths, f.count) ?: return null
                val height = if (f.id < a.fontInfoCount) heights[f.id * 12 + 5].toInt() and 0xFF else 16
                f.id to Gen3Font(glyphs, widths, f.glyphBytes, height)
            }
            val frames = rom(a.userFrames, a.userFrameCount * 8) ?: return null
            val frameTiles = List(a.userFrameCount) { rom(u32(frames, it * 8), FRAME_TILE_BYTES) ?: return null }
            val framePalettes = List(a.userFrameCount) { rom(u32(frames, it * 8 + 4), 32)?.let { p -> colors(p, 16) } ?: return null }
            val windowTextPalette = a.windowTextPalette?.let { lz(it, 0x80)?.let { p -> colors(p, 16) } ?: return null }
                ?: IntArray(16).also {
                    // FR/LG's battle_bg.c sets these four in code: RGB(9,9,9), RGB(9,9,9), RGB(31,31,31), RGB(26,26,25).
                    it[12] = 0x2529; it[13] = 0x2529; it[14] = 0x7FFF; it[15] = 0x675A
                }
            return Gen3Assets(
                tiles = tiles,
                textboxPalette = palette,
                tilemap = map,
                templates = templates,
                texts = texts,
                fonts = fonts,
                battleMenu = string(a.battleMenuText) ?: return null,
                ppLabel = string(a.ppText) ?: return null,
                typeLabel = string(a.typeText) ?: return null,
                dynamicColors = string(a.dynamicColorsText) ?: return null,
                typeNames = rom(a.typeNames, 18 * 7)?.let { b -> List(18) { t -> b.copyOfRange(t * 7, t * 7 + 7).takeWhile { it != 0xFF.toByte() }.map { it.toInt() and 0xFF } } } ?: return null,
                ppPalette = rom(a.ppPalette, 32)?.let { colors(it, 16) } ?: return null,
                frameTiles = frameTiles,
                framePalettes = framePalettes,
                windowTextPalette = windowTextPalette,
                typeWindow = a.typeWindow,
                levelUpStatNames = rom(a.levelUpStatNames, 6 * 4)?.let { pointers ->
                    List(6) { i -> string(u32(pointers, i * 4), 32) ?: return null }
                } ?: return null,
                levelUpPlus = string(a.levelUpPlus) ?: return null,
                levelUpMinus = string(a.levelUpMinus) ?: return null,
                normalFont = a.normalFont,
                levelUpGainSpaced = a.levelUpGainSpaced,
                partyBgTiles = lz(a.partyBgTiles, 0x400) ?: return null,
                partyBgPalette = lz(a.partyBgPalette, 0x200)?.takeIf { it.size >= PARTY_PALETTES * 32 }
                    ?.let { colors(it, PARTY_PALETTES * 16) } ?: return null,
                slotWideNoHp = rom(a.slotWideNoHp, SLOT_TILES)?.let { b -> IntArray(SLOT_TILES) { b[it].toInt() and 0xFF } } ?: return null,
                menuInfoTiles = rom(a.menuInfoTiles, MENU_INFO_BYTES) ?: return null,
                menuInfoPalette = rom(a.menuInfoPalette, 32)?.let { colors(it, 16) } ?: return null,
                menuInfoIcons = rom(a.menuInfoIcons, MENU_INFO_ICONS * 4)?.let { b ->
                    List(MENU_INFO_ICONS) { i -> intArrayOf(b[i * 4].toInt() and 0xFF, b[i * 4 + 1].toInt() and 0xFF,
                        (b[i * 4 + 2].toInt() and 0xFF) or ((b[i * 4 + 3].toInt() and 0xFF) shl 8)) }
                } ?: return null,
            )
        }
    }
}
