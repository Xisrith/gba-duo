/* Gen3Bottom.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3Bottom.kt (the comments on the class and
 * its fields are in Gen3Bottom.h). */
#include "Gen3Bottom.h"

#include "BottomFit.h"
#include "Canvas.h"
#include "Gen3Native.h"

#include <stdlib.h>
#include <string.h>

/* ---- the private companion object (here before its use) ---- */

/* TAG = "Gen3Bottom": for the Log lines, left out. */

/** A GBA colour (BGR555) as the frame shows it (mGBA widens each 5-bit channel as x << 3 | x >> 2).
 * C: Color.rgb's 32 bits (0xFFRRGGBB). */
static uint32_t gbaColor(int32_t c) {
	/* fun wide(x: Int) = (x shl 3) or (x shr 2) */
#define wide(x) ((uint32_t) (((x) << 3) | ((x) >> 2)))
	return 0xFF000000u | wide(c & 0x1F) << 16 | wide((c >> 5) & 0x1F) << 8 | wide((c >> 10) & 0x1F);
#undef wide
}

/** Snapshots in a row a new screen (or the battle starting or ending) must hold before it shows. */
#define SCREEN_CHANGE_SNAPSHOTS 2

/** How long a black picture stays black while the game's fade reads clear between two fades. */
#define DARK_GAP_SNAPSHOTS 20

/* android.graphics.Color's BLACK and TRANSPARENT. */
#define BLACK 0xFF000000u
#define TRANSPARENT 0x00000000u

/* C: the BottomPainter's functions on a Gen3Bottom. */
static void painterResize(void* self, int32_t widthPx, int32_t heightPx, int32_t scale) {
	Gen3Bottom_resize(self, widthPx, heightPx, scale);
}

static void painterFrame(void* self, const struct BottomTarget* target) {
	Gen3Bottom_frame(self, target);
}

/* The fields' initial values (the constructor's, and a new one's in restart). */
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
	p->mirroring = false;
	p->holding = false;
	p->mirrorShown = false;
	p->helpShown = false;
	p->afterMirror = false;
	memset(p->mirrorFrame, 0, sizeof(p->mirrorFrame));
	p->mirrorPadding = BLACK;
	p->builder = NULL;
	p->builderFor = NULL;
	p->hasShown = false;
	p->hasCandidate = false;
	p->candidateCount = 0;
	p->hasLastCommands = false;
	p->screen = NULL;
	p->screenFor = NULL;
	memset(p->screenBitmap, 0, sizeof(p->screenBitmap));
	p->fadeShown = MenuFade_CLEAR;
	p->darkGap = 0;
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
	if (!BagPanel_init(&p->bagPanel, rom)) {
		PartyScreen_free(&p->party);
		return false;
	}
	if (!HelpScreen_init(&p->helpScreen)) {
		BagPanel_free(&p->bagPanel);
		PartyScreen_free(&p->party);
		return false;
	}
	if (!CaseScreen_init(&p->caseScreen)) {
		HelpScreen_free(&p->helpScreen);
		BagPanel_free(&p->bagPanel);
		PartyScreen_free(&p->party);
		return false;
	}
	if (!SummaryScreen_init(&p->summaryScreen)) {
		CaseScreen_free(&p->caseScreen);
		HelpScreen_free(&p->helpScreen);
		BagPanel_free(&p->bagPanel);
		PartyScreen_free(&p->party);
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
	SummaryScreen_free(&p->summaryScreen);
	CaseScreen_free(&p->caseScreen);
	HelpScreen_free(&p->helpScreen);
	BagPanel_free(&p->bagPanel);
	PartyScreen_free(&p->party);
	free(p);
}

void Gen3Bottom_prepare(struct Gen3Bottom* p) {
	if (!p->preparedBuilder) {
		p->preparedBuilder = Gen3Battle_newBandBuilder(p->battle);
	}
	BagPanel_prepare(&p->bagPanel, p->battle);
	PartyScreen_prepare(&p->party, p->battle);
	CaseScreen_prepare(&p->caseScreen, p->battle);
	SummaryScreen_prepare(&p->summaryScreen, p->battle);
}

