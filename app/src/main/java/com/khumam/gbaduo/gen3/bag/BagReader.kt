package com.khumam.gbaduo.gen3.bag

import com.khumam.gbaduo.gen3.Gen3Menus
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
    /** gMain.callback2 of the game's home screens (the battle scene, the overworld). */
    private val home: Set<Long> = emptySet(),
    /** gPaletteFade (see [Gen3Menus.fadeSettled]); 0: not known. */
    private val paletteFade: Long = 0,
) {

    enum class Phase {
        /** The item list, taking the player's buttons (or switching pockets): rebuilt. */
        LIST,
        /** On the way out (the Bag fading out, the screens after it): whatever shows stays. */
        KEEP,
        /** Something the rebuild doesn't draw (a USE / GIVE / TOSS menu, a message, another screen): the mirror. */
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

    /**
     * The game is on a screen of its own that isn't the Bag or home, and done fading in: one opened from the Bag (FR / LG
     * the TM Case or the Berry Pouch). Not the black setups and fades between screens.
     */
    fun elsewhere(snapshot: ByteBuffer): Boolean {
        val s = Ram(snapshot)
        val callback2 = s.u32(gMain + 4)
        if (callback2 == release.bagRun || callback2 in home || paletteFade == 0L) return false
        return Gen3Menus.fadeSettled(s.u32(paletteFade + 4))
    }

    fun phase(snapshot: ByteBuffer): Phase {
        val s = Ram(snapshot)
        if (s.u32(gMain + 4) != release.bagRun) return Phase.OTHER
        if (s.u8(release.state + 4) !in shownLocations) return Phase.OTHER
        val (_, func) = bagTask(s) ?: return Phase.OTHER
        return if (func in release.exitTasks) Phase.KEEP else Phase.LIST
    }

    /** The Bag's item list as [snapshot] has it; null when the game isn't on it ([phase] not LIST). */
    fun view(snapshot: ByteBuffer): BagView? {
        val s = Ram(snapshot)
        if (s.u32(gMain + 4) != release.bagRun) return null
        val location = s.u8(release.state + 4)
        if (location !in shownLocations) return null
        val (task, func) = bagTask(s) ?: return null
        if (func in release.exitTasks) return null
        val pockets = release.pocketCount
        val now = if (emerald) s.u8(release.state + 5) else s.u16(release.state + 6)
        if (now !in 0 until pockets) return null
        // A pocket switch is drawn as done at once: the pocket it goes to (FR / LG stop at the ends, Emerald wraps).
        var pocket = now
        if (func == release.switchTask) {
            val dir = s.s16(task + 8 + SWITCH_DIR * 2).coerceIn(-1, 1)
            pocket = if (emerald) (now + dir + pockets) % pockets else (now + dir).coerceIn(0, pockets - 1)
        }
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
        )
    }

    /** The places the Bag is rebuilt for: opened from the start menu or a battle (not a shop, the PC, a party Give). */
    private val shownLocations = if (emerald) setOf(0, 1) else setOf(0, 5)

    companion object {
        private const val TASKS = 16
        private const val TASK_SIZE = 0x28
        private const val SWITCH_DIR = 11 // tSwitchDir / tPocketSwitchDir: data[11]
        /** Rows the game's list shows at most (FR / LG 6, Emerald MAX_ITEMS_SHOWN 8). */
        const val FRLG_SHOWN = 6
        const val EMERALD_SHOWN = 8
    }
}
