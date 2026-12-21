/* PartyScreenTest.c: tests of core/gen3/party/PartyScreen.c with no Kotlin test class behind them (no Kotlin test runs
 * PartyScreen: it draws through Android). What they check is only the C's own plumbing, on the research captures:
 * that render and renderIdle paint when the Kotlin's logic says they do (and not otherwise), and that what they paint
 * on a 213 x 160 canvas is the builder's picture, which the Kotlin reference holds (PartyScreenRomTest's pictures),
 * with the fade laid over it by MenuFade_paint. The fade's own pixels have no oracle (decision D18): where a capture is
 * faded the expected picture is the reference with the same MenuFade_paint laid over it, so those cases check the
 * order of the calls, not the blend. timesPerCall prints what the per-frame calls cost on this machine. */
#include "t.h"

#include "Canvas.h"
#include "Gen3Battle.h"
#include "Gen3Game.h"
#include "MenuFade.h"
#include "party/PartyScreen.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#define WIDTH PartyScreenBuilder_WIDTH
#define HEIGHT PartyScreenBuilder_HEIGHT

/* FireRed's battle (its assets) and the ROM the screen reads, made once for the run. */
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

/* The paint lambda of the frontend: the block drawn on a canvas of the test's, the calls counted. */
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

/* The reference picture key with the fade of snap (FireRed's gPaletteFade) laid over it as MenuFade_paint does. */
static uint32_t* expectedFaded(const char* key, const struct T_Capture* snap, const struct Gen3Battle* battle,
                               bool clearIfWhite) {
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
	struct Canvas c = { out, WIDTH, HEIGHT };
	MenuFade_paint(&fade, &c);
	return out;
}

TEST(theMenuIsPaintedAsBuiltOnceSteadyAndAgainOnlyWhenAsked) {
	const struct Gen3Mem* rom = NULL;
	const struct Gen3Battle* battle = fireRed(&rom);
	struct T_Capture* snap = capture("party_firered_b_slot0");
	struct PartyScreen* screen = t_alloc(sizeof(*screen));
	ASSERT_TRUE(PartyScreen_init(screen, rom));
	PartyScreen_prepare(screen, battle);
	struct Painter* p = painter();
	// The menu's key holds for 2 snapshots before it shows (Steady): nothing painted on the first.
	ASSERT_FALSE(PartyScreen_render(screen, battle, &snap->mem, false, paintOn, p));
	ASSERT_EQ_INT(0, p->paints);
	ASSERT_TRUE(PartyScreen_render(screen, battle, &snap->mem, false, paintOn, p));
	ASSERT_EQ_INT(1, p->paints);
	uint32_t* expected = expectedFaded("PartyScreenRomTest/check/firered/b_slot0", snap, battle, false);
	ASSERT_EQ_BYTES(expected, p->canvas.pixels, WIDTH * HEIGHT * sizeof(uint32_t));
	// Nothing changed: not painted again; redraw: painted again.
	ASSERT_TRUE(PartyScreen_render(screen, battle, &snap->mem, false, paintOn, p));
	ASSERT_EQ_INT(1, p->paints);
	ASSERT_TRUE(PartyScreen_render(screen, battle, &snap->mem, true, paintOn, p));
	ASSERT_EQ_INT(2, p->paints);
	// No snapshot: drawn again only when asked, while it shows.
	ASSERT_TRUE(PartyScreen_render(screen, battle, NULL, false, paintOn, p));
	ASSERT_EQ_INT(2, p->paints);
	ASSERT_TRUE(PartyScreen_render(screen, battle, NULL, true, paintOn, p));
	ASSERT_EQ_INT(3, p->paints);
	ASSERT_EQ_BYTES(expected, p->canvas.pixels, WIDTH * HEIGHT * sizeof(uint32_t));
	// The cursor moves (another view): painted at once, the same key.
	struct T_Capture* next = capture("party_firered_b_slot1");
	memcpy(next->bytes + T_SNAPSHOT_OFF_FRAME, snap->bytes + T_SNAPSHOT_OFF_FRAME, 8); /* the same session */
	t_capture_refresh(next);
	ASSERT_TRUE(PartyScreen_render(screen, battle, &next->mem, false, paintOn, p));
	ASSERT_EQ_INT(4, p->paints);
	ASSERT_EQ_BYTES(expectedFaded("PartyScreenRomTest/check/firered/b_slot1", next, battle, false), p->canvas.pixels,
	                WIDTH * HEIGHT * sizeof(uint32_t));
	PartyScreen_free(screen);
}

