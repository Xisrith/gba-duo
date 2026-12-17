package com.khumam.gbaduo.gen3.bag

import com.khumam.gbaduo.gen3.Gen3Font

/**
 * The Bag screen for the bottom screen, rebuilt from the game's own art ([BagArt]) and its state ([BagView]): the
 * pocket name, the item list with quantities, the cursor and scroll arrows where the game has them, CANCEL /
 * CLOSE BAG, the selected item's icon and description. One GBA pixel is one pixel here; the picture is [WIDTH] x
 * [HEIGHT] (the bottom screen at 6 screen pixels a GBA pixel). Same art, fonts, colours and text positions as the
 * game's 240-pixel screen; only where the pieces sit differs, to fit 213:
 *
 * - FireRed / LeafGreen: the game's screen, narrowed by leaving out columns that are the same all along (inside the
 *   list's panel between the names and the quantities, plain stripes). Its descriptions are up to 198 pixels wide,
 *   so the item's icon box moves up beside the list, where the bag picture stood, and the description gets the bar.
 * - Emerald: the list's panel is used whole (TMs, HMs and berries fill its width). The left column is rebuilt from the
 *   game's own tiles 80 pixels wide: the pocket name bar (without its Poké Ball), the dots, the icon box, and the
 *   description box grown upwards to 5 lines, where the bag picture stood; descriptions are re-wrapped to its width.
 *
 * Pure Kotlin: one builder per render thread (it reuses its buffers).
 */
class BagScreen(private val art: BagArt) {

    private val emerald = art.release.kind == BagRelease.Kind.EMERALD
    private val game = IntArray(GAME_W * GAME_H)
    private val clean = IntArray(GAME_W * GAME_H)
    private val out = IntArray(WIDTH * HEIGHT)

    /** Where drawing goes: [game] (FR / LG, narrowed after) or Emerald's layout ([EM_W] wide, cropped after). */
    private var target = game
    private var targetW = GAME_W

    /** The picture for [v] before it is narrowed or cropped, and its width: for checking it against the game. */
    internal fun layer(v: BagView): Pair<IntArray, Int> {
        if (emerald) drawEmerald(v) else drawFrlg(v)
        return target to targetW
    }

    /** The picture for [v], [WIDTH] x [HEIGHT] ARGB (the same array each call). */
    fun build(v: BagView): IntArray {
        if (emerald) {
            drawEmerald(v)
            for (y in 0 until HEIGHT) System.arraycopy(game, y * EM_W, out, y * WIDTH, WIDTH)
        } else {
            drawFrlg(v)
            narrow(FRLG_CUTS)
        }
        return out
    }

    // ---- FireRed / LeafGreen --------------------------------------------------------------------------------------

