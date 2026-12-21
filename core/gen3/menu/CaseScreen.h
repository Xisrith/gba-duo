/* CaseScreen.h: FR/LG TM Case, FR/LG Berry Pouch, and Emerald Pokeblock Case rebuilt as native 213x160 bottom
 * screens. Uses MenuLayers (VRAM/BG/OAM/gWindows), Reflow for bottom description boxes, Popups for item/action
 * popups, and MenuFade for smooth fades in step with the game. */
#ifndef GEN3_MENU_CASE_SCREEN_H
#define GEN3_MENU_CASE_SCREEN_H

#include "Frontend.h"
#include "Gen3Battle.h"
#include "gen3_mem.h"
#include "menu/MenuLayers.h"
#include "popup/Popups.h"

#include <stdbool.h>
#include <stdint.h>

enum CaseScreen_Kind {
	CaseScreen_NONE,
	CaseScreen_TM_CASE,
	CaseScreen_BERRY_POUCH,
	CaseScreen_POKEBLOCK_CASE,
};

struct CaseScreen {
	uint32_t* pixels; /* MenuLayers_PIXELS (213x160), unfaded */
	uint32_t* faded;  /* MenuLayers_PIXELS (213x160), faded */
	struct MenuLayers_Scratch scratch;
	const struct WindowRelease* release;
	struct Popups popups;
	bool hasPopups;
	struct Popups_Shown shownPopups;
	bool active;
};

bool CaseScreen_init(struct CaseScreen* s);
void CaseScreen_free(struct CaseScreen* s);
void CaseScreen_prepare(struct CaseScreen* s, const struct Gen3Battle* battle);
void CaseScreen_restart(struct CaseScreen* s);

/* Detects whether snapshot is on TM Case, Berry Pouch, or Pokeblock Case. */
enum CaseScreen_Kind CaseScreen_detect(const struct Gen3Battle* battle, const struct Gen3Mem* snapshot);

/* Renders the active case screen onto target if snapshot is on one of the 3 cases.
 * Returns true if handled. */
bool CaseScreen_render(struct CaseScreen* s, const struct Gen3Battle* battle, const struct Gen3Mem* buffer,
                       const struct BottomTarget* target, int32_t surfaceW, int32_t surfaceH, int32_t scale,
                       bool redraw);

/* Pure builder: builds the 213x160 picture (with fade applied) into s->faded. */
void CaseScreen_build(struct CaseScreen* s, const struct Gen3Battle* battle, const struct Gen3Mem* snapshot,
                      enum CaseScreen_Kind kind);

#endif
