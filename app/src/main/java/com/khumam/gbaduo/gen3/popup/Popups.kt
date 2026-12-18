package com.khumam.gbaduo.gen3.popup

import java.nio.ByteBuffer

/**
 * A window of the game's, by its template: bg, left and top, width and height (tiles; -1: any).
 */
data class WindowKey(val bg: Int, val left: Int, val top: Int, val width: Int, val height: Int) {
    fun matches(w: GameWindow) = w.bg == bg && (left < 0 || w.left == left) && (top < 0 || w.top == top) &&
        (width < 0 || w.width == width) && (height < 0 || w.height == height)
}

/**
 * A box of the rebuilt screen's own that one of the game's windows prints into: the window's lines go there as the
 * game printed them ([x], [y]: where the window's top-left pixel goes), as much of each as fits [room] pixels across
 * (less where a popup covers the box's rows), at most [lines] lines of [pitch] rows; the window's fill left out, so
 * the box shows through.
 */
data class Slot(val x: Int, val y: Int, val room: Int, val lines: Int, val pitch: Int = 16, val reflow: Boolean = false)

/**
 * A message window wider than the canvas (the party's message box, the Bag's): drawn across the whole canvas in the
 * frame the game drew around it ([side] tiles at each end: 1 the player's frame, 2 the dialog frame; where the game's
 * screen cut its right end off, the left end turned over: [GameWindows.strip]), on its rows, the message re-wrapped to it from the game's printed words ([Reflow]).
 */
data class MessageBox(val side: Int)

/**
 * Windows the game shows in a box of its screen's own art, which the rebuilt screen has no room for: drawn side by side
 * (in order, no gaps) at [x], [y] (the first window's top-left pixel), on the popup's fill colour in the popup's frame
 * (the frame of the popup up with them).
 */
data class Panel(val windows: List<WindowKey>, val x: Int, val y: Int)

/**
 * What a rebuilt screen (the Bag, the party) tells the popup layer: its own windows (drawn by the screen itself, left
 * alone), the windows that print into one of its boxes ([slots]), windows put together in a box of their own
 * ([panels]), and whether sprites the game shows with a popup (FR / LG's quantity arrows) move with it.
 */
class PopupParent(
    val own: List<WindowKey>,
    val slots: Map<WindowKey, Slot> = emptyMap(),
    val panels: List<Panel> = emptyList(),
    val messages: Map<WindowKey, MessageBox> = emptyMap(),
    val carrySprites: Boolean = false,
)

/**
 * The game's popups over a rebuilt screen, drawn from the game's own pixels (render thread). [read] finds them in a
 * snapshot: every window on the screen that isn't the parent's own; [draw] puts them into the rebuilt picture (ARGB,
 * [width] x [height], one GBA pixel each) where [PopupLayout] places them, each in the frame the game drew around it,
 * the slot windows into their boxes. Colours are the game's unfaded ones: the parent fades the whole picture.
 */
class Popups(private val release: WindowRelease) {

    /** The popups of one snapshot: equal values draw the same picture. */
    class Shown internal constructor(
        /** Which windows (by template): a change of this is a popup opening or closing. */
        val key: List<WindowKey>,
        internal val layers: List<Layer>,
        private val hash: Int,
    ) {
        val isEmpty: Boolean get() = layers.isEmpty()
        override fun equals(other: Any?) = other is Shown && other.key == key && other.hash == hash && other.layers == layers
        override fun hashCode() = hash
    }

    /** One window's picture where it goes. */
    internal data class Layer(val x: Int, val y: Int, val pixels: IntArray, val width: Int, val height: Int) {
        override fun equals(other: Any?) = other is Layer && other.x == x && other.y == y && other.width == width &&
            other.height == height && other.pixels.contentEquals(pixels)
        override fun hashCode() = (x * 31 + y) * 31 + pixels.contentHashCode()
    }

