package com.khumam.gbaduo.gen3.party

import com.khumam.gbaduo.gen3.Gen3Font

/**
 * Draws the party menu (single layout) the way party_menu.c composes it, from the game's own art, onto the bottom
 * screen's 213x160 canvas (one GBA pixel = 6 bottom pixels): the background (BG1), the six slot boxes (windows on BG0:
 * the box tiles, the name, level, gender, HP numbers and bar printed into them), the sprites (Poké Balls, icons, held
 * item marks, status icons), the CANCEL button and the message box.
 *
 * The game's screen is 240 wide; 213 fit. What gives: the right column's HP bar is 3 of its 6 tiles long (24 pixels,
 * filled to the same fraction), the right column ends at the canvas' right edge (everything right of the bar's middle
 * moves left by 27, the rest by 3), the left column moves left by 2 and the message box is 4 tiles narrower. All in
 * whole GBA pixels; nothing is scaled.
 */
class PartyScreenBuilder(private val art: PartyArt) {

    val pixels = IntArray(WIDTH * HEIGHT)
    private val background = IntArray(GBA_WIDTH * HEIGHT)
    private var backgroundDrawn = false
    private val window = IntArray(18 * 8 * 7 * 8) // a box's window, palette indices (0 transparent)

    fun build(view: PartyView): IntArray {
        drawBackground()
        for (i in 0 until 6) drawSlot(view, i)
        if (!view.idle) { // the idle party: the background where CANCEL and the message box go
            drawCancel(view)
            drawMessage(view)
            sprite(view.cancelBall, art.pokeball, art.pokeballPalette, 32, 32, view.cancelBall.frame * 16, RIGHT_END_DX)
        }
        return pixels
    }

    /**
     * The placeholder for a bottom screen with nothing to show yet (before the game proper, before the first Pokémon):
     * the party menu's own background, with ([ball]) its closed Poké Ball in the middle.
     */
    fun placeholder(ball: Boolean): IntArray {
        drawBackground()
        // The background's empty button where CANCEL goes would read as a button: the panel's stripes from beside it.
        for (y in CANCEL_Y - 8 until CANCEL_Y + 24) for (x in CANCEL_X + RIGHT_END_DX - 8 until WIDTH) {
            pixels[y * WIDTH + x] = pixels[y * WIDTH + x - PILL_SHIFT]
        }
        // The panel framed on both sides: its left edge (the dark margin, the frame, the rounded corners) mirrored onto
        // the right, as the game's tiles flipped horizontally.
        val surround = pixels[(HEIGHT / 2) * WIDTH]
        val left = (0 until WIDTH / 2).first { pixels[(HEIGHT / 2) * WIDTH + it] != surround }
        for (y in 0 until HEIGHT) for (x in 0 until left + CORNER) {
            pixels[y * WIDTH + WIDTH - 1 - x] = pixels[y * WIDTH + x]
        }
        if (ball) {
            // The ball's own pixels (not its 32x32 sprite) in the exact middle of the framed panel, in whole pixels.
            val top = (0 until HEIGHT / 2).first { pixels[it * WIDTH + WIDTH / 2] != surround }
            val bottom = (HEIGHT - 1 downTo HEIGHT / 2).first { pixels[it * WIDTH + WIDTH / 2] != surround }
            val (bx0, by0, bx1, by1) = spriteBounds(art.pokeball, BALL, BALL, 0)
            val x = left + (WIDTH - 2 * left - (bx1 - bx0 + 1)) / 2 - bx0
            val y = top + (bottom - top + 1 - (by1 - by0 + 1)) / 2 - by0
            sprite(SpriteView(x, y, 0, true), art.pokeball, art.pokeballPalette, BALL, BALL, 0, 0)
        }
        return pixels
    }

