package com.khumam.gbaduo.gen3.bag

import com.khumam.gbaduo.gen3.Gen3Font

/**
 * The Bag screen for the bottom screen, rebuilt from the game's own art ([BagArt]) and its state ([BagView]): the
 * pocket name, the bag picture for the pocket, the item list with quantities, the cursor and scroll arrows, CANCEL /
 * CLOSE BAG, and the selected item's icon and description in the bottom box. One GBA pixel is one pixel here; the
 * picture is [WIDTH] x [HEIGHT] (the bottom screen at 6 screen pixels a GBA pixel). Same art, fonts, colours and text
 * positions as the game's 240-pixel screen; what differs, to fit 213 at one pixel size:
 *
 * - FireRed / LeafGreen: columns that are the same all along are left out (inside the list's panel between the names
 *   and the quantities, plain stripes); rows, list and bar as the game's. A description that fits 3 lines beside
 *   the icon box (172 pixels, re-wrapped) shows with the icon; a longer one shows as the game wraps it (200 pixels)
 *   across the whole bar, without the icon.
 * - Emerald: the list's panel is used whole (TMs, HMs and berries fill its width), the left column rebuilt 80 pixels
 *   wide from the game's own tiles (the name bar without its Poké Ball, the dots, the bag, the icon box), and the
 *   description box runs along the bottom under both, icon box joined on top as the game has it (2 lines hold every
 *   description); the list shows [EMERALD_ROWS] rows.
 *
 * The rows shown are the game's own window less the rows that don't fit, always with the cursor's row in it
 * ([window]). Under a popup ([BagView.popup]) the screen is as the game leaves it meanwhile: no arrows, no
 * description (the popup layer prints the game's message where the game prints it), the cursor in the colours the
 * game reprinted it in ([BagView.greyCursor]). Pure Kotlin: one builder per render thread (it reuses its buffers).
 */
class BagScreen(private val art: BagArt) {

    private val emerald = art.release.kind == BagRelease.Kind.EMERALD
    private val game = IntArray(GAME_W * GAME_H)
    private val clean = IntArray(GAME_W * GAME_H)
    private val out = IntArray(WIDTH * HEIGHT)

    /** Where drawing goes (the background first, then the picture). */
    private var target = game
    private var targetW = GAME_W

    /** The rows shown: the first one, how many, and the cursor's place among them. */
    data class Window(val first: Int, val rows: Int, val cursor: Int)

    /**
     * The game shows [BagView.scroll] .. + its maximum rows with the cursor on [BagView.cursor]; this shows [maxRows]
     * of them: the top ones, or (cursor further down) the ones ending at the cursor's row.
     */
    fun window(v: BagView): Window {
        val maxRows = if (emerald) EMERALD_ROWS else FRLG_ROWS
        val rows = minOf(v.total, maxRows)
        val skip = maxOf(0, v.cursor - (rows - 1))
        return Window(v.scroll + skip, rows, v.cursor - skip)
    }

    /** The picture for [v], [WIDTH] x [HEIGHT] ARGB (the same array each call). */
    fun build(v: BagView): IntArray {
        if (emerald) drawEmerald(v) else drawFrlg(v)
        return out
    }

    /**
     * How many lines [item]'s description takes in this layout, the most it has room for, and whether the item's icon
     * shows beside it (FR / LG: only when it fits [FR_TEXT_LINES] lines beside the icon box).
     */
    internal fun descriptionLines(item: Int): Triple<Int, Int, Boolean> {
        val text = art.items.getOrNull(item)?.description ?: emptyList()
        if (emerald) return Triple(lines(wrap(text, font(EM_NORMAL), EM_TEXT_WIDTH)), EM_TEXT_LINES, true)
        val (shown, withIcon) = frlgDescription(text)
        return Triple(lines(shown), FR_TEXT_LINES, withIcon)
    }

    private fun lines(text: List<Int>): Int = text.count { it == NEWLINE } + 1

    /**
     * FR / LG: the description re-wrapped beside the icon box when it fits [FR_TEXT_LINES] lines there (true), else
     * the game's own lines (its 200-pixel wrap) across the whole bar, without the icon (false).
     */
    private fun frlgDescription(text: List<Int>): Pair<List<Int>, Boolean> {
        val beside = wrap(text, font(FR_NORMAL), FR_TEXT_WIDTH)
        return if (lines(beside) <= FR_TEXT_LINES) beside to true else text to false
    }