    fun read(snapshot: ByteBuffer, parent: PopupParent, width: Int): Shown {
        val g = GameWindows(release, snapshot)
        val windows = g.shown.filter { w -> parent.own.none { it.matches(w) } }
        val slotted = windows.mapNotNull { w -> parent.slots.entries.firstOrNull { it.key.matches(w) }?.let { w to it.value } }
        val panelled = windows.filter { w -> parent.panels.any { p -> p.windows.any { it.matches(w) } } }
        // (Emerald's Bag has two windows on the message box's template and tiles, its own and the item menu's: one box,
        // the one the game prints in)
        val boxed = windows.mapNotNull { w -> parent.messages.entries.firstOrNull { it.key.matches(w) }?.let { w to it.value } }
            .groupBy { (w, _) -> listOf(w.bg, w.left, w.top, w.width, w.height) }.values
            .map { same -> same.maxByOrNull { (w, _) -> g.printed(w) }!! }
        val popups = windows.filter { w -> slotted.none { it.first === w } && w !in panelled && parent.messages.keys.none { it.matches(w) } }
            // back to front: the BG behind first, then by id (the later window over the earlier one)
            .sortedWith(compareBy({ -g.priority(it.bg) }, { it.id }))
        val frames = popups.map { g.frame(it) }
        val boxes = popups.mapIndexed { i, w ->
            PopupLayout.Box(w.left * 8, w.top * 8, w.width * 8, w.height * 8, g.usedWidth(w), frames[i] != null)
        }
        val placed = PopupLayout.place(boxes, width).toMutableList()
        // A popup over a slot's text (the party's prompt beside its action list) is cut to what it prints, its right
        // edge staying, so the text shows whole where it can.
        for ((w, slot) in slotted) {
            val textEnd = slot.x + g.usedWidth(w)
            val top = slot.y
            val bottom = slot.y + minOf(w.height * 8, slot.lines * slot.pitch)
            popups.indices.forEach { i ->
                val border = if (boxes[i].framed) PopupLayout.FRAME else 0
                val p = placed[i]
                val rows = boxes[i].y - border < bottom && boxes[i].y + boxes[i].height + border > top
                if (rows && p.x - border < textEnd && boxes[i].used < p.width) {
                    placed[i] = PopupLayout.Placed(p.x + p.width - boxes[i].used, boxes[i].used)
                }
            }
        }
        val layers = ArrayList<Layer>()
        val sprites = if (parent.carrySprites && popups.isNotEmpty()) g.sprites() else emptyList()
        // Slot windows first (they are the parent's boxes' text), each cut where a popup covers its rows.
        for ((w, slot) in slotted) {
            val px = g.pixels(w)
            val fillIndex = g.fill(w)
            val fill = if (fillIndex == 0) 0 else g.color(w.palette * 16 + fillIndex)
            val rows = minOf(px.height, slot.lines * slot.pitch)
            val bottom = slot.y + rows
            var room = slot.room
            popups.forEachIndexed { i, _ ->
                val border = if (boxes[i].framed) PopupLayout.FRAME else 0
                val top = boxes[i].y - border
                val end = boxes[i].y + boxes[i].height + border
                if (top < bottom && end > slot.y) room = minOf(room, placed[i].x - border - slot.x)
            }
            if (slot.reflow) {
                // Re-wrapped to the room it has (Emerald's Bag messages in the rebuilt description box).
                if (room <= 0) continue
                val text = Reflow.render(px, fill, room, slot.lines, slot.pitch)
                layers.add(Layer(slot.x, slot.y, text.argb, text.width, text.height))
                continue
            }
            val cols = room.coerceIn(0, px.width)
            if (cols == 0 || rows == 0) continue
            val out = IntArray(cols * rows)
            for (y in 0 until rows) for (x in 0 until cols) {
                val c = px[x, y]
                out[y * cols + x] = if (c == fill) 0 else c
            }
            layers.add(Layer(slot.x, slot.y, out, cols, rows))
        }
        // Panels (under the popups): their windows side by side on the fill of the popup up with them, in its frame.
        val host = popups.indices.firstOrNull { frames[it] != null }
        if (host != null) for (panel in parent.panels) {
            val ws = panel.windows.map { k -> panelled.firstOrNull { k.matches(it) } ?: return@map null }
            if (ws.any { it == null }) continue
            val pics = ws.map { g.pixels(it!!) }
            val pw = pics.sumOf { it.width }
            val ph = pics.maxOf { it.height }
            val lw = pw + 2 * PopupLayout.FRAME
            val lh = ph + 2 * PopupLayout.FRAME
            val out = IntArray(lw * lh)
            val hw = popups[host]
            val fill = g.color(hw.palette * 16 + g.fill(hw))
            for (y in PopupLayout.FRAME until lh - PopupLayout.FRAME) for (x in PopupLayout.FRAME until lw - PopupLayout.FRAME) out[y * lw + x] = fill
            drawFrame(frames[host]!!, out, lw, lh)
            var at = PopupLayout.FRAME
            for (pic in pics) {
                for (y in 0 until pic.height) for (x in 0 until pic.width) {
                    val c = pic[x, y]
                    if (c != 0) out[(y + PopupLayout.FRAME) * lw + at + x] = c
                }
                at += pic.width
            }
            layers.add(Layer(panel.x - PopupLayout.FRAME, panel.y - PopupLayout.FRAME, out, lw, lh))
        }
        // Message boxes (over the panels, under the popups): across the canvas, the message re-wrapped.
        for ((w, box) in boxed) {
            val strip = g.strip(w, box.side) ?: continue
            val border = box.side * 8
            val inner = width - 2 * border
            val lw = width
            val lh = w.height * 8 + 16
            val out = IntArray(lw * lh)
            drawStrip(strip, out, lw, lh)
            val fillIndex = g.fill(w)
            val fill = g.color(w.palette * 16 + fillIndex)
            for (y in 8 until lh - 8) for (x in border until lw - border) out[y * lw + x] = if (fillIndex == 0) 0 else fill
            val text = Reflow.render(g.pixels(w), if (fillIndex == 0) 0 else fill, inner, w.height * 8 / 16)
            for (y in 0 until text.height) for (x in 0 until text.width) {
                val c = text[x, y]
                if (c != 0) out[(y + 8) * lw + border + x] = c
            }
            layers.add(Layer(0, w.top * 8 - 8, out, lw, lh))
        }
        // Boxes reaching under the popup to their right first, then the rest (the game's order).
        val order = popups.indices.sortedBy { if (placed[it].under) 0 else 1 }
        for (i in order) {
            val w = popups[i]
            val p = placed[i]
            val px = g.pixels(w)
            val frame = frames[i]
            val border = if (frame != null) PopupLayout.FRAME else 0
            val lw = p.width + 2 * border
            val lh = px.height + 2 * border
            val out = IntArray(lw * lh)
            if (frame != null) drawFrame(frame, out, lw, lh)
            // The inside: the window's own pixels from its left; cut, it keeps its left part (where the text starts);
            // reaching under the next popup, its fill beyond its own width.
            val fill = g.fill(w).let { if (it == 0) 0 else g.color(w.palette * 16 + it) }
            for (y in 0 until px.height) for (x in 0 until p.width) {
                val c = if (x < px.width) px[x, y] else fill
                if (c != 0) out[(y + border) * lw + x + border] = c
            }
            layers.add(Layer(p.x - border, w.top * 8 - border, out, lw, lh))
            // The sprites the game shows around it (FR / LG's quantity arrows) move with it.
            val dx = p.x + p.width - (w.left * 8 + w.width * 8)
            for (s in sprites) {
                val cx = s.x + s.pixels.width / 2
                val cy = s.y + s.pixels.height / 2
                if (cx >= w.left * 8 - border && cx < (w.left + w.width) * 8 + border &&
                    cy >= w.top * 8 - border - CARRY_ROWS && cy < (w.top + w.height) * 8 + border + CARRY_ROWS
                ) layers.add(Layer(s.x + dx, s.y, s.pixels.argb, s.pixels.width, s.pixels.height))
            }
        }
        val key = (slotted.map { it.first } + panelled + boxed.map { it.first } + popups).map { WindowKey(it.bg, it.left, it.top, it.width, it.height) }
        return Shown(key, layers, layers.fold(key.hashCode()) { h, l -> h * 31 + l.hashCode() })
    }

