/* PopupRomTest.c: app/src/test/java/com/khumam/gbaduo/gen3/popup/PopupRomTest.kt translated, with the helpers of
 * PopupReference.kt (app/src/test/java/com/khumam/gbaduo/gen3/popup/) that write its pictures and texts: here each
 * compares instead (expect_picture, expect_text), the text rebuilt byte for byte.
 *
 * Ported in step C: 6 of its 8 tests; step D the two that build the Bag's own picture or read its list window with the
 * Bag's code (theListsCursorIsGreyUnderAPopup, theBagUnderAPopupIsTheGames) and the helpers only they use (roms,
 * Loaded, loadBag), in their places below.
 *
 * Not translated (tests/README.md): the comparisons with the game's own frames (frame(), the .png captures:
 * windowsAndFramesAreTheGamesPixels' pixel check of every window and frame tile against the game's frame, the covered
 * sprites it leaves out, and its assertEquals(0, bad)) and the POPUP_MOCKS pictures (mock(), Png.write). The pictures
 * the Kotlin writes to the reference only while POPUP_MOCKS is set (messagesAreReWrappedWhole's ".drawn") are in the
 * reference (a reference run sets it), so they are compared here always. */
#include "t.h"

#include "Gen3Game.h"
#include "bag/BagArt.h"
#include "bag/BagPanel.h"
#include "bag/BagReader.h"
#include "bag/BagRelease.h"
#include "bag/BagScreen.h"
#include "popup/GameWindows.h"
#include "popup/PopupParents.h"
#include "popup/Popups.h"
#include "Snapshot.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/**
 * The popups against the games themselves: snapshots (the app's slot layout) and frames captured in a headless mGBA
 * with the Bag's and the party's popups up (gba-duo-research tools/popups/cap.sh: captures/popups/party_<game>_<name>),
 * from the FireRed and Emerald research states with every Bag pocket filled and six Pokémon. Needs the captures
 * (GEN3_CAPTURES) and, for the Bag's own picture, the ROMs (GEN3_ROMS); skipped where they aren't. With POPUP_MOCKS set
 * to a folder it writes the bottom screen's pictures there (1280 x 960).
 */

/* ---- the C's helpers: text, and the objects a test reuses ---- */

/* A StringBuilder, freed when the test ends. */
struct Text {
	char* s;
	size_t size;
	size_t capacity;
};

static struct Text text(void) {
	struct Text t = { t_alloc(1024), 0, 1024 };
	return t;
}

static void append(struct Text* t, const char* format, ...) __attribute__((format(printf, 2, 3)));

static void append(struct Text* t, const char* format, ...) {
	va_list args;
	va_start(args, format);
	int n = vsnprintf(NULL, 0, format, args);
	va_end(args);
	if (t->size + (size_t) n + 1 > t->capacity) {
		size_t capacity = (t->size + (size_t) n + 1) * 2;
		char* s = t_alloc(capacity);
		memcpy(s, t->s, t->size + 1);
		t->s = s;
		t->capacity = capacity;
	}
	va_start(args, format);
	vsnprintf(t->s + t->size, t->capacity - t->size, format, args);
	va_end(args);
	t->size += (size_t) n;
}

/* Popups(release): one each release, made once for the whole run (a Popups keeps nothing between reads). */
static struct Popups* popupsOf(const struct WindowRelease* release) {
	static struct Popups frlg;
	static struct Popups emerald;
	static bool made[2];
	int i = release == &WindowRelease_EMERALD ? 1 : 0;
	struct Popups* p = i ? &emerald : &frlg;
	if (!made[i]) {
		ASSERT_TRUE(Popups_init(p, release));
		made[i] = true;
	}
	return p;
}

/* The Shown read gives: room for one, made once for the whole run (each test reads one at a time). */
static struct Popups_Shown* shownStorage(void) {
	static struct Popups_Shown shown;
	static bool made;
	if (!made) {
		ASSERT_TRUE(Popups_Shown_init(&shown));
		made = true;
	}
	return &shown;
}

/* Popups(release).read(snapshot, parent, width) */
static struct Popups_Shown* readShown(const struct WindowRelease* release, const struct T_Capture* snap,
                                 const struct PopupParent* parent, int32_t width) {
	struct Popups_Shown* shown = shownStorage();
	Popups_read(popupsOf(release), &snap->mem, parent, width, shown);
	return shown;
}

/* g.pixels(w) into storage of the test's */
static struct Pixels pixelsOf(const struct GameWindows* g, const struct GameWindow* w) {
	return GameWindows_pixels(g, w, t_alloc((size_t) w->width * 8 * w->height * 8 * sizeof(uint32_t)));
}

/* ---- PopupReference ---- */

/** `<key>.pix`. */
static void referencePixels(const char* key, const struct Pixels* px) {
	expect_picture(key, px->argb, (unsigned) px->width, (unsigned) px->height);
}

/* An 8 x 8 tile (C: its 64 pixels) as a Pixels. */
static struct Pixels tilePixels(const uint32_t* argb) {
	struct Pixels p = { 8, 8, (uint32_t*) argb };
	return p;
}

/**
 * What [Popups.read] gave: `<key>/layers.txt` (a line "key <bg> <left> <top> <width> <height>" per window key, then
 * a line "layer <x> <y> <width> <height>" per layer, in order) and each layer's pixels as `<key>/layer_<i>.pix`.
 */
static const struct Popups_Shown* referenceShown(const char* key, const struct Popups_Shown* shown) {
	struct Text t = text();
	for (int32_t i = 0; i < shown->keySize; ++i) {
		const struct WindowKey* k = &shown->key[i];
		append(&t, "key %d %d %d %d %d\n", k->bg, k->left, k->top, k->width, k->height);
	}
	for (int32_t i = 0; i < shown->layersSize; ++i) {
		const struct Popups_Layer* l = &shown->layers[i];
		append(&t, "layer %d %d %d %d\n", l->x, l->y, l->width, l->height);
		expect_picture(t_format("%s/layer_%d", key, i), l->pixels, (unsigned) l->width, (unsigned) l->height);
	}
	expect_text(t_format("%s/layers", key), t.s);
	return shown;
}

/**
 * The windows on the game's screen: `<key>/windows.txt`, a line "<id> <bg> <left> <top> <width> <height> <palette>
 * <baseBlock> <data, hex>" for each of [GameWindows.shown], in order.
 */
static void referenceWindows(const char* key, const struct GameWindows* g) {
	struct Text t = text();
	for (int32_t i = 0; i < g->shownSize; ++i) {
		const struct GameWindow* w = &g->shown[i];
		append(&t, "%d %d %d %d %d %d %d %d %08llX\n", w->id, w->bg, w->left, w->top, w->width, w->height, w->palette,
		       w->baseBlock, (unsigned long long) w->data);
	}
	expect_text(t_format("%s/windows", key), t.s);
}

/**
 * The sprites on the game's screen ([GameWindows.sprites]): `<key>/sprites.txt`, a line "<x> <y> <width> <height>
 * <priority>" each, in order, and each one's pixels as `<key>/sprite_<i>.pix`.
 */
static void referenceSprites(const char* key, const struct GameWindows* g) {
	struct Text t = text();
	struct Sprite* sprites = t_alloc(GameWindows_MAX_SPRITES * sizeof(struct Sprite));
	uint32_t* storage = t_alloc((size_t) GameWindows_MAX_SPRITES * GameWindows_SPRITE_PIXELS * sizeof(uint32_t));
	int32_t size = GameWindows_sprites(g, sprites, storage);
	for (int32_t i = 0; i < size; ++i) {
		const struct Sprite* s = &sprites[i];
		append(&t, "%d %d %d %d %d\n", s->x, s->y, s->pixels.width, s->pixels.height, s->priority);
		referencePixels(t_format("%s/sprite_%d", key, i), &s->pixels);
	}
	expect_text(t_format("%s/sprites", key), t.s);
}

/** A window's frame: its 8 tiles as `<key>_<k>.pix`, k as in [Frame] (0 top-left .. 7 bottom-right). */
static void referenceFrame(const char* key, const struct Frame* frame) {
	for (int32_t k = 0; k < 8; ++k) {
		struct Pixels t = tilePixels(frame->tiles[k]);
		referencePixels(t_format("%s_%d", key, k), &t);
	}
}

/**
 * A message box's frame row by row: `<key>_row<r>_left<i>.pix`, `<key>_row<r>_edge.pix` (where the row has one)
 * and `<key>_row<r>_right<i>.pix`.
 */
static void referenceStrip(const char* key, const struct Strip* strip) {
	for (int32_t r = 0; r < strip->rowsSize; ++r) {
		const struct Strip_Row* row = &strip->rows[r];
		for (int32_t i = 0; i < row->leftSize; ++i) {
			struct Pixels t = tilePixels(row->left[i]);
			referencePixels(t_format("%s_row%d_left%d", key, r, i), &t);
		}
		if (row->hasEdge) {
			struct Pixels t = tilePixels(row->edge);
			referencePixels(t_format("%s_row%d_edge", key, r), &t);
		}
		for (int32_t i = 0; i < row->rightSize; ++i) {
			struct Pixels t = tilePixels(row->right[i]);
			referencePixels(t_format("%s_row%d_right%d", key, r, i), &t);
		}
	}
}

/* ---- the class's fields ---- */

static struct T_Capture* snapshot(const char* game, const char* name) {
	return t_capture_snap("popups/party_%s_%s", game, name);
}

/* frame(game, name): the game's .png frame, not translated (above). */

/* release.getValue(game) */
static const struct WindowRelease* release(const char* game) {
	if (strcmp(game, "firered") == 0) {
		return &WindowRelease_FRLG;
	}
	if (strcmp(game, "emerald") == 0) {
		return &WindowRelease_EMERALD;
	}
	FAIL("no release %s", game);
}

static const struct PopupParent* bagParent(const char* game) {
	return strcmp(game, "emerald") == 0 ? &PopupParents_EMERALD_BAG : &PopupParents_FRLG_BAG;
}

static const struct PopupParent* partyParent(const char* game) {
	(void) game;
	return &PopupParents_PARTY;
}

/** The snapshots with popups up, and the screen they are over. */
static const struct {
	const char* first;
	const struct PopupParent* (*second)(const char* game);
} popupShots[] = {
	{ "bag_ctx", bagParent }, { "bag_qty2", bagParent }, { "bag_tossyn", bagParent },
	{ "keyitems_ctx", bagParent }, { "tmhm_ctx", bagParent }, { "berries_ctx", bagParent },
	{ "party_act", partyParent }, { "party_item", partyParent },
};
#define POPUP_SHOTS 8

static const char* const games[] = { "firered", "emerald" };

/* `matchesAny(keys) { it.matches(w) }` over a parent's own, slots' keys or messages' keys */
static bool ownMatches(const struct PopupParent* parent, const struct GameWindow* w) {
	for (int32_t i = 0; i < parent->ownSize; ++i) {
		if (WindowKey_matches(&parent->own[i], w)) {
			return true;
		}
	}
	return false;
}

static bool slotMatches(const struct PopupParent* parent, const struct GameWindow* w) {
	for (int32_t i = 0; i < parent->slotsSize; ++i) {
		if (WindowKey_matches(&parent->slots[i].key, w)) {
			return true;
		}
	}
	return false;
}

static bool messageMatches(const struct PopupParent* parent, const struct GameWindow* w) {
	for (int32_t i = 0; i < parent->messagesSize; ++i) {
		if (WindowKey_matches(&parent->messages[i].key, w)) {
			return true;
		}
	}
	return false;
}

/**
 * Every popup window, drawn where the game has it with the frame read around it, is the game's own picture there:
 * the window's pixels and the frame tiles match the frame the game showed, pixel for pixel.
 */
TEST(windowsAndFramesAreTheGamesPixels) {
	int checked = 0;
	for (int gi = 0; gi < 2; ++gi) {
		const char* game = games[gi];
		for (int s = 0; s < POPUP_SHOTS; ++s) {
			const char* name = popupShots[s].first;
			struct T_Capture* snap = snapshot(game, name);
			if (!snap) {
				continue;
			}
			/* val f = frame(game, name): not translated */
			struct GameWindows* g = t_alloc(sizeof(*g));
			GameWindows_init(g, release(game), &snap->mem);
			const struct PopupParent* parent = popupShots[s].second(game);
			const char* key = t_format("PopupRomTest/windowsAndFramesAreTheGamesPixels/%s/%s", game, name);
			referenceWindows(key, g);
			referenceSprites(key, g);
			// (where a sprite is over the window, the game shows the sprite: FR / LG's quantity arrows)
			/* covered: only for the check against the game's frame, not translated */
			for (int32_t i = 0; i < g->shownSize; ++i) {
				const struct GameWindow* w = &g->shown[i];
				if (ownMatches(parent, w) || slotMatches(parent, w)) {
					continue;
				}
				struct Pixels px = pixelsOf(g, w);
				referencePixels(t_format("%s/window_%d", key, w->id), &px);
				/* check(x, y, c) of every pixel against the game's frame: not translated */
				struct Frame* fr = t_alloc(sizeof(*fr));
				if (GameWindows_frame(g, w, fr)) {
					referenceFrame(t_format("%s/window_%d.frame", key, w->id), fr);
					/* the spots of the frame's tiles checked against the game's frame: not translated */
				}
				/* assertEquals("$game $name window ${w.id}: first off at $first", 0, bad): not translated */
				checked++;
			}
		}
	}
	ASSUME(checked > 0, "captures not here");
}

/* layers.single { predicate }: the one layer for which it holds (a failure when none or more) */
static const struct Popups_Layer* single(const struct Popups_Shown* shown, bool (*predicate)(const struct Popups_Layer*, int32_t),
                                         int32_t value) {
	const struct Popups_Layer* found = NULL;
	for (int32_t i = 0; i < shown->layersSize; ++i) {
		if (predicate(&shown->layers[i], value)) {
			if (found) {
				FAIL("more than one layer");
			}
			found = &shown->layers[i];
		}
	}
	if (!found) {
		FAIL("no layer");
	}
	return found;
}

static bool yIs(const struct Popups_Layer* l, int32_t y) {
	return l->y == y;
}

static bool yIsNot(const struct Popups_Layer* l, int32_t y) {
	return l->y != y;
}

/* WindowKey(..) in key */
static bool hasKey(const struct Popups_Shown* shown, struct WindowKey k) {
	for (int32_t i = 0; i < shown->keySize; ++i) {
		if (WindowKey_equals(&shown->key[i], &k)) {
			return true;
		}
	}
	return false;
}

TEST(theBagsPopupsAreFoundAndPlaced) {
	struct T_Capture* fr = snapshot("firered", "bag_ctx");
	struct T_Capture* em = snapshot("emerald", "bag_ctx");
	ASSUME(fr != NULL && em != NULL, "captures not here");
	// FireRed: USE / GIVE / TOSS / CANCEL against the right edge, cut to its words; "POTION is selected." at its place.
	const struct Popups_Shown* f = readShown(&WindowRelease_FRLG, fr, &PopupParents_FRLG_BAG, BagScreen_WIDTH);
	referenceShown("PopupRomTest/theBagsPopupsAreFoundAndPlaced/firered/bag_ctx", f);
	{
		/* assertEquals(listOf(..), f.key.sortedBy { -it.left }): a stable sort */
		struct WindowKey sorted[Popups_MAX_KEY];
		int32_t size = f->keySize;
		for (int32_t i = 0; i < size; ++i) {
			struct WindowKey k = f->key[i];
			int32_t j = i;
			while (j > 0 && -sorted[j - 1].left > -k.left) {
				sorted[j] = sorted[j - 1];
				j--;
			}
			sorted[j] = k;
		}
		const struct WindowKey expected[] = { { 0, 22, 11, 7, 8 }, { 0, 6, 15, 14, 4 } };
		ASSERT_EQ_INT(2, size);
		for (int32_t i = 0; i < 2; ++i) {
			ASSERT_TRUE(WindowKey_equals(&expected[i], &sorted[i]));
		}
	}
	const struct Popups_Layer* menu = single(f, yIs, 11 * 8 - 8);
	t_context("the menu's frame ends at the canvas's edge");
	ASSERT_EQ_INT(BagScreen_WIDTH, menu->x + menu->width);
	t_context(NULL);
	const struct Popups_Layer* message = single(f, yIs, 15 * 8 - 8);
	ASSERT_EQ_INT(6 * 8 - 8, message->x);
	t_context("the message reaches under the menu (no gap)");
	ASSERT_TRUE(message->x + message->width > menu->x);
	t_context("…its frame hidden under the menu's inside");
	ASSERT_TRUE(message->x + message->width <= menu->x + 8 + 8);
	t_context(NULL);
	/* (menu and message point into f, which the next read refills: what the asserts need is read above) */
	// Emerald: the 2x2 menu at the right; "POTION is selected." (the description window) in the rebuilt box.
	const struct Popups_Shown* e = readShown(&WindowRelease_EMERALD, em, &PopupParents_EMERALD_BAG, BagScreen_WIDTH);
	referenceShown("PopupRomTest/theBagsPopupsAreFoundAndPlaced/emerald/bag_ctx", e);
	{
		/* assertEquals(setOf(..), e.key.toSet()) */
		const struct WindowKey expected[] = { { 0, 0, 13, 14, 6 }, { 1, 15, 15, 14, 4 } };
		for (int32_t i = 0; i < e->keySize; ++i) {
			ASSERT_TRUE(WindowKey_equals(&expected[0], &e->key[i]) || WindowKey_equals(&expected[1], &e->key[i]));
		}
		ASSERT_TRUE(hasKey(e, expected[0]));
		ASSERT_TRUE(hasKey(e, expected[1]));
	}
	const struct Popups_Layer* slot = single(e, yIs, 122);
	const struct Popups_Layer* grid = single(e, yIs, 15 * 8 - 8);
	ASSERT_EQ_INT(0, slot->x);
	ASSERT_EQ_INT(BagScreen_WIDTH, grid->x + grid->width);
	t_context("the message stops where the menu starts");
	ASSERT_TRUE(slot->x + slot->width <= grid->x);
}

TEST(thePartysPopupsAreFoundAndPlaced) {
	int checked = 0;
	for (int gi = 0; gi < 2; ++gi) {
		const char* game = games[gi];
		const char* const names[] = { "party_act", "party_item" };
		for (int n = 0; n < 2; ++n) {
			const char* name = names[n];
			struct T_Capture* snap = snapshot(game, name);
			if (!snap) {
				continue;
			}
			const struct Popups_Shown* p = readShown(release(game), snap, &PopupParents_PARTY, 213);
			referenceShown(t_format("PopupRomTest/thePartysPopupsAreFoundAndPlaced/%s/%s", game, name), p);
			// The prompt ("Do what with this PKMN?" / "an item?") in the rebuilt prompt box, the list at the right,
			// cut to its words, clear of the prompt's text.
			const struct Popups_Layer* prompt = single(p, yIs, 136);
			ASSERT_EQ_INT(8, prompt->x);
			const struct Popups_Layer* list = single(p, yIsNot, 136);
			ASSERT_EQ_INT(213, list->x + list->width);
			struct GameWindows* g = t_alloc(sizeof(*g));
			GameWindows_init(g, release(game), &snap->mem);
			const struct GameWindow* window = NULL; /* g.shown.single { PopupParents.PARTY.slots.keys.first().matches(it) } */
			for (int32_t i = 0; i < g->shownSize; ++i) {
				if (WindowKey_matches(&PopupParents_PARTY.slots[0].key, &g->shown[i])) {
					if (window) {
						FAIL("more than one window");
					}
					window = &g->shown[i];
				}
			}
			if (!window) {
				FAIL("no window");
			}
			int32_t used = GameWindows_usedWidth(g, window);
			t_context("%s %s: the prompt's text clear of the list", game, name);
			ASSERT_TRUE(prompt->x + used <= list->x);
			t_context("the prompt whole");
			ASSERT_EQ_INT(used, prompt->width < used ? prompt->width : used);
			t_context(NULL);
			checked++;
		}
	}
	ASSUME(checked > 0, "captures not here");
}

/** Printed (not background) pixels of a window. */
static int32_t printed(const struct GameWindows* g, const struct GameWindow* w) {
	int32_t fill = GameWindows_fill(g, w);
	int32_t n = 0;
	for (int32_t y = 0; y < w->height * 8; ++y) {
		for (int32_t x = 0; x < w->width * 8; ++x) {
			int32_t i = GameWindows_index(g, w, x, y);
			if (i != fill && i != 0) {
				n++;
			}
		}
	}
	return n;
}

/* The cases of the message tests: (game, name, parent). */
struct Case {
	const char* first;
	const char* second;
	const struct PopupParent* third;
};

/**
 * Messages wider than the canvas (the Bag's dialog box, the party's message box) go across it in the game's frame,
 * every printed pixel of the message re-wrapped into it; Emerald's 3-line Bag message goes into the 2-line
 * description box, beside the YES / NO, whole.
 */
TEST(messagesAreReWrappedWhole) {
	int checked = 0;
	const struct Case cases[] = {
		{ "firered", "bag_msg", &PopupParents_FRLG_BAG }, { "firered", "party_msg", &PopupParents_PARTY },
		{ "emerald", "bag_tm_msg", &PopupParents_EMERALD_BAG }, { "emerald", "bag_tm_teach", &PopupParents_EMERALD_BAG },
	};
	for (int c = 0; c < 4; ++c) {
		const char* game = cases[c].first;
		const char* name = cases[c].second;
		const struct PopupParent* parent = cases[c].third;
		struct T_Capture* snap = snapshot(game, name);
		if (!snap) {
			continue;
		}
		struct GameWindows* g = t_alloc(sizeof(*g));
		GameWindows_init(g, release(game), &snap->mem);
		/* g.shown.filter { w -> parent.messages.keys.any { it.matches(w) } }.maxByOrNull { g.printed(it) } ?: error(..) */
		const struct GameWindow* w = NULL;
		int32_t most = 0;
		for (int32_t i = 0; i < g->shownSize; ++i) {
			if (!messageMatches(parent, &g->shown[i])) {
				continue;
			}
			int32_t n = GameWindows_printed(g, &g->shown[i]);
			if (!w || n > most) {
				w = &g->shown[i];
				most = n;
			}
		}
		if (!w) {
			FAIL("%s %s: no message window among the %d shown", game, name, g->shownSize);
		}
		const struct Popups_Shown* shown = readShown(release(game), snap, parent, 213);
		referenceShown(t_format("PopupRomTest/messagesAreReWrappedWhole/%s/%s", game, name), shown);
		const struct Popups_Layer* box = NULL; /* shown.layers.firstOrNull { it.width == 213 } ?: error(..) */
		for (int32_t i = 0; i < shown->layersSize && !box; ++i) {
			if (shown->layers[i].width == 213) {
				box = &shown->layers[i];
			}
		}
		if (!box) {
			FAIL("%s %s: no box among %d layers", game, name, shown->layersSize);
		}
		t_context("%s %s: on the window's rows", game, name);
		ASSERT_EQ_INT(w->top * 8 - 8, box->y);
		// The text: every printed pixel of the window's once (the box's fill and frame aside: count the window's
		// own text colours inside the frame).
		uint32_t fill = GameWindows_color(g, w->palette * 16 + GameWindows_fill(g, w));
		int32_t side = parent->messages[0].value.side * 8;
		int32_t n = 0;
		for (int32_t y = 8; y < box->height - 8; ++y) {
			for (int32_t x = side; x < 213 - side; ++x) {
				uint32_t px = box->pixels[y * 213 + x];
				if (px != 0 && px != fill) {
					n++;
				}
			}
		}
		t_context("%s %s: the whole message", game, name);
		ASSERT_EQ_INT(printed(g, w), n);
		t_context(NULL);
		/* mocks?.let { .. }: the picture drawn (in the reference, see above); its mockup not translated */
		{
			uint32_t* pic = t_alloc(213 * 160 * sizeof(uint32_t));
			Popups_draw(popupsOf(release(game)), shown, pic, 213, 160);
			expect_picture(t_format("PopupRomTest/messagesAreReWrappedWhole/%s/%s.drawn", game, name), pic, 213, 160);
		}
		checked++;
	}
	struct T_Capture* toss = snapshot("emerald", "bag_tossyn");
	if (toss) {
		struct GameWindows* g = t_alloc(sizeof(*g));
		GameWindows_init(g, &WindowRelease_EMERALD, &toss->mem);
		const struct GameWindow* w = NULL; /* g.shown.single { PopupParents.EMERALD_BAG.slots.keys.first().matches(it) } */
		for (int32_t i = 0; i < g->shownSize; ++i) {
			if (WindowKey_matches(&PopupParents_EMERALD_BAG.slots[0].key, &g->shown[i])) {
				if (w) {
					FAIL("more than one window");
				}
				w = &g->shown[i];
			}
		}
		if (!w) {
			FAIL("no window");
		}
		const struct Popups_Shown* shown = referenceShown("PopupRomTest/messagesAreReWrappedWhole/emerald/bag_tossyn",
		                                                  readShown(&WindowRelease_EMERALD, toss, &PopupParents_EMERALD_BAG, 213));
		const struct Popups_Layer* slot = single(shown, yIs, 122);
		t_context("2 lines");
		ASSERT_EQ_INT(32, slot->height);
		int32_t count = 0; /* slot.pixels.count { it != 0 } */
		for (int32_t i = 0; i < slot->width * slot->height; ++i) {
			if (slot->pixels[i] != 0) {
				count++;
			}
		}
		t_context("the whole message");
		ASSERT_EQ_INT(printed(g, w), count);
		t_context(NULL);
		checked++;
	}
	ASSUME(checked > 0, "captures not here");
}

/** A BG's tilemap buffer entry, read as the game has it (for checking what [GameWindows.strip] builds). */
static int32_t GameWindowsTestAccess_entry(const struct T_Capture* snapshot, const struct WindowRelease* release,
                                           int32_t bg, int32_t tx, int32_t ty) {
	const uint8_t* b = snapshot->bytes; /* snapshot.duplicate().order(LITTLE_ENDIAN) */
	int32_t at = Snapshot_ramOffset(release->bgConfigs2 + bg * 16 + 4);
	if (at < 0) {
		FAIL("getInt at -1"); /* Kotlin: throws */
	}
	int64_t map = (int64_t) ((uint32_t) b[at] | (uint32_t) b[at + 1] << 8 | (uint32_t) b[at + 2] << 16 |
	                         (uint32_t) b[at + 3] << 24);
	int32_t e = Snapshot_ramOffset(map + (ty * 32 + tx) * 2);
	if (e < 0) {
		FAIL("getShort at -1"); /* Kotlin: throws */
	}
	return (b[e] | b[e + 1] << 8) & 0xFFFF;
}

/**
 * Emerald's Bag message box (its frame would pass the game's screen: the game draws the right end one tile in) takes
 * its left end turned over as its right end: the game's frames are symmetric (its outer right tile on the screen
 * equals the outer left one turned over); every box closes at the canvas's right edge (frame there, not empty).
 */
TEST(messageBoxesCloseWithTheirOwnFrameTurnedOver) {
	int checked = 0;
	const struct Case cases[] = {
		{ "firered", "bag_msg", &PopupParents_FRLG_BAG }, { "firered", "party_msg", &PopupParents_PARTY },
		{ "emerald", "bag_tm_msg", &PopupParents_EMERALD_BAG }, { "emerald", "bag_tm_teach", &PopupParents_EMERALD_BAG },
		{ "emerald", "party_hp_msg", &PopupParents_PARTY },
	};
	for (int c = 0; c < 5; ++c) {
		const char* game = cases[c].first;
		const char* name = cases[c].second;
		const struct PopupParent* parent = cases[c].third;
		struct T_Capture* snap = snapshot(game, name);
		if (!snap) {
			continue;
		}
		struct GameWindows* g = t_alloc(sizeof(*g));
		GameWindows_init(g, release(game), &snap->mem);
		const struct GameWindow* w = NULL; /* g.shown.firstOrNull { w -> parent.messages.keys.any { it.matches(w) } } */
		for (int32_t i = 0; i < g->shownSize && !w; ++i) {
			if (messageMatches(parent, &g->shown[i])) {
				w = &g->shown[i];
			}
		}
		if (!w) {
			continue;
		}
		int32_t side = parent->messages[0].value.side;
		struct Strip* strip = t_alloc(sizeof(*strip));
		ASSERT_TRUE(GameWindows_strip(g, w, side, strip)); /* !! */
		referenceStrip(t_format("PopupRomTest/messageBoxesCloseWithTheirOwnFrameTurnedOver/%s/%s/strip", game, name),
		               strip);
		if (w->left + w->width + side > 30) {
			for (int32_t r = 0; r < strip->rowsSize; ++r) {
				const struct Strip_Row* row = &strip->rows[r];
				// the game's outer right tile (column 29) is what the turned-over left end puts there
				int32_t ty = w->top - 1 + r;
				uint32_t* argb = t_alloc(64 * sizeof(uint32_t));
				struct Pixels outer =
					GameWindows_tile(g, w->bg, GameWindowsTestAccess_entry(snap, release(game), w->bg, 29, ty), argb);
				referencePixels(
					t_format("PopupRomTest/messageBoxesCloseWithTheirOwnFrameTurnedOver/%s/%s/outer_row%d", game, name, r),
					&outer);
				t_context("%s %s row %d: symmetric", game, name, r);
				ASSERT_TRUE(memcmp(row->right[side - 1], outer.argb, 64 * sizeof(uint32_t)) == 0);
				t_context(NULL);
			}
		}
		const struct Popups_Shown* all = referenceShown(
			t_format("PopupRomTest/messageBoxesCloseWithTheirOwnFrameTurnedOver/%s/%s", game, name),
			readShown(release(game), snap, parent, 213));
		/* all.filter { it.width == 213 && it.y == w.top * 8 - 8 }.singleOrNull() ?: error(..) */
		const struct Popups_Layer* box = NULL;
		int found = 0;
		for (int32_t i = 0; i < all->layersSize; ++i) {
			if (all->layers[i].width == 213 && all->layers[i].y == w->top * 8 - 8) {
				box = &all->layers[i];
				found++;
			}
		}
		if (found != 1) {
			FAIL("%s %s: %d layers, %d of them the box", game, name, all->layersSize, found);
		}
		int32_t lastColumn = 0;
		for (int32_t y = 8; y < box->height - 8; ++y) {
			if (box->pixels[y * 213 + 212] != 0) {
				lastColumn++;
			}
		}
		for (int32_t y = 8; y < box->height - 8; ++y) {
			if (box->pixels[y * 213 + 213 - 8 * side] != 0) {
				lastColumn++;
			}
		}
		t_context("%s %s: frame at the right edge", game, name);
		ASSERT_TRUE(lastColumn > 0);
		t_context(NULL);
		checked++;
	}
	ASSUME(checked > 0, "captures not here");
}

TEST(otherPocketsMenusAreFoundAndPlaced) {
	struct T_Capture* keys = snapshot("firered", "keyitems_ctx");
	struct T_Capture* tm = snapshot("emerald", "tmhm_ctx");
	struct T_Capture* berries = snapshot("emerald", "berries_ctx");
	ASSUME(keys != NULL && tm != NULL && berries != NULL, "captures not here");
	// FireRed key items: USE / REGISTER / CANCEL at the right.
	const struct Popups_Shown* k = readShown(&WindowRelease_FRLG, keys, &PopupParents_FRLG_BAG, BagScreen_WIDTH);
	referenceShown("PopupRomTest/otherPocketsMenusAreFoundAndPlaced/firered/keyitems_ctx", k);
	ASSERT_TRUE(hasKey(k, (struct WindowKey) { 0, 22, 13, 7, 6 }));
	// Emerald TMs: TYPE / POWER / ACCURACY / PP in a box of their own (both windows side by side), the menu over it.
	const struct Popups_Shown* t = readShown(&WindowRelease_EMERALD, tm, &PopupParents_EMERALD_BAG, BagScreen_WIDTH);
	referenceShown("PopupRomTest/otherPocketsMenusAreFoundAndPlaced/emerald/tmhm_ctx", t);
	ASSERT_TRUE(hasKey(t, (struct WindowKey) { 0, 1, 13, 5, 6 }) && hasKey(t, (struct WindowKey) { 0, 7, 13, 4, 6 }));
	ASSERT_TRUE(t->layersSize > 0); /* layers.first(): throws on none */
	const struct Popups_Layer* panel = &t->layers[0];
	ASSERT_EQ_INT(0, panel->x);
	ASSERT_EQ_INT(96, panel->y);
	ASSERT_EQ_INT(72 + 16, panel->width);
	// Emerald berries: CHECK TAG / USE / GIVE / TOSS / CANCEL (2x3) at the right.
	const struct Popups_Shown* b = readShown(&WindowRelease_EMERALD, berries, &PopupParents_EMERALD_BAG, BagScreen_WIDTH);
	referenceShown("PopupRomTest/otherPocketsMenusAreFoundAndPlaced/emerald/berries_ctx", b);
	const struct Popups_Layer* grid = single(b, yIs, 13 * 8 - 8);
	ASSERT_EQ_INT(BagScreen_WIDTH, grid->x + grid->width);
}

TEST(theListsCursorIsGreyUnderAPopup) {
	int checked = 0;
	for (int gi = 0; gi < 2; ++gi) {
		const char* game = games[gi];
		const struct PopupParent* parent = bagParent(game); /* "firered" to FRLG_BAG, "emerald" to EMERALD_BAG */
		struct T_Capture* list = snapshot(game, "bag");
		if (!list) {
			continue;
		}
		struct T_Capture* ctx = snapshot(game, "bag_ctx");
		if (!ctx) {
			continue;
		}
		t_context("%s", game);
		ASSERT_FALSE(BagPanel_greyCursor(release(game), parent, &list->mem));
		ASSERT_TRUE(BagPanel_greyCursor(release(game), parent, &ctx->mem));
		t_context(NULL);
		checked++;
	}
	ASSUME(checked > 0, "captures not here");
}

/* roms: GEN3_ROMS, read through t_rom. */

/* private class Loaded(game, screen, reader). C: with the art the screen draws; one a game, made once for the run. */
struct Loaded {
	const struct Gen3Game* game;
	struct BagArt* art;
	struct BagScreen screen;
	struct BagReader reader;
};

/* loadBag(file, code, revision): C: the ROM by its release ("firered", "emerald": the Kotlin's file). */
static struct Loaded* loadBag(const char* file, const char* code, int32_t revision) {
	static struct Loaded loaded[2];
	static bool made[2];
	int i = strcmp(file, "emerald") == 0 ? 1 : 0;
	if (made[i]) {
		return &loaded[i];
	}
	const struct T_Rom* bytes = t_rom(file);
	if (!bytes) {
		return NULL;
	}
	struct T_Capture* read = t_capture_blank();
	read->mem.rom = bytes->bytes;
	read->mem.romSize = bytes->size;
	struct Loaded* l = &loaded[i];
	l->game = Gen3Game_detect(code, revision);
	ASSERT_NOT_NULL(l->game);
	const struct BagRelease* r = BagRelease_of(l->game->name);
	ASSERT_NOT_NULL(r);
	ASSERT_NOT_NULL(l->game->ui);
	l->art = BagArt_load(r, l->game->ui, &read->mem);
	ASSERT_NOT_NULL(l->art);
	ASSERT_TRUE(BagScreen_init(&l->screen, l->art));
	ASSERT_NOT_NULL(l->game->menus);
	BagReader_init(&l->reader, r, l->game->gMain, l->game->menus->paletteFade);
	made[i] = true;
	return l;
}

/**
 * The Bag under a popup is the game's: the list's rows and the grey cursor match the game's frame (FireRed: the
 * list's left part where the game has it; Emerald: the list 24 pixels left), and the reader calls it a popup.
 */
TEST(theBagUnderAPopupIsTheGames) {
	int checked = 0;
	struct {
		const char* first;
		struct Loaded* second;
		/* third: the rectangle of the check against the game's frame (not translated) */
	} bags[] = {
		{ "firered", loadBag("firered", "BPRE", 1) },
		{ "emerald", loadBag("emerald", "BPEE", 0) },
	};
	for (int b = 0; b < 2; ++b) {
		const char* game = bags[b].first;
		struct Loaded* l = bags[b].second;
		if (!l) {
			continue;
		}
		const char* const names[] = { "bag_ctx", "bag_qty2", "bag_tossyn", "keyitems_ctx", "tmhm_ctx", "berries_ctx" };
		for (int n = 0; n < 6; ++n) {
			const char* name = names[n];
			struct T_Capture* snap = snapshot(game, name);
			if (!snap) {
				continue;
			}
			t_context("%s %s", game, name);
			ASSERT_EQ_INT(BagReader_Phase_POPUP, BagReader_phase(&l->reader, &snap->mem));
			const struct PopupParent* parent = strcmp(game, "emerald") == 0 ? &PopupParents_EMERALD_BAG : &PopupParents_FRLG_BAG;
			struct BagView* v = t_alloc(sizeof(*v));
			ASSERT_TRUE(BagReader_view(&l->reader, &snap->mem, v)); /* !! */
			v->greyCursor = BagPanel_greyCursor(release(game), parent, &snap->mem); /* .copy(greyCursor = ..) */
			ASSERT_TRUE(v->popup);
			const uint32_t* ours = BagScreen_build(&l->screen, v);
			expect_picture(t_format("PopupRomTest/theBagUnderAPopupIsTheGames/%s/%s", game, name), ours, BagScreen_WIDTH,
			               BagScreen_HEIGHT);
			/* val f = frame(game, name), covered, the rows compared with the game's frame and assertEquals(.., 0, bad):
			 * not translated */
			/* if (mocks != null): the picture drawn is in the reference (a reference run sets POPUP_MOCKS): compared always */
			{
				uint32_t* pic = t_alloc(BagScreen_WIDTH * BagScreen_HEIGHT * sizeof(uint32_t));
				memcpy(pic, ours, BagScreen_WIDTH * BagScreen_HEIGHT * sizeof(uint32_t)); /* ours.copyOf() */
				struct Popups* p = popupsOf(release(game));
				Popups_draw(p, readShown(release(game), snap, parent, BagScreen_WIDTH), pic, BagScreen_WIDTH, BagScreen_HEIGHT);
				expect_picture(t_format("PopupRomTest/theBagUnderAPopupIsTheGames/%s/%s.drawn", game, name), pic,
				               BagScreen_WIDTH, BagScreen_HEIGHT);
				/* mock(pic).write(..): not translated */
			}
			t_context(NULL);
			checked++;
		}
	}
	ASSUME(checked > 0, "ROMs or captures not here");
}

/* mock(pic): the POPUP_MOCKS picture, not translated. */
