/* CrossCheckTest.c: the bottom canvas the running core gave against what the verified painters give for the same
 * memory (battle commands and idle overworld party). */
#include "t.h"

#include "BattleBand.h"
#include "BattleScreen.h"
#include "BottomFit.h"
#include "Canvas.h"
#include "Gen3Battle.h"
#include "Gen3Game.h"
#include "MenuFade.h"
#include "party/PartyArt.h"
#include "party/PartyRelease.h"
#include "party/PartyScreenBuilder.h"
#include "party/PartyState.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 213
#define H 160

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

struct Release {
	const struct T_Rom* rom;
	struct Gen3Mem romMem;
	const struct Gen3Game* game;
	struct Gen3Battle* battle;
	struct BattleBandBuilder* builder;
	struct BattleScreen screen;
	struct PartyArt* partyArt;
	struct PartyReader partyReader;
	struct PartyScreenBuilder partyBuilder;
};

static struct Release* releaseOf(const char* release) {
	static struct Release releases[3];
	static bool made[3];
	int i = strcmp(release, "emerald") == 0 ? 1 : strcmp(release, "leafgreen") == 0 ? 2 : 0;
	if (made[i]) {
		return &releases[i];
	}
	struct Release* r = &releases[i];
	r->rom = t_need_rom(release);
	static uint8_t zeroIwram[3][GEN3_IWRAM_SIZE];
	static uint8_t zeroEwram[3][GEN3_EWRAM_SIZE];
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
	const struct PartyRelease* party = PartyRelease_of(r->game->name);
	ASSERT_NOT_NULL(party);
	r->partyArt = PartyArt_load(party, r->game->ui, r->battle->assets, &r->romMem);
	ASSERT_NOT_NULL(r->partyArt);
	PartyReader_init(&r->partyReader, party, r->partyArt, r->game, r->game->ui->saveBlock2Ptr);
	ASSERT_TRUE(PartyScreenBuilder_init(&r->partyBuilder, r->partyArt));
	made[i] = true;
	return r;
}

struct Case {
	struct Release* release;
	struct T_Capture* snap;
	uint32_t* core;
	struct Canvas canvas;
	int32_t layoutW;
	int32_t layoutH;
	struct Placement at;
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
	bool wide = c.canvas.width >= Gen3BattleLayout_WIDE_WIDTH && c.canvas.height >= Gen3BattleLayout_WIDE_HEIGHT;
	c.layoutW = wide ? Gen3BattleLayout_WIDE_WIDTH : W;
	c.layoutH = wide ? Gen3BattleLayout_WIDE_HEIGHT : H;
	c.at = BottomFit_place(c.layoutW, c.layoutH, c.canvas.width, c.canvas.height, 1);
	t_context("%s", c.name);
	return c;
}

static void place(struct Case* c, const uint32_t* picture) {
	Canvas_drawBitmap(&c->canvas, picture, c->layoutW, c->layoutH, 0, 0, c->layoutW, c->layoutH, c->at.left, c->at.top);
}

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

static void battle(const char* release, const char* kind) {
	struct Case c = caseOf(release, kind);
	struct Release* r = c.release;
	struct BandState state;
	ASSERT_TRUE(Gen3Battle_bandState(r->battle, &c.snap->mem, &state));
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
	BattleScreen_initSize(&r->screen, r->game->windows, c.layoutW, c.layoutH);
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

TEST(leafGreenBattleCommands) {
	battle("leafgreen", "battle");
}

TEST(emeraldBattleCommands) {
	battle("emerald", "battle");
}

static void idleParty(const char* release, const char* kind) {
	struct Case c = caseOf(release, kind);
	struct Release* r = c.release;
	const struct Gen3Mem* snap = &c.snap->mem;
	struct PartyView view;
	static uint32_t composed[PartyScreenBuilder_MAX_WIDTH * PartyScreenBuilder_MAX_HEIGHT];
	ASSERT_TRUE(PartyReader_idle(&r->partyReader, snap));
	ASSERT_TRUE(PartyReader_readIdle(&r->partyReader, snap, false, &view));
	PartyScreenBuilder_setSize(&r->partyBuilder, c.layoutW, c.layoutH);
	memcpy(composed, PartyScreenBuilder_build(&r->partyBuilder, &view),
	       (size_t) (c.layoutW * c.layoutH) * sizeof(uint32_t));
	uint32_t edge = r->partyBuilder.pixels[0];
	struct MenuFade fade = MenuFade_of(snap, r->game->menus->paletteFade, false);
	Canvas_drawColor(&c.canvas, edge);
	place(&c, composed);
	MenuFade_paint(&fade, &c.canvas);
	compare(&c);
}

TEST(fireRedIdleParty) {
	idleParty("firered", "idle");
}

TEST(leafGreenIdleParty) {
	idleParty("leafgreen", "idle");
}

TEST(emeraldIdleParty) {
	idleParty("emerald", "idle");
}
