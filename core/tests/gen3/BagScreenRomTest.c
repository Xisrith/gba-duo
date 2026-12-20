/* BagScreenRomTest.c: app/src/test/java/com/khumam/gbaduo/gen3/bag/BagScreenRomTest.kt translated.
 *
 * Not translated (tests/README.md): the comparisons with the game's own frames (Png.read of the .png captures:
 * theRebuildMatchesTheGamesPixels' check of the exact rectangles and its assertEquals(0, bad)) and the GEN3_MOCKUPS
 * pictures (mock(), Png.write). theBottomScreenMockups runs always here (the Kotlin's only with GEN3_MOCKUPS set):
 * every picture it gives Reference is compared; the class Png and the exact rectangles are not needed. */
#include "t.h"

#include "Gen3Game.h"
#include "MenuFade.h"
#include "bag/BagArt.h"
#include "bag/BagReader.h"
#include "bag/BagScreen.h"
#include "bag/BagShowing.h"

#include <stdio.h>
#include <string.h>

/**
 * The rebuilt Bag against the games themselves: RAM dumps and frames captured in a headless mGBA with the Bag open
 * from the start menu and from a battle (gba-duo-research/tools/bagui: mk.py fills every pocket, cap.py opens the Bag,
 * scrolls, switches pockets, opens the item menu and closes it). Needs the player's ROMs and the captures (environment:
 * GEN3_ROMS, GEN3_CAPTURES), skipped where they aren't. With GEN3_MOCKUPS set to a folder it also writes the bottom
 * screen's picture for each capture there (1280 x 960, the game's frame beside it in research/).
 */

struct Release {
	const char* code;
	int32_t revision;
	const char* tag; /* also the ROM's release for t_rom (the Kotlin's file name) */
};

static const struct Release releases[] = {
	{ "BPRE", 1, "firered" },
	{ "BPGE", 1, "leafgreen" },
	{ "BPEE", 0, "emerald" },
};
#define RELEASES 3

/* private class Loaded(game, art, reader); C: with the BagScreen each test makes of it (one is enough: a build draws
 * every pixel of its buffers, so nothing carries from one build to the next). Made once a release for the whole run. */
struct Loaded {
	const struct Gen3Game* game;
	struct BagArt* art;
	struct BagReader reader;
	struct BagScreen screen;
};

static struct Loaded* load(const struct Release* r) {
	static struct Loaded loaded[RELEASES];
	static bool made[RELEASES];
	int i = (int) (r - releases);
	if (made[i]) {
		return &loaded[i];
	}
	const struct T_Rom* bytes = t_rom(r->tag);
	if (!bytes) {
		return NULL;
	}
	struct T_Capture* read = t_capture_blank();
	read->mem.rom = bytes->bytes;
	read->mem.romSize = bytes->size;
	struct Loaded* l = &loaded[i];
	l->game = Gen3Game_detect(r->code, r->revision);
	ASSERT_NOT_NULL(l->game);
	const struct BagRelease* release = BagRelease_of(l->game->name);
	ASSERT_NOT_NULL(release);
	ASSERT_NOT_NULL(l->game->ui);
	l->art = BagArt_load(release, l->game->ui, &read->mem);
	ASSERT_NOT_NULL(l->art);
	ASSERT_NOT_NULL(l->game->menus);
	BagReader_init(&l->reader, release, l->game->gMain, l->game->menus->paletteFade);
	ASSERT_TRUE(BagScreen_init(&l->screen, l->art));
	made[i] = true;
	return l;
}

static struct T_Capture* snapshot(const char* name) {
	return t_capture_ram("%s", name);
}

static const char* const listShots[] = { "open", "d3", "d9", "end", "end_up", "switching", "pocket1", "pocket2",
	"battle_open", "battle_d7", "battle_pocket1", "pocket3", "pocket4", "pocket0_wrap", "pocket2_again", "pocket0_back" };
#define LIST_SHOTS 16

/* fun view(n) = snapshot("bag_${r.tag}_$n")?.let { l.reader.view(it) }: NULL for null */
static struct BagView* viewOf(struct Loaded* l, const struct Release* r, const char* n) {
	struct T_Capture* s = snapshot(t_format("bag_%s_%s", r->tag, n));
	if (!s) {
		return NULL;
	}
	struct BagView* v = t_alloc(sizeof(*v));
	return BagReader_view(&l->reader, &s->mem, v) ? v : NULL;
}

