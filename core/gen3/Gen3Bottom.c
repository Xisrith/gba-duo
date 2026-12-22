/* Gen3Bottom.c: the Gen III games' bottom screen (see Gen3Bottom.h). */
#include "Gen3Bottom.h"

#include "BottomFit.h"
#include "Canvas.h"
#include "Gen3Native.h"

#include <stdlib.h>
#include <string.h>

/** Snapshots in a row a new screen (or the battle starting or ending) must hold before it shows. */
#define SCREEN_CHANGE_SNAPSHOTS 2

/** How long a black picture stays black while the game's fade reads clear between two fades. */
#define DARK_GAP_SNAPSHOTS 20

#define BLACK 0xFF000000u
#define TRANSPARENT 0x00000000u

static void painterResize(void* self, int32_t widthPx, int32_t heightPx, int32_t scale) {
	Gen3Bottom_resize(self, widthPx, heightPx, scale);
}

static void painterFrame(void* self, const struct BottomTarget* target) {
	Gen3Bottom_frame(self, target);
}

static void initial(struct Gen3Bottom* p) {
	p->surfaceWidth = 0;
	p->surfaceHeight = 0;
	p->redraw = true;
	p->target = NULL;
	p->hasBand = false;
	p->bandRows = 0;
	p->hasMode = false;
	p->clear = false;
	p->scale = 1;
	p->holding = false;
	p->builder = NULL;
	p->builderFor = NULL;
	p->hasShown = false;
	p->hasCandidate = false;
	p->candidateCount = 0;
	p->hasLastCommands = false;
	p->screen = NULL;
	p->screenFor = NULL;
	p->screenWidth = Gen3BattleLayout_WIDTH;
	p->screenHeight = Gen3BattleLayout_HEIGHT;
	memset(p->screenBitmap, 0, sizeof(p->screenBitmap));
	p->fadeShown = MenuFade_CLEAR;
	p->darkGap = 0;
	BattleTransition_init(&p->battleTransition);
	p->hasMenuCopy = false;
}

bool Gen3Bottom_init(struct Gen3Bottom* p, const struct Gen3Battle* battle, const struct Gen3Mem* rom) {
	memset(p, 0, sizeof(*p));
	p->painter = (struct BottomPainter) { p, painterResize, painterFrame };
	p->battle = battle;
	initial(p);
	if (!PartyScreen_init(&p->party, rom)) {
		return false;
	}
	return true;
}

struct Gen3Bottom* Gen3Bottom_new(const struct Gen3Battle* battle, const struct Gen3Mem* rom) {
	struct Gen3Bottom* p = malloc(sizeof(*p));
	if (!p || !Gen3Bottom_init(p, battle, rom)) {
		free(p);
		return NULL;
	}
	return p;
}

void Gen3Bottom_free(struct Gen3Bottom* p) {
	if (!p) {
		return;
	}
	BattleBandBuilder_free(p->preparedBuilder);
	PartyScreen_free(&p->party);
	free(p);
}

void Gen3Bottom_prepare(struct Gen3Bottom* p) {
	if (!p->preparedBuilder) {
		p->preparedBuilder = Gen3Battle_newBandBuilder(p->battle);
	}
	PartyScreen_prepare(&p->party, p->battle);
}

void Gen3Bottom_restart(struct Gen3Bottom* p) {
	initial(p);
	PartyScreen_restart(&p->party);
}

void Gen3Bottom_resize(struct Gen3Bottom* p, int32_t widthPx, int32_t heightPx, int32_t scale) {
	p->surfaceWidth = widthPx;
	p->surfaceHeight = heightPx;
	p->scale = scale;
	PartyScreen_resize(&p->party, widthPx, heightPx, scale);
	p->redraw = true;
}

static void renderFromAssets(struct Gen3Bottom* p, const struct Gen3Battle* battle, const struct Gen3Mem* buffer);
static void renderLive(struct Gen3Bottom* p, const struct Gen3Mem* buffer);