void Gen3Bottom_restart(struct Gen3Bottom* p) {
	initial(p);
	PartyScreen_restart(&p->party);
	BagPanel_restart(&p->bagPanel);
	HelpScreen_restart(&p->helpScreen);
	CaseScreen_restart(&p->caseScreen);
	SummaryScreen_restart(&p->summaryScreen);
}

void Gen3Bottom_resize(struct Gen3Bottom* p, int32_t widthPx, int32_t heightPx, int32_t scale) {
	p->surfaceWidth = widthPx;
	p->surfaceHeight = heightPx;
	p->scale = scale;
	p->party.scale = scale;
	p->redraw = true;
	/* canvasWidth, canvasHeight (widthPx / scale.coerceAtLeast(1), ...): only for the Log line when they are not
	 * Gen3BattleLayout's 213x160, left out. The battle, the Bag and the party are laid out for 213x160 only: centred on
	 * a bigger canvas, at a smaller scale (or shrunk) on a smaller one (BottomFit). */
}

static void renderMirror(struct Gen3Bottom* p, const struct Gen3Battle* battle, const struct Gen3Mem* buffer);
static void renderFromAssets(struct Gen3Bottom* p, const struct Gen3Battle* battle, const struct Gen3Mem* buffer);
static void renderLive(struct Gen3Bottom* p, const struct Gen3Mem* buffer);

void Gen3Bottom_frame(struct Gen3Bottom* p, const struct BottomTarget* target) {
	p->target = target;
	const struct Gen3Battle* b = p->battle;
	const struct Gen3Mem* buffer = NULL;
	BagPanel_prepare(&p->bagPanel, b); // BAG v1: its art loads on its own thread before the Bag first opens
	/* val slot = Gen3Native.snapshotAcquire(); if (slot >= 0) buffer = slots[slot] ?: ... : C: the memory or NULL */
	buffer = Gen3Native_snapshotAcquire();
	if (buffer) {
		uint32_t flags = buffer->flags; /* the slot's int at Snapshot.OFF_FLAGS */
		p->mirroring = (flags & Snapshot_FLAG_MIRROR) != 0;
		p->holding = (flags & Snapshot_FLAG_HOLD) != 0;
	}
	if (p->mirroring) {
		renderMirror(p, b, buffer);
		return;
	}
	if (p->mirrorShown) {
		BagPanel_reset(&p->bagPanel); // BAG v1
		// Back from a menu: the last mirrored frame stays until the battle's next screen is steady (never the
		// screen from before the menu, never a cleared one in between).
		p->mirrorShown = false;
		p->helpShown = false;
		p->hasShown = false;
		p->hasCandidate = false;
		p->candidateCount = 0;
		p->afterMirror = true;
		p->redraw = true;
	}
	if (b->assets) {
		renderFromAssets(p, b, buffer);
	} else {
		renderLive(p, buffer);
	}
}

// ---- A full-screen menu, mirrored whole (the game's own frame) --------------------------------------------------

/* party.render's paint, { draw -> target.draw(draw) }: the block drawn on the target (its answer not used). */
static void paintOnTarget(void* paintContext, PartyScreen_Block* block, void* context) {
	struct Gen3Bottom* p = paintContext;
	p->target->draw(p->target->self, block, context);
}

static void blit(const struct Canvas* c, const uint32_t* b, int32_t bw, int32_t bh, int32_t sl, int32_t st, int32_t sr,
                 int32_t sb, int32_t dl, int32_t dt, int32_t dr, int32_t db);

