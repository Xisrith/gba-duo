package com.khumam.gbaduo.gen3

import com.khumam.gbaduo.gen3.BattleBandBuilder.Companion.rgb

/**
 * The battle's command and move buttons for the bottom screen, from the game's own art only: each button is a party
 * menu slot box (gPartyMenuBg_Gfx, the wide slot without an HP bar, stretched tile by tile) in the party menu's own box
 * colours, the one under the game's cursor in its current-selection colours (party_menu.c's palette tables). The text
 * is the battle's (the menu string, move names, PP) in its normal font, printed in the box's colours as the party menu
 * prints a name; a move's type is the summary screen's type icon. Draws into a picture [width] pixels wide.
 */
class BattleButtons(
    private val assets: Gen3Assets,
    private val moveNames: (Int) -> List<Int>,
    private val moveType: (Int) -> Int,
) {
    private val font = assets.fonts[assets.normalFont] ?: assets.fonts.values.first()
    private val spacing = assets.texts[WIN_ACTION_MENU].letterSpacing
    private val normal = boxPalette(selected = false)
    private val selected = boxPalette(selected = true)

    /** FIGHT, BAG, POKéMON, RUN: the battle menu's string cut at its line break and its CLEAR_TO codes. */
    val labels: List<List<Int>> = run {
        val s = assets.battleMenu
        val out = ArrayList<List<Int>>()
        var cur = ArrayList<Int>()
        var i = 0
        while (i < s.size) {
            val b = s[i]
            when (b) {
                NEWLINE -> { out.add(cur); cur = ArrayList(); i++ }
                CONTROL -> {
                    val code = s.getOrElse(i + 1) { 0 }
                    if (code == CLEAR_TO) { out.add(cur); cur = ArrayList() }
                    i += 2 + (BattleBandBuilder.CONTROL_ARGS[code] ?: 1)
                }
                else -> { cur.add(b); i++ }
            }
        }
        out.add(cur)
        out.filter { it.isNotEmpty() }
    }

    /** Command [command] (0 FIGHT, 1 BAG, 2 POKéMON, 3 RUN) in [box], [chosen] when the game's cursor is on it. */
    fun command(out: IntArray, width: Int, box: Box, command: Int, chosen: Boolean) {
        val pal = if (chosen) selected else normal
        slotBox(out, width, box, pal)
        val label = labels.getOrElse(command) { emptyList() }
        text(out, width, box, label, box.left + (box.width - textWidth(label)) / 2, box.top + (box.height - LINE) / 2 - 1,
            pal[INK], pal[INK_SHADOW])
    }

    /**
     * Move [i] of [state] in [box]: its name, and under it its type icon, "PP" and the PP left and maximum (in the game's
     * PP colours once it runs low); [chosen] when the game's cursor is on it. A slot without a move shows the game's "-".
     */
    fun move(out: IntArray, width: Int, box: Box, state: BandState, i: Int, chosen: Boolean) {
        val pal = if (chosen) selected else normal
        slotBox(out, width, box, pal)
        val id = state.moves.getOrElse(i) { 0 }
        val x = box.left + PAD
        val y = box.top + (box.height - 2 * LINE) / 2 - 1
        text(out, width, box, moveNames(id), x, y, pal[INK], pal[INK_SHADOW])
        if (id == 0) return
        val iconWidth = typeIcon(out, width, box, moveType(id), x, y + LINE + 1)
        val pp = state.pps.getOrElse(i) { 0 }
        val max = state.maxPps.getOrElse(i) { 0 }
        val s = BattleBandBuilder.ppState(pp, max)
        val fg = if (s == PP_NORMAL) pal[INK] else rgb(assets.ppPalette[s * 2])
        val shadow = if (s == PP_NORMAL) pal[INK_SHADOW] else rgb(assets.ppPalette[s * 2 + 1])
        text(out, width, box, assets.ppLabel, x + iconWidth + ICON_GAP, y + LINE, fg, shadow)
        val numbers = BattleBandBuilder.number2(pp) + listOf(SLASH) + BattleBandBuilder.number2(max)
        text(out, width, box, numbers, box.right - PAD - textWidth(numbers), y + LINE, fg, shadow)
    }

    /** The widest a move cell's two lines get (the name, or the icon, "PP" and "99/99"), padding included. */
    fun moveWidth(id: Int): Int = 2 * PAD + maxOf(textWidth(moveNames(id)),
        typeIconSize(moveType(id)).first + ICON_GAP + textWidth(assets.ppLabel) + ICON_GAP +
            textWidth(BattleBandBuilder.number2(99) + listOf(SLASH) + BattleBandBuilder.number2(99)))

    fun labelWidth(command: Int): Int = textWidth(labels.getOrElse(command) { emptyList() })

    /** The slot box's 16 colours (ARGB): its palette bank with the colours LoadPartyBoxPalette loads for the state. */
    private fun boxPalette(selected: Boolean): IntArray {
        val buf = assets.partyBgPalette
        val p = IntArray(16) { buf[BOX_BANK * 16 + it] }
        val (ids1, ids2) = if (selected) CURR_SELECTION_1 to CURR_SELECTION_2 else NORMAL_1 to NORMAL_2
        ids1.forEachIndexed { k, id -> p[OFFSETS_1[k]] = buf[id] }
        ids2.forEachIndexed { k, id -> p[OFFSETS_2[k]] = buf[id] }
        return IntArray(16) { rgb(p[it]) }
    }

    /** The wide slot box stretched over [box]: its first and last tile columns and rows as they are, the middle repeated. */
    private fun slotBox(out: IntArray, width: Int, box: Box, pal: IntArray) {
        val across = (box.width + 7) / 8
        val down = (box.height + 7) / 8
        for (ty in 0 until down) for (tx in 0 until across) {
            val col = when (tx) { 0 -> 0; across - 1 -> SLOT_COLUMNS - 1; else -> SLOT_MIDDLE }
            val row = when (ty) { 0 -> 0; down - 1 -> 2; else -> 1 }
            val px = if (tx == across - 1) box.right - 8 else box.left + tx * 8
            val py = if (ty == down - 1) box.bottom - 8 else box.top + ty * 8
            val tile = assets.slotWideNoHp[row * SLOT_COLUMNS + col]
            for (y in 0 until 8) for (x in 0 until 8) {
                val o = tile * 32 + y * 4 + x / 2
                if (o >= assets.partyBgTiles.size) continue
                val c = (assets.partyBgTiles[o].toInt() shr (4 * (x and 1))) and 0xF
                if (c != 0) put(out, width, box, px + x, py + y, pal[c])
            }
        }
    }

    private fun typeIconSize(type: Int): Pair<Int, Int> =
        assets.menuInfoIcons.getOrNull(type + 1)?.let { it[0] to it[1] } ?: (0 to 0)

    /** The summary screen's icon for [type] at ([x0], [y0]); its width. */
    private fun typeIcon(out: IntArray, width: Int, box: Box, type: Int, x0: Int, y0: Int): Int {
        val icon = assets.menuInfoIcons.getOrNull(type + 1) ?: return 0
        val (w, h, tile) = Triple(icon[0], icon[1], icon[2])
        for (y in 0 until h) for (x in 0 until w) {
            val t = tile + (y / 8) * SHEET_TILES + x / 8
            val o = t * 32 + (y % 8) * 4 + (x % 8) / 2
            if (o >= assets.menuInfoTiles.size) continue
            val c = (assets.menuInfoTiles[o].toInt() shr (4 * (x and 1))) and 0xF
            if (c != 0) put(out, width, box, x0 + x, y0 + y, rgb(assets.menuInfoPalette[c]))
        }
        return w
    }

    private fun textWidth(t: List<Int>): Int = glyphs(t).sumOf { font.width(it) + spacing }

    /** The glyphs [t] prints (control codes and placeholders left out). */
    private fun glyphs(t: List<Int>): List<Int> {
        val out = ArrayList<Int>()
        var i = 0
        while (i < t.size) {
            val b = t[i++]
            when (b) {
                CONTROL -> i += 1 + (BattleBandBuilder.CONTROL_ARGS[t.getOrElse(i) { 0 }] ?: 1)
                PLACEHOLDER -> i++
                NEWLINE -> {}
                else -> out.add(b)
            }
        }
        return out
    }

    private fun text(out: IntArray, width: Int, box: Box, t: List<Int>, x0: Int, y0: Int, fg: Int, shadow: Int) {
        var x = x0
        for (g in glyphs(t)) {
            val gw = font.width(g)
            for (gy in 0 until LINE) for (gx in 0 until gw) {
                val v = font.pixel(g, gx, gy)
                if (v == 1 || v == 2) put(out, width, box, x + gx, y0 + gy, if (v == 1) fg else shadow)
            }
            x += gw + spacing
        }
    }

    private fun put(out: IntArray, width: Int, box: Box, x: Int, y: Int, c: Int) {
        if (x in box.left until box.right && y in box.top until box.bottom) out[y * width + x] = c
    }

    companion object {
        private const val WIN_ACTION_MENU = 2
        private const val LINE = 16
        private const val PAD = 8
        private const val ICON_GAP = 3
        private const val PP_NORMAL = 3
        private const val SLOT_COLUMNS = 18
        private const val SLOT_MIDDLE = 8
        private const val SHEET_TILES = 16
        /** The box's text colours, as the party menu prints a Pokémon's name into it. */
        private const val INK = 3
        private const val INK_SHADOW = 2
        private const val NEWLINE = 0xFE
        private const val PLACEHOLDER = 0xFD
        private const val CONTROL = 0xFC
        private const val CLEAR_TO = 0x13
        private const val SLASH = 0xBA

        // party_menu.c: the slot box's palette bank, and the palBuffer colours it loads into it per state.
        private const val BOX_BANK = 3
        private val OFFSETS_1 = intArrayOf(4, 5, 6)
        private val OFFSETS_2 = intArrayOf(1, 7, 8)
        private val NORMAL_1 = intArrayOf(52, 53, 54)
        private val NORMAL_2 = intArrayOf(49, 55, 56)
        private val CURR_SELECTION_1 = intArrayOf(116, 117, 118)
        private val CURR_SELECTION_2 = intArrayOf(97, 103, 104)
    }
}