    private fun drawFrlg(v: BagView) {
        target = game
        targetW = GAME_W
        val bgPal = if (v.female) art.bgPalettesFemale else art.bgPalettes
        // The description box's rows take palette 1 while the list is up (Bag_FillMessageBoxWithPalette(0)).
        drawTiles(bgPal, 30) { tx, ty -> art.bgMap[ty * 32 + tx].let { if (ty >= 14) (it and 0x0FFF) or (1 shl 12) else it } }
        game.copyInto(clean)
        // The bag picture's floor shadow goes (the icon box stands there), the bar's icon box moves up to it.
        fillRowsFrom(FR_SHADOW_L, FR_SHADOW_T, FR_SHADOW_R, FR_SHADOW_B, FR_TEAL_X)
        fillRowsFrom(0, FR_BAR_T, FR_BOX_R + 4, GAME_H, FR_BAR_X)
        // Its rounded corners are blended with the bar's blue: left out with the bar around it.
        val cornerBlend = clean[FR_BOX_T * GAME_W + FR_BOX_L + 1]
        for (y in FR_BOX_T until FR_BOX_B) for (x in FR_BOX_L until FR_BOX_R) {
            val c = clean[y * GAME_W + x]
            if (c != clean[y * GAME_W + FR_BAR_X] && c != cornerBlend) game[(y - FR_BOX_T + FR_BOX_Y) * GAME_W + x - FR_BOX_L + FR_BOX_X] = c
        }

        val pal = art.windowPalette
        val normal = font(FR_NORMAL)
        // The pocket name, centred in its tab (window 2: tiles 1,1 9x2), FONT_NORMAL_COPY_1, colours {0, 1, 2}.
        val name = art.pocketNames.getOrElse(v.pocket) { emptyList() }
        print(name, FR_NORMAL_COPY, Win(8, 8, 72, 16), (0x48 - width(name, font(FR_NORMAL_COPY))) / 2, 1, pal, 1, 2)

        // The list (window 0: tiles 11,1 18x12): rows from upText_Y 2, a row every font height + 2.
        val list = Win(88, 8, 144, 96)
        val pitch = normal.height + 2
        val shown = minOf(v.total, BagReader.FRLG_SHOWN)
        for (i in 0 until shown) {
            val index = v.scroll + i
            val y = 2 + i * pitch
            if (index >= v.rows.size) {
                print(art.cancelLabel, FR_NORMAL, list, 9, y, pal, 2, 3)
                continue
            }
            val row = v.rows[index]
            val item = art.items.getOrNull(row.item)
            val blue = row.item == ITEM_TM_CASE || row.item == ITEM_BERRY_POUCH
            print(item?.name ?: emptyList(), FR_NORMAL, list, 9, y, pal, if (blue) 8 else 2, if (blue) 9 else 3)
            if (v.pocket != FR_KEY_ITEMS && item?.important != true) {
                print(art.times, FR_SMALL, list, 0x6E, y, pal, 2, 3, mapOf(STR_VAR_1 to number(row.quantity, 3, SPACER)))
            } else if (v.registered != 0 && v.registered == row.item) {
                blit(art.selectIcon, 3, 2, list.x + 0x70, list.y + y, pal)
            }
        }
        print(art.selector, FR_NORMAL, list, 1, 2 + v.cursor * pitch, pal, 2, 3)

        // The description (window 1: tiles 5,14 25x6) at (0, 3), colours {0, 1, 2}, the game's own line breaks.
        print(description(v), FR_NORMAL, Win(40, 112, 200, 48), 0, 3, pal, 1, 2)

        // The item's icon in its box; the pocket arrows either side of it, the list's scroll arrows.
        icon(v, FR_BOX_X + 2, FR_BOX_Y + 2)
        if (v.pocket > 0) arrow(LEFT, 8, FR_POCKET_ARROW_Y)
        if (v.pocket < art.release.pocketCount - 1) arrow(RIGHT, 72, FR_POCKET_ARROW_Y)
        scrollArrows(v, shown, FR_SCROLL_X, 8, 104)
    }

    // ---- Emerald -------------------------------------------------------------------------------------------------

    /**
     * The tile Emerald's layout puts at ([tx], [ty]) (27 x 20 tiles): the left column (10 tiles) rebuilt from the
     * game's own tiles, then the game's list panel (its tile columns 13..29) as it is.
     */
    private fun emeraldTile(tx: Int, ty: Int, pocket: Int): Int {
        fun g(x: Int, y: Int) = art.bgMap[y * 32 + x]
        if (tx >= EM_LEFT_TILES) {
            val gx = tx - EM_LEFT_TILES + EM_PANEL_TILE
            if (gx != EM_PANEL_TILE || ty < EM_BOX_TOP) return g(gx, ty)
            // The panel's left edge where the description box meets it: its top corner, its side, its bottom corner.
            return when (ty) {
                EM_BOX_TOP -> g(EM_PANEL_TILE, 12)
                19 -> g(EM_PANEL_TILE, 19)
                else -> g(EM_PANEL_TILE, 13)
            }
        }
        return when {
            ty == 0 -> if (tx == 0) g(0, 0) else STRIPES
            // The name bar: its left end, eight middle tiles (the name's 64 pixels), its right end.
            ty == 1 || ty == 2 -> g(if (tx == 0) 3 else if (tx == 9) 12 else 4 + (tx - 1), ty)
            // DrawPocketIndicatorSquare: a dot per pocket under the name, the current pocket's lit.
            ty == 3 -> if (tx - EM_DOTS in 0 until art.release.pocketCount) (if (tx - EM_DOTS == pocket) 0x102B else 0x1017) else STRIPES
            // The icon box, as the game has it on the left (its bottom joins the description box's top).
            ty < EM_BOX_TOP -> if (tx < 5) g(tx, ty - EM_ICON_TOP + 8) else STRIPES
            // The description box: its top edge (joined to the icon box), sides, inside and bottom edge.
            ty == EM_BOX_TOP -> g(minOf(tx, 5), 12)
            ty == 19 -> g(minOf(tx, 1), 19)
            else -> if (tx == 0) g(0, if (ty == EM_BOX_TOP + 1) 13 else if (ty == 18) 18 else 14) else g(1, 14)
        }
    }