/* renderMirror's target.draw block: its captures are the painter's fields. */
static void mirrorBlock(void* context, const struct Canvas* canvas) {
	struct Gen3Bottom* p = context;
	Canvas_drawColor(canvas, p->mirrorPadding); /* drawColor(mirrorPadding, PorterDuff.Mode.SRC) */
	// As big as fits (not a whole-number scale): on the 4:3 screen it fills the width, the padding
	// only above and below.
	/* C: val scale = minOf(surfaceWidth / BAND_WIDTH, surfaceHeight / BAND_MAX_ROWS) as Floats, w = round(BAND_WIDTH
	 * * scale), h = round(BAND_MAX_ROWS * scale): the core never scales (the frontend does, at one scale for the whole
	 * canvas), so the frame is copied at one canvas pixel a game pixel: w and h are the frame's own 240 x 160, centred
	 * as the Kotlin centres it. A canvas smaller than the frame gets it through drawFitted instead, scaled by the
	 * frontend as the Kotlin scaled it; only a target without that (the stacked test output) shows the middle columns
	 * here. */
	int32_t w = Snapshot_BAND_WIDTH;
	int32_t h = Snapshot_BAND_MAX_ROWS;
	int32_t x = (p->surfaceWidth - w) / 2;
	int32_t y = (p->surfaceHeight - h) / 2;
	blit(canvas, p->mirrorFrame, Snapshot_BAND_WIDTH, Snapshot_BAND_MAX_ROWS, 0, 0, Snapshot_BAND_WIDTH,
	     Snapshot_BAND_MAX_ROWS, x, y, x + w, y + h);
}

/* renderMirror's block on drawFitted's surface (C only): the frame is the whole surface, so of the Kotlin's block only
 * the blit is left; the padding colour it filled around the frame (above and below it on the Retroid: 53 and 54 of 960
 * screen rows) lies outside the surface, where the frontend's border is. */
static void fittedBlock(void* context, const struct Canvas* canvas) {
	struct Gen3Bottom* p = context;
	Canvas_drawBitmap(canvas, p->mirrorFrame, Snapshot_BAND_WIDTH, Snapshot_BAND_MAX_ROWS, 0, 0, Snapshot_BAND_WIDTH,
	                  Snapshot_BAND_MAX_ROWS, 0, 0);
}

/* C: Bitmap.copyPixelsFromBuffer of `rows` rows of the slot's band (bytes R, G, B, A, as mGBA's 0xAABBGGRR lies in
 * memory) into to as ARGB Ints; the rest of to as it was (a Bitmap's pixels past the buffer's end stay). */
static void copyBand(uint32_t* to, const uint8_t* band, int32_t rows) {
	int32_t n = Snapshot_BAND_WIDTH * rows;
	for (int32_t i = 0; i < n; ++i) {
		const uint8_t* px = band + (size_t) i * 4;
		to[i] = (uint32_t) px[3] << 24 | (uint32_t) px[0] << 16 | (uint32_t) px[1] << 8 | px[2];
	}
}

/**
 * The game's whole frame at the biggest whole scale that fits, centred, the gap around it in one colour from the
 * game's palette RAM (the menu screen's own [MenuScreens.callbacks] entry, as the game shows it now, so it fades with
 * the frame); kept as it was while the game is on a screen that names none (a setup or the way back home).
 */
