/* CrossCheckTest.c: C only (step F), no Kotlin source. The bottom canvas the running core gave against what the
 * already-verified painters give for the same memory.
 *
 * The CTest script cross_check.cmake runs a game in duo-run to a screen and writes, after the same frame, the game's
 * memory as a capture (duo-run --snap: cross/<release>_<case>.snap) and the bottom canvas as the core gave it
 * (cross/<release>_<case>.pix, every pixel's 32 bits), then runs this class with GEN3_CAPTURES set to its folder. Each
 * test builds the screen from the capture with the calls the Kotlin tests make for that kind of screen (bandState,
 * BattleBandBuilder.build and BattleScreen.compose as Gen3BattleScreenRomTest; BagReader.view and BagScreen.build as
 * BagScreenRomTest; Popups.read and draw as PopupRomTest; PartyReader.read or readIdle and PartyScreenBuilder.build
 * as PartyScreenRomTest: the pictures the reference matched), lays it on a canvas of the .pix's size the way its
 * painter's Android drawing calls do (Gen3Bottom.present, BagPanel.draw, PartyScreen.draw: the fill, the picture at
 * BottomFit's place, the fade), and compares every pixel with the core's canvas. Equal: the core gives the painters
 * the game's memory of that frame, and their pictures reach the bottom canvas unchanged, centring included.
 *
 * Without those files (GEN3_CAPTURES pointing at the research captures) every test is skipped. */
#include "t.h"

#include "BattleBand.h"
#include "BattleScreen.h"
#include "BottomFit.h"
#include "Canvas.h"
#include "Gen3Battle.h"
#include "Gen3Game.h"
#include "MenuFade.h"
#include "bag/BagArt.h"
#include "bag/BagPanel.h"
#include "bag/BagReader.h"
#include "bag/BagRelease.h"
#include "bag/BagScreen.h"
#include "party/PartyArt.h"
#include "party/PartyRelease.h"
#include "party/PartyScreenBuilder.h"
#include "party/PartyState.h"
#include "popup/GameWindows.h"
#include "popup/PopupParents.h"
#include "popup/Popups.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 213
#define H 160

/* The core's bottom canvas: "<GEN3_CAPTURES>/cross/<name>.pix" (duo-run's .pix: "DPIX", 1, width, height, pixels),
 * NULL when it is not there. */
static uint32_t* canvasOf(const char* name, int32_t* width, int32_t* height) {
	const char* folder = getenv("GEN3_CAPTURES");
	if (!folder) {
		return NULL;
	}
	FILE* file = fopen(t_format("%s/cross/%s.pix", folder, name), "rb");
	if (!file) {
		return NULL;
	}
	uint8_t header[16];
	uint32_t* pixels = NULL;
	if (fread(header, 1, 16, file) == 16 && memcmp(header, "DPIX", 4) == 0) {
		*width = (int32_t) (header[8] | header[9] << 8 | header[10] << 16 | (uint32_t) header[11] << 24);
		*height = (int32_t) (header[12] | header[13] << 8 | header[14] << 16 | (uint32_t) header[15] << 24);
		size_t count = (size_t) *width * (size_t) *height;
		pixels = t_alloc(count * sizeof(*pixels));
		uint8_t* bytes = t_alloc(count * 4);
		if (fread(bytes, 4, count, file) != count) {
			pixels = NULL;
		} else {
			for (size_t i = 0; i < count; ++i) {
				pixels[i] = bytes[i * 4] | bytes[i * 4 + 1] << 8 | bytes[i * 4 + 2] << 16 | (uint32_t) bytes[i * 4 + 3] << 24;
			}
		}
	}
	fclose(file);
	if (!pixels) {
		FAIL("%s.pix is not a picture duo-run wrote", name);
	}
	return pixels;
}