    /** The bounding box (x0, y0, x1, y1) of a 4bpp sprite's drawn (non-transparent) pixels. */
    private fun spriteBounds(tiles: ByteArray, w: Int, h: Int, tile: Int): List<Int> {
        var x0 = w
        var y0 = h
        var x1 = -1
        var y1 = -1
        val across = w / 8
        for (ty in 0 until h / 8) for (tx in 0 until across) {
            drawTile(tiles, tile + ty * across + tx, false, false) { x, y, c ->
                if (c != 0) {
                    x0 = minOf(x0, tx * 8 + x); x1 = maxOf(x1, tx * 8 + x)
                    y0 = minOf(y0, ty * 8 + y); y1 = maxOf(y1, ty * 8 + y)
                }
            }
        }
        return listOf(x0, y0, x1, y1)
    }

    // ---- BG1: the background, with the cut --------------------------------------------------------------------

    private fun drawBackground() {
        if (!backgroundDrawn) {
            val pal = art.bgPalette
            for (ty in 0 until 20) for (tx in 0 until 30) {
                val e = art.bgMap[ty * 32 + tx]
                drawTile(art.bgTiles, e and 0x3FF, e and 0x400 != 0, e and 0x800 != 0) { x, y, c ->
                    background[(ty * 8 + y) * GBA_WIDTH + tx * 8 + x] = rgb(if (c == 0) pal[0] else pal[((e shr 12) and 0xF) * 16 + c])
                }
            }
            backgroundDrawn = true
        }
        for (y in 0 until HEIGHT) for (x in 0 until WIDTH) {
            val gx = if (x < BG_CUT) x - LEFT_DX else x - RIGHT_END_DX
            pixels[y * WIDTH + x] = background[y * GBA_WIDTH + gx]
        }
    }

    // ---- The slot boxes -------------------------------------------------------------------------------------------

    private fun drawSlot(view: PartyView, i: Int) {
        val slot = view.slots[i]
        val left = i == 0
        val dims = art.infoRects[if (left) 0 else 1]
        val tilesW = if (left) 10 else RIGHT_TILES
        val tilesH = if (left) 7 else 3
        val ww = tilesW * 8
        val wh = tilesH * 8
        window.fill(0, 0, ww * wh)
        val map = when {
            left -> if (slot.egg) art.slotMainNoHp else art.slotMain
            slot.empty -> art.slotWideEmpty
            slot.egg -> art.slotWideNoHp
            else -> art.slotWide
        }
        val mapW = if (left) 10 else 18
        for (ty in 0 until tilesH) for (tx in 0 until tilesW) {
            // The right column skips three of the HP bar's six tiles (columns 14..16 of 18).
            val sx = if (left || tx < CUT_COLUMN) tx else tx + CUT_TILES
            val tile = map[ty * mapW + sx]
            drawTile(art.bgTiles, tile, false, false) { x, y, c -> window[(ty * 8 + y) * ww + tx * 8 + x] = c }
        }
        val pal = boxPalette(slot)
        if (!slot.empty) {
            val shift = if (left) 0 else -CUT_PX // what sits right of the cut (the HP numbers and the bar's end)
            print(window, ww, wh, slot.nickname, dims[0], dims[1], 3, 2)
            if (!slot.egg) {
                if (slot.ailment == 0 || slot.ailment == PartyReader.AILMENT_PKRS) {
                    print(window, ww, wh, art.levelText + digits(slot.level, 0, false), dims[4], dims[5], 3, 2)
                }
                when (slot.gender) {
                    0 -> print(window, ww, wh, art.maleText, dims[8], dims[9], 11, 12)
                    254 -> print(window, ww, wh, art.femaleText, dims[8], dims[9], 11, 12)
                }
                print(window, ww, wh, digits(slot.hp, 3, true) + SLASH, dims[12] + shift, dims[13], 3, 2)
                print(window, ww, wh, art.slashText + digits(slot.maxHp, 3, true), dims[16] + shift, dims[17], 3, 2)
                hpBar(slot, dims, left)
            }
        }
        val wx = if (left) GAME_LEFT_X + LEFT_DX else GAME_RIGHT_X + RIGHT_DX
        val wy = if (left) GAME_LEFT_Y else GAME_RIGHT_Y + (i - 1) * 24
        for (y in 0 until wh) for (x in 0 until ww) {
            val c = window[y * ww + x]
            if (c != 0) put(wx + x, wy + y, rgb(pal[c]))
        }
        if (slot.empty) return
        val dx = if (left) LEFT_DX else RIGHT_DX
        slot.ball?.let { sprite(it, art.pokeball, art.pokeballPalette, 32, 32, it.frame * 16, dx) }
        slot.icon?.let { s -> art.icon(slot.iconSpecies)?.let { (tiles, p) -> sprite(s, tiles, p, 32, 32, s.frame * 16, dx) } }
        slot.item?.let { sprite(it, art.heldItem, art.heldItemPalette, 8, 8, it.frame, dx) }
        slot.status?.let { sprite(it, art.status, art.statusPalette, 32, 8, it.frame * 4, dx) }
    }