    private fun drawEmerald(v: BagView) {
        target = game
        targetW = EM_W
        val bgPal = if (v.female) art.bgPalettesFemale else art.bgPalettes
        drawTiles(bgPal, EM_W / 8) { tx, ty -> emeraldTile(tx, ty, v.pocket) }
        val pal = if (v.female) art.windowPaletteFemale else art.windowPalette
        val dx = -EM_SHIFT

        // The item's icon in its box, the pocket arrows at the ends of the name bar (2 further in than the game's, so
        // the left one stays on the screen; the longest name still clears them).
        icon(v, 8, EM_ICON_TOP * 8 + 8)
        arrow(LEFT, 6, 16)
        arrow(RIGHT, 74, 16)

        // The pocket name, centred in the bar's 64 pixels (the game's window 2), COLORID_POCKET_NAME {0, 1, 4}.
        val name = art.pocketNames.getOrElse(v.pocket) { emptyList() }
        print(name, EM_NORMAL, Win(8, 8, 64, 16), (0x40 - width(name, font(EM_NORMAL))) / 2, 1, pal, 1, 4)

        // The list (window 0: tiles 14,2 15x16): FONT_NARROW, rows from upText_Y 1, a row every font height.
        val list = Win(112 + dx, 16, 120, 128)
        val pitch = font(EM_NARROW).height
        val shown = minOf(v.total, BagReader.EMERALD_SHOWN)
        for (i in 0 until shown) {
            val index = v.scroll + i
            val y = 1 + i * pitch
            if (index >= v.rows.size) {
                print(art.cancelLabel, EM_NARROW, list, 8, y, pal, 1, 3)
                continue
            }
            val row = v.rows[index]
            val item = art.items.getOrNull(row.item)
            if (row.item in ITEM_HM01..ITEM_HM08) art.hmIcon?.let { blit(it, 2, 2, list.x + 8, list.y + y - 1, pal) }
            print(emeraldName(v.pocket, row.item), EM_NARROW, list, 8, y, pal, 1, 3)
            val digits = when {
                v.pocket == EM_BERRIES -> 3
                v.pocket != EM_KEY_ITEMS && item?.important != true -> 2
                else -> 0
            }
            if (digits > 0) {
                val vars = mapOf(STR_VAR_1 to number(row.quantity, digits, SPACER))
                val w = width(expand(art.times, vars), font(EM_NARROW))
                print(art.times, EM_NARROW, list, 119 - w, y, pal, 1, 3, vars)
            } else if (v.registered != 0 && v.registered == row.item) {
                blit(art.selectIcon, 3, 2, list.x + 96, list.y + y - 1, pal)
            }
        }
        print(art.selector, EM_NORMAL, list, 0, 1 + v.cursor * pitch, pal, 1, 3)
        scrollArrows(v, shown, 172 + dx, 12, 148)

        // The description at (3, 1) in the box's window (8 below its top), COLORID_NORMAL {0, 1, 3}, re-wrapped to
        // the box's width (5 lines hold every item's).
        val box = Win(0, EM_BOX_TOP * 8 + 8, EM_LEFT_TILES * 8 + 2, 160 - EM_BOX_TOP * 8 - 8)
        print(wrap(description(v), font(EM_NORMAL), EM_TEXT_WIDTH), EM_NORMAL, box, 3, 1, pal, 1, 3)
    }