/* The release's art, made once for the run (as the tests of steps B to E make theirs). */
struct Release {
	const struct T_Rom* rom;
	struct Gen3Mem romMem;
	const struct Gen3Game* game;
	struct Gen3Battle* battle;
	struct BattleBandBuilder* builder;
	struct BattleScreen screen;
	struct BagArt* bagArt;
	struct BagScreen bagScreen;
	struct BagReader bagReader;
	struct PartyArt* partyArt;
	struct PartyReader partyReader;
	struct PartyScreenBuilder partyBuilder;
	struct Popups popups;
	struct Popups_Shown shown;
};

static struct Release* releaseOf(const char* release) {
	static struct Release releases[2];
	static bool made[2];
	int i = strcmp(release, "emerald") == 0 ? 1 : 0;
	if (made[i]) {
		return &releases[i];
	}
	struct Release* r = &releases[i];
	r->rom = t_need_rom(release);
	static uint8_t zeroIwram[2][GEN3_IWRAM_SIZE];
	static uint8_t zeroEwram[2][GEN3_EWRAM_SIZE];
	r->romMem.iwram = zeroIwram[i];
	r->romMem.ewram = zeroEwram[i];
	r->romMem.rom = r->rom->bytes;
	r->romMem.romSize = r->rom->size;
	r->game = Gen3Game_detect(r->rom->code, r->rom->revision);
	ASSERT_NOT_NULL(r->game);
	r->battle = Gen3Battle_load(r->game, &r->romMem, &r->romMem);
	ASSERT_NOT_NULL(r->battle);
	ASSERT_NOT_NULL(r->battle->assets);
	r->builder = Gen3Battle_newBandBuilder(r->battle);
	ASSERT_NOT_NULL(r->builder);
	BattleScreen_init(&r->screen, r->game->windows);
	const struct BagRelease* bag = BagRelease_of(r->game->name);
	ASSERT_NOT_NULL(bag);
	r->bagArt = BagArt_load(bag, r->game->ui, &r->romMem);
	ASSERT_NOT_NULL(r->bagArt);
	ASSERT_TRUE(BagScreen_init(&r->bagScreen, r->bagArt));
	BagReader_init(&r->bagReader, bag, r->game->gMain, r->game->menus->paletteFade);
	const struct PartyRelease* party = PartyRelease_of(r->game->name);
	ASSERT_NOT_NULL(party);
	r->partyArt = PartyArt_load(party, r->game->ui, r->battle->assets, &r->romMem);
	ASSERT_NOT_NULL(r->partyArt);
	PartyReader_init(&r->partyReader, party, r->partyArt, r->game, r->game->ui->saveBlock2Ptr);
	ASSERT_TRUE(PartyScreenBuilder_init(&r->partyBuilder, r->partyArt));
	ASSERT_TRUE(Popups_init(&r->popups, WindowRelease_of(r->game->name)));
	ASSERT_TRUE(Popups_Shown_init(&r->shown));
	made[i] = true;
	return r;
}

/* One case: its capture with the release's ROM, and the core's canvas. Skips when the case's files are not there. */
struct Case {
	struct Release* release;
	struct T_Capture* snap;
	uint32_t* core;
	struct Canvas canvas; /* the expected canvas, the core's size */
	struct Placement at;  /* where the 213x160 picture goes on it (BottomFit at scale 1) */
	const char* name;
};

static struct Case caseOf(const char* release, const char* kind) {
	struct Case c;
	memset(&c, 0, sizeof(c));
	c.name = t_format("%s_%s", release, kind);
	c.snap = t_capture_snap("cross/%s", c.name);
	ASSUME(c.snap != NULL, "no cross/%s.snap (cross_check.cmake writes it)", c.name);
	c.core = canvasOf(c.name, &c.canvas.width, &c.canvas.height);
	ASSERT_NOT_NULL(c.core);
	c.release = releaseOf(release);
	c.snap->mem.rom = c.release->rom->bytes;
	c.snap->mem.romSize = c.release->rom->size;
	c.canvas.pixels = t_alloc((size_t) c.canvas.width * c.canvas.height * sizeof(uint32_t));
	c.at = BottomFit_place(W, H, c.canvas.width, c.canvas.height, 1);
	t_context("%s", c.name);
	return c;
}