    // ---- FireRed / LeafGreen --------------------------------------------------------------------------------------

    private fun drawFrlg(v: BagView) {
        target = game
        targetW = GAME_W
        val bgPal = if (v.female) art.bgPalettesFemale else art.bgPalettes
        // The description box's rows take palette 1 while the list is up (Bag_FillMessageBoxWithPalette(0)).
        drawTiles(bgPal, 30) { tx, ty -> art.bgMap[ty * 32 + tx].let { if (ty >= 14) (it and 0x0FFF) or (1 shl 12) else it } }
        game.copyInto(clean)

        // The top: the game's rows, its columns less 24 in the panel and 3 of stripes at the right.
        for (y in 0 until FR_TOP) for (x in 0 until WIDTH) {
            out[y * WIDTH + x] = clean[y * GAME_W + if (x < FR_CUT_X) x else x + FR_CUT_W]
        }
        // The bar (each row the same all across), its icon box only when the description fits beside it.
        val (described, fits) = frlgDescription(description(v))
        // Under a popup the bar keeps the icon and loses the description (the game clears its window).
        val text = if (v.popup) emptyList() else described
        val withIcon = fits || v.popup
        for (y in FR_TOP until HEIGHT) {
            val c = clean[y * GAME_W + FR_BAR_X]
            for (x in 0 until WIDTH) out[y * WIDTH + x] = c
        }
        if (withIcon) for (y in FR_BOX_T until FR_BOX_B) for (x in FR_BOX_L until FR_BOX_R) out[y * WIDTH + x] = clean[y * GAME_W + x]

        target = out
        targetW = WIDTH
        val pal = art.windowPalette
        val normal = font(FR_NORMAL)
        // The pocket name, centred in its tab (window 2: tiles 1,1 9x2), FONT_NORMAL_COPY_1, colours {0, 1, 2}.
        val name = art.pocketNames.getOrElse(v.pocket) { emptyList() }
        print(name, FR_NORMAL_COPY, Win(8, 8, 72, 16), (0x48 - width(name, font(FR_NORMAL_COPY))) / 2, 1, pal, 1, 2)

        // The bag for the pocket (its sprite at 40,68 in the game).
        val frame = when (v.pocket) { 0 -> 2; 1 -> 3; else -> 1 }
        blit(if (v.female) art.bagFemale else art.bagMale, 8, 8, 8, 36, art.bagPalette, firstTile = frame * 64)

        // The list (window 0: tiles 11,1 18x12): rows from upText_Y 2, a row every font height + 2; the quantities 24
        // further left than the game's.
        val list = Win(88, 8, WIDTH - 88, FR_TOP - 8)
        val pitch = normal.height + 2
        val w = window(v)
        for (i in 0 until w.rows) {
            val index = w.first + i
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
                print(art.times, FR_SMALL, list, 0x6E - FR_CUT_W, y, pal, 2, 3, mapOf(STR_VAR_1 to number(row.quantity, 3, SPACER)))
            } else if (v.registered != 0 && v.registered == row.item) {
                blit(art.selectIcon, 3, 2, list.x + 0x70 - FR_CUT_W, list.y + y, pal)
            }
        }
        // The cursor, grey ({0, 3, 2}) where the game reprints it so under a popup.
        if (v.greyCursor) print(art.selector, FR_NORMAL, list, 1, 2 + w.cursor * pitch, pal, 3, 2)
        else print(art.selector, FR_NORMAL, list, 1, 2 + w.cursor * pitch, pal, 2, 3)

        // The description, colours {0, 1, 2}: beside the icon box at the game's (40, 3) in the bar, re-wrapped; or, too
        // long for that, the game's own lines centred across the whole bar (its 200-pixel window) without the icon.
        val textX = if (withIcon) 40 else (WIDTH - 200) / 2
        print(text, FR_NORMAL, Win(textX, FR_TOP, WIDTH - textX, HEIGHT - FR_TOP), 0, 3, pal, 1, 2)