    /** An item's name as Emerald's list shows it: TMs / HMs and berries numbered ("No.01 FOCUS PUNCH"). */
    private fun emeraldName(pocket: Int, item: Int): List<Int> {
        val name = art.items.getOrNull(item)?.name ?: emptyList()
        return when (pocket) {
            EM_TMHM -> {
                val move = art.tmhmMoves.getOrElse(item - ITEM_TM01) { 0 }
                val moveName = art.moveNames.getOrElse(move) { emptyList() }
                if (item >= ITEM_HM01) expand(art.hmFormat, mapOf(STR_VAR_1 to number(item - ITEM_HM01 + 1, 1, DIGIT_0), STR_VAR_2 to moveName))
                else expand(art.tmFormat, mapOf(STR_VAR_1 to number(item - ITEM_TM01 + 1, 2, DIGIT_0), STR_VAR_2 to moveName))
            }
            EM_BERRIES -> expand(art.tmFormat, mapOf(STR_VAR_1 to number(item - FIRST_BERRY + 1, 2, DIGIT_0), STR_VAR_2 to name))
            else -> name
        }
    }

    // ---- Shared pieces -------------------------------------------------------------------------------------------

    /** The selected item's description; for CANCEL / CLOSE BAG, FR / LG "CLOSE BAG", Emerald "Return to the …". */
    private fun description(v: BagView): List<Int> = when {
        v.selected < v.rows.size -> art.items.getOrNull(v.rows[v.selected].item)?.description ?: emptyList()
        emerald -> expand(art.returnTo, mapOf(STR_VAR_1 to art.returnToPlaces.getOrElse(v.location) { emptyList() }))
        else -> art.cancelDescription
    }

    private fun scrollArrows(v: BagView, shown: Int, x: Int, top: Int, bottom: Int) {
        if (v.scroll > 0) arrow(UP, x, top)
        if (v.scroll < v.total - shown) arrow(DOWN, x, bottom)
    }

    private fun icon(v: BagView, x: Int, y: Int) {
        val item = if (v.selected < v.rows.size) v.rows[v.selected].item else -1
        val icon = art.icon(item) ?: return
        for (py in 0 until 24) for (px in 0 until 24) {
            val c = icon.pixels[py * 24 + px]
            if (c != 0) put(x + px, y + py, rgb(icon.palette[c]))
        }
    }

    /** A scroll arrow (the game's 16x16 sprite, centred on [cx], [cy], at rest). */
    private fun arrow(dir: Int, cx: Int, cy: Int) {
        val first = if (dir == UP || dir == DOWN) 4 else 0
        blit(art.arrows, 2, 2, cx - 8, cy - 8, art.arrowPalette, firstTile = first, hflip = dir == RIGHT, vflip = dir == DOWN)
    }

    /** [w] x [h] tiles of [tiles] (one-dimensional, from [firstTile]) at ([x], [y]) in [palette]; colour 0 transparent. */
    private fun blit(
        tiles: Tiles, w: Int, h: Int, x: Int, y: Int, palette: IntArray, firstTile: Int = 0,
        hflip: Boolean = false, vflip: Boolean = false,
    ) {
        for (py in 0 until h * 8) for (px in 0 until w * 8) {
            val sx = if (hflip) w * 8 - 1 - px else px
            val sy = if (vflip) h * 8 - 1 - py else py
            val c = tiles.index(firstTile + (sy / 8) * w + sx / 8, sx % 8, sy % 8)
            if (c != 0) put(x + px, y + py, rgb(palette[c]))
        }
    }

