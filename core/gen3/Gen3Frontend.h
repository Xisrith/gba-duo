/* Gen3Frontend.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3Frontend.kt.
 *
 * Step A has only what TopScreenControllerTest needs: the companion's BAND and the class TopRequests. Step F
 * translates the rest of the file here, in its order (Gen3Frontend, its Session and LateBottom, the companion's
 * detect and widenFor). */
#ifndef GEN3_FRONTEND_GEN3_H
#define GEN3_FRONTEND_GEN3_H

#include "Frontend.h"
#include "Gen3Game.h"
#include "Gen3Menus.h"

#include <stdbool.h>

/* ---- companion object ---- */

/** Gen III battles: the text box and command menus are the frame's bottom 48 rows.
 * C: SplitGate.pack(112, 48) worked out, so that it is a constant ((y shl 16) or (rows and 0xFFFF)). */
#define Gen3Frontend_BAND ((int32_t) ((112 << 16) | 48))

/**
 * The top screen's request for one loop: the battle scene cut at [BAND] (widened by [widen]), and what [MenuMirror]
 * settled on. Each of the 16 is made once, so a loop allocates nothing.
 */
struct Gen3Frontend_TopRequests {
	struct TopRequest all[16];
};

/* The constructor: TopRequests(widen), widen NULL for null. */
void Gen3Frontend_TopRequests_init(struct Gen3Frontend_TopRequests* requests, const struct BattleTop* widen);

const struct TopRequest* Gen3Frontend_TopRequests_of(const struct Gen3Frontend_TopRequests* requests, bool scene,
                                                     const struct MenuMirror* menus);

/** The whole frame on the top: no split, no hold, no mirror. */
const struct TopRequest* Gen3Frontend_TopRequests_whole(const struct Gen3Frontend_TopRequests* requests);

#endif