    /** Draws [shown] into [picture] ([width] x [height] ARGB), transparent pixels left as they are. */
    fun draw(shown: Shown, picture: IntArray, width: Int, height: Int) {
        for (l in shown.layers) for (y in 0 until l.height) {
            val py = l.y + y
            if (py !in 0 until height) continue
            for (x in 0 until l.width) {
                val px = l.x + x
                val c = l.pixels[y * l.width + x]
                if (c != 0 && px in 0 until width) picture[py * width + px] = c
            }
        }
    }

    /** The frame's 9 slices around a [w] x [h] picture: corners, edges tiled (the last tile cut), the inside left as is. */
    private fun drawFrame(f: Frame, out: IntArray, w: Int, h: Int) {
        fun tile(t: Pixels, x0: Int, y0: Int, maxX: Int, maxY: Int) {
            for (y in 0 until 8) for (x in 0 until 8) {
                val px = x0 + x
                val py = y0 + y
                val c = t[x, y]
                if (c != 0 && px < maxX && py < maxY) out[py * w + px] = c
            }
        }
        val t = f.tiles
        var x = 8
        while (x < w - 8) {
            tile(t[Frame.T], x, 0, w - 8, h)
            tile(t[Frame.B], x, h - 8, w - 8, h)
            x += 8
        }
        var y = 8
        while (y < h - 8) {
            tile(t[Frame.L], 0, y, w, h - 8)
            tile(t[Frame.R], w - 8, y, w, h - 8)
            y += 8
        }
        tile(t[Frame.TL], 0, 0, w, h)
        tile(t[Frame.TR], w - 8, 0, w, h)
        tile(t[Frame.BL], 0, h - 8, w, h)
        tile(t[Frame.BR], w - 8, h - 8, w, h)
    }