    /** The slot box's palette: the box colours LoadPartyBoxPalette picks for its state, the HP bar's and gender's. */
    private fun boxPalette(slot: SlotView): IntArray {
        val buf = art.bgPalette
        val p = IntArray(16) { buf[3 * 16 + it] }
        fun load(ids: IntArray, offsets: IntArray) = ids.forEachIndexed { k, id -> p[offsets[k]] = buf[id] }
        val f = slot.palFlags
        val sel = f and PartyReader.PAL_SELECTED != 0
        when {
            f and PartyReader.PAL_NO_MON != 0 -> load(NO_MON, NO_MON_OFFSETS)
            f and PartyReader.PAL_TO_SOFTBOIL != 0 || f and PartyReader.PAL_TO_SWITCH != 0 -> {
                load(SELECTED_FOR_ACTION_1, OFFSETS_1)
                load(if (sel) CURR_SELECTION_2 else SELECTED_FOR_ACTION_2, OFFSETS_2)
            }
            f and PartyReader.PAL_SWITCHING != 0 -> {
                load(SELECTED_FOR_ACTION_1, OFFSETS_1)
                load(SELECTED_FOR_ACTION_2, OFFSETS_2)
            }
            f and PartyReader.PAL_FAINTED != 0 -> {
                load(if (sel) CURR_SELECTION_FAINTED else FAINTED_1, OFFSETS_1)
                load(if (sel) CURR_SELECTION_2 else FAINTED_2, OFFSETS_2)
            }
            sel -> {
                load(CURR_SELECTION_1, OFFSETS_1)
                load(CURR_SELECTION_2, OFFSETS_2)
            }
            !slot.empty -> {
                load(EMPTY_SLOT_1, OFFSETS_1)
                load(EMPTY_SLOT_2, OFFSETS_2)
            }
        }
        if (!slot.empty && !slot.egg) {
            load(if (slot.gender == 254) FEMALE else MALE, GENDER_OFFSETS)
            load(when (hpBarLevel(slot.hp, slot.maxHp)) { 3, 4 -> HP_GREEN; 2 -> HP_YELLOW; else -> HP_RED }, HP_OFFSETS)
        }
        return p
    }

    /** DisplayPartyPokemonHPBar into the window, over the right column's shorter bar. */
    private fun hpBar(slot: SlotView, dims: IntArray, left: Boolean) {
        val x = dims[20]
        val y = dims[21]
        val full = if (left) dims[22] else dims[22] - CUT_PX
        val ww = if (left) 80 else RIGHT_TILES * 8
        val f = scaledFraction(slot.hp, slot.maxHp, full)
        fun fill(c: Int, fx: Int, fy: Int, w: Int, h: Int) {
            for (yy in fy until fy + h) for (xx in fx until fx + w) window[yy * ww + xx] = c
        }
        fill(HP_OFFSETS[1], x, y, f, 1)
        fill(HP_OFFSETS[0], x, y + 1, f, 2)
        if (f != full) {
            fill(0x0D, x + f, y, full - f, 1)
            fill(0x02, x + f, y + 1, full - f, 2)
        }
    }

    // ---- CANCEL and the message box ---------------------------------------------------------------------------------

