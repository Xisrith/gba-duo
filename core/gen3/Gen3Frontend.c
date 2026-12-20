/* Gen3Frontend.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3Frontend.kt; step A's part
 * (Gen3Frontend.h): the class TopRequests. */
#include "Gen3Frontend.h"

/* TopRequests' private companion */
#define SCENE 1
#define HOLD 2
#define MIRROR 4
#define KEEP 8

void Gen3Frontend_TopRequests_init(struct Gen3Frontend_TopRequests* requests, const struct BattleTop* widen) {
	for (int i = 0; i < 16; ++i) {
		requests->all[i] = (struct TopRequest) {
			.band = (i & SCENE) != 0 ? Gen3Frontend_BAND : SplitGate_NONE,
			.widen = widen,
			.hold = (i & HOLD) != 0,
			.mirror = (i & MIRROR) != 0,
			.keepTop = (i & KEEP) != 0,
		};
	}
}

const struct TopRequest* Gen3Frontend_TopRequests_of(const struct Gen3Frontend_TopRequests* requests, bool scene,
                                                     const struct MenuMirror* menus) {
	return &requests->all[(scene ? SCENE : 0) | (menus->hold ? HOLD : 0) | (menus->mirror ? MIRROR : 0) |
	                      (menus->keep ? KEEP : 0)];
}

const struct TopRequest* Gen3Frontend_TopRequests_whole(const struct Gen3Frontend_TopRequests* requests) {
	return &requests->all[0];
}