void Gen3Bottom_frame(struct Gen3Bottom* p, const struct BottomTarget* target) {
	p->target = target;
	const struct Gen3Battle* b = p->battle;
	const struct Gen3Mem* buffer = Gen3Native_snapshotAcquire();
	if (buffer) {
		p->holding = (buffer->flags & Snapshot_FLAG_HOLD) != 0;
	}
	if (b->assets) {
		renderFromAssets(p, b, buffer);
	} else {
		renderLive(p, buffer);
	}
}

static void paintOnTarget(void* paintContext, PartyScreen_Block* block, void* context) {
	struct Gen3Bottom* p = paintContext;
	p->target->draw(p->target->self, block, context);
}

struct TransitionPaintContext {
	struct Gen3Bottom* p;
	PartyScreen_Block* inner;
	void* innerContext;
};

static void transitionPaintBlock(void* context, const struct Canvas* canvas) {
	struct TransitionPaintContext* d = context;
	d->inner(d->innerContext, canvas);
	BattleTransition_paint(&d->p->battleTransition, canvas);
}

static void paintWithTransition(void* paintContext, PartyScreen_Block* block, void* context) {
	struct Gen3Bottom* p = paintContext;
	struct TransitionPaintContext d = { p, block, context };
	p->target->draw(p->target->self, transitionPaintBlock, &d);
}

static void blit(const struct Canvas* c, const uint32_t* b, int32_t bw, int32_t bh, int32_t sl, int32_t st, int32_t sr,
                 int32_t sb, int32_t dl, int32_t dt, int32_t dr, int32_t db);

static void copyBand(uint32_t* to, const uint8_t* band, int32_t rows) {
	int32_t n = Snapshot_BAND_WIDTH * rows;
	for (int32_t i = 0; i < n; ++i) {
		const uint8_t* px = band + (size_t) i * 4;
		to[i] = (uint32_t) px[3] << 24 | (uint32_t) px[0] << 16 | (uint32_t) px[1] << 8 | px[2];
	}
}

// ---- From the game's own art, preloaded (FR / LG / Emerald) ------------------------------------------------

static bool bandStatesEqual(bool hasA, const struct BandState* a, bool hasB, const struct BandState* b) {
	if (!hasA || !hasB) {
		return hasA == hasB;
	}
	return BandState_equals(a, b);
}

static bool sameMode(bool hasA, const struct BandState* a, bool hasB, const struct BandState* b) {
	if (!hasA || !hasB) {
		return hasA == hasB;
	}
	return a->mode == b->mode;
}

static struct MenuFade fadeOf(const struct Gen3Battle* battle, const struct Gen3Mem* buffer, bool allPalettes) {
	const struct Gen3Menus* menus = battle->game->menus;
	return menus ? MenuFade_of(buffer, menus->paletteFade, allPalettes) : MenuFade_CLEAR;
}

static void drawState(struct Gen3Bottom* p, bool hasState, const struct BandState* state, struct MenuFade fade);
static void present(struct Gen3Bottom* p, bool hasBackdrop, uint32_t backdrop, struct MenuFade fade);