        // The item's icon in its box; the pocket arrows either side of the bag, the list's scroll arrows.
        if (withIcon) icon(v, FR_BOX_L + 2, FR_BOX_T + 2)
        if (v.popup) return
        if (v.pocket > 0) arrow(LEFT, 8, 72)
        if (v.pocket < art.release.pocketCount - 1) arrow(RIGHT, 72, 72)
        scrollArrows(v, w, FR_SCROLL_X, 8, 104)
    }

    // ---- Emerald -------------------------------------------------------------------------------------------------

    /**
     * The tile Emerald's layout puts at ([tx], [ty]) (27 x 20 tiles): the left column (10 tiles) rebuilt from the
     * game's own tiles, the game's list panel (its tile columns 13..29) with rows 2..13 of its list, and the
     * description box along the bottom (rows 15..19), the icon box joined on its top left.
     */
    private fun emeraldTile(tx: Int, ty: Int, pocket: Int): Int {
        fun g(x: Int, y: Int) = art.bgMap[y * 32 + x]
        val last = EM_W / 8 - 1
        when {
            // The box ends a tile short of the right edge (the last tile's 3 right pixels are cropped), its right side
            // the left one turned over.
            ty >= EM_BOX_TOP && tx == last -> return STRIPES
            ty == EM_BOX_TOP -> return when {
                tx < 5 -> g(tx, 12) // under the icon box, joined to it
                tx == last - 1 -> 0x400 or g(0, 12)
                else -> g(5, 12)
            }
            ty > EM_BOX_TOP -> return when {
                ty == 19 -> if (tx == 0) g(0, 19) else if (tx == last - 1) 0x400 or g(0, 19) else g(1, 19)
                tx == 0 -> g(0, 14)
                tx == last - 1 -> 0x400 or g(0, 14)
                else -> g(1, 14)
            }
        }
        if (tx >= EM_LEFT_TILES) {
            val gx = tx - EM_LEFT_TILES + EM_PANEL_TILE
            // The panel: its top and the list's first rows as the game has them, then its bottom edge.
            if (ty == EM_BOX_TOP - 1) return if (gx == EM_PANEL_TILE) 0x800 or g(EM_PANEL_TILE, 0) else g(gx, 19)
            return if (gx == EM_PANEL_TILE && ty >= 12) g(EM_PANEL_TILE, 11) else g(gx, ty)
        }
        return when {
            ty == 0 -> if (tx == 0) g(0, 0) else STRIPES
            // The name bar: its left end, eight middle tiles (the name's 64 pixels), its right end.
            ty == 1 || ty == 2 -> g(if (tx == 0) 3 else if (tx == 9) 12 else 4 + (tx - 1), ty)
            // DrawPocketIndicatorSquare: a dot per pocket under the name, the current pocket's lit.
            ty == 3 -> if (tx - EM_DOTS in 0 until art.release.pocketCount) (if (tx - EM_DOTS == pocket) 0x102B else 0x1017) else STRIPES
            // The icon box (the game's, its bottom joined to the description box's top).
            ty >= EM_ICON_TOP && tx < 5 -> g(tx, ty - EM_ICON_TOP + 8)
            else -> STRIPES
        }
    }

    private fun drawEmerald(v: BagView) {
        target = game
        targetW = EM_W
        val bgPal = if (v.female) art.bgPalettesFemale else art.bgPalettes
        drawTiles(bgPal, EM_W / 8) { tx, ty -> emeraldTile(tx, ty, v.pocket) }
        for (y in 0 until HEIGHT) System.arraycopy(game, y * EM_W, out, y * WIDTH, WIDTH)
        // The box's top right corner is its top left turned over, which brings the icon box's join along: above the
        // box's top edge it takes the stripes, as the plain top edge beside it has.
        val cornerX = EM_W - 16
        for (y in EM_BOX_TOP * 8 until EM_BOX_TOP * 8 + 8) {
            val stripe = out[y * WIDTH + EM_W - 6]
            if (out[y * WIDTH + cornerX - 4] == stripe) for (x in cornerX until cornerX + 8) out[y * WIDTH + x] = stripe
        }
        target = out
        targetW = WIDTH
        val pal = if (v.female) art.windowPaletteFemale else art.windowPalette

        // The bag (its frame for the pocket), above the icon box; the item's icon in its box; the pocket arrows at the
        // ends of the name bar (2 further in than the game's, so the left one stays on the screen).
        blit(if (v.female) art.bagFemale else art.bagMale, 8, 8, EM_BAG_X, EM_BAG_Y, art.bagPalette, firstTile = (v.pocket + 1) * 64)
        icon(v, 8, EM_ICON_TOP * 8 + 8)
        if (!v.popup) {
            arrow(LEFT, 6, 16)
            arrow(RIGHT, 74, 16)
        }

        // The pocket name, centred in the bar's 64 pixels (the game's window 2), COLORID_POCKET_NAME {0, 1, 4}.
        val name = art.pocketNames.getOrElse(v.pocket) { emptyList() }
        print(name, EM_NORMAL, Win(8, 8, 64, 16), (0x40 - width(name, font(EM_NORMAL))) / 2, 1, pal, 1, 4)

        // The list (window 0: tiles 14,2 15x16, here 24 further left): FONT_NARROW, rows from upText_Y 1, a row every
        // font height.
        val list = Win(112 - EM_SHIFT, 16, 120, EMERALD_ROWS * 16)
        val pitch = font(EM_NARROW).height
        val w = window(v)
        for (i in 0 until w.rows) {
            val index = w.first + i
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
                val qw = width(expand(art.times, vars), font(EM_NARROW))
                print(art.times, EM_NARROW, list, 119 - qw, y, pal, 1, 3, vars)
            } else if (v.registered != 0 && v.registered == row.item) {
                blit(art.selectIcon, 3, 2, list.x + 96, list.y + y - 1, pal)
            }
        }
        // The cursor, COLORID_GRAY_CURSOR {0, 3, 6} where the game reprints it so under a popup.
        if (v.greyCursor) print(art.selector, EM_NORMAL, list, 0, 1 + w.cursor * pitch, pal, 3, 6)
        else print(art.selector, EM_NORMAL, list, 0, 1 + w.cursor * pitch, pal, 1, 3)
        if (v.popup) return // the game's message goes in the box instead of the description (gen3/popup)
        scrollArrows(v, w, 172 - EM_SHIFT, 12, 16 + EMERALD_ROWS * 16 + 4)

        // The description along the bottom box, COLORID_NORMAL {0, 1, 3}, re-wrapped to its width (2 lines).
        val box = Win(0, EM_BOX_TOP * 8, WIDTH, HEIGHT - EM_BOX_TOP * 8)
        print(wrap(description(v), font(EM_NORMAL), EM_TEXT_WIDTH), EM_NORMAL, box, 3, EM_TEXT_Y, pal, 1, 3)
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

    private fun scrollArrows(v: BagView, w: Window, x: Int, top: Int, bottom: Int) {
        if (w.first > 0) arrow(UP, x, top)
        if (w.first + w.rows < v.total) arrow(DOWN, x, bottom)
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

    private fun put(x: Int, y: Int, c: Int) {
        if (x in 0 until targetW && y in 0 until GAME_H) target[y * targetW + x] = c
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

        /** The list rows shown (the game: FR / LG 6, Emerald 8). */
        const val FRLG_ROWS = 6
        const val EMERALD_ROWS = 6

        // FR / LG layout (game coordinates where they're the game's).
        /** The top part's height, the bar's top (the game's: the bar is 48 rows). */
        private const val FR_TOP = 112
        /** Where the panel's 24 left-out columns start. */
        private const val FR_CUT_X = 172
        private const val FR_CUT_W = 24
        private const val FR_BAR_X = 120
        /** The icon box in the game's bar. */
        private const val FR_BOX_L = 6
        private const val FR_BOX_T = 122
        private const val FR_BOX_R = 34
        private const val FR_BOX_B = 150
        /** The game's scroll arrows sit 2 right of its panel's middle; the narrowed panel's middle is 12 further left. */
        private const val FR_SCROLL_X = 148
        /** The description's width beside the icon box, and the lines the bar holds. */
        private const val FR_TEXT_WIDTH = 172
        private const val FR_TEXT_LINES = 3

        // Emerald layout (27 tiles wide, the last 3 pixels, plain stripes, cropped): 10 tiles of left column, then
        // the game's panel from its tile column 13, so everything in the panel sits 24 pixels left of the game's.
        private const val EM_W = 216
        private const val EM_LEFT_TILES = 10
        private const val EM_PANEL_TILE = 13
        private const val EM_SHIFT = (EM_PANEL_TILE - EM_LEFT_TILES) * 8
        private const val EM_DOTS = 2
        /** The icon box's tile rows (4) right above the description box's (from [EM_BOX_TOP] to the bottom). */
        private const val EM_ICON_TOP = 11
        private const val EM_BOX_TOP = 15
        /** The bag sprite's corner: its art (56 wide) between the dots and the icon box, clear of the panel. */
        private const val EM_BAG_X = 20
        private const val EM_BAG_Y = 26
        /** The description's place in the bottom box, its width, and the lines it holds (every item's fits). */
        private const val EM_TEXT_Y = 3
        private const val EM_TEXT_WIDTH = 200
        private const val EM_TEXT_LINES = 2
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