static void renderMirror(struct Gen3Bottom* p, const struct Gen3Battle* battle, const struct Gen3Mem* buffer) {
	// FR / LG Help System: runs inside AgbMain while gMain.callback2 stays on the underlying menu, so bypass the
	// rebuilt Bag/Party painters while Help is active and force a redraw once Help closes.
	bool help = buffer ? Gen3Battle_helpActive(battle, buffer) : p->helpShown;
	bool wasHelp = p->helpShown;
	if (!help) {
		if (wasHelp) {
			p->helpShown = false;
			p->redraw = true;
		}
		// ---- PARTY v1 (gen3/party/PartyScreen.kt): the party menu rebuilt at scale 6 while it chooses; else the mirror.
		if (PartyScreen_render(&p->party, battle, buffer, p->redraw, paintOnTarget, p)) {
			p->mirrorShown = true;
			p->redraw = false;
			p->clear = false;
			return;
		}
		// BAG v1 (gen3/bag): the Bag's item list rebuilt at the bottom scale instead of the mirrored frame.
		if (BagPanel_update(&p->bagPanel, battle, buffer)) {
			if (p->bagPanel.dirty || p->redraw) {
				BagPanel_drawTo(&p->bagPanel, p->target, p->surfaceWidth, p->surfaceHeight, p->scale);
			}
			p->mirrorShown = true;
			p->redraw = false;
			p->clear = false;
			return;
		}
		// TM Case (FR/LG), Berry Pouch (FR/LG), and Pokeblock Case (Emerald) rebuilt at 213x160.
		if (CaseScreen_render(&p->caseScreen, battle, buffer, p->target, p->surfaceWidth, p->surfaceHeight, p->scale,
		                      p->redraw)) {
			p->mirrorShown = true;
			p->redraw = false;
			p->clear = false;
			return;
		}
		// Pokemon Summary Screen (FR/LG & Emerald) rebuilt at 213x160.
		if (SummaryScreen_render(&p->summaryScreen, battle, buffer, p->target, p->surfaceWidth, p->surfaceHeight,
		                         p->scale, p->redraw)) {
			p->mirrorShown = true;
			p->redraw = false;
			p->clear = false;
			return;
		}
		if (wasHelp && buffer && Gen3Battle_mirrorPadding(battle, buffer) < 0) {
			return;
		}
	} else {
		p->helpShown = true;
		if (HelpScreen_render(&p->helpScreen, battle, buffer, p->target, p->surfaceWidth, p->surfaceHeight, p->scale,
		                      p->redraw)) {
			p->mirrorShown = true;
			p->redraw = false;
			p->clear = false;
			return;
		}
	}
	if (buffer) {
		/* view = the slot's band area (BAND_WIDTH * BAND_MAX_ROWS * 4 bytes): mirrorFrame.copyPixelsFromBuffer(..).
		 * C: the band's rows the core has (all 160 while mirrored); none when it has no band. */
		int32_t rows = buffer->band ? (int32_t) buffer->bandRows : 0;
		if (rows > Snapshot_BAND_MAX_ROWS) {
			rows = Snapshot_BAND_MAX_ROWS;
		}
		if (rows > 0) {
			copyBand(p->mirrorFrame, buffer->band, rows);
		}
		int32_t index = Gen3Battle_mirrorPadding(battle, buffer);
		if (index >= 0 && index < Snapshot_PALETTE_SIZE / 2) {
			/* buffer.getShort(OFF_PALETTE + index * 2).toInt(): signed, as the Kotlin's Short; gbaColor masks it */
			int32_t c = (int16_t) (Snapshot_get(buffer, Snapshot_OFF_PALETTE + index * 2) |
			                       Snapshot_get(buffer, Snapshot_OFF_PALETTE + index * 2 + 1) << 8);
			p->mirrorPadding = gbaColor(c);
		}
	} else if (!p->redraw) {
		return;
	}
	/* C: where the canvas is smaller than the frame, the frame whole on a surface of its own size, which the frontend
	 * scales to fit as the Kotlin's blit did (drawFitted); else on the canvas, unscaled and centred (mirrorBlock). */
	bool drawn = (p->target->drawFitted && p->target->drawFitted(p->target->self, fittedBlock, p)) ||
	             p->target->draw(p->target->self, mirrorBlock, p);
	if (!drawn) {
		return;
	}
	p->mirrorShown = true;
	p->redraw = false;
	p->clear = false;
}

// ---- From the game's own art, preloaded (FR / LG / Emerald) ------------------------------------------------

/* a == b for BandState? (the data class's ==, null equal only to null) */
static bool bandStatesEqual(bool hasA, const struct BandState* a, bool hasB, const struct BandState* b) {
	if (!hasA || !hasB) {
		return hasA == hasB;
	}
	return BandState_equals(a, b);
}