    private fun drawCancel(view: PartyView) {
        val selected = view.cursor == PartyReader.SLOT_CANCEL
        val pal = art.bgPalette
        for (ty in 0 until 2) for (tx in 0 until 7) {
            val e = art.cancelMap[ty * 7 + tx]
            val bank = if (selected) 2 else 1 // AnimatePartySlot(SLOT_CANCEL): SetBgTilemapPalette 1 / 2
            drawTile(art.bgTiles, e and 0x3FF, e and 0x400 != 0, e and 0x800 != 0) { x, y, c ->
                put(CANCEL_X + RIGHT_END_DX + tx * 8 + x, CANCEL_Y + ty * 8 + y, rgb(if (c == 0) pal[0] else pal[bank * 16 + c]))
            }
        }
        // The CANCEL window (24, 17), 6x2 tiles, palette 3: FONT_SMALL centred in 48 pixels from 3.
        val w = textWidth(art.cancelText, art.smallFont, art.smallSpacing)
        val p = IntArray(16) { art.bgPalette[3 * 16 + it] }
        glyphs(art.cancelText, art.smallFont, art.smallSpacing, CANCEL_TEXT_X + RIGHT_END_DX + 3 + (48 - w) / 2, CANCEL_Y + 1,
            WIDTH, HEIGHT) { x, y, v -> put(x, y, rgb(p[if (v == 1) 3 else 2])) }
    }

    /**
     * The message window with the frame around it (DrawStdFrameWithCustomTileAndPalette), its text in FONT_NORMAL. 17
     * tiles wide; a longer message (FR's "Choose a POKéMON or CANCEL.") widens it, to the right up to the CANCEL
     * button's Poké Ball, then to the left up to the screen's edge (the frame tiles' outer columns are empty).
     */
    private fun drawMessage(view: PartyView) {
        if (view.prompt.isEmpty() && !view.promptBox) return
        val need = textWidth(view.prompt, art.normalFont, art.normalSpacing)
        val w = maxOf(MESSAGE_TILES * 8, need)
        val left = minOf(MESSAGE_X, MESSAGE_RIGHT - w).coerceAtLeast(MESSAGE_MIN_X)
        val top = MESSAGE_Y
        val h = 16
        val (frameTiles, framePal) = if (art.release.userFrame) {
            val t = view.frameType.coerceIn(0, art.assets.frameTiles.size - 1)
            art.assets.frameTiles[t] to art.assets.framePalettes[t]
        } else {
            (art.stdFrame ?: return) to art.messagePalette
        }
        fun frameTile(n: Int, px: Int, py: Int, clipRight: Int = WIDTH) =
            drawTile(frameTiles, n, false, false) { x, y, c -> if (c != 0 && px + x < clipRight) put(px + x, py + y, rgb(framePal[c])) }
        frameTile(0, left - 8, top - 8)
        frameTile(2, left + w, top - 8)
        frameTile(6, left - 8, top + h)
        frameTile(8, left + w, top + h)
        for (k in 0 until (w + 7) / 8) {
            frameTile(1, left + k * 8, top - 8, left + w)
            frameTile(7, left + k * 8, top + h, left + w)
        }
        for (k in 0 until 2) {
            frameTile(3, left - 8, top + k * 8)
            frameTile(5, left + w, top + k * 8)
        }
        val tp = art.messagePalette
        val (fg, bg, shadow) = Triple(art.normalColors[0], art.normalColors[1], art.normalColors[2])
        for (y in 0 until h) for (x in 0 until w) put(left + x, top + y, rgb(tp[bg]))
        glyphs(view.prompt, art.normalFont, art.normalSpacing, left, top + art.release.messageY, left + w, top + h) { x, y, v ->
            put(x, y, rgb(tp[if (v == 1) fg else shadow]))
        }
    }

    // ---- Drawing helpers --------------------------------------------------------------------------------------

