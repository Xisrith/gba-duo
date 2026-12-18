package com.khumam.gbaduo.gen3.bag

import com.khumam.gbaduo.gen3.Snapshot
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** One item row of a pocket: the item and how many. */
data class BagRow(val item: Int, val quantity: Int)

/**
 * Everything the rebuilt Bag screen shows; equal values draw the same picture. [pocket] in the game's pocket order
 * (FR / LG: ITEMS, KEY ITEMS, POKé BALLS; Emerald: ITEMS, POKé BALLS, TMs & HMs, BERRIES, KEY ITEMS), [rows] the
 * pocket's items (the CANCEL / CLOSE BAG row after them is the screen's own), [scroll] the first row shown and
 * [cursor] the cursor's place among the rows shown, as the game's own list has them.
 */
data class BagView(
    val pocket: Int,
    val rows: List<BagRow>,
    val scroll: Int,
    val cursor: Int,
    /** Where the Bag was opened (the game's ITEMMENULOCATION_*). */
    val location: Int,
    val female: Boolean,
    /** The item on SELECT (FR / LG / E registeredItem), 0 for none. */
    val registered: Int,
    /**
     * A popup is up over the list (the item menu, a quantity, a message): the game greys the list's cursor, takes the
     * arrows away and empties the description meanwhile.
     */
    val popup: Boolean = false,
    /** The list's cursor as the game reprinted it under a popup: grey (the Bag reads it from the game's list window). */
    val greyCursor: Boolean = false,
) {
    /** The rows of the list: the items, then CANCEL / CLOSE BAG. */
    val total: Int get() = rows.size + 1

    /** The row the cursor is on (rows.size: CANCEL / CLOSE BAG). */
    val selected: Int get() = scroll + cursor
}

/**
 * Reads the Bag from a snapshot of the game's RAM (render thread, cheap): whether the game is on the Bag's item list
 * ([phase]) and what it shows ([view]). The game keeps the list's scroll and cursor in its Bag state every frame
 * (Task_BagMenu_HandleInput copies them out of its list menu), and the pocket's items in the save's bag pockets
 * (quantities XORed with the save's key).
 */