/* The 213x160 picture copied at the case's place, as the painters copy it (unscaled, clipped). */
static void place(struct Case* c, const uint32_t* picture) {
	Canvas_drawBitmap(&c->canvas, picture, W, H, 0, 0, W, H, c->at.left, c->at.top);
}

/* Every pixel of the expected canvas against the core's. */
static void compare(struct Case* c) {
	size_t count = (size_t) c->canvas.width * c->canvas.height;
	size_t differing = 0;
	size_t first = 0;
	for (size_t i = 0; i < count; ++i) {
		if (c->canvas.pixels[i] != c->core[i] && !differing++) {
			first = i;
		}
	}
	if (differing) {
		FAIL("%u of %u pixels differ; first at (%u, %u): painter %08X, core %08X", (unsigned) differing, (unsigned) count,
		     (unsigned) (first % (size_t) c->canvas.width), (unsigned) (first / (size_t) c->canvas.width),
		     (unsigned) c->canvas.pixels[first], (unsigned) c->core[first]);
	}
	printf("  %s: %dx%d, every pixel the painter's\n", c->name, c->canvas.width, c->canvas.height);
}

/* ---- the battle: Gen3Bottom.drawState and present ---- */

static void battle(const char* release, const char* kind) {
	struct Case c = caseOf(release, kind);
	struct Release* r = c.release;
	struct BandState state;
	ASSERT_TRUE(Gen3Battle_bandState(r->battle, &c.snap->mem, &state));
	/* the command screen's state: the state itself on the command screen (Gen3Bottom's lastCommands), else as the
	 * battle will show it (a case is taken where the commands were last seen with the state's frame type) */
	struct BandState commands;
	if (state.mode == BattleMode_ACTION) {
		commands = state;
	} else {
		BandState_init(&commands, BattleMode_ACTION, state.frameType);
	}
	static uint32_t band[BattleBandBuilder_WIDTH * BattleBandBuilder_ROWS];
	static uint32_t menu[BattleBandBuilder_WIDTH * BattleBandBuilder_ROWS];
	memcpy(band, BattleBandBuilder_build(r->builder, &state), sizeof(band));
	memcpy(menu, BattleBandBuilder_build(r->builder, &commands), sizeof(menu));
	const uint32_t* picture =
	    BattleScreen_compose(&r->screen, &state, r->builder->backdrop, band, menu, r->builder, &commands);
	struct MenuFade fade = MenuFade_of(&c.snap->mem, r->game->menus->paletteFade, true);
	Canvas_drawColor(&c.canvas, 0xFF000000u);
	Canvas_drawColor(&c.canvas, r->builder->backdrop);
	place(&c, picture);
	MenuFade_paint(&fade, &c.canvas);
	compare(&c);
}

TEST(fireRedBattleCommands) {
	battle("firered", "battle");
}

TEST(emeraldBattleCommands) {
	battle("emerald", "battle");
}

/* ---- the Bag: BagPanel.update (steady: the list, or a popup over it) and draw ---- */