    /** A 4bpp sprite ([w] x [h], 1D tiles from [tile]) at its place on the game's screen, moved by [dx]. */
    private fun sprite(s: SpriteView, tiles: ByteArray, pal: IntArray, w: Int, h: Int, tile: Int, dx: Int) {
        if (!s.visible) return
        val across = w / 8
        for (ty in 0 until h / 8) for (tx in 0 until across) {
            drawTile(tiles, tile + ty * across + tx, false, false) { x, y, c ->
                if (c != 0) put(s.x + dx + tx * 8 + x, s.y + ty * 8 + y, rgb(pal[c]))
            }
        }
    }

    private inline fun drawTile(tiles: ByteArray, tile: Int, hflip: Boolean, vflip: Boolean, out: (Int, Int, Int) -> Unit) {
        for (y in 0 until 8) for (x in 0 until 8) {
            val sx = if (hflip) 7 - x else x
            val sy = if (vflip) 7 - y else y
            val o = tile * 32 + sy * 4 + sx / 2
            if (o >= tiles.size) continue
            val c = (tiles[o].toInt() shr (4 * (sx and 1))) and 0xF
            out(x, y, c)
        }
    }

    /** AddTextPrinterParameterized3 into a box window: FONT_SMALL, colour indices [fg] and [shadow], clipped to it. */
    private fun print(win: IntArray, ww: Int, wh: Int, text: List<Int>, x0: Int, y0: Int, fg: Int, shadow: Int) {
        glyphs(text, art.smallFont, art.smallSpacing, x0, y0, ww, wh) { x, y, v -> if (x >= 0 && y >= 0) win[y * ww + x] = if (v == 1) fg else shadow }
    }

    /** The glyphs of [text] from ([x0], [y0]); [out] gets each letter (1) and shadow (2) pixel inside [maxX] x [maxY]. */
    private inline fun glyphs(text: List<Int>, font: Gen3Font, spacing: Int, x0: Int, y0: Int, maxX: Int, maxY: Int,
                              out: (Int, Int, Int) -> Unit) {
        var x = x0
        var i = 0
        while (i < text.size) {
            var g = text[i++]
            when (g) {
                CONTROL -> { i += 2; continue }
                PLACEHOLDER -> { i++; continue }
                EXTRA_SYMBOL -> g = 0x100 + text.getOrElse(i++) { 0 }
                NEWLINE -> break
            }
            val gw = font.width(g)
            for (gy in 0 until 16) for (gx in 0 until gw) {
                val v = font.pixel(g, gx, gy)
                if (v != 1 && v != 2) continue
                val px = x + gx
                val py = y0 + gy
                if (px < maxX && py < maxY) out(px, py, v)
            }
            x += gw + spacing
        }
    }

    private fun textWidth(text: List<Int>, font: Gen3Font, spacing: Int): Int = text.sumOf { font.width(it) + spacing }

    /** ConvertIntToDecimalStringN: left-aligned, or right-aligned in [n] places padded with the release's pad. */
    private fun digits(v: Int, n: Int, right: Boolean): List<Int> {
        val s = v.toString().map { 0xA1 + (it - '0') }
        return if (right && s.size < n) List(n - s.size) { art.release.numberPad } + s else s
    }

    private fun put(x: Int, y: Int, c: Int) {
        if (x in 0 until WIDTH && y in 0 until HEIGHT) pixels[y * WIDTH + x] = c
    }