TEST(theBlackSetupIsPaintedFadedAllTheWay) {
	const struct Gen3Mem* rom = NULL;
	const struct Gen3Battle* battle = fireRed(&rom);
	struct T_Capture* snap = capture("party_firered_b_open02");
	struct PartyScreen* screen = t_alloc(sizeof(*screen));
	ASSERT_TRUE(PartyScreen_init(screen, rom));
	PartyScreen_prepare(screen, battle);
	struct Painter* p = painter();
	ASSERT_EQ_INT(16, MenuFade_of(&snap->mem, battle->game->menus->paletteFade, false).level);
	PartyScreen_render(screen, battle, &snap->mem, false, paintOn, p);
	ASSERT_TRUE(PartyScreen_render(screen, battle, &snap->mem, false, paintOn, p));
	ASSERT_EQ_INT(1, p->paints);
	for (int32_t i = 0; i < WIDTH * HEIGHT; ++i) {
		ASSERT_EQ_HEX(0xFF000000u, p->canvas.pixels[i]); /* overlay 0xFF000000 over the picture: black */
	}
	PartyScreen_free(screen);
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
	ASSERT_TRUE(PartyScreen_renderIdle(screen, battle, &title->mem, false, paintOn, p));
	ASSERT_EQ_INT(1, p->paints);
	ASSERT_EQ_BYTES(expectedFaded("PartyScreenRomTest/placeholders/firered/with_ball", title, battle, true),
	                p->canvas.pixels, WIDTH * HEIGHT * sizeof(uint32_t));
	ASSERT_TRUE(PartyScreen_renderIdle(screen, battle, &title->mem, false, paintOn, p));
	ASSERT_EQ_INT(1, p->paints); /* the same fade: not painted again */
	// The field: the game is loaded, the idle party drawn.
	struct T_Capture* ow = capture("party_firered_ow6");
	ASSERT_TRUE(PartyScreen_renderIdle(screen, battle, &ow->mem, false, paintOn, p));
	ASSERT_EQ_INT(2, p->paints);
	ASSERT_EQ_BYTES(expectedFaded("PartyScreenRomTest/idle/firered/ow6", ow, battle, false), p->canvas.pixels,
	                WIDTH * HEIGHT * sizeof(uint32_t));
	ASSERT_TRUE(PartyScreen_renderIdle(screen, battle, &ow->mem, false, paintOn, p));
	ASSERT_EQ_INT(2, p->paints);
	// Hidden: drawn afresh when it is back.
	PartyScreen_idleHidden(screen);
	ASSERT_FALSE(PartyScreen_renderIdle(screen, battle, NULL, true, paintOn, p));
	ASSERT_EQ_INT(2, p->paints);
	ASSERT_TRUE(PartyScreen_renderIdle(screen, battle, &ow->mem, false, paintOn, p));
	ASSERT_EQ_INT(3, p->paints);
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
	// Frames 0..64: green/yellow/red slots toggle only at multiples of 8 (0, 8, 16, 24, 32, 40, 48, 56, 64 -> 9 paints).
	for (uint64_t f = 0; f <= 64; ++f) {
		ow->mem.frame = f;
		ASSERT_TRUE(PartyScreen_renderIdle(screen, battle, &ow->mem, false, paintOn, p));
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
	// Frame 8 differs from frame 0 (green-HP icons toggled), and frame 64 returns to frame 0 (full 64-frame LCM cycle).
	ASSERT_TRUE(memcmp(frame0, frame8, WIDTH * HEIGHT * sizeof(uint32_t)) != 0);
	ASSERT_EQ_BYTES(frame0, p->canvas.pixels, WIDTH * HEIGHT * sizeof(uint32_t));
	ow->mem.frame = savedFrame;
	PartyScreen_free(screen);
}

/* A wider canvas: the picture centred (BottomFit, scale 1), the rest in its edge colour. */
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
	struct T_Capture* field = capture("party_firered_boot_field"); /* loaded */
	PartyScreen_renderIdle(screen, battle, &field->mem, false, paintOn, p);
	ASSERT_TRUE(PartyScreen_renderIdle(screen, battle, &ow->mem, false, paintOn, p));
	uint32_t* expected = expectedFaded("PartyScreenRomTest/idle/firered/ow6", ow, battle, false);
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
	struct T_Capture* a = capture("party_firered_b_slot0");
	struct T_Capture* b = capture("party_firered_b_slot1");
	memcpy(b->bytes + T_SNAPSHOT_OFF_FRAME, a->bytes + T_SNAPSHOT_OFF_FRAME, 8);
	t_capture_refresh(b);
	struct T_Capture* ow = capture("party_firered_ow6");
	struct T_Capture* field = capture("party_firered_boot_field");
	struct PartyScreen* screen = t_alloc(sizeof(*screen));
	ASSERT_TRUE(PartyScreen_init(screen, rom));
	PartyScreen_prepare(screen, battle);
	struct Painter* p = painter();
	const int n = 2000;
	struct PartyView* view = t_alloc(sizeof(*view));
	double t0 = now();
	for (int i = 0; i < n; ++i) {
		PartyReader_read(screen->reader, &a->mem, false, false, view);
	}
	double read = (now() - t0) / n;
	t0 = now();
	for (int i = 0; i < n; ++i) {
		PartyScreenBuilder_build(screen->builder, view);
	}
	double build = (now() - t0) / n;
	PartyScreen_render(screen, battle, &a->mem, false, paintOn, p);
	PartyScreen_render(screen, battle, &a->mem, false, paintOn, p);
	t0 = now();
	for (int i = 0; i < n; ++i) {
		PartyScreen_render(screen, battle, &a->mem, false, paintOn, p);
	}
	double same = (now() - t0) / n;
	t0 = now();
	for (int i = 0; i < n; ++i) {
		PartyScreen_render(screen, battle, i % 2 ? &a->mem : &b->mem, false, paintOn, p);
	}
	double changed = (now() - t0) / n;
	PartyScreen_renderIdle(screen, battle, &field->mem, false, paintOn, p);
	PartyScreen_renderIdle(screen, battle, &ow->mem, false, paintOn, p);
	t0 = now();
	for (int i = 0; i < n; ++i) {
		PartyScreen_renderIdle(screen, battle, &ow->mem, false, paintOn, p);
	}
	double idleSame = (now() - t0) / n;
	t0 = now();
	for (int i = 0; i < n; ++i) {
		PartyScreen_idleHidden(screen);
		PartyScreen_renderIdle(screen, battle, &ow->mem, false, paintOn, p);
	}
	double idleChanged = (now() - t0) / n;
	printf("per call: read %.1f us, build %.1f us, render unchanged %.1f us, render changed %.1f us (built, painted), "
	       "renderIdle unchanged %.1f us, renderIdle changed %.1f us\n",
	       read * 1e6, build * 1e6, same * 1e6, changed * 1e6, idleSame * 1e6, idleChanged * 1e6);
	printf("FireRed's party art: the struct %u bytes, its unpacked sheets bgTiles %d, pokeball %d, status %d bytes\n",
	       (unsigned) sizeof(*screen->art), (int) screen->art->bgTiles.size, (int) screen->art->pokeball.size,
	       (int) screen->art->status.size);
	PartyScreen_free(screen);
}