TEST(theBagIsReadAsTheGameHasIt) {
	int checked = 0;
	for (int ri = 0; ri < RELEASES; ++ri) {
		const struct Release* r = &releases[ri];
		struct Loaded* l = load(r);
		if (!l) {
			continue;
		}
		struct BagView* open = viewOf(l, r, "open");
		if (!open) {
			continue;
		}
		t_context("%s", r->tag);
		ASSERT_EQ_INT(0, open->pocket);
		ASSERT_EQ_INT(0, BagView_selected(open));
		{
			/* assertEquals(listOf(BagRow(13, 5), BagRow(22, 3), BagRow(14, 2)), open.rows.take(3)) */
			const struct BagRow expected[] = { { 13, 5 }, { 22, 3 }, { 14, 2 } };
			ASSERT_EQ_INT(3, open->rowsSize < 3 ? open->rowsSize : 3);
			for (int i = 0; i < 3; ++i) {
				ASSERT_TRUE(BagRow_equals(&expected[i], &open->rows[i]));
			}
		}
		struct BagView* v = viewOf(l, r, "d3");
		ASSERT_NOT_NULL(v);
		ASSERT_EQ_INT(3, BagView_selected(v));
		v = viewOf(l, r, "d9");
		ASSERT_NOT_NULL(v);
		ASSERT_EQ_INT(9, BagView_selected(v));
		struct BagView* end = viewOf(l, r, "end");
		ASSERT_NOT_NULL(end);
		ASSERT_EQ_INT(end->rowsSize, BagView_selected(end)); // CANCEL / CLOSE BAG
		// A pocket switch shows the pocket it goes to.
		v = viewOf(l, r, "switching");
		ASSERT_NOT_NULL(v);
		ASSERT_EQ_INT(1, v->pocket);
		v = viewOf(l, r, "pocket1");
		ASSERT_NOT_NULL(v);
		ASSERT_EQ_INT(1, v->pocket);
		v = viewOf(l, r, "pocket2");
		ASSERT_NOT_NULL(v);
		ASSERT_EQ_INT(2, v->pocket);
		v = viewOf(l, r, "battle_open");
		ASSERT_NOT_NULL(v);
		ASSERT_EQ_INT(strcmp(r->tag, "emerald") == 0 ? 1 : 5, v->location);
		// The item menu over the list: a popup (gen3/popup draws it), the list under it as the player left it;
		// closing keeps what shows.
		struct T_Capture* context = snapshot(t_format("bag_%s_context", r->tag));
		ASSERT_NOT_NULL(context);
		{
			/* assertEquals(true, l.reader.view(context)?.popup) */
			struct BagView* c = t_alloc(sizeof(*c));
			ASSERT_TRUE(BagReader_view(&l->reader, &context->mem, c));
			ASSERT_TRUE(c->popup);
		}
		ASSERT_EQ_INT(BagReader_Phase_POPUP, BagReader_phase(&l->reader, &context->mem));
		struct T_Capture* s = snapshot(t_format("bag_%s_closing", r->tag));
		ASSERT_NOT_NULL(s);
		ASSERT_EQ_INT(BagReader_Phase_KEEP, BagReader_phase(&l->reader, &s->mem));
		s = snapshot(t_format("bag_%s_d3", r->tag));
		ASSERT_NOT_NULL(s);
		ASSERT_EQ_INT(BagReader_Phase_LIST, BagReader_phase(&l->reader, &s->mem));
		s = snapshot(t_format("bag_%s_closed", r->tag));
		ASSERT_NOT_NULL(s);
		ASSERT_EQ_INT(BagReader_Phase_OTHER, BagReader_phase(&l->reader, &s->mem));
		t_context(NULL);
		checked++;
	}
	ASSUME(checked > 0, "ROMs or captures not here");
}

TEST(aPocketSwitchShowsThePocketItGoesToThroughout) {
	int checked = 0;
	for (int ri = 0; ri < RELEASES; ++ri) {
		const struct Release* r = &releases[ri];
		struct Loaded* l = load(r);
		if (!l) {
			continue;
		}
		// Items (scrolled) to the next pocket: early in the switch (the game's index still on Items) and late (the
		// game's index already moved, its switch task still running).
		const char* const names[] = { "switch_early", "switch_late" };
		for (int k = 0; k < 2; ++k) {
			const char* n = names[k];
			struct BagView* v = viewOf(l, r, n);
			if (!v) {
				continue;
			}
			t_context("%s %s", r->tag, n);
			ASSERT_EQ_INT(1, v->pocket);
			ASSERT_EQ_INT(0, BagView_selected(v));
			t_context(NULL);
			checked++;
		}
	}
	ASSUME(checked > 0, "ROMs or captures not here");
}