    companion object {
        const val WIDTH = 213
        const val HEIGHT = 160
        private const val GBA_WIDTH = 240
        private const val BALL = 32
        private const val PILL_SHIFT = 64
        /** Columns past the panel's left edge that the mirrored frame takes (its rounded corners). */
        private const val CORNER = 8

        /** The left column (slot 0) moves left by 2; the right column by 3 up to its cut, by 27 after it. */
        const val LEFT_DX = -2
        const val RIGHT_DX = -3
        const val RIGHT_END_DX = -27
        private const val CUT_TILES = 3
        private const val CUT_PX = CUT_TILES * 8
        private const val CUT_COLUMN = 14 // box columns 14..16 (three of the bar's tiles 11..16) are left out
        private const val RIGHT_TILES = 18 - CUT_TILES
        /** Where the background switches from the left offset to the right one (under the right column's boxes). */
        private const val BG_CUT = 150

        private const val GAME_LEFT_X = 8 // window (1, 3)
        private const val GAME_LEFT_Y = 24
        private const val GAME_RIGHT_X = 96 // windows (12, 1 + 3k)
        private const val GAME_RIGHT_Y = 8
        private const val CANCEL_X = 184 // sCancelButton_Tilemap at (23, 17)
        private const val CANCEL_TEXT_X = 192 // its window at (24, 17)
        private const val CANCEL_Y = 136
        /** The message window (1, 17): 17 tiles of the game's 21 here, so it ends before CANCEL. */
        private const val MESSAGE_X = 8
        private const val MESSAGE_Y = 136
        const val MESSAGE_TILES = 17
        /** A long message's window: it ends at 150 or later (its right frame then goes under CANCEL's ball), starts at 6 or later. */
        private const val MESSAGE_RIGHT = 150
        private const val MESSAGE_MIN_X = 6
        /** The widest message that still shows whole (its frame's right edge under the ball): FR's 147-pixel one. */
        const val MESSAGE_MAX_WIDTH = 147

        private const val CONTROL = 0xFC
        private const val PLACEHOLDER = 0xFD
        private const val NEWLINE = 0xFE
        private const val EXTRA_SYMBOL = 0xF9
        private const val SLASH = 0xBA

        // party_menu.c's palette tables: palBuffer ids into the box palette's entries.
        private val OFFSETS_1 = intArrayOf(4, 5, 6)
        private val OFFSETS_2 = intArrayOf(1, 7, 8)
        private val GENDER_OFFSETS = intArrayOf(11, 12)
        private val HP_OFFSETS = intArrayOf(9, 10)
        private val NO_MON_OFFSETS = intArrayOf(1, 11, 12)
        private val MALE = intArrayOf(59, 60)
        private val FEMALE = intArrayOf(75, 76)
        private val HP_GREEN = intArrayOf(57, 58)
        private val HP_YELLOW = intArrayOf(73, 74)
        private val HP_RED = intArrayOf(89, 90)
        private val EMPTY_SLOT_1 = intArrayOf(52, 53, 54)
        private val FAINTED_1 = intArrayOf(84, 85, 86)
        private val CURR_SELECTION_1 = intArrayOf(116, 117, 118)
        private val CURR_SELECTION_FAINTED = intArrayOf(148, 149, 150)
        private val SELECTED_FOR_ACTION_1 = intArrayOf(100, 101, 102)
        private val EMPTY_SLOT_2 = intArrayOf(49, 55, 56)
        private val FAINTED_2 = intArrayOf(81, 87, 88)
        private val CURR_SELECTION_2 = intArrayOf(97, 103, 104)
        private val SELECTED_FOR_ACTION_2 = intArrayOf(161, 167, 168)
        private val NO_MON = intArrayOf(17, 27, 28)

        /** BGR555 to ARGB, as mGBA expands it. */
        fun rgb(c: Int): Int {
            fun e(v: Int) = (v shl 3) or (v shr 2)
            return (0xFF shl 24) or (e(c and 31) shl 16) or (e((c shr 5) and 31) shl 8) or e((c shr 10) and 31)
        }

        /** GetScaledHPFraction. */
        fun scaledFraction(hp: Int, max: Int, scale: Int): Int {
            if (max <= 0) return 0
            val f = (hp * scale / max).coerceIn(0, scale)
            return if (f == 0 && hp > 0) 1 else f
        }

        /** GetHPBarLevel: 4 full, 3 green, 2 yellow, 1 red, 0 empty (on the game's 48-pixel scale). */
        fun hpBarLevel(hp: Int, max: Int): Int {
            if (hp == max) return 4
            val f = scaledFraction(hp, max, 48)
            return when {
                f > 24 -> 3
                f > 9 -> 2
                f > 0 -> 1
                else -> 0
            }
        }
    }
}