    /** A frame drawn row by row ([Strip]) around a [w] x [h] picture: its ends as the game has them, its edges tiled. */
    private fun drawStrip(f: Strip, out: IntArray, w: Int, h: Int) {
        fun tile(t: Pixels, x0: Int, y0: Int, maxX: Int) {
            for (y in 0 until 8) for (x in 0 until 8) {
                val px = x0 + x
                val py = y0 + y
                val c = t[x, y]
                if (c != 0 && px in 0 until maxX && py in 0 until h) out[py * w + px] = c
            }
        }
        val side = f.side * 8
        f.rows.forEachIndexed { r, row ->
            val y = r * 8
            row.edge?.let { e -> var x = side; while (x < w - side) { tile(e, x, y, w - side); x += 8 } }
            row.left.forEachIndexed { k, t -> tile(t, k * 8, y, w) }
            row.right.forEachIndexed { k, t -> tile(t, w - side + k * 8, y, w) }
        }
    }

    private companion object {
        /** How far above or below a popup its sprites can be (the quantity's arrows sit on its frame). */
        const val CARRY_ROWS = 16
    }
}

/**
 * Steadiness for popups opening and closing (pure logic): a new [key] shows once it has held for [snapshots] snapshots
 * in a row, so no picture mixes the screen before and after; what changes within the same key shows at once.
 */
class Steady<T>(private val snapshots: Int = 2) {
    var shown: T? = null
        private set
    private var candidate: T? = null
    private var count = 0
    private var started = false

    /** One snapshot's [key]: true when it is the one to show now. */
    fun step(key: T): Boolean {
        if (started && key == shown) {
            candidate = null
            count = 0
            return true
        }
        if (key == candidate) count++ else {
            candidate = key
            count = 1
        }
        if (count >= snapshots) {
            shown = key
            started = true
            candidate = null
            count = 0
            return true
        }
        return false
    }

    /** Forget what showed: the next key waits again. */
    fun reset() {
        shown = null
        started = false
        candidate = null
        count = 0
    }
}
