/* PartyScreenTest.c: tests of core/gen3/party/PartyScreen.c (live overworld party HUD, placeholder, and dimming). */
#include "t.h"

#include "Canvas.h"
#include "Gen3Battle.h"
#include "Gen3Bottom.h"
#include "Gen3Game.h"
#include "MenuFade.h"
#include "party/PartyScreen.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#define WIDTH PartyScreenBuilder_WIDTH
#define HEIGHT PartyScreenBuilder_HEIGHT

static const struct Gen3Battle* fireRed(const struct Gen3Mem** rom) {
	static struct Gen3Mem mem;
	static struct Gen3Battle* battle;
	static uint8_t zeroIwram[GEN3_IWRAM_SIZE];
	static uint8_t zeroEwram[GEN3_EWRAM_SIZE];
	if (!battle) {
		const struct T_Rom* bytes = t_need_rom("firered");
		const struct Gen3Game* game = Gen3Game_detect(bytes->code, bytes->revision);
		ASSERT_NOT_NULL(game);
		mem.iwram = zeroIwram;
		mem.ewram = zeroEwram;
		mem.rom = bytes->bytes;
		mem.romSize = bytes->size;
		battle = Gen3Battle_load(game, &mem, &mem);
		ASSERT_NOT_NULL(battle);
		ASSERT_NOT_NULL(battle->assets);
	}
	*rom = &mem;
	return battle;
}

struct Painter {
	struct Canvas canvas;
	int paints;
};

static void paintOn(void* paintContext, PartyScreen_Block* block, void* context) {
	struct Painter* p = paintContext;
	p->paints++;
	block(context, &p->canvas);
}

static struct Painter* painter(void) {
	struct Painter* p = t_alloc(sizeof(*p));
	p->canvas = (struct Canvas) { t_alloc(WIDTH * HEIGHT * sizeof(uint32_t)), WIDTH, HEIGHT };
	return p;
}

static struct T_Capture* capture(const char* name) {
	struct T_Capture* c = t_capture_snap("%s", name);
	ASSUME(c != NULL, "captures not here");
	return c;
}

static uint32_t* expectedFaded(const char* key, const struct T_Capture* snap, const struct Gen3Battle* battle,
                               bool clearIfWhite, int32_t minDim) {
	unsigned w = 0;
	unsigned h = 0;
	const uint32_t* ref = t_reference_picture(key, &w, &h);
	ASSERT_EQ_INT(WIDTH, w);
	ASSERT_EQ_INT(HEIGHT, h);
	uint32_t* out = t_alloc(WIDTH * HEIGHT * sizeof(uint32_t));
	memcpy(out, ref, WIDTH * HEIGHT * sizeof(uint32_t));
	struct MenuFade fade = MenuFade_of(&snap->mem, battle->game->menus->paletteFade, false);
	if (clearIfWhite && fade.white) {
		fade = MenuFade_CLEAR;
	}
	if (minDim > 0 && !fade.white && fade.level < minDim) {
		fade.level = minDim;
	}
	struct Canvas c = { out, WIDTH, HEIGHT };
	MenuFade_paint(&fade, &c);
	return out;
}

TEST(theIdlePartyAndThePlaceholderArePaintedAsBuilt) {
	const struct Gen3Mem* rom = NULL;
	const struct Gen3Battle* battle = fireRed(&rom);
	struct PartyScreen* screen = t_alloc(sizeof(*screen));
	ASSERT_TRUE(PartyScreen_init(screen, rom));
	PartyScreen_prepare(screen, battle);
	struct Painter* p = painter();
	// Before the game proper: the placeholder (with its ball), the intro's white left out.
	struct T_Capture* title = capture("party_firered_boot_title");
	ASSERT_TRUE(PartyScreen_renderIdle(screen, battle, &title->mem, 0, false, paintOn, p));
	ASSERT_EQ_INT(1, p->paints);
	ASSERT_EQ_BYTES(expectedFaded("PartyScreenRomTest/placeholders/firered/with_ball", title, battle, true, 0),
	                p->canvas.pixels, WIDTH * HEIGHT * sizeof(uint32_t));
	ASSERT_TRUE(PartyScreen_renderIdle(screen, battle, &title->mem, 0, false, paintOn, p));
	ASSERT_EQ_INT(1, p->paints);
	// The field: the game is loaded, the idle party drawn.
	struct T_Capture* ow = capture("party_firered_ow6");
	ASSERT_TRUE(PartyScreen_renderIdle(screen, battle, &ow->mem, 0, false, paintOn, p));
	ASSERT_EQ_INT(2, p->paints);
	ASSERT_TRUE(PartyScreen_renderIdle(screen, battle, &ow->mem, 0, false, paintOn, p));
	ASSERT_EQ_INT(2, p->paints);
	// Dimmed idle party (e.g., Bag/Party/Help open on top screen).
	uint32_t* bright = t_alloc(WIDTH * HEIGHT * sizeof(uint32_t));
	memcpy(bright, p->canvas.pixels, WIDTH * HEIGHT * sizeof(uint32_t));
	ASSERT_TRUE(PartyScreen_renderIdle(screen, battle, &ow->mem, Gen3Bottom_MENU_DIM_LEVEL, false, paintOn, p));
	ASSERT_EQ_INT(3, p->paints);
	struct Canvas c = { bright, WIDTH, HEIGHT };
	struct MenuFade dim = { Gen3Bottom_MENU_DIM_LEVEL, false };
	MenuFade_paint(&dim, &c);
	ASSERT_EQ_BYTES(bright, p->canvas.pixels, WIDTH * HEIGHT * sizeof(uint32_t));
	// Hidden: drawn afresh when it is back.
	PartyScreen_idleHidden(screen);
	ASSERT_FALSE(PartyScreen_renderIdle(screen, battle, NULL, 0, true, paintOn, p));
	ASSERT_EQ_INT(3, p->paints);
	ASSERT_TRUE(PartyScreen_renderIdle(screen, battle, &ow->mem, 0, false, paintOn, p));
	ASSERT_EQ_INT(4, p->paints);
	PartyScreen_free(screen);
}