class BagReader(
    private val release: BagRelease,
    private val gMain: Long,
    /** gPaletteFade (see [com.khumam.gbaduo.gen3.MenuFade]); 0: not known (no fade followed). */
    private val paletteFade: Long = 0,
) {

    enum class Phase {
        /** The item list, taking the player's buttons (or switching pockets): rebuilt. */
        LIST,
        /** On the way out (the Bag fading out, the screens after it): whatever shows stays. */
        KEEP,
        /**
         * On the Bag's screen, its list not taking the buttons (no list task): something is up over it (the item menu, a
         * quantity, a message), drawn with the game's popups (gen3/popup) when there are some.
         */
        POPUP,
        /** Something the rebuild doesn't draw (another screen, another place the Bag is opened from): the mirror. */
        OTHER,
    }

    private class Ram(buffer: ByteBuffer) {
        private val b = buffer.duplicate().order(ByteOrder.LITTLE_ENDIAN)
        fun u8(a: Long): Int = Snapshot.ramOffset(a).let { if (it < 0) 0 else b.get(it).toInt() and 0xFF }
        fun u16(a: Long): Int = Snapshot.ramOffset(a).let { if (it < 0 || it + 1 >= b.limit()) 0 else b.getShort(it).toInt() and 0xFFFF }
        fun s16(a: Long): Int = u16(a).toShort().toInt()
        fun u32(a: Long): Long = Snapshot.ramOffset(a).let { if (it < 0 || it + 3 >= b.limit()) 0 else b.getInt(it).toLong() and 0xFFFFFFFFL }
    }

    private val emerald = release.kind == BagRelease.Kind.EMERALD

    /** The Bag's own task (the one reading the buttons) and its function, or null when there is none. */
    private fun bagTask(s: Ram): Pair<Long, Long>? {
        for (t in 0 until TASKS) {
            val base = release.tasks + t * TASK_SIZE
            if (s.u8(base + 4) == 0) continue
            val func = s.u32(base)
            if (func == release.listTask || func == release.switchTask || func in release.exitTasks) return base to func
        }
        return null
    }

    /** The game is on the Bag's screen (its list or anything over it). */
    fun onBagScreen(snapshot: ByteBuffer): Boolean = Ram(snapshot).u32(gMain + 4) == release.bagRun

    /** The u32 at gPaletteFade + 4 (the fade's amount and colour), 0 when not known. */
    fun fade(snapshot: ByteBuffer): Long = if (paletteFade == 0L) 0 else Ram(snapshot).u32(paletteFade + 4)

    fun phase(snapshot: ByteBuffer): Phase {
        val s = Ram(snapshot)
        if (s.u32(gMain + 4) != release.bagRun) return Phase.OTHER
        if (s.u8(release.state + 4) !in shownLocations) return Phase.OTHER
        val (_, func) = bagTask(s) ?: return Phase.POPUP
        return if (func in release.exitTasks) Phase.KEEP else Phase.LIST
    }

    /**
     * The Bag's item list as [snapshot] has it; null when the game isn't on it ([phase] not LIST or POPUP). Under a
     * popup ([BagView.popup]) the list is as the player left it: the Bag's state keeps its pocket, scroll and cursor.
     */
    fun view(snapshot: ByteBuffer): BagView? {
        val s = Ram(snapshot)
        if (s.u32(gMain + 4) != release.bagRun) return null
        val location = s.u8(release.state + 4)
        if (location !in shownLocations) return null
        val func = bagTask(s)?.second ?: 0L
        if (func in release.exitTasks) return null
        val pockets = release.pocketCount
        val now = if (emerald) s.u8(release.state + 5) else s.u16(release.state + 6)
        if (now !in 0 until pockets) return null
        // A pocket switch is drawn as done at once: the pocket it goes to (FR / LG stop at the ends, Emerald wraps).
        // A pocket switch is drawn as done at once: the pocket it goes to, as the bag sprite already shows it. (Not the
        // game's pocket index plus the switch's direction: the game moves its index half way through the switch while
        // the switch task still runs, which would show the pocket after the one it goes to for a few frames.)
        val pocket = if (func == release.switchTask) switchTarget(s).takeIf { it in 0 until pockets } ?: now else now
        val cursorAt = release.state + 8
        val scrollAt = release.state + if (emerald) 0x12 else 0xE
        val saveBlock2 = s.u32(release.saveBlock2Ptr)
        val key = s.u32(saveBlock2 + release.keyOffset).toInt() and 0xFFFF
        val slots = s.u32(release.pockets + pocket * 8)
        val capacity = s.u8(release.pockets + pocket * 8 + 4)
        val rows = ArrayList<BagRow>()
        for (i in 0 until capacity) {
            val item = s.u16(slots + i * 4)
            if (item == 0) break
            rows.add(BagRow(item, s.u16(slots + i * 4 + 2) xor key))
        }
        val total = rows.size + 1
        val shown = minOf(total, if (emerald) EMERALD_SHOWN else FRLG_SHOWN)
        val scroll = s.u16(scrollAt + pocket * 2).coerceIn(0, total - shown)
        val cursor = s.u16(cursorAt + pocket * 2).coerceIn(0, shown - 1)
        return BagView(
            pocket = pocket, rows = rows, scroll = scroll, cursor = cursor, location = location,
            female = s.u8(saveBlock2 + 8) != 0,
            registered = s.u16(s.u32(release.saveBlock1Ptr) + release.registeredOffset),
            popup = func == 0L,
        )
    }

    /** The pocket a switch under way goes to, from the bag sprite (see [BagRelease.sprites]); -1 if unknown. */
    private fun switchTarget(s: Ram): Int {
        val id = if (emerald) s.u8(s.u32(release.bagMenuPtr) + 0x804) else s.u8(release.bagSpriteId)
        if (id >= MAX_SPRITES) return -1
        val sprite = release.sprites + id * SPRITE_SIZE
        return if (emerald) s.u16(sprite + SPRITE_DATA0) - 1 else s.u8(sprite + SPRITE_ANIM_NUM)
    }

    /** The places the Bag is rebuilt for: opened from the start menu or a battle (not a shop, the PC, a party Give). */
    private val shownLocations = if (emerald) setOf(0, 1) else setOf(0, 5)

    companion object {
        private const val TASKS = 16
        private const val TASK_SIZE = 0x28
        private const val MAX_SPRITES = 64
        private const val SPRITE_SIZE = 0x44
        private const val SPRITE_ANIM_NUM = 0x2A
        private const val SPRITE_DATA0 = 0x2E
        /** Rows the game's list shows at most (FR / LG 6, Emerald MAX_ITEMS_SHOWN 8). */
        const val FRLG_SHOWN = 6
        const val EMERALD_SHOWN = 8
    }
}
