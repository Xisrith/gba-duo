package com.khumam.gbaduo.gen3.bag

/**
 * Whether the bottom screen shows the rebuilt Bag or the mirrored frame, decided once a snapshot while the mirror is on
 * (pure logic). The item list (or a pocket switch) is rebuilt, and so is the list with the game's popups over it (the
 * USE / GIVE / TOSS menu, a quantity, a message) or fading out after one ([BagReader.Phase.POPUP]: the caller passes
 * it only with popups to draw or a fade under way). A screen the Bag leads to through one of those (the party to use
 * an item on, the TM Case, the Berry Pouch) goes to the mirror. On the way out of the Bag itself (closed: its exit
 * fade, the screens after it, home again: the battle coming back reads as a screen of its own, done fading, while
 * still dark) whatever shows stays, so neither the fade nor the black ever shows.
 */
class BagShowing {

    var showing = false
        private set

    /** The Bag was closed (its exit fade seen): the screens after it are the way home. */
    private var leaving = false

    /**
     * One snapshot: the Bag's [phase], the game [onBagScreen] (its list or anything over it), on a [mirrored] screen.
     * True when the rebuilt picture has just come back and must be drawn again even if what it shows hasn't changed.
     */
    fun step(phase: BagReader.Phase, onBagScreen: Boolean, mirrored: Boolean): Boolean {
        when (phase) {
            BagReader.Phase.LIST, BagReader.Phase.POPUP -> {
                val back = !showing
                showing = true
                leaving = false
                return back
            }
            BagReader.Phase.KEEP -> leaving = true
            BagReader.Phase.OTHER -> if (onBagScreen || mirrored || !leaving) showing = false
        }
        return false
    }

    /** The mirror has ended: the next one starts from the mirror until the Bag's list is seen. */
    fun reset() {
        showing = false
        leaving = false
    }
}