static void bag(const char* release, const char* kind) {
	struct Case c = caseOf(release, kind);
	struct Release* r = c.release;
	const struct Gen3Mem* snap = &c.snap->mem;
	const struct PopupParent* parent =
	    r->bagReader.release->kind == BagRelease_Kind_FRLG ? &PopupParents_FRLG_BAG : &PopupParents_EMERALD_BAG;
	enum BagReader_Phase phase = BagReader_phase(&r->bagReader, snap);
	ASSERT_TRUE(phase == BagReader_Phase_LIST || phase == BagReader_Phase_POPUP);
	struct BagView view;
	ASSERT_TRUE(BagReader_view(&r->bagReader, snap, &view));
	const struct WindowRelease* windows = WindowRelease_of(r->game->name);
	if (view.popup) {
		view.greyCursor = BagPanel_greyCursor(windows, parent, snap);
	}
	static uint32_t base[W * H];
	static uint32_t faded[W * H];
	memcpy(base, BagScreen_build(&r->bagScreen, &view), sizeof(base));
	if (phase == BagReader_Phase_POPUP) {
		Popups_read(&r->popups, snap, parent, W, &r->shown);
		Popups_draw(&r->popups, &r->shown, base, W, H);
	}
	int64_t fade4 = BagReader_fade(&r->bagReader, snap);
	ASSERT_TRUE(BagReader_onBagScreen(&r->bagReader, snap));
	MenuFade_apply(base, W * H, MenuFade_amount(fade4), MenuFade_color(fade4), faded);
	/* BagPanel.draw: black, the spare columns either side the picture's own edge columns, the picture */
	Canvas_drawColor(&c.canvas, 0xFF000000u);
	for (int32_t x = 0; x < c.at.left; ++x) {
		Canvas_drawBitmap(&c.canvas, faded, W, H, 0, 0, 1, H, x, c.at.top);
	}
	for (int32_t x = c.at.right; x < c.canvas.width; ++x) {
		Canvas_drawBitmap(&c.canvas, faded, W, H, W - 1, 0, W, H, x, c.at.top);
	}
	place(&c, faded);
	compare(&c);
}

TEST(fireRedBagList) {
	bag("firered", "bag");
}

TEST(fireRedBagItemMenu) {
	bag("firered", "bag_menu");
}

TEST(fireRedBagTossQuantity) {
	bag("firered", "bag_toss");
}

TEST(emeraldBagList) {
	bag("emerald", "bag");
}

TEST(emeraldBagItemMenu) {
	bag("emerald", "bag_menu");
}

TEST(emeraldBagTossQuantity) {
	bag("emerald", "bag_toss");
}

/* ---- the party menu and the idle party: PartyScreen.render and renderIdle (steady), and draw ---- */

static void party(const char* release, const char* kind, bool idle) {
	struct Case c = caseOf(release, kind);
	struct Release* r = c.release;
	const struct Gen3Mem* snap = &c.snap->mem;
	struct PartyView view;
	static uint32_t composed[W * H];
	if (idle) {
		ASSERT_TRUE(PartyReader_idle(&r->partyReader, snap));
		ASSERT_TRUE(PartyReader_readIdle(&r->partyReader, snap, false, &view));
		memcpy(composed, PartyScreenBuilder_build(&r->partyBuilder, &view), sizeof(composed));
	} else {
		enum PartyMode mode = PartyReader_mode(&r->partyReader, snap);
		ASSERT_TRUE(mode == PartyMode_SHOW || mode == PartyMode_POPUP);
		ASSERT_TRUE(PartyReader_read(&r->partyReader, snap, false, mode == PartyMode_POPUP, &view));
		memcpy(composed, PartyScreenBuilder_build(&r->partyBuilder, &view), sizeof(composed));
		if (mode == PartyMode_POPUP) {
			Popups_read(&r->popups, snap, &PopupParents_PARTY, W, &r->shown);
			Popups_draw(&r->popups, &r->shown, composed, W, H);
		}
	}
	uint32_t edge = r->partyBuilder.pixels[0];
	struct MenuFade fade = MenuFade_of(snap, r->game->menus->paletteFade, false);
	Canvas_drawColor(&c.canvas, edge);
	place(&c, composed);
	MenuFade_paint(&fade, &c.canvas);
	compare(&c);
}

TEST(fireRedPartyMenu) {
	party("firered", "party", false);
}

TEST(fireRedPartyPokemonMenu) {
	party("firered", "party_menu", false);
}

TEST(fireRedIdleParty) {
	party("firered", "idle", true);
}

TEST(emeraldPartyMenu) {
	party("emerald", "party", false);
}

TEST(emeraldPartyPokemonMenu) {
	party("emerald", "party_menu", false);
}

TEST(emeraldIdleParty) {
	party("emerald", "idle", true);
}