    /**
     * [columns] x 20 background tiles, [entry] giving each tilemap entry (tile, flips, palette). Colour 0 shows the
     * backdrop: black, as the Bag sets it.
     */
    private fun drawTiles(palettes: IntArray, columns: Int, entry: (Int, Int) -> Int) {
        for (ty in 0 until 20) for (tx in 0 until columns) {
            val e = entry(tx, ty)
            val tile = e and 0x3FF
            val hf = e and 0x400 != 0
            val vf = e and 0x800 != 0
            val bank = (e shr 12 and 0xF) * 16
            for (y in 0 until 8) for (x in 0 until 8) {
                val c = art.bgTiles.index(tile, if (hf) 7 - x else x, if (vf) 7 - y else y)
                target[(ty * 8 + y) * targetW + tx * 8 + x] = if (c == 0) BLACK else rgb(palettes.getOrElse(bank + c) { 0 })
            }
        }
    }

    /** Each row of the rectangle takes the colour of column [fromX] on that row (for backgrounds striped across). */
    private fun fillRowsFrom(l: Int, t: Int, r: Int, b: Int, fromX: Int) {
        for (y in t until b) {
            val c = clean[y * GAME_W + fromX]
            for (x in l until r) game[y * GAME_W + x] = c
        }
    }

    private fun put(x: Int, y: Int, c: Int) {
        if (x in 0 until targetW && y in 0 until GAME_H) target[y * targetW + x] = c
    }

    /** The 240-wide picture to [WIDTH]: each band of rows leaves out its column ranges. */
    private fun narrow(cuts: List<Cut>) {
        for (y in 0 until HEIGHT) {
            val ranges = cuts.first { y < it.bottom }.columns
            var o = 0
            var x = 0
            while (x < GAME_W && o < WIDTH) {
                val skip = ranges.firstOrNull { x in it }
                if (skip != null) {
                    x = skip.last + 1
                    continue
                }
                out[y * WIDTH + o++] = game[y * GAME_W + x++]
            }
        }
    }

    // ---- Text ------------------------------------------------------------------------------------------------------

    /** A text window: its place on the screen; text is clipped to it. */
    private class Win(val x: Int, val y: Int, val w: Int, val h: Int)

    private fun font(id: Int): Gen3Font = art.fonts[id] ?: art.fonts.values.first()

    /** [text] with its placeholders ({STR_VAR_n}) filled in from [vars]. */
    private fun expand(text: List<Int>, vars: Map<Int, List<Int>>): List<Int> {
        if (vars.isEmpty()) return text
        val out = ArrayList<Int>(text.size + 16)
        var i = 0
        while (i < text.size) {
            val b = text[i++]
            if (b == PLACEHOLDER && i < text.size) {
                val v = vars[text[i]]
                if (v != null) {
                    out.addAll(v)
                    i++
                    continue
                }
                out.add(b)
                continue
            }
            out.add(b)
            if (b == CONTROL && i < text.size) {
                val n = 1 + (CONTROL_ARGS[text[i]] ?: 1)
                for (k in 0 until n) if (i < text.size) out.add(text[i++])
            }
        }
        return out
    }

    /** The width of one line of [text] (glyphs only) in [font]. */
    private fun width(text: List<Int>, font: Gen3Font): Int {
        var w = 0
        var i = 0
        while (i < text.size) {
            val b = text[i++]
            when (b) {
                CONTROL -> i += 1 + (CONTROL_ARGS[text.getOrElse(i) { 0 }] ?: 1)
                PLACEHOLDER -> i++
                NEWLINE, PARAGRAPH, SCROLL -> return w
                EXTRA_SYMBOL -> w += font.width(0x100 or text.getOrElse(i++) { 0 })
                else -> w += font.width(b)
            }
        }
        return w
    }

