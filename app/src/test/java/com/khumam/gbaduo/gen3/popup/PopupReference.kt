package com.khumam.gbaduo.gen3.popup

import com.khumam.gbaduo.gen3.Reference

/** The popups' pictures for [Reference]: each call writes what it is given (when a reference is being written) and hands it back. */
internal object PopupReference {

    /** `<key>.pix`. */
    fun pixels(key: String, px: Pixels): Pixels {
        Reference.picture(key, px.argb, px.width, px.height)
        return px
    }

    /**
     * What [Popups.read] gave: `<key>/layers.txt` (a line "key <bg> <left> <top> <width> <height>" per window key, then
     * a line "layer <x> <y> <width> <height>" per layer, in order) and each layer's pixels as `<key>/layer_<i>.pix`.
     */
    fun shown(key: String, shown: Popups.Shown): Popups.Shown {
        if (!Reference.on) return shown
        val text = StringBuilder()
        for (k in shown.key) text.append("key ${k.bg} ${k.left} ${k.top} ${k.width} ${k.height}\n")
        for ((i, l) in shown.layers.withIndex()) {
            text.append("layer ${l.x} ${l.y} ${l.width} ${l.height}\n")
            Reference.picture("$key/layer_$i", l.pixels, l.width, l.height)
        }
        Reference.text("$key/layers", text.toString())
        return shown
    }

    /**
     * The windows on the game's screen: `<key>/windows.txt`, a line "<id> <bg> <left> <top> <width> <height> <palette>
     * <baseBlock> <data, hex>" for each of [GameWindows.shown], in order.
     */
    fun windows(key: String, g: GameWindows) {
        if (!Reference.on) return
        val text = StringBuilder()
        for (w in g.shown) {
            text.append("${w.id} ${w.bg} ${w.left} ${w.top} ${w.width} ${w.height} ${w.palette} ${w.baseBlock} %08X\n".format(w.data))
        }
        Reference.text("$key/windows", text.toString())
    }

    /**
     * The sprites on the game's screen ([GameWindows.sprites]): `<key>/sprites.txt`, a line "<x> <y> <width> <height>
     * <priority>" each, in order, and each one's pixels as `<key>/sprite_<i>.pix`.
     */
    fun sprites(key: String, g: GameWindows) {
        if (!Reference.on) return
        val text = StringBuilder()
        for ((i, s) in g.sprites().withIndex()) {
            text.append("${s.x} ${s.y} ${s.pixels.width} ${s.pixels.height} ${s.priority}\n")
            pixels("$key/sprite_$i", s.pixels)
        }
        Reference.text("$key/sprites", text.toString())
    }

    /** A window's frame: its 8 tiles as `<key>_<k>.pix`, k as in [Frame] (0 top-left .. 7 bottom-right). */
    fun frame(key: String, frame: Frame): Frame {
        for ((k, t) in frame.tiles.withIndex()) pixels("${key}_$k", t)
        return frame
    }

    /**
     * A message box's frame row by row: `<key>_row<r>_left<i>.pix`, `<key>_row<r>_edge.pix` (where the row has one)
     * and `<key>_row<r>_right<i>.pix`.
     */
    fun strip(key: String, strip: Strip): Strip {
        for ((r, row) in strip.rows.withIndex()) {
            for ((i, t) in row.left.withIndex()) pixels("${key}_row${r}_left$i", t)
            row.edge?.let { pixels("${key}_row${r}_edge", it) }
            for ((i, t) in row.right.withIndex()) pixels("${key}_row${r}_right$i", t)
        }
        return strip
    }
}
