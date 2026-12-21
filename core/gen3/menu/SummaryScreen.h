/* SummaryScreen.h: Pokemon Summary Screen (FireRed/LeafGreen & Emerald — all pages, move details, move-replace)
 * rebuilt as a native 213x160 bottom screen using MenuLayers and MenuFade. */
#ifndef GEN3_MENU_SUMMARY_SCREEN_H
#define GEN3_MENU_SUMMARY_SCREEN_H

#include "Frontend.h"
#include "Gen3Battle.h"
#include "gen3_mem.h"
#include "menu/MenuLayers.h"

#include <stdbool.h>
#include <stdint.h>

enum SummaryScreen_Family {
	SummaryScreen_NONE,
	SummaryScreen_FRLG,
	SummaryScreen_EMERALD,
};

struct SummaryScreen {
	uint32_t* pixels; /* MenuLayers_PIXELS (213x160), unfaded */
	uint32_t* faded;  /* MenuLayers_PIXELS (213x160), faded */
	struct MenuLayers_Scratch scratch;
	const struct WindowRelease* release;
	bool active;
};

bool SummaryScreen_init(struct SummaryScreen* s);
void SummaryScreen_free(struct SummaryScreen* s);
void SummaryScreen_prepare(struct SummaryScreen* s, const struct Gen3Battle* battle);
void SummaryScreen_restart(struct SummaryScreen* s);

/* Detects whether snapshot is on the Pokemon Summary Screen (FR/LG or Emerald). */
enum SummaryScreen_Family SummaryScreen_detect(const struct Gen3Battle* battle, const struct Gen3Mem* snapshot);

/* Renders the Summary Screen onto target if snapshot is on it. Returns true if handled. */
bool SummaryScreen_render(struct SummaryScreen* s, const struct Gen3Battle* battle, const struct Gen3Mem* buffer,
                          const struct BottomTarget* target, int32_t surfaceW, int32_t surfaceH, int32_t scale,
                          bool redraw);

/* Pure builder: builds the 213x160 picture (with fade applied) into s->faded. */
void SummaryScreen_build(struct SummaryScreen* s, const struct Gen3Battle* battle, const struct Gen3Mem* snapshot,
                         enum SummaryScreen_Family family);

#endif
