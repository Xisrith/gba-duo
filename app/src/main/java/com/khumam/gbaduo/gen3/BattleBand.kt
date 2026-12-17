package com.khumam.gbaduo.gen3

/**
 * What the battle's windows show right now, read from the game's RAM: everything the bottom screen's picture depends
 * on and nothing else, so equal states draw identical pictures (and a picture is drawn only when the state changes).
 * Strings are the game's own encoded bytes.
 */
data class BandState(
    val mode: BattleMode,
    /** Options > FRAME (0-based): the menu windows' frame art and colours. */
    val frameType: Int,
    /** MESSAGE: the whole message (gDisplayedStringBattle); ACTION: "What will X do?". */
    val text: List<Int> = emptyList(),
    /** How many bytes of [text] the game has printed so far (all of it on the command screen). */
    val printed: Int = text.size,
    val actionCursor: Int = 0,
    /** MOVES: the four move ids (0 none), the cursor, and the chosen move's PP and type. */
    val moves: List<Int> = emptyList(),
    val moveCursor: Int = 0,
    val pp: Int = 0,
    val maxPp: Int = 0,
    val moveType: Int = 0,
    /** MOVES: every move's PP left and maximum, as the game's move menu has them. */
    val pps: List<Int> = emptyList(),
    val maxPps: List<Int> = emptyList(),
    /**
     * LEVEL_UP: the level-up window's page (1: what each stat gained, 2: the new stats) and its six numbers in the
     * window's order (MAX. HP, ATTACK, DEFENSE, SP. ATK, SP. DEF, SPEED).
     */
    val levelUpPage: Int = 0,
    val levelUpStats: List<Int> = emptyList(),
)

/**
 * Builds the frame's bottom 48 rows as the game would draw them for a [BandState], from [Gen3Assets] only: the text
 * box's tiles and map, the player's window frame, the window layouts, fonts, colours and strings, exactly as the game's
 * own code places them (pret's battle_controller_player.c / battle_message.c). Checked against the game's own frames
 * in a headless mGBA: identical. [BattleScreen] then lays these windows out anew for the bottom screen.
 */