/* a?.mode == b?.mode && (a == null) == (b == null) */
static bool sameMode(bool hasA, const struct BandState* a, bool hasB, const struct BandState* b) {
	if (!hasA || !hasB) {
		return hasA == hasB;
	}
	return a->mode == b->mode;
}

/* battle.game.menus?.let { MenuFade.of(buffer, it.paletteFade, allPalettes) } ?: MenuFade.CLEAR */
static struct MenuFade fadeOf(const struct Gen3Battle* battle, const struct Gen3Mem* buffer, bool allPalettes) {
	const struct Gen3Menus* menus = battle->game->menus;
	return menus ? MenuFade_of(buffer, menus->paletteFade, allPalettes) : MenuFade_CLEAR;
}

static void drawState(struct Gen3Bottom* p, bool hasState, const struct BandState* state, struct MenuFade fade);
static void present(struct Gen3Bottom* p, bool hasBackdrop, uint32_t backdrop, struct MenuFade fade);

/**
 * The battle's state from the newest snapshot, through a steadiness filter: a change of screen (message, commands,
 * moves, or the battle starting or ending) must hold for two snapshots, so a frame in between never shows; within
 * a screen (the message printing on, the cursor moving) a change shows at once. Drawn only when it changed.
 */
static void renderFromAssets(struct Gen3Bottom* p, const struct Gen3Battle* battle, const struct Gen3Mem* buffer) {
	if (p->builderFor != battle) {
		/* builder = battle.newBandBuilder(): C: the one Gen3Bottom_prepare made for this battle */
		p->builder = p->preparedBuilder;
		p->builderFor = battle;
		p->hasShown = false;
		p->hasCandidate = false;
		p->hasLastCommands = false;
		p->redraw = true;
	}
	// MENU FADE (gen3/MenuFade.kt; the party and Bag screens fade their own pictures the same way): on the way into
	// or out of the Bag or the party screen the battle UI fades with the game frame by frame (the commands as the
	// player left them), never the empty message box the battle has meanwhile.
	if (buffer && Gen3Battle_inMenuTransition(battle, buffer)) {
		struct MenuFade fade = fadeOf(battle, buffer, false);
		/* val picture = shown ?: lastCommands */
		bool hasPicture = p->hasShown || p->hasLastCommands;
		struct BandState picture = p->hasShown ? p->shown : p->lastCommands;
		if (!hasPicture || (MenuFade_equals(&fade, &p->fadeShown) && !p->redraw)) {
			return;
		}
		drawState(p, true, &picture, fade);
		p->redraw = false;
		p->clear = false;
		return;
	} else if (buffer) {
		struct BandState state;
		memset(&state, 0, sizeof(state)); /* C: copied into candidate whole, also when it is null */
		bool hasState = Gen3Battle_bandState(battle, buffer, &state);
		if (!p->afterMirror && sameMode(hasState, &state, p->hasShown, &p->shown)) {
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
	if (p->afterMirror) {
		if (p->candidateCount < SCREEN_CHANGE_SNAPSHOTS) {
			return; // the mirrored frame stays meanwhile
		}
		p->afterMirror = false;
	}
	/* val next = if (candidateCount >= SCREEN_CHANGE_SNAPSHOTS) candidate else shown */
	bool hasNext = p->candidateCount >= SCREEN_CHANGE_SNAPSHOTS ? p->hasCandidate : p->hasShown;
	struct BandState next = p->candidateCount >= SCREEN_CHANGE_SNAPSHOTS ? p->candidate : p->shown;
	// ---- OVERWORLD PARTY (gen3/party/PartyScreen.kt): outside the battle scene the idle party (before the game proper
	// or the first Pokémon the placeholder), faded with the game (false: a release without the party art, black).
	if (!hasNext && PartyScreen_renderIdle(&p->party, battle, buffer, p->redraw, paintOnTarget, p)) {
		p->hasShown = false;
		p->redraw = false;
		p->clear = false;
		p->fadeShown = MenuFade_CLEAR;
		return;
	} else {
		PartyScreen_idleHidden(&p->party); // OVERWORLD PARTY: the bottom screen shows something else from here
	}
	if (!hasNext && p->holding) {
		// A menu's way in or out. Outside a battle the black screen, under the game's fade (MENU FADE). In a
		// battle what shows stays until the hold ends.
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
	// Once in a fade (MENU FADE), the picture follows the game's fade until it is clear, whatever the battle's
	// controller says meanwhile.
	// OVERWORLD PARTY: and in a battle from its scene (its fade in and its fade out at the end, back to the idle party).
	struct MenuFade fade;
	if ((p->fadeShown.level > 0 || hasNext) && buffer) {
		// (in a battle only a fade of all the palettes: not a move's animation)
		fade = fadeOf(battle, buffer, hasNext);
	} else {
		fade = p->fadeShown;
	}
	// Between two fades (FR's battle end: a fast fade out, then a normal one) the game's fade reads clear for a
	// snapshot or two while the screen stays dark: a black picture stays black that long.
	if (p->fadeShown.level >= MenuFade_FULL - 1 && fade.level == 0 && p->darkGap < DARK_GAP_SNAPSHOTS) {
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

static struct BattleScreen* screenFor(struct Gen3Bottom* p, const struct BattleWindows* windows) {
	/* screen?.takeIf { screenFor === windows } ?: BattleScreen(windows).also { .. }: C: made in its storage */
	if (p->screen && p->screenFor == windows) {
		return p->screen;
	}
	BattleScreen_init(&p->screenStorage, windows);
	p->screen = &p->screenStorage;
	p->screenFor = windows;
	return p->screen;
}

/* fade's default is MenuFade.CLEAR; every C caller gives it. */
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
		// The commands as the game last showed them (the prompt the move screen keeps in the text box: the game
		// has written the move's type over it by then); before the first command screen of the battle, as it will
		// show them (an empty text box).
		struct BandState commands;
		if (p->hasLastCommands && p->lastCommands.frameType == state->frameType) {
			commands = p->lastCommands;
		} else {
			BandState_init(&commands, BattleMode_ACTION, state->frameType);
		}
		memcpy(p->commandsBand, BattleBandBuilder_build(builder, &commands), sizeof(p->commandsBand));
		const uint32_t* picture = BattleScreen_compose(screenFor(p, game->windows), state, builder->backdrop,
		                                               p->stateBand, p->commandsBand, builder, &commands);
		memcpy(p->screenBitmap, picture, sizeof(p->screenBitmap)); /* screenBitmap.setPixels(picture, ..) */
		backdrop = builder->backdrop;
	} else {
		p->hasLastCommands = false;
	}
	present(p, hasState, backdrop, fade);
}

/* present's target.draw block: its captures. */
struct PresentContext {
	struct Gen3Bottom* p;
	bool hasBackdrop;
	uint32_t backdrop;
	struct MenuFade fade;
};

static void presentBlock(void* context, const struct Canvas* canvas) {
	struct PresentContext* d = context;
	struct Gen3Bottom* p = d->p;
	Canvas_drawColor(canvas, BLACK); /* drawColor(Color.BLACK, PorterDuff.Mode.SRC) */
	if (d->hasBackdrop) {
		Canvas_drawColor(canvas, d->backdrop); /* drawColor(backdrop): the band's own colour, opaque */
		struct Placement at = BottomFit_place(Gen3BattleLayout_WIDTH, Gen3BattleLayout_HEIGHT, p->surfaceWidth,
		                                      p->surfaceHeight, p->scale);
		blit(canvas, p->screenBitmap, Gen3BattleLayout_WIDTH, Gen3BattleLayout_HEIGHT, 0, 0, Gen3BattleLayout_WIDTH,
		     Gen3BattleLayout_HEIGHT, at.left, at.top, at.right, at.bottom);
	}
	MenuFade_paint(&d->fade, canvas);
}

/**
 * The battle picture at the bottom scale, centred on [backdrop] ([BottomFit]); null: black; [fade] laid over it all.
 * C: hasBackdrop false for null; fade's default is MenuFade.CLEAR, every C caller gives it.
 */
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
	p->afterMirror = false;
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
		/* b.getPixels(liveBand, 0, WIDTH, 0, 0, WIDTH, ROWS): the band's first 48 rows */
		memcpy(p->liveBand, p->band, sizeof(p->liveBand));
		backdrop = p->liveBand[0]; // the band's own backdrop
		hasBackdrop = true;
		const uint32_t* picture = BattleScreen_composeLive(screenFor(p, game->windows), p->mode, backdrop, p->liveBand,
		                                                   p->hasMenuCopy ? p->menuCopy : NULL);
		memcpy(p->screenBitmap, picture, sizeof(p->screenBitmap)); /* screenBitmap.setPixels(picture, ..) */
	}
	present(p, hasBackdrop, backdrop, MenuFade_CLEAR);
	p->redraw = false;
	p->clear = !showing;
}

/* C: the Kotlin's blit with mirror false (no caller mirrors). Android scales the source rectangle onto the
 * destination; the core never scales: the source is copied at one canvas pixel a bitmap pixel with its top-left
 * corner at (dl, dt), as large as the destination where that is smaller (BottomFit shrinking a picture onto a canvas
 * smaller than it: its top-left part shows), clipped to the canvas. */
static void blit(const struct Canvas* c, const uint32_t* b, int32_t bw, int32_t bh, int32_t sl, int32_t st, int32_t sr,
                 int32_t sb, int32_t dl, int32_t dt, int32_t dr, int32_t db) {
	if (sr <= sl || sb <= st || dr <= dl || db <= dt) {
		return;
	}
	int32_t w = sr - sl < dr - dl ? sr - sl : dr - dl;
	int32_t h = sb - st < db - dt ? sb - st : db - dt;
	Canvas_drawBitmap(c, b, bw, bh, sl, st, sl + w, st + h, dl, dt);
}

/** Render thread: keeps the command menu as the game last drew it; forgets it when the battle ends. */
static void keepMenuCopy(struct Gen3Bottom* p) {
	if (p->bandRows < BandWindow_BAND_ROWS || !p->hasBand) {
		p->hasMenuCopy = false;
		return;
	}
	if (!p->hasMode || p->mode != BattleMode_ACTION) {
		return;
	}
	/* val copy = menuCopy ?: IntArray(..).also { menuCopy = it }: C: its room */
	p->hasMenuCopy = true;
	memcpy(p->menuCopy, p->band, sizeof(p->menuCopy)); /* b.getPixels(copy, .., ROWS): the first 48 rows */
}

/** Copies the band (the game's own pixels of its text box and menus) out of a snapshot slot. */
static void takeBand(struct Gen3Bottom* p, const struct Gen3Mem* slot) {
	/* slot's int at OFF_BAND_ROWS .coerceIn(0, BAND_MAX_ROWS) */
	int32_t rows = slot->bandRows > Snapshot_BAND_MAX_ROWS ? Snapshot_BAND_MAX_ROWS : (int32_t) slot->bandRows;
	p->bandRows = rows;
	if (rows == 0) {
		return;
	}
	/* var b = band; if (b == null || b.height != rows) a new Bitmap of rows rows: C: the room is there */
	p->hasBand = true;
	/* b.copyPixelsFromBuffer(the slot's band, rows rows). C: a slot always has the band's room; the core gives a band
	 * whenever it says it has rows. */
	if (slot->band) {
		copyBand(p->band, slot->band, rows);
	}
}
