/* HelpScreen.h: FR/LG L/R Help System rebuilt as a native 213x160 bottom screen.
 *
 * The Help System runs inside AgbMain (sInHelpSystem != 0) and writes directly to BG0 VRAM (charBase 3, mapBase 31)
 * and live palette RAM (0x05000000) without touching gWindows or sGpuBgConfigs. This painter renders BG0 from VRAM
 * and live palette RAM, narrows the header bar by dropping 27px of empty space between "HELP" and the button hints,
 * narrows any white panel borders to fit 213px, and reflows any body text lines wider than 205px with Reflow. */
#ifndef GEN3_MENU_HELP_SCREEN_H
#define GEN3_MENU_HELP_SCREEN_H

#include "Frontend.h"
#include "Gen3Battle.h"
#include "gen3_mem.h"
#include "menu/MenuLayers.h"

#include <stdbool.h>
#include <stdint.h>

struct HelpScreen {
	uint32_t* pixels;     /* MenuLayers_PIXELS (213x160) */
	uint32_t* fullFrame;  /* 240x160 decoded BG0 from VRAM */
	struct MenuLayers_Scratch scratch;
	bool active;
};

bool HelpScreen_init(struct HelpScreen* s);
void HelpScreen_free(struct HelpScreen* s);
void HelpScreen_restart(struct HelpScreen* s);

/* Renders the FR/LG Help System onto target when Gen3Battle_helpActive(battle, buffer) is true.
 * Returns true if Help System was rendered (or held while active with NULL buffer). */
bool HelpScreen_render(struct HelpScreen* s, const struct Gen3Battle* battle, const struct Gen3Mem* buffer,
                       const struct BottomTarget* target, int32_t surfaceW, int32_t surfaceH, int32_t scale,
                       bool redraw);

/* Pure builder: builds the 213x160 Help System picture from snapshot into s->pixels. */
void HelpScreen_build(struct HelpScreen* s, const struct Gen3Mem* snapshot);

#endif