class BattleBandBuilder(
    private val assets: Gen3Assets,
    private val moveNames: (Int) -> List<Int>,
    private val moveType: (Int) -> Int = { 0 },
) {

    private val pixels = IntArray(WIDTH * ROWS)
    private var tilesFrame = -1
    private var tiles = assets.tiles

    /** The battle's backdrop behind the windows (the text box palette's darkest colour). */
    val backdrop: Int = rgb(assets.textboxPalette[9])

    /** The strip for [state], ARGB, 240 x 48 (a shared buffer: valid until the next call). */
    fun build(state: BandState): IntArray {
        val frame = useFrame(state)
        val palette = palette(frame, state)
        val screen = when (state.mode) {
            BattleMode.MESSAGE, BattleMode.LEVEL_UP -> 0
            BattleMode.ACTION -> 1
            BattleMode.MOVES -> 2
        }
        drawScreen(screen, palette)
        when (state.mode) {
            BattleMode.MESSAGE, BattleMode.LEVEL_UP -> printWindow(screen, WIN_MSG, visibleLines(state.text.take(state.printed)), palette)
            BattleMode.ACTION -> {
                printWindow(screen, WIN_ACTION_PROMPT, state.text, palette)
                printWindow(screen, WIN_ACTION_MENU, assets.battleMenu, palette)
                val c = state.actionCursor
                putTiles(screen, 7 * (c and 1) + 16, 35 + (c and 2), CURSOR_TILES, palette)
            }
            BattleMode.MOVES -> {
                for (i in 0 until 4) {
                    printWindow(screen, WIN_MOVE_NAME_1 + i, assets.dynamicColors + moveNames(state.moves.getOrElse(i) { 0 }), palette)
                }
                printWindow(screen, WIN_PP, assets.ppLabel, palette)
                printWindow(screen, WIN_PP_REMAINING, number2(state.pp) + listOf(SLASH) + number2(state.maxPp), palette)
                printWindow(screen, assets.typeWindow,
                    assets.typeLabel + listOf(0xFC, 0x06, 0x01) + assets.dynamicColors + assets.typeNames.getOrElse(state.moveType) { emptyList() },
                    palette)
                val c = state.moveCursor
                putTiles(screen, 9 * (c and 1) + 1, 55 + (c and 2), CURSOR_TILES, palette)
            }
        }
        return pixels
    }

    /** The tiles for [state]'s window frame; returns the frame index. */
    private fun useFrame(state: BandState): Int {
        val frame = state.frameType.coerceIn(0, assets.frameTiles.size - 1)
        if (frame != tilesFrame) {
            // LoadUserWindowGfx(2, 0x12 / 0x22, palette 1): the player's frame replaces these tiles in battle.
            tiles = assets.tiles.copyOf().also { t ->
                for (start in USER_FRAME_TILES) assets.frameTiles[frame].copyInto(t, start * 32)
            }
            tilesFrame = frame
        }
        return frame
    }

    // ---- The bottom screen's own text layout, in the game's fonts and colours -------------------------------

    /** Game pixels (ARGB) to be scaled up whole into a window's inside. */
    class TextBlock(val width: Int, val height: Int, val pixels: IntArray)

    /** A font and the colours to draw it in, from one of the game's battle windows. */
    private class Ink(val font: Gen3Font, val bank: IntArray, val fg: Int, val shadow: Int, val fill: Int,
                      val letterSpacing: Int, val lineHeight: Int)

    /** [fontWindow]'s font with [colorWindow]'s colours (its palette bank, foreground, shadow and fill). */
    private fun ink(fontWindow: Int, colorWindow: Int, palette: IntArray): Ink {
        val style = assets.texts[fontWindow]
        val colors = assets.texts[colorWindow]
        val base = assets.templates[colorWindow].palette * 16
        val bank = IntArray(16) { rgb(palette[base + it]) }
        val font = assets.fonts[style.font] ?: assets.fonts.values.first()
        return Ink(font, bank, colors.fg, colors.shadow, bank[colors.fill and 0xF], style.letterSpacing,
            maxOf(LINE_HEIGHT, font.height + style.lineSpacing))
    }

    /** One glyph placed on a line: its index in the text, its code, x, and colour indices. */
    private class Placed(val index: Int, val glyph: Int, val x: Int, val fg: Int, val shadow: Int)

    /**
     * Greedy word wrap of [text] [from]..[to] to [width] game pixels in [ink]'s font. The game's own line breaks inside
     * a paragraph become spaces (the bottom screen is wider than its window); colour codes carry on.
     */
    private fun wrap(text: List<Int>, from: Int, to: Int, ink: Ink, width: Int): List<List<Placed>> {
        val lines = ArrayList<List<Placed>>()
        var line = ArrayList<Placed>()
        var lineWidth = 0
        var fg = ink.fg
        var shadow = ink.shadow
        val space = ink.font.width(0x00) + ink.letterSpacing
        var i = from
        while (i < to) {
            // One word: glyphs up to the next space or break.
            val word = ArrayList<Pair<Int, Int>>() // index, glyph
            val colors = ArrayList<Pair<Int, Int>>()
            var wordWidth = 0
            while (i < to) {
                val b = text[i]
                if (b == 0x00 || b == NEWLINE || b == SCROLL || b == PARAGRAPH) break
                when (b) {
                    CONTROL -> {
                        val code = text.getOrElse(i + 1) { 0 }
                        fun arg(k: Int) = text.getOrElse(i + 2 + k) { 0 }
                        when (code) {
                            0x01 -> fg = arg(0)
                            0x03 -> shadow = arg(0)
                            0x04 -> { fg = arg(0); shadow = arg(2) }
                        }
                        i += 2 + (CONTROL_ARGS[code] ?: 1)
                        continue
                    }
                    PLACEHOLDER -> { i += 2; continue }
                }
                word.add(i to b)
                colors.add(fg to shadow)
                wordWidth += ink.font.width(b) + ink.letterSpacing
                i++
            }
            if (word.isNotEmpty()) {
                val gap = if (line.isEmpty()) 0 else space
                if (line.isNotEmpty() && lineWidth + gap + wordWidth > width) {
                    lines.add(line)
                    line = ArrayList()
                    lineWidth = 0
                }
                var x = lineWidth + if (line.isEmpty()) 0 else space
                for ((k, g) in word.withIndex()) {
                    val w = ink.font.width(g.second) + ink.letterSpacing
                    if (x + w > width && line.isNotEmpty()) { // a word longer than the line: break it
                        lines.add(line)
                        line = ArrayList()
                        x = 0
                    }
                    line.add(Placed(g.first, g.second, x, colors[k].first, colors[k].second))
                    x += w
                }
                lineWidth = x
            }
            if (i < to) i++ // the separator
        }
        if (line.isNotEmpty() || lines.isEmpty()) lines.add(line)
        return lines
    }

    private fun drawGlyph(block: IntArray, bw: Int, bh: Int, ink: Ink, p: Placed, x0: Int, y0: Int, fg: Int = ink.bank[p.fg], shadow: Int = ink.bank[p.shadow]) {
        for (gy in 0 until 16) for (gx in 0 until ink.font.width(p.glyph)) {
            val v = ink.font.pixel(p.glyph, gx, gy)
            if (v != 1 && v != 2) continue
            val x = x0 + p.x + gx
            val y = y0 + gy
            if (x in 0 until bw && y in 0 until bh) block[y * bw + x] = if (v == 1) fg else shadow
        }
    }

    private fun drawTileInto(block: IntArray, bw: Int, bh: Int, entry: Int, px: Int, py: Int, palette: IntArray) {
        val tile = entry and 0x3FF
        val bank = (entry shr 12) and 0xF
        for (y in 0 until 8) for (x in 0 until 8) {
            val o = tile * 32 + y * 4 + x / 2
            val index = if (o < tiles.size) (tiles[o].toInt() shr (4 * (x and 1))) and 0xF else 0
            val xx = px + x
            val yy = py + y
            if (index != 0 && xx in 0 until bw && yy in 0 until bh) block[yy * bw + xx] = rgb(palette[bank * 16 + index])
        }
    }

    /** The top box's text for [state]: what [topText] shows, before it is fitted. */
    private fun topSource(state: BandState): Pair<List<Int>, Int> = when (state.mode) {
        BattleMode.MOVES -> assets.moveDescriptions.getOrElse(state.moves.getOrElse(state.moveCursor) { 0 }) { emptyList() }
            // A word the game hyphenated over two of its lines ("whip-/like") is one word across the bottom screen.
            .let { d -> d.filterIndexed { i, b -> !(b == NEWLINE && i > 0 && d[i - 1] == HYPHEN) } }
            .let { it to it.size }
        else -> state.text to state.printed.coerceIn(0, state.text.size)
    }

    private fun topInk(state: BandState, palette: IntArray): Ink =
        if (state.mode == BattleMode.MOVES) ink(WIN_MSG, WIN_MOVE_NAME_1, palette) else ink(WIN_MSG, WIN_MSG, palette)

    /** How many lines the top box's whole text takes at [width] game pixels (to pick a scale that fits two). */
    fun topLineCount(state: BandState, width: Int): Int {
        val palette = palette(useFrame(state), state)
        val (text, _) = topSource(state)
        return wrap(text, 0, text.size, topInk(state, palette), width - 2 * TEXT_PAD).size
    }

    /**
     * The top box's inside, [width] x [height] game pixels: two lines in the game's font (a move's description: three),
     * word-wrapped to the full width. A message is wrapped whole and revealed as far as the game has printed it (so a
     * word never jumps to the next line while it is typed), showing the two lines the game has reached; a new paragraph
     * starts over.
     */
    fun topText(state: BandState, width: Int, height: Int): TextBlock {
        val palette = palette(useFrame(state), state)
        val ink = topInk(state, palette)
        val block = IntArray(width * height) { ink.fill }
        val (text, printed) = topSource(state)
        if (printed > 0) {
            val last = printed - 1
            // A paragraph mark just printed is the game waiting for A with the paragraph still up: it starts over
            // only once the next one prints.
            val start = (0 until last).lastOrNull { text[it] == PARAGRAPH }?.plus(1) ?: 0
            val end = (start until text.size).firstOrNull { text[it] == PARAGRAPH } ?: text.size
            val lines = wrap(text, start, end, ink, width - 2 * TEXT_PAD)
            val shown = if (state.mode == BattleMode.MOVES) DESCRIPTION_LINES else TOP_LINES
            val reached = lines.indexOfLast { line -> line.any { it.index <= last } }.coerceAtLeast(0)
            val first = if (reached >= shown) reached - (shown - 1) else 0
            val y0 = (height - shown * ink.lineHeight) / 2
            for (k in 0 until shown) {
                val line = lines.getOrNull(first + k) ?: break
                for (p in line) if (p.index < printed) drawGlyph(block, width, height, ink, p, TEXT_PAD, y0 + k * ink.lineHeight)
            }
        }
        return TextBlock(width, height, block)
    }

    /** The move grid's natural size in game pixels (the widest entry decides the columns). */
    fun movesSize(state: BandState): Pair<Int, Int> {
        val palette = palette(useFrame(state), state)
        val ink = ink(WIN_MOVE_NAME_1, WIN_MOVE_NAME_1, palette)
        val cell = (0 until 4).maxOf { cellWidth(state, it, ink) }
        return (2 * cell + COLUMN_GAP) to (2 * CELL_LINES * ink.lineHeight + ROW_GAP)
    }

    /** The move's type name, as the game's move menu writes it after "TYPE/". */
    private fun typeName(id: Int): List<Int> = assets.typeNames.getOrElse(moveType(id)) { emptyList() }

    /** "PP" and the PP left and maximum, as the game's move menu writes them ("PP 35/35"). */
    private fun ppLine(state: BandState, i: Int): List<Int> =
        assets.ppLabel + listOf(0x00) + number2(state.pps.getOrElse(i) { 0 }) + listOf(SLASH) + number2(state.maxPps.getOrElse(i) { 0 })

    private fun textWidth(text: List<Int>, ink: Ink): Int = text.sumOf { ink.font.width(it) + ink.letterSpacing }

    /** A move's cell: the cursor, then the name, or under it the PP and, a gap on, the type. */
    private fun cellWidth(state: BandState, i: Int, ink: Ink): Int {
        val id = state.moves.getOrElse(i) { 0 }
        val name = textWidth(moveNames(id), ink)
        if (id == 0) return CURSOR_WIDTH + name
        return CURSOR_WIDTH + maxOf(name, textWidth(ppLine(state, i), ink) + TYPE_GAP + textWidth(typeName(id), ink))
    }

    /**
     * The move list as the DS games lay it out, in the game's own font and colours: the four moves in the game's 2x2
     * order with its cursor, each in the middle of its quarter of [width] x [height] game pixels, two lines a move: the
     * name, and under it its PP (in the game's PP colours for how much is left) and its type ending at the column's
     * right edge.
     */
    fun moves(state: BandState, width: Int, height: Int): TextBlock {
        val palette = palette(useFrame(state), state)
        val ink = ink(WIN_MOVE_NAME_1, WIN_MOVE_NAME_1, palette)
        val block = IntArray(width * height) { ink.fill }
        val cell = (0 until 4).maxOf { cellWidth(state, it, ink) }
        val colW = width / 2
        val rowH = height / 2
        for (i in 0 until 4) {
            val id = state.moves.getOrElse(i) { 0 }
            val x0 = (i and 1) * colW + (colW - cell) / 2
            val y = (i shr 1) * rowH + (rowH - CELL_LINES * ink.lineHeight) / 2
            if (i == state.moveCursor) {
                for ((k, t) in CURSOR_TILES.withIndex()) drawTileInto(block, width, height, t, x0, y + k * 8, palette)
            }
            placeRun(block, width, height, ink, moveNames(id), x0 + CURSOR_WIDTH, y, ink.bank[ink.fg], ink.bank[ink.shadow])
            if (id == 0) continue
            val s = ppState(state.pps.getOrElse(i) { 0 }, state.maxPps.getOrElse(i) { 0 })
            val ppFg = rgb(assets.ppPalette[s * 2])
            val ppShadow = rgb(assets.ppPalette[s * 2 + 1])
            val line2 = y + ink.lineHeight
            placeRun(block, width, height, ink, ppLine(state, i), x0 + CURSOR_WIDTH, line2, ppFg, ppShadow)
            val type = typeName(id)
            placeRun(block, width, height, ink, type, x0 + cell - textWidth(type, ink), line2, ink.bank[ink.fg], ink.bank[ink.shadow])
        }
        return TextBlock(width, height, block)
    }

    // ---- The level-up window ---------------------------------------------------------------------------------

    /** The level-up window's colours: palette 5's TEXT_DYNAMIC_COLOR_5 / _4 / _6 (fill, letters, shadow). */
    private fun levelUpColor(index: Int): Int = rgb(assets.windowTextPalette[index])

    /**
     * A string as the game's text printer runs it in [font], with no letter spacing (as the level-up window prints):
     * font changes (FC 06) and extra symbols (F9 n, glyph 0x100 + n) applied; its width in pixels. Drawn at ([x0],
     * [y0]) into [block] when given.
     */
    private fun run(text: List<Int>, font: Int, block: IntArray? = null, bw: Int = 0, bh: Int = 0, x0: Int = 0, y0: Int = 0,
                    fg: Int = 0, shadow: Int = 0): Int {
        var f = assets.fonts[font] ?: assets.fonts.values.first()
        var x = 0
        var i = 0
        while (i < text.size) {
            var b = text[i++]
            when (b) {
                CONTROL -> {
                    val code = text.getOrElse(i) { 0 }
                    if (code == 0x06) assets.fonts[text.getOrElse(i + 1) { 0 }]?.let { f = it }
                    i += 1 + (CONTROL_ARGS[code] ?: 1)
                    continue
                }
                PLACEHOLDER -> { i++; continue }
                NEWLINE, PARAGRAPH, SCROLL -> continue
                EXTRA_SYMBOL -> b = 0x100 or text.getOrElse(i++) { 0 }
            }
            if (block != null) {
                for (gy in 0 until 16) for (gx in 0 until f.width(b)) {
                    val v = f.pixel(b, gx, gy)
                    if (v != 1 && v != 2) continue
                    val px = x0 + x + gx
                    val py = y0 + gy
                    if (px in 0 until bw && py in 0 until bh) block[py * bw + px] = if (v == 1) fg else shadow
                }
            }
            x += f.width(b)
        }
        return x
    }

    /** A number in the game's digits (ConvertIntToDecimalStringN, left-aligned). */
    private fun digits(n: Int): List<Int> = n.toString().map { 0xA1 + (it - '0') }

    /** What the window writes after a stat's name: page 1 the sign and the gain, page 2 the new stat. */
    private fun levelUpValue(state: BandState, i: Int): Pair<List<Int>, List<Int>> {
        val n = state.levelUpStats.getOrElse(i) { 0 }
        return if (state.levelUpPage == 2) emptyList<Int>() to digits(n)
        else (if (n >= 0) assets.levelUpPlus else assets.levelUpMinus) to digits(kotlin.math.abs(n))
    }

    /**
     * The level-up window as the game draws it (DrawLevelUpWindowPg1 / Pg2 into B_WIN_LEVEL_UP_BOX, 80 x 88): each
     * stat's name at the left, 15 pixels a row; page 1 the sign at 56 and the gain after it, page 2 the stat ending at
     * the same place.
     */
    fun levelUpWindow(state: BandState): TextBlock {
        val w = LEVEL_UP_WIDTH
        val h = LEVEL_UP_HEIGHT
        val block = IntArray(w * h) { levelUpColor(LVLUP_FILL) }
        val fg = levelUpColor(LVLUP_FG)
        val shadow = levelUpColor(LVLUP_SHADOW)
        val font = assets.normalFont
        for (i in 0 until 6) {
            val y = i * LEVEL_UP_ROW
            run(assets.levelUpStatNames[i], font, block, w, h, 0, y, fg, shadow)
            val (sign, number) = levelUpValue(state, i)
            val n = state.levelUpStats.getOrElse(i) { 0 }
            if (state.levelUpPage == 2) {
                run(number, font, block, w, h, LEVEL_UP_VALUE_X + 6 * (4 - number.size), y, fg, shadow)
            } else {
                run(sign, font, block, w, h, LEVEL_UP_VALUE_X, y, fg, shadow)
                val oneDigit = kotlin.math.abs(n) <= 9
                if (assets.levelUpGainSpaced) {
                    run(listOf(0x00) + number, font, block, w, h, LEVEL_UP_VALUE_X + if (oneDigit) 12 else 6, y, fg, shadow)
                } else {
                    run(number, font, block, w, h, LEVEL_UP_VALUE_X + if (oneDigit) 18 else 12, y, fg, shadow)
                }
            }
        }
        return TextBlock(w, h, block)
    }

    /**
     * The level-up panel's natural size in game pixels: the names, a gap, and a value column as wide as the widest
     * value either page can show, so turning the page never changes the scale.
     */
    fun levelUpSize(): Pair<Int, Int> {
        val font = assets.normalFont
        val names = assets.levelUpStatNames.maxOf { run(it, font) }
        return (names + COLUMN_GAP + levelUpValueWidth()) to (6 * LEVEL_UP_ROW)
    }

    private fun levelUpValueWidth(): Int {
        val font = assets.normalFont
        val gain = maxOf(run(assets.levelUpPlus, font), run(assets.levelUpMinus, font)) + run(digits(99), font)
        return maxOf(gain + run(listOf(0x00), font), run(digits(999), font))
    }

    /**
     * The level-up window laid out for the bottom screen, [width] x [height] game pixels, in the game's font and its
     * colours on the command box's own fill: the six names down the left, and in a column beside them page 1's signs
     * and gains or page 2's stats, numbers ending at the column's right edge as the game aligns them.
     */
    fun levelUpPanel(state: BandState, width: Int, height: Int): TextBlock {
        val palette = palette(useFrame(state), state)
        val menu = ink(WIN_ACTION_MENU, WIN_ACTION_MENU, palette)
        val block = IntArray(width * height) { menu.fill }
        val fg = levelUpColor(LVLUP_FG)
        val shadow = levelUpColor(LVLUP_SHADOW)
        val font = assets.normalFont
        val (natural, naturalH) = levelUpSize()
        val x0 = (width - natural) / 2
        val y0 = (height - naturalH) / 2
        val valueRight = x0 + natural
        val valueLeft = valueRight - levelUpValueWidth()
        for (i in 0 until 6) {
            val y = y0 + i * LEVEL_UP_ROW
            run(assets.levelUpStatNames[i], font, block, width, height, x0, y, fg, shadow)
            val (sign, number) = levelUpValue(state, i)
            if (sign.isNotEmpty()) run(sign, font, block, width, height, valueLeft, y, fg, shadow)
            run(number, font, block, width, height, valueRight - run(number, font), y, fg, shadow)
        }
        return TextBlock(width, height, block)
    }

    private fun placeRun(block: IntArray, bw: Int, bh: Int, ink: Ink, text: List<Int>, x0: Int, y0: Int, fg: Int, shadow: Int) {
        var x = 0
        for (b in text) {
            if (b == CONTROL || b == PLACEHOLDER) continue
            drawGlyph(block, bw, bh, ink, Placed(0, b, x, ink.fg, ink.shadow), x0, y0, fg, shadow)
            x += ink.font.width(b) + ink.letterSpacing
        }
    }

    /** Banks 0 (text box), 1 (the player's frame), 5 (the menus' text, with the PP colours for the chosen move). */
    private fun palette(frame: Int, state: BandState): IntArray {
        val p = IntArray(16 * 16)
        assets.textboxPalette.copyInto(p, 0, 0, 16)
        assets.framePalettes[frame].copyInto(p, 16)
        assets.windowTextPalette.copyInto(p, 5 * 16)
        if (state.mode == BattleMode.MOVES) {
            val s = ppState(state.pp, state.maxPp)
            p[5 * 16 + 12] = assets.ppPalette[s * 2]
            p[5 * 16 + 11] = assets.ppPalette[s * 2 + 1]
        }
        return p
    }

    private fun drawScreen(screen: Int, palette: IntArray) {
        for (ty in 0 until 6) for (tx in 0 until 30) {
            val entry = assets.tilemap[(screen * 20 + FIRST_ROW + ty) * 32 + tx]
            drawTile(entry, tx * 8, ty * 8, palette)
        }
    }

    private fun drawTile(entry: Int, px: Int, py: Int, palette: IntArray) {
        val tile = entry and 0x3FF
        val hflip = entry and 0x400 != 0
        val vflip = entry and 0x800 != 0
        val bank = (entry shr 12) and 0xF
        for (y in 0 until 8) for (x in 0 until 8) {
            val sx = if (hflip) 7 - x else x
            val sy = if (vflip) 7 - y else y
            val o = tile * 32 + sy * 4 + sx / 2
            val index = if (o < tiles.size) (tiles[o].toInt() shr (4 * (sx and 1))) and 0xF else 0
            val yy = py + y
            if (yy in 0 until ROWS) pixels[yy * WIDTH + px + x] = if (index == 0) backdrop else rgb(palette[bank * 16 + index])
        }
    }

    private fun putTiles(screen: Int, tx: Int, ty: Int, tileIds: IntArray, palette: IntArray) {
        for ((k, t) in tileIds.withIndex()) drawTile(t, tx * 8, (ty + k - (screen * 20 + FIRST_ROW)) * 8, palette)
    }

    /** The game's text printer, for one window: fill it, then the glyphs with its colours, control codes applied. */
    private fun printWindow(screen: Int, window: Int, text: List<Int>, palette: IntArray) {
        val t = assets.templates[window]
        val style = assets.texts[window]
        val left = t.left * 8
        val top = (t.top - (screen * 20 + FIRST_ROW)) * 8
        val w = t.width * 8
        val h = t.height * 8
        val bank = t.palette * 16
        val fill = rgb(palette[bank + (style.fill and 0xF)])
        for (y in 0 until h) for (x in 0 until w) {
            val yy = top + y
            if (yy in 0 until ROWS && left + x < WIDTH) pixels[yy * WIDTH + left + x] = fill
        }
        var font = assets.fonts[style.font] ?: return
        var fg = style.fg
        var shadow = style.shadow
        var x = style.x
        var y = style.y
        var i = 0
        while (i < text.size) {
            val b = text[i++]
            when (b) {
                NEWLINE -> { x = style.x; y += font.height + style.lineSpacing }
                PLACEHOLDER -> i++
                CONTROL -> {
                    val code = text.getOrElse(i) { 0 }
                    fun arg(k: Int) = text.getOrElse(i + 1 + k) { 0 }
                    when (code) {
                        0x01 -> fg = arg(0)
                        0x03 -> shadow = arg(0)
                        0x04 -> { fg = arg(0); shadow = arg(2) }
                        0x06 -> font = assets.fonts[arg(0)] ?: font
                        0x13 -> x = arg(0)
                    }
                    i += 1 + (CONTROL_ARGS[code] ?: 1)
                }
                else -> {
                    val gw = font.width(b)
                    for (gy in 0 until 16) for (gx in 0 until gw) {
                        val v = font.pixel(b, gx, gy)
                        if (v != 1 && v != 2) continue
                        val px = x + gx
                        val py = y + gy
                        if (px >= w || py >= h) continue
                        val yy = top + py
                        if (yy in 0 until ROWS) pixels[yy * WIDTH + left + px] = rgb(palette[bank + if (v == 1) fg else shadow])
                    }
                    x += gw + style.letterSpacing
                }
            }
        }
    }

    companion object {
        const val WIDTH = 240
        const val ROWS = 48
        private const val FIRST_ROW = 14 // the band is tile rows 14..19 of each 20-row screen of the text box map
        private val USER_FRAME_TILES = intArrayOf(0x12, 0x22)
        private val CURSOR_TILES = intArrayOf(1, 2) // ActionSelectionCreateCursorAt: tiles 1, 2, palette 0
        /** The command menu: each command 7 tiles wide (the cursor and its name), 2 tiles tall. */
        const val COMMAND_CELL_WIDTH = 56

        /**
         * Command [c]'s cell in the command screen's band, [left, top, right, bottom): where the game puts its cursor
         * (ActionSelectionCreateCursorAt: tile 16 + 7 * (c & 1), 35 + (c & 2)) and the name after it, cut at the frame.
         */
        fun commandCell(c: Int): IntArray {
            val x = (16 + 7 * (c and 1)) * 8
            val y = (35 + (c and 2) - (20 + FIRST_ROW)) * 8
            return intArrayOf(x, y, minOf(x + COMMAND_CELL_WIDTH, WIDTH - 6), y + 16)
        }

        /** The top box always holds two lines: all a battle message ever needs. */
        const val TOP_LINES = 2
        /** A move's description needs three lines across the bottom screen (FireRed's longest, in the game's font). */
        const val DESCRIPTION_LINES = 3
        private const val LINE_HEIGHT = 16
        private const val TEXT_PAD = 3
        private const val CURSOR_WIDTH = 8
        private const val CELL_LINES = 2 // a move: its name, then its PP and type
        private const val TYPE_GAP = 6
        private const val COLUMN_GAP = 8
        private const val ROW_GAP = 4
        private const val WIN_MSG = 0
        private const val WIN_ACTION_PROMPT = 1
        private const val WIN_ACTION_MENU = 2
        private const val WIN_MOVE_NAME_1 = 3
        private const val WIN_PP = 7
        private const val WIN_PP_REMAINING = 9
        private const val NEWLINE = 0xFE
        private const val PLACEHOLDER = 0xFD
        private const val CONTROL = 0xFC
        private const val PARAGRAPH = 0xFB
        private const val SCROLL = 0xFA
        private const val EXTRA_SYMBOL = 0xF9
        private const val SLASH = 0xBA
        private const val HYPHEN = 0xAE
        /** B_WIN_LEVEL_UP_BOX: 10 x 11 tiles; a row every 15 pixels, the values from 56. */
        const val LEVEL_UP_WIDTH = 80
        const val LEVEL_UP_HEIGHT = 88
        private const val LEVEL_UP_ROW = 15
        private const val LEVEL_UP_VALUE_X = 56
        private const val LVLUP_FILL = 14
        private const val LVLUP_FG = 13
        private const val LVLUP_SHADOW = 15
        private const val SPACER = 0x77
        private val CONTROL_ARGS = mapOf(0x04 to 3, 0x07 to 0, 0x09 to 0, 0x0A to 0, 0x0B to 2, 0x0F to 0, 0x10 to 2,
            0x15 to 0, 0x16 to 0, 0x17 to 0, 0x18 to 0)

        /** BGR555 to ARGB, as mGBA expands it. */
        fun rgb(c: Int): Int {
            fun e(v: Int) = (v shl 3) or (v shr 2)
            return (0xFF shl 24) or (e(c and 31) shl 16) or (e((c shr 5) and 31) shl 8) or e((c shr 10) and 31)
        }

        /** ConvertIntToDecimalStringN(.., STR_CONV_MODE_RIGHT_ALIGN, 2). */
        fun number2(n: Int): List<Int> {
            val v = n.coerceIn(0, 99)
            val tens = if (v >= 10) 0xA1 + v / 10 else SPACER
            return listOf(tens, 0xA1 + v % 10)
        }

        /** GetCurrentPpToMaxPpState: 3 normal ... 0 nearly out. */
        fun ppState(cur: Int, max: Int): Int = when {
            max == cur -> 3
            max <= 2 -> if (cur > 1) 3 else 2 - cur
            max <= 7 -> if (cur > 2) 3 else 2 - cur
            cur == 0 -> 2
            cur <= max / 4 -> 1
            cur > max / 2 -> 3
            else -> 0
        }

        /**
         * The message window's two lines for what has been printed: a new paragraph clears it, a scroll or newline
         * starts a line, and only the last two lines stay (the window is two lines tall). Control codes stay in place.
         */
        fun visibleLines(printed: List<Int>): List<Int> {
            val lines = ArrayList<MutableList<Int>>().apply { add(ArrayList()) }
            var i = 0
            while (i < printed.size) {
                val b = printed[i++]
                when (b) {
                    // the last one printed: the game waits for A with the paragraph still up
                    PARAGRAPH -> if (i < printed.size) { lines.clear(); lines.add(ArrayList()) }
                    NEWLINE, SCROLL -> lines.add(ArrayList())
                    CONTROL -> {
                        val code = printed.getOrElse(i) { 0 }
                        val n = 1 + (CONTROL_ARGS[code] ?: 1)
                        lines.last().add(b)
                        repeat(n) { k -> printed.getOrNull(i + k)?.let { lines.last().add(it) } }
                        i += n
                    }
                    PLACEHOLDER -> i++
                    else -> lines.last().add(b)
                }
            }
            val shown = lines.takeLast(2)
            return shown.flatMapIndexed { k, line -> if (k == 0) line else listOf(NEWLINE) + line }
        }
    }
}