    /**
     * Plain text (a description) re-wrapped to [maxWidth]: its words in order, a line break wherever the next word
     * would pass the width, a hyphenated word broken after a hyphen when it has to be.
     */
    private fun wrap(text: List<Int>, font: Gen3Font, maxWidth: Int): List<Int> {
        // Pieces: a word, or the part of one up to and with a hyphen; glued = no space before it.
        val pieces = ArrayList<Pair<List<Int>, Boolean>>()
        var word = ArrayList<Int>()
        var glued = false
        fun flush(nextGlued: Boolean) {
            if (word.isNotEmpty()) pieces.add(word to glued)
            word = ArrayList()
            glued = nextGlued
        }
        for (b in text) {
            when (b) {
                SPACE, NEWLINE, PARAGRAPH, SCROLL -> flush(false)
                HYPHEN -> { word.add(b); flush(true) }
                else -> word.add(b)
            }
        }
        flush(false)
        val out = ArrayList<Int>()
        var line = 0
        val space = font.width(SPACE)
        for ((piece, stuck) in pieces) {
            val w = width(piece, font)
            val gap = if (stuck) 0 else space
            if (line > 0 && line + gap + w > maxWidth) {
                out.add(NEWLINE)
                line = 0
            } else if (line > 0 && !stuck) {
                out.add(SPACE)
            }
            out.addAll(piece)
            line += (if (line > 0) gap else 0) + w
        }
        return out
    }

    /**
     * Prints [text] into [win] from ([x], [y]) as the game's text printer does (instantly): glyph by glyph in [fontId],
     * the letter in [fg] and its shadow in [shadow] (indices into [palette]); line breaks, colour and font changes,
     * CLEAR / SKIP / CLEAR_TO and placeholders ([vars]) as the game's control codes say.
     */
    private fun print(
        text: List<Int>, fontId: Int, win: Win, x: Int, y: Int, palette: IntArray, fg: Int, shadow: Int,
        vars: Map<Int, List<Int>> = emptyMap(),
    ) {
        val t = expand(text, vars)
        var font = font(fontId)
        var cx = x
        var cy = y
        var fgc = fg
        var shc = shadow
        var i = 0
        while (i < t.size) {
            var b = t[i++]
            when (b) {
                NEWLINE, PARAGRAPH, SCROLL -> {
                    cx = x
                    cy += font.height
                    continue
                }
                PLACEHOLDER -> {
                    i++
                    continue
                }
                CONTROL -> {
                    val code = t.getOrElse(i) { 0 }
                    fun arg(k: Int) = t.getOrElse(i + 1 + k) { 0 }
                    when (code) {
                        0x01 -> fgc = arg(0)
                        0x03 -> shc = arg(0)
                        0x04 -> { fgc = arg(0); shc = arg(2) }
                        0x06 -> font = art.fonts[arg(0)] ?: font
                        0x0D, 0x12 -> cx = x + arg(0)
                        0x11 -> cx += arg(0)
                        0x13 -> cx = maxOf(cx, x + arg(0))
                    }
                    i += 1 + (CONTROL_ARGS[code] ?: 1)
                    continue
                }
                EXTRA_SYMBOL -> b = 0x100 or t.getOrElse(i++) { 0 }
            }
            val gw = font.width(b)
            for (gy in 0 until 16) for (gx in 0 until gw) {
                val p = font.pixel(b, gx, gy)
                if (p != 1 && p != 2) continue
                val px = cx + gx
                val py = cy + gy
                if (px < 0 || py < 0 || px >= win.w || py >= win.h) continue
                put(win.x + px, win.y + py, rgb(palette.getOrElse(if (p == 1) fgc else shc) { 0 }))
            }
            cx += gw
        }
    }

    /** ConvertIntToDecimalStringN: [n] in [digits] digits, padded on the left with [pad] (SPACER: right-aligned). */
    private fun number(n: Int, digits: Int, pad: Int): List<Int> {
        val s = n.coerceIn(0, POWERS[digits] - 1).toString()
        return List(digits - s.length) { pad } + s.map { DIGIT_0 + (it - '0') }
    }

    private class Cut(val bottom: Int, val columns: List<IntRange>)