TEST(theFadeIsTheGames) {
	int checked = 0;
	for (int ri = 0; ri < RELEASES; ++ri) {
		const struct Release* r = &releases[ri];
		struct Loaded* l = load(r);
		if (!l) {
			continue;
		}
		struct T_Capture* closing = snapshot(t_format("bag_%s_closing", r->tag));
		if (!closing) {
			continue;
		}
		struct T_Capture* d3 = snapshot(t_format("bag_%s_d3", r->tag));
		if (!d3) {
			continue;
		}
		ASSERT_EQ_INT(0, MenuFade_amount(BagReader_fade(&l->reader, &d3->mem)));
		int32_t amount = MenuFade_amount(BagReader_fade(&l->reader, &closing->mem));
		t_context("%s closing: %d", r->tag, amount);
		ASSERT_TRUE(amount >= 1 && amount <= 16);
		t_context(NULL);
		checked++;
	}
	ASSUME(checked > 0, "ROMs or captures not here");
	const uint32_t px[] = { 0xFFFFFFFFu, 0xFF7B7B7Bu };
	uint32_t out[2] = { 0, 0 };
	MenuFade_apply(px, 2, 16, 0, out);
	expect_picture("BagScreenRomTest/theFadeIsTheGames/any/amount_16", out, 2, 1);
	ASSERT_EQ_HEX(0xFF000000u, out[0]);
	MenuFade_apply(px, 2, 8, 0, out);
	expect_picture("BagScreenRomTest/theFadeIsTheGames/any/amount_8", out, 2, 1);
	ASSERT_EQ_HEX(0xFF7B7B7Bu, out[0]); // 31 -> 31 - 15 = 16: half way
}

/* fun step(n): Boolean?: -1 for null, else 0 / 1 */
static int step(struct Loaded* l, const struct Release* r, struct BagShowing* showing, const char* n) {
	struct T_Capture* s = snapshot(t_format("bag_%s_%s", r->tag, n));
	if (!s) {
		return -1;
	}
	int64_t cb2 = gen3_read32(&s->mem, l->game->gMain + 4); /* s.getInt(ramOffset(gMain + 4)) and 0xFFFFFFFF */
	bool mirrored = MenuScreens_callbacksGet(&l->game->menus->screens, cb2, NULL); /* cb2 in callbacks */
	return BagShowing_step(showing, BagReader_phase(&l->reader, &s->mem), BagReader_onBagScreen(&l->reader, &s->mem),
	                       mirrored);
}

TEST(theRebuildShowsOnTheListAndHandsOverToTheMirror) {
	int checked = 0;
	for (int ri = 0; ri < RELEASES; ++ri) {
		const struct Release* r = &releases[ri];
		struct Loaded* l = load(r);
		if (!l) {
			continue;
		}
		struct BagShowing showing;
		BagShowing_init(&showing);
		if (step(l, r, &showing, "open") != 1) {
			continue; // drawn as it comes
		}
		t_context("%s", r->tag);
		ASSERT_TRUE(showing.showing);
		step(l, r, &showing, "d3");
		ASSERT_TRUE(showing.showing);
		step(l, r, &showing, "context"); // the item menu: the list with the popup over it
		ASSERT_TRUE(showing.showing);
		step(l, r, &showing, "context_back"); // back on the list
		ASSERT_TRUE(showing.showing);
		step(l, r, &showing, "closing"); // fading out: stays
		ASSERT_TRUE(showing.showing);
		step(l, r, &showing, "closed"); // home again (the mirror ends after a few loops): stays meanwhile
		ASSERT_TRUE(showing.showing);
		if (strcmp(r->tag, "firered") == 0) {
			step(l, r, &showing, "open");
			step(l, r, &showing, "tmcase_menu"); // its OPEN menu: a popup over the list
			ASSERT_TRUE(showing.showing);
			step(l, r, &showing, "tmcase_open"); // the TM Case itself: the mirror
			ASSERT_FALSE(showing.showing);
		}
		t_context(NULL);
		checked++;
	}
	ASSUME(checked > 0, "ROMs or captures not here");
}

/* exact: the rectangles of the check against the game's frames (not translated). */

TEST(theRebuildMatchesTheGamesPixels) {
	int checked = 0;
	for (int ri = 0; ri < RELEASES; ++ri) {
		const struct Release* r = &releases[ri];
		struct Loaded* l = load(r);
		if (!l) {
			continue;
		}
		struct BagScreen* screen = &l->screen;
		for (int k = 0; k < LIST_SHOTS; ++k) {
			const char* n = listShots[k];
			if (strcmp(n, "switching") == 0) {
				continue; /* listShots - "switching" */
			}
			const char* name = t_format("bag_%s_%s", r->tag, n);
			struct T_Capture* snap = snapshot(name);
			if (!snap) {
				continue;
			}
			/* val frame = Png.read(...): not translated */
			struct BagView* v = t_alloc(sizeof(*v));
			t_context("%s", name);
			ASSERT_TRUE(BagReader_view(&l->reader, &snap->mem, v)); /* assertNotNull(name, v) */
			t_context(NULL);
			if (BagScreen_window(screen, v).first != v->scroll) {
				continue;
			}
			const uint32_t* ours = BagScreen_build(screen, v);
			expect_picture(t_format("BagScreenRomTest/theRebuildMatchesTheGamesPixels/%s/%s", r->tag, name), ours,
			               BagScreen_WIDTH, BagScreen_HEIGHT);
			/* the exact rectangles against the game's frame, and assertEquals(.., 0, bad): not translated */
			checked++;
		}
	}
	ASSUME(checked > 0, "ROMs or captures not here");
}