static void renderFromAssets(struct Gen3Bottom* p, const struct Gen3Battle* battle, const struct Gen3Mem* buffer) {
	if (p->builderFor != battle) {
		p->builder = p->preparedBuilder;
		p->builderFor = battle;
		p->hasShown = false;
		p->hasCandidate = false;
		p->hasLastCommands = false;
		p->redraw = true;
	}
	bool help = buffer && Gen3Battle_helpActive(battle, buffer);
	bool inBattle = buffer && (gen3_read8(buffer, battle->game->gMain + battle->game->inBattleOffset) & 0x02) != 0;
	bool battleScene = buffer && Gen3Battle_isBattleScene(battle, buffer);

	// On the way into or back from a native Bag or Party menu in battle: fade the command screen smoothly with the game.
	if (buffer && !help && battleScene && Gen3Battle_inMenuTransition(battle, buffer)) {
		struct MenuFade fade = fadeOf(battle, buffer, false);
		bool hasPicture = p->hasShown || p->hasLastCommands;
		struct BandState picture = p->hasLastCommands ? p->lastCommands : p->shown;
		if (!hasPicture || (MenuFade_equals(&fade, &p->fadeShown) && !p->redraw)) {
			return;
		}
		drawState(p, true, &picture, fade);
		p->shown = picture;
		p->hasShown = true;
		p->redraw = false;
		p->clear = false;
		return;
	}

	// Native full-screen menu open from battle (Bag, Party, Summary, or L/R Help): keep the battle bottom screen
	// visible and dimmed while the player navigates the native menu on the top screen.
	if (buffer && (help || (inBattle && !battleScene)) && (p->hasShown || p->hasLastCommands)) {
		struct BandState picture = (help && p->hasShown) ? p->shown
		                                                 : (p->hasLastCommands ? p->lastCommands : p->shown);
		struct MenuFade fade = fadeOf(battle, buffer, false);
		if (!fade.white && fade.level < Gen3Bottom_MENU_DIM_LEVEL) {
			fade.level = Gen3Bottom_MENU_DIM_LEVEL;
		}
		if (MenuFade_equals(&fade, &p->fadeShown) && bandStatesEqual(true, &picture, p->hasShown, &p->shown) &&
		    !p->redraw) {
			return;
		}
		drawState(p, true, &picture, fade);
		p->shown = picture;
		p->hasShown = true;
		p->redraw = false;
		p->clear = false;
		return;
	}

	if (buffer) {
		struct BandState state;
		memset(&state, 0, sizeof(state));
		bool hasState = !help && Gen3Battle_bandState(battle, buffer, &state);
		if (sameMode(hasState, &state, p->hasShown, &p->shown)) {
			p->candidate = state;
			p->hasCandidate = hasState;
			p->candidateCount = SCREEN_CHANGE_SNAPSHOTS;
		} else if (sameMode(hasState, &state, p->hasCandidate, &p->candidate) && p->candidateCount > 0) {
			p->candidate = state;
			p->hasCandidate = hasState;
			p->candidateCount = kt_inc(p->candidateCount);
		} else {
			p->candidate = state;
			p->hasCandidate = hasState;
			p->candidateCount = 1;
		}
	}
	bool hasNext = p->candidateCount >= SCREEN_CHANGE_SNAPSHOTS ? p->hasCandidate : p->hasShown;
	struct BandState next = p->candidateCount >= SCREEN_CHANGE_SNAPSHOTS ? p->candidate : p->shown;
	BattleTransition_step(&p->battleTransition, battle->game->battleTransition, buffer, hasNext);
	if (!hasNext && p->battleTransition.stage == BattleTransition_BLACK) {
		PartyScreen_idleHidden(&p->party);
		if (!p->clear || p->redraw) {
			present(p, false, 0, MenuFade_CLEAR);
			p->hasShown = false;
			p->hasLastCommands = false;
			p->redraw = false;
			p->clear = true;
		}
		return;
	}
	// ---- OVERWORLD PARTY: outside a battle scene, show the live party HUD (or placeholder before the first
	// Pokémon). Dim it while a native full-screen menu or L/R Help is open on the top screen.
	if (!hasNext) {
		bool transitioning = p->battleTransition.stage == BattleTransition_OUT;
		int32_t minDim = 0;
		if (buffer && !transitioning) {
			bool overworldMenu = !inBattle && p->party.loaded.loaded && battle->game->menus &&
			                     gen3_read32(buffer, battle->game->gMain + 4) != battle->game->menus->overworldCb2;
			if (help || overworldMenu) {
				minDim = Gen3Bottom_MENU_DIM_LEVEL;
			}
		}
		PartyScreen_Paint* paint = transitioning ? paintWithTransition : paintOnTarget;
		if (PartyScreen_renderIdle(&p->party, battle, buffer, minDim, p->redraw || transitioning, paint, p)) {
			p->hasShown = false;
			p->hasLastCommands = false;
			p->redraw = false;
			p->clear = false;
			p->fadeShown = MenuFade_CLEAR;
			return;
		}
	}
	PartyScreen_idleHidden(&p->party);
	if (!hasNext && p->holding) {
		if (!p->hasShown && buffer) {
			struct MenuFade fade = fadeOf(battle, buffer, false);
			if (!MenuFade_equals(&fade, &p->fadeShown) || p->redraw) {
				present(p, false, 0, fade);
				p->redraw = false;
				p->clear = fade.level == 0;
			}
		}
		return;
	}
	struct MenuFade fade;
	if ((p->fadeShown.level > 0 || hasNext) && buffer) {
		fade = fadeOf(battle, buffer, hasNext);
	} else {
		fade = p->fadeShown;
	}
	if (hasNext && p->battleTransition.stage == BattleTransition_IN) {
		struct MenuFade inFade = BattleTransition_fadeIn(&p->battleTransition);
		if (inFade.level > fade.level) {
			fade = inFade;
		}
		p->darkGap = 0;
	} else if (p->fadeShown.level >= MenuFade_FULL - 1 && fade.level == 0 && p->darkGap < DARK_GAP_SNAPSHOTS) {
		fade = p->fadeShown;
		p->darkGap++;
	} else {
		p->darkGap = 0;
	}
	if (!MenuFade_equals(&fade, &p->fadeShown)) {
		p->redraw = true;
	}
	if (bandStatesEqual(hasNext, &next, p->hasShown, &p->shown) && !p->redraw) {
		return;
	}
	if (!hasNext && !p->hasShown && p->clear && !p->redraw) {
		return;
	}
	drawState(p, hasNext, &next, fade);
	p->shown = next;
	p->hasShown = hasNext;
	p->redraw = false;
	p->clear = !hasNext && fade.level == 0;
}

