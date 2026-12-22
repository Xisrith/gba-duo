/* PartyScreen.h: live overworld party HUD and placeholder screen on the bottom screen (213x160).
 *
 * Slim v1: full-screen menus (Party, Bag, Summary, Help, etc.) run natively on the top screen while the bottom
 * screen keeps the live party HUD (or placeholder before the first Pokémon), dimmed via [minDim] while a native
 * menu is open on top. */
#ifndef GEN3_PARTY_PARTY_SCREEN_H
#define GEN3_PARTY_PARTY_SCREEN_H

#include "Canvas.h"
#include "Gen3Battle.h"
#include "MenuFade.h"
#include "gen3_mem.h"
#include "party/PartyArt.h"
#include "party/PartyScreenBuilder.h"
#include "party/PartyState.h"

#include <stdbool.h>
#include <stdint.h>

/* C: the maximum pixels of the picture (PartyScreenBuilder's largest layout: 240x180). */
#define PartyScreen_PIXELS (PartyScreenBuilder_MAX_WIDTH * PartyScreenBuilder_MAX_HEIGHT)

/* C: renderIdle's paint: ((Canvas) -> Unit) -> Unit, a function with one context (paintContext) that is
 * given the block to draw (a function with one context of its own) and runs it on its canvas. */
typedef void PartyScreen_Block(void* context, const struct Canvas* canvas);
typedef void PartyScreen_Paint(void* paintContext, PartyScreen_Block* block, void* context);

struct PartyScreen {
	const struct Gen3Mem* rom;

	struct PartyArt* art; /* NULL for null */
	const struct Gen3Battle* artFor; /* NULL for null */
	struct PartyReader* reader; /* NULL for null; readerStorage */
	struct PartyScreenBuilder* builder; /* NULL for null; builderStorage */
	uint32_t* bitmap;
	/** The game's fade (plus any menu dim floor) the picture on screen was drawn with. */
	struct MenuFade shownFade;
	uint32_t edge;

	struct PartyView idleView; /* hasIdleView false for null */
	bool hasIdleView;
	int32_t idleTorn;

	/** Whether the game being played is loaded (the idle party shows only then). */
	struct GameLoaded loaded;
	bool placeholderShown;

	/** Bottom pixels per GBA pixel (1 in the core: it never scales). */
	int32_t scale;
	/** Active layout size (213x160 on 16:9x4:3, 240x180 on dual 4:3 / >= 240x180). */
	int32_t layoutWidth;
	int32_t layoutHeight;

	struct PartyReader readerStorage;
	struct PartyScreenBuilder builderStorage;
	struct PartyView view;
};

bool PartyScreen_init(struct PartyScreen* p, const struct Gen3Mem* rom);
/** Updates the bottom canvas size and selects 240x180 (when >= 240x180) or 213x160 without reallocating. */
void PartyScreen_resize(struct PartyScreen* p, int32_t widthPx, int32_t heightPx, int32_t scale);
void PartyScreen_free(struct PartyScreen* p);

/** OVERWORLD PARTY: the bottom screen draws something else now; the idle party is drawn afresh when it is back. */
void PartyScreen_idleHidden(struct PartyScreen* p);

/**
 * OVERWORLD PARTY: one snapshot outside a battle: true if the bottom screen shows the idle party (the six slots as
 * the party menu draws them, no cursor, no message box, no CANCEL), faded as the game's screen is (with a minimum
 * dim level of [minDim] out of MenuFade_FULL while a native menu is open on the top screen), drawn through [paint]
 * only when what it shows changed (or [redraw]); before the game proper or the first Pokémon the placeholder instead;
 * false: a release without the art (the bottom screen black).
 */
bool PartyScreen_renderIdle(struct PartyScreen* p, const struct Gen3Battle* battle, const struct Gen3Mem* buffer,
                            int32_t minDim, bool redraw, PartyScreen_Paint* paint, void* paintContext);

void PartyScreen_prepare(struct PartyScreen* p, const struct Gen3Battle* battle);
void PartyScreen_restart(struct PartyScreen* p);

#endif
