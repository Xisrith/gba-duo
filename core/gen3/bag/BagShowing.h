/* BagShowing.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/bag/BagShowing.kt. */
#ifndef GEN3_BAG_BAG_SHOWING_H
#define GEN3_BAG_BAG_SHOWING_H

#include "bag/BagReader.h"

#include <stdbool.h>

/**
 * Whether the bottom screen shows the rebuilt Bag or the mirrored frame, decided once a snapshot while the mirror is on
 * (pure logic). The item list (or a pocket switch) is rebuilt, and so is the list with the game's popups over it (the
 * USE / GIVE / TOSS menu, a quantity, a message) or fading out after one ([BagReader.Phase.POPUP]: the caller passes
 * it only with popups to draw or a fade under way). A screen the Bag leads to through one of those (the party to use
 * an item on, the TM Case, the Berry Pouch) goes to the mirror. On the way out of the Bag itself (closed: its exit
 * fade, the screens after it, home again: the battle coming back reads as a screen of its own, done fading, while
 * still dark) whatever shows stays, so neither the fade nor the black ever shows.
 */
struct BagShowing {
	/* showing: read-only outside BagShowing.c (private set). */
	bool showing;

	/** The Bag was closed (its exit fade seen): the screens after it are the way home. */
	bool leaving;
};

/* The Kotlin constructor: the initial values. */
void BagShowing_init(struct BagShowing* s);

/**
 * One snapshot: the Bag's [phase], the game [onBagScreen] (its list or anything over it), on a [mirrored] screen.
 * True when the rebuilt picture has just come back and must be drawn again even if what it shows hasn't changed.
 */
bool BagShowing_step(struct BagShowing* s, enum BagReader_Phase phase, bool onBagScreen, bool mirrored);

/** The mirror has ended: the next one starts from the mirror until the Bag's list is seen. */
void BagShowing_reset(struct BagShowing* s);

#endif