static void battleLayoutSize(const struct Gen3Bottom* p, int32_t* w, int32_t* h) {
	if (p->surfaceWidth >= Gen3BattleLayout_WIDE_WIDTH && p->surfaceHeight >= Gen3BattleLayout_WIDE_HEIGHT) {
		*w = Gen3BattleLayout_WIDE_WIDTH;
		*h = Gen3BattleLayout_WIDE_HEIGHT;
	} else {
		*w = Gen3BattleLayout_WIDTH;
		*h = Gen3BattleLayout_HEIGHT;
	}
}

static struct BattleScreen* screenFor(struct Gen3Bottom* p, const struct BattleWindows* windows) {
	int32_t w, h;
	battleLayoutSize(p, &w, &h);
	if (p->screen && p->screenFor == windows && p->screen->width == w && p->screen->height == h) {
		return p->screen;
	}
	BattleScreen_initSize(&p->screenStorage, windows, w, h);
	p->screen = &p->screenStorage;
	p->screenFor = windows;
	return p->screen;
}

static void drawState(struct Gen3Bottom* p, bool hasState, const struct BandState* state, struct MenuFade fade) {
	struct BattleBandBuilder* builder = p->builder;
	if (!builder) {
		return;
	}
	const struct Gen3Game* game = p->battle->game;
	uint32_t backdrop = TRANSPARENT;
	if (hasState) {
		memcpy(p->stateBand, BattleBandBuilder_build(builder, state), sizeof(p->stateBand));
		if (state->mode == BattleMode_ACTION) {
			p->lastCommands = *state;
			p->hasLastCommands = true;
		}
		struct BandState commands;
		if (p->hasLastCommands && p->lastCommands.frameType == state->frameType) {
			commands = p->lastCommands;
		} else {
			BandState_init(&commands, BattleMode_ACTION, state->frameType);
		}
		memcpy(p->commandsBand, BattleBandBuilder_build(builder, &commands), sizeof(p->commandsBand));
		struct BattleScreen* s = screenFor(p, game->windows);
		const uint32_t* picture =
			BattleScreen_compose(s, state, builder->backdrop, p->stateBand, p->commandsBand, builder, &commands);
		p->screenWidth = s->width;
		p->screenHeight = s->height;
		memcpy(p->screenBitmap, picture, (size_t) (s->width * s->height) * sizeof(uint32_t));
		backdrop = builder->backdrop;
	} else {
		p->hasLastCommands = false;
	}
	present(p, hasState, backdrop, fade);
}

struct PresentContext {
	struct Gen3Bottom* p;
	bool hasBackdrop;
	uint32_t backdrop;
	struct MenuFade fade;
};