    companion object {
        const val WIDTH = 213
        const val HEIGHT = 160
        private const val GAME_W = 240
        private const val GAME_H = 160
        private const val BLACK = 0xFF000000.toInt()

        /** BGR555 to ARGB, as mGBA widens it. */
        fun rgb(c: Int): Int {
            fun e(v: Int) = (v shl 3) or (v shr 2)
            return (0xFF shl 24) or (e(c and 31) shl 16) or (e((c shr 5) and 31) shl 8) or e((c shr 10) and 31)
        }

        // FR / LG: 27 columns out of the list's panel (between the names, at most 72 wide, and the quantities) and the
        // stripes at the right edge; the bar loses its icon box's columns (the box moved up).
        private val FRLG_CUTS = listOf(Cut(112, listOf(172..195, 237..239)), Cut(160, listOf(6..32)))

        // FR / LG layout pieces (game coordinates).
        private const val FR_TEAL_X = 2
        private const val FR_SHADOW_L = 4
        private const val FR_SHADOW_T = 26
        private const val FR_SHADOW_R = 78
        private const val FR_SHADOW_B = 110
        private const val FR_BAR_T = 112
        private const val FR_BAR_X = 120
        /** The icon box in the bar (its art), and where it goes: centred where the bag stood, level with the arrows. */
        private const val FR_BOX_L = 6
        private const val FR_BOX_T = 122
        private const val FR_BOX_R = 34
        private const val FR_BOX_B = 150
        private const val FR_BOX_X = 26
        private const val FR_BOX_Y = 58
        private const val FR_POCKET_ARROW_Y = 72
        /** The game's scroll arrows sit 2 right of its panel's middle; the narrowed panel's middle is 12 further left. */
        private const val FR_SCROLL_X = 148

        // Emerald layout (27 tiles wide, the last 3 pixels, plain stripes, cropped): 10 tiles of left column, then
        // the game's panel from its tile column 13, so everything in the panel sits 24 pixels left of the game's.
        private const val EM_W = 216
        private const val EM_LEFT_TILES = 10
        private const val EM_PANEL_TILE = 13
        private const val EM_SHIFT = (EM_PANEL_TILE - EM_LEFT_TILES) * 8
        private const val EM_DOTS = 2
        private const val EM_ICON_TOP = 4
        private const val EM_BOX_TOP = 8
        /** The description's width in the narrowed box: every item's fits 5 lines, hyphenated words broken. */
        private const val EM_TEXT_WIDTH = 78
        private const val STRIPES = 0x0002

        private const val FR_SMALL = 0
        private const val FR_NORMAL_COPY = 1
        private const val FR_NORMAL = 2
        private const val EM_NORMAL = 1
        private const val EM_NARROW = 7
        private const val FR_KEY_ITEMS = 1
        private const val EM_TMHM = 2
        private const val EM_BERRIES = 3
        private const val EM_KEY_ITEMS = 4

        private const val ITEM_TM_CASE = 364
        private const val ITEM_BERRY_POUCH = 365
        private const val ITEM_TM01 = 289
        private const val ITEM_HM01 = 339
        private const val ITEM_HM08 = 346
        private const val FIRST_BERRY = 133

        private const val LEFT = 0
        private const val RIGHT = 1
        private const val UP = 2
        private const val DOWN = 3

        private const val STR_VAR_1 = 0x02
        private const val STR_VAR_2 = 0x03
        private const val SPACE = 0x00
        private const val HYPHEN = 0xAE
        private const val DIGIT_0 = 0xA1
        private const val SPACER = 0x77
        private const val NEWLINE = 0xFE
        private const val PLACEHOLDER = 0xFD
        private const val CONTROL = 0xFC
        private const val PARAGRAPH = 0xFB
        private const val SCROLL = 0xFA
        private const val EXTRA_SYMBOL = 0xF9
        private val POWERS = intArrayOf(1, 10, 100, 1000, 10000)
        /** Bytes after a 0xFC control code, by code (pret's text control codes); codes not listed take one. */
        private val CONTROL_ARGS = mapOf(0x04 to 3, 0x07 to 0, 0x09 to 0, 0x0A to 0, 0x0B to 2, 0x0F to 0, 0x10 to 2,
            0x15 to 0, 0x16 to 0, 0x17 to 0, 0x18 to 0)
    }
}