TEST(everyDescriptionFits) {
	int checked = 0;
	for (int ri = 0; ri < RELEASES; ++ri) {
		const struct Release* r = &releases[ri];
		struct Loaded* l = load(r);
		if (!l) {
			continue;
		}
		struct BagScreen* screen = &l->screen;
		int32_t most = 0;
		int32_t noIcon = 0;
		for (int32_t item = 0; item < l->art->itemsSize; ++item) {
			struct BagScreen_DescriptionLines d = BagScreen_descriptionLines(screen, item);
			t_context("%s item %d: %d lines, room for %d", r->tag, item, d.first, d.second);
			ASSERT_TRUE(d.first <= d.second);
			most = most > d.first ? most : d.first;
			if (!d.third && l->art->items[item].description.size > 0) {
				noIcon++;
			}
		}
		t_context(NULL);
		printf("%s: %d descriptions, at most %d lines, %d without the icon\n", r->tag, l->art->itemsSize, most, noIcon);
		checked++;
	}
	ASSUME(checked > 0, "ROMs not here");
}

/** The rows shown follow the game's: its top ones, or those ending at the cursor's row. */
TEST(theRowsShownKeepTheCursor) {
	const struct Release* r = &releases[0];
	struct Loaded* l = load(r);
	ASSUME(l != NULL, "ROM not here");
	struct BagScreen* screen = &l->screen;
	struct BagView* v = t_alloc(sizeof(*v));
	for (int32_t scroll = 0; scroll <= 8; ++scroll) {
		for (int32_t cursor = 0; cursor <= 5; ++cursor) {
			BagView_init(v, 0, scroll, cursor, 0, false, 0);
			for (int32_t i = 0; i < 13; ++i) {
				v->rows[v->rowsSize++] = (struct BagRow) { 13, 1 }; /* List(13) { BagRow(13, 1) } */
			}
			struct BagScreen_Window w = BagScreen_window(screen, v);
			ASSERT_EQ_INT(BagScreen_FRLG_ROWS, w.rows);
			ASSERT_EQ_INT(BagView_selected(v), w.first + w.cursor);
			ASSERT_TRUE(w.first >= scroll && w.first + w.rows <= scroll + 6);
			ASSERT_EQ_INT(scroll, w.first); // FR / LG: the game's own rows
		}
	}
}

/* mock(pic): the 1280 x 960 mockup, not translated. */

TEST(theBottomScreenMockups) {
	/* GEN3_MOCKUPS: the Kotlin skips without it; here the pictures are compared always (above) */
	for (int ri = 0; ri < RELEASES; ++ri) {
		const struct Release* r = &releases[ri];
		struct Loaded* l = load(r);
		if (!l) {
			continue;
		}
		struct BagScreen* screen = &l->screen;
		for (int k = 0; k < LIST_SHOTS; ++k) {
			const char* n = listShots[k];
			struct BagView* v = viewOf(l, r, n);
			if (!v) {
				continue;
			}
			expect_picture(t_format("BagScreenRomTest/theBottomScreenMockups/%s/bag_%s_%s", r->tag, r->tag, n),
			               BagScreen_build(screen, v), BagScreen_WIDTH, BagScreen_HEIGHT);
			/* png.write(...): not translated */
		}
		// The Items pocket on the item with the most lines of description.
		int32_t longest = -1; /* indices.filter { description.isNotEmpty() }.maxBy { descriptionLines(it).first } */
		int32_t longestLines = 0;
		for (int32_t item = 0; item < l->art->itemsSize; ++item) {
			if (l->art->items[item].description.size == 0) {
				continue;
			}
			int32_t n = BagScreen_descriptionLines(screen, item).first;
			if (longest < 0 || n > longestLines) {
				longest = item;
				longestLines = n;
			}
		}
		ASSERT_TRUE(longest >= 0); /* maxBy: throws on none */
		struct BagView* v = t_alloc(sizeof(*v));
		BagView_init(v, 0, 0, 0, 0, false, 0);
		v->rows[0] = (struct BagRow) { longest, 3 };
		v->rows[1] = (struct BagRow) { 13, 5 };
		v->rows[2] = (struct BagRow) { 22, 3 };
		v->rowsSize = 3;
		expect_picture(t_format("BagScreenRomTest/theBottomScreenMockups/%s/longest_description", r->tag),
		               BagScreen_build(screen, v), BagScreen_WIDTH, BagScreen_HEIGHT);
	}
}