TEST(theIdlePartyRepaintsOnlyWhenAnIconToggles) {
	const struct Gen3Mem* rom = NULL;
	const struct Gen3Battle* battle = fireRed(&rom);
	struct T_Capture* ow = capture("party_firered_ow6");
	struct PartyScreen* screen = t_alloc(sizeof(*screen));
	ASSERT_TRUE(PartyScreen_init(screen, rom));
	PartyScreen_prepare(screen, battle);
	struct Painter* p = painter();
	uint32_t* frame0 = t_alloc(WIDTH * HEIGHT * sizeof(uint32_t));
	uint32_t* frame8 = t_alloc(WIDTH * HEIGHT * sizeof(uint32_t));
	uint64_t savedFrame = ow->mem.frame;
	for (uint64_t f = 0; f <= 64; ++f) {
		ow->mem.frame = f;
		ASSERT_TRUE(PartyScreen_renderIdle(screen, battle, &ow->mem, 0, false, paintOn, p));
		int wantPaints = (int) (f / 8) + 1;
		t_context("frame %llu", (unsigned long long) f);
		ASSERT_EQ_INT(wantPaints, p->paints);
		if (f == 0) {
			memcpy(frame0, p->canvas.pixels, WIDTH * HEIGHT * sizeof(uint32_t));
		} else if (f == 8) {
			memcpy(frame8, p->canvas.pixels, WIDTH * HEIGHT * sizeof(uint32_t));
		}
	}
	t_context(NULL);
	ASSERT_TRUE(memcmp(frame0, frame8, WIDTH * HEIGHT * sizeof(uint32_t)) != 0);
	ASSERT_EQ_BYTES(frame0, p->canvas.pixels, WIDTH * HEIGHT * sizeof(uint32_t));
	ow->mem.frame = savedFrame;
	PartyScreen_free(screen);
}

TEST(aWiderCanvasHasThePictureCentredInItsEdgeColour) {
	const struct Gen3Mem* rom = NULL;
	const struct Gen3Battle* battle = fireRed(&rom);
	struct T_Capture* ow = capture("party_firered_ow6");
	struct PartyScreen* screen = t_alloc(sizeof(*screen));
	ASSERT_TRUE(PartyScreen_init(screen, rom));
	PartyScreen_prepare(screen, battle);
	struct Painter* p = t_alloc(sizeof(*p));
	const int32_t cw = 240;
	const int32_t ch = 164;
	p->canvas = (struct Canvas) { t_alloc((size_t) (cw * ch) * sizeof(uint32_t)), cw, ch };
	struct T_Capture* field = capture("party_firered_boot_field");
	PartyScreen_renderIdle(screen, battle, &field->mem, 0, false, paintOn, p);
	ASSERT_TRUE(PartyScreen_renderIdle(screen, battle, &ow->mem, 0, false, paintOn, p));
	uint32_t* expected = expectedFaded("PartyScreenRomTest/idle/firered/ow6", ow, battle, false, 0);
	const int32_t left = (cw - WIDTH) / 2;
	const int32_t top = (ch - HEIGHT) / 2;
	for (int32_t y = 0; y < ch; ++y) {
		for (int32_t x = 0; x < cw; ++x) {
			bool inside = x >= left && x < left + WIDTH && y >= top && y < top + HEIGHT;
			uint32_t want = inside ? expected[(y - top) * WIDTH + x - left] : expected[0];
			t_context("(%d, %d)", (int) x, (int) y);
			ASSERT_EQ_HEX(want, p->canvas.pixels[y * cw + x]);
		}
	}
	t_context(NULL);
	PartyScreen_free(screen);
}

static double now(void) {
	struct timespec t;
	timespec_get(&t, TIME_UTC);
	return (double) t.tv_sec + (double) t.tv_nsec * 1e-9;
}

TEST(timesPerCall) {
	const struct Gen3Mem* rom = NULL;
	const struct Gen3Battle* battle = fireRed(&rom);
	struct T_Capture* ow = capture("party_firered_ow6");
	struct T_Capture* field = capture("party_firered_boot_field");
	struct PartyScreen* screen = t_alloc(sizeof(*screen));
	ASSERT_TRUE(PartyScreen_init(screen, rom));
	PartyScreen_prepare(screen, battle);
	struct Painter* p = painter();
	const int n = 2000;
	PartyScreen_renderIdle(screen, battle, &field->mem, 0, false, paintOn, p);
	PartyScreen_renderIdle(screen, battle, &ow->mem, 0, false, paintOn, p);
	double t0 = now();
	for (int i = 0; i < n; ++i) {
		PartyScreen_renderIdle(screen, battle, &ow->mem, 0, false, paintOn, p);
	}
	double idleSame = (now() - t0) / n;
	t0 = now();
	for (int i = 0; i < n; ++i) {
		PartyScreen_idleHidden(screen);
		PartyScreen_renderIdle(screen, battle, &ow->mem, 0, false, paintOn, p);
	}
	double idleChanged = (now() - t0) / n;
	printf("per call: renderIdle unchanged %.1f us, renderIdle changed %.1f us\n", idleSame * 1e6, idleChanged * 1e6);
	PartyScreen_free(screen);
}
