package com.khumam.gbaduo.gen3.bag

/**
 * Whether the bottom screen shows the rebuilt Bag or the mirrored frame, decided once a snapshot while the mirror is on
 * (pure logic). The item list (or a pocket switch) is rebuilt. Anything the rebuild doesn't draw goes back to the
 * mirror: the Bag's own screen with something over its list (the USE / GIVE / TOSS menu, a quantity, a message), a
 * mirrored screen (the party, picked to use an item on), or another screen opened from the Bag once it is up (FR / LG
 * the TM Case). On the way out (the Bag fading, the black screens after it, home again) whatever shows stays, so
 * neither the fade nor the black ever shows.
 */
class BagShowing {

    var showing = false
        private set

    /**
     * One snapshot: the Bag's [phase], the game [onBagScreen] (its list or anything over it), on a [mirrored] screen,
     * on a screen [elsewhere] (see [BagReader.elsewhere]). True when the rebuilt picture has just come back and must
     * be drawn again even if what it shows hasn't changed.
     */
    fun step(phase: BagReader.Phase, onBagScreen: Boolean, mirrored: Boolean, elsewhere: Boolean): Boolean {
        when (phase) {
            BagReader.Phase.LIST -> {
                val back = !showing
                showing = true
                return back
            }
            BagReader.Phase.KEEP -> Unit
            BagReader.Phase.OTHER -> if (onBagScreen || mirrored || elsewhere) showing = false
        }
        return false
    }

    /** The mirror has ended: the next one starts from the mirror until the Bag's list is seen. */
    fun reset() {
        showing = false
    }
}