static void presentBlock(void* context, const struct Canvas* canvas) {
	struct PresentContext* d = context;
	struct Gen3Bottom* p = d->p;
	Canvas_drawColor(canvas, BLACK);
	if (d->hasBackdrop) {
		Canvas_drawColor(canvas, d->backdrop);
		struct Placement at =
			BottomFit_place(p->screenWidth, p->screenHeight, p->surfaceWidth, p->surfaceHeight, p->scale);
		blit(canvas, p->screenBitmap, p->screenWidth, p->screenHeight, 0, 0, p->screenWidth, p->screenHeight, at.left,
		     at.top, at.right, at.bottom);
	}
	MenuFade_paint(&d->fade, canvas);
}

static void present(struct Gen3Bottom* p, bool hasBackdrop, uint32_t backdrop, struct MenuFade fade) {
	p->fadeShown = fade;
	struct PresentContext d = { p, hasBackdrop, backdrop, fade };
	p->target->draw(p->target->self, presentBlock, &d);
}

// ---- From the game's live pixels (Ruby / Sapphire until their art is mapped) ------------------------------

static void takeBand(struct Gen3Bottom* p, const struct Gen3Mem* slot);
static void keepMenuCopy(struct Gen3Bottom* p);

static void renderLive(struct Gen3Bottom* p, const struct Gen3Mem* buffer) {
	bool fresh = false;
	if (buffer) {
		takeBand(p, buffer);
		p->hasMode = Gen3Battle_mode(p->battle, buffer, &p->mode);
		keepMenuCopy(p);
		fresh = true;
	}
	const struct Gen3Game* game = p->battle->game;
	bool showing = p->bandRows >= BandWindow_BAND_ROWS && p->hasBand && p->hasMode;
	if (!fresh && !p->redraw) {
		return;
	}
	if (!showing && p->clear && !p->redraw) {
		return;
	}
	bool hasBackdrop = false;
	uint32_t backdrop = 0;
	if (showing) {
		memcpy(p->liveBand, p->band, sizeof(p->liveBand));
		backdrop = p->liveBand[0];
		hasBackdrop = true;
		struct BattleScreen* s = screenFor(p, game->windows);
		const uint32_t* picture =
			BattleScreen_composeLive(s, p->mode, backdrop, p->liveBand, p->hasMenuCopy ? p->menuCopy : NULL);
		p->screenWidth = s->width;
		p->screenHeight = s->height;
		memcpy(p->screenBitmap, picture, (size_t) (s->width * s->height) * sizeof(uint32_t));
	}
	present(p, hasBackdrop, backdrop, MenuFade_CLEAR);
	p->redraw = false;
	p->clear = !showing;
}

static void blit(const struct Canvas* c, const uint32_t* b, int32_t bw, int32_t bh, int32_t sl, int32_t st, int32_t sr,
                 int32_t sb, int32_t dl, int32_t dt, int32_t dr, int32_t db) {
	if (sr <= sl || sb <= st || dr <= dl || db <= dt) {
		return;
	}
	int32_t w = sr - sl < dr - dl ? sr - sl : dr - dl;
	int32_t h = sb - st < db - dt ? sb - st : db - dt;
	Canvas_drawBitmap(c, b, bw, bh, sl, st, sl + w, st + h, dl, dt);
}

static void keepMenuCopy(struct Gen3Bottom* p) {
	if (p->bandRows < BandWindow_BAND_ROWS || !p->hasBand) {
		p->hasMenuCopy = false;
		return;
	}
	if (!p->hasMode || p->mode != BattleMode_ACTION) {
		return;
	}
	p->hasMenuCopy = true;
	memcpy(p->menuCopy, p->band, sizeof(p->menuCopy));
}

static void takeBand(struct Gen3Bottom* p, const struct Gen3Mem* slot) {
	int32_t rows = slot->bandRows > Snapshot_BAND_MAX_ROWS ? Snapshot_BAND_MAX_ROWS : (int32_t) slot->bandRows;
	p->bandRows = rows;
	if (rows == 0) {
		return;
	}
	p->hasBand = true;
	if (slot->band) {
		copyBand(p->band, slot->band, rows);
	}
}
