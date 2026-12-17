package com.khumam.gbaduo.gen3.bag

/**
 * Whether the bottom screen shows the rebuilt Bag or the mirrored frame, decided once a snapshot while the mirror is on
 * (pure logic). The item list (or a pocket switch) is rebuilt. Anything the rebuild doesn't draw goes back to the
 * mirror: the Bag's own screen with something over its list (the USE / GIVE / TOSS menu, a quantity, a message), or
 * a mirrored screen (the party, picked to use an item on). A screen opened from the Bag (FR / LG the TM Case) is only
 * reached through its item menu, so the mirror already shows by then. On the way out (the Bag fading, the screens
 * after it, home again: the battle coming back reads as a screen of its own, done fading, while still dark) whatever
 * shows stays, so neither the fade nor the black ever shows.
 */
class BagShowing {

    var showing = false
        private set

    /**
     * One snapshot: the Bag's [phase], the game [onBagScreen] (its list or anything over it), on a [mirrored] screen.
     * True when the rebuilt picture has just come back and must be drawn again even if what it shows hasn't changed.
     */
    fun step(phase: BagReader.Phase, onBagScreen: Boolean, mirrored: Boolean): Boolean {
        when (phase) {
            BagReader.Phase.LIST -> {
                val back = !showing
                showing = true
                return back
            }
            BagReader.Phase.KEEP -> Unit
            BagReader.Phase.OTHER -> if (onBagScreen || mirrored) showing = false
        }
        return false
    }

    /** The mirror has ended: the next one starts from the mirror until the Bag's list is seen. */
    fun reset() {
        showing = false
    }
}
