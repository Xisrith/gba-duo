/* BagPanel.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/bag/BagPanel.kt (the comments on the types
 * and public functions are in BagPanel.h). */
#include "bag/BagPanel.h"

#include "BottomFit.h"
#include "Canvas.h"
#include "MenuFade.h"
#include "kotlin.h"

#include <stdlib.h>
#include <string.h>

/* ---- the companion's private constants (here before their use) ---- */

/** The steadiness key of the list with nothing over it.
 * C: the String's characters, 4 bytes: a List<WindowKey> key is a whole number of WindowKeys (20 bytes each, 0 for
 * none), so no key of popups is ever these bytes, as no List equals a String. */
static const char LIST[4] = { 'l', 'i', 's', 't' };

/** How long the frames between the list and a popup keep what shows (then the mirror: something unknown). */
#define BETWEEN_SNAPSHOTS 30

/** gPaletteFade's active bit (the u32 at +4). */
#define FADE_ACTIVE 0x80000000LL

/** The list window's columns left of its text: the cursor's (FR / LG text from 9, Emerald from 8). */
#define CURSOR_COLUMNS 8

#define WIDTH BagScreen_WIDTH
#define HEIGHT BagScreen_HEIGHT
#define PIXELS BagPanel_PIXELS

/* The C's frees of a Loaded (the Kotlin's garbage collector). */
static void freeLoaded(struct BagPanel_Loaded* l) {
	if (l->hasScreen) {
		BagScreen_free(&l->screen);
	}
	if (l->hasPopups) {
		Popups_free(&l->popups);
	}
	BagArt_free(l->art);
	memset(l, 0, sizeof(*l));
}

bool BagPanel_init(struct BagPanel* p, const struct Gen3Mem* rom) {
	memset(p, 0, sizeof(*p));
	p->rom = rom;
	Steady_init(&p->steady, 2);
	BagShowing_init(&p->decision);
	p->bitmap = calloc(PIXELS, sizeof(uint32_t));
	p->base = calloc(PIXELS, sizeof(uint32_t));
	p->built = calloc(PIXELS, sizeof(uint32_t));
	p->faded = calloc(PIXELS, sizeof(uint32_t));
	bool shown0 = Popups_Shown_init(&p->shownStorage[0]);
	bool shown1 = Popups_Shown_init(&p->shownStorage[1]);
	p->shownAmount = -1;
	if (!p->bitmap || !p->base || !p->built || !p->faded || !shown0 || !shown1) {
		if (shown0) {
			Popups_Shown_free(&p->shownStorage[0]);
		}
		if (shown1) {
			Popups_Shown_free(&p->shownStorage[1]);
		}
		free(p->bitmap);
		free(p->base);
		free(p->built);
		free(p->faded);
		return false;
	}
	return true;
}

void BagPanel_free(struct BagPanel* p) {
	freeLoaded(&p->loaded);
	Popups_Shown_free(&p->shownStorage[0]);
	Popups_Shown_free(&p->shownStorage[1]);
	free(p->bitmap);
	free(p->base);
	free(p->built);
	free(p->faded);
	p->bitmap = p->base = p->built = p->faded = NULL;
}

void BagPanel_reset(struct BagPanel* p) {
	BagShowing_reset(&p->decision);
	p->hasShownView = false;
	p->shownPopups = NULL;
	Steady_reset(&p->steady);
	p->shownAmount = -1;
}

static bool take(struct BagPanel* p, const struct Gen3Battle* battle);

/* shown != shownPopups (Shown? against Shown?) */
static bool shownDiffers(const struct Popups_Shown* a, const struct Popups_Shown* b) {
	if (!a || !b) {
		return a != b;
	}
	return !Popups_Shown_equals(a, b);
}

bool BagPanel_update(struct BagPanel* p, const struct Gen3Battle* battle, const struct Gen3Mem* snapshot) {
	if (p->forBattle != battle && !take(p, battle)) {
		return false;
	}
	struct BagReader* reader = p->reader;
	if (!reader) {
		return false;
	}
	if (!snapshot) {
		return p->decision.showing;
	}
	enum BagReader_Phase phase = BagReader_phase(reader, snapshot);
	// Over the list: the game's popups, drawn from its own windows. None left while the game fades out (an item
	// used: on to the party, the TM Case…): the list as it stays, faded with the game. Else the mirror.
	struct Popups_Shown* shown = NULL;
	if (phase == BagReader_Phase_POPUP) {
		if (p->popups && p->parent) {
			/* C: into the storage that is not shownPopups (the Kotlin's new Shown) */
			shown = p->shownPopups == &p->shownStorage[0] ? &p->shownStorage[1] : &p->shownStorage[0];
			Popups_read(p->popups, snapshot, p->parent, WIDTH, shown);
		}
		int64_t fade4 = BagReader_fade(reader, snapshot);
		bool fading = (fade4 & FADE_ACTIVE) != 0 || MenuFade_amount(fade4) > 0;
		// The frames between the list and a popup (the game switching its tasks, nothing up yet): what shows stays,
		// for a while.
		p->between = shown && Popups_Shown_isEmpty(shown) && !fading ? kt_inc(p->between) : 0;
		if (p->between >= 1 && p->between <= BETWEEN_SNAPSHOTS && p->decision.showing) {
			return true;
		}
		if (!shown || (Popups_Shown_isEmpty(shown) && !fading)) {
			phase = BagReader_Phase_OTHER;
		}
	} else {
		p->between = 0;
	}
	if (phase == BagReader_Phase_LIST || phase == BagReader_Phase_POPUP) {
		bool steady = shown ? Steady_step(&p->steady, shown->key, shown->keySize * (int32_t) sizeof(struct WindowKey))
		                    : Steady_step(&p->steady, LIST, (int32_t) sizeof(LIST));
		if (!steady) {
			return p->decision.showing; // opening or closing: what shows stays a snapshot
		}
	} else {
		Steady_reset(&p->steady);
	}
	bool hasView = false;
	struct BagView* view = &p->view;
	if (phase == BagReader_Phase_LIST || phase == BagReader_Phase_POPUP) {
		if (!BagReader_view(reader, snapshot, view)) {
			return p->decision.showing;
		}
		const struct WindowRelease* release = p->windows;
		const struct PopupParent* parent = p->parent;
		if (view->popup && release && parent) {
			view->greyCursor = BagPanel_greyCursor(release, parent, snapshot);
		}
		hasView = true;
	}
	bool onBag = BagReader_onBagScreen(reader, snapshot);
	if (BagShowing_step(&p->decision, phase, onBag, Gen3Battle_mirrorPadding(battle, snapshot) >= 0)) {
		p->dirty = true; // back from the mirror (the item menu closed): drawn again even if the list is as it was
		p->shownAmount = -1;
	}
	bool viewChanged = hasView && (!p->hasShownView || !BagView_equals(view, &p->shownView));
	if (hasView && (viewChanged || shownDiffers(shown, p->shownPopups))) {
		if (viewChanged && p->screen) {
			memcpy(p->built, BagScreen_build(p->screen, view), PIXELS * sizeof(uint32_t));
		}
		memcpy(p->base, p->built, PIXELS * sizeof(uint32_t));
		if (shown && p->popups) {
			Popups_draw(p->popups, shown, p->base, WIDTH, HEIGHT);
		}
		p->shownView = *view;
		p->hasShownView = true;
		p->shownPopups = shown;
		p->shownAmount = -1;
	}
	int64_t fade4 = BagReader_fade(reader, snapshot);
	int32_t amount = MenuFade_amount(fade4);
	int32_t color = MenuFade_color(fade4);
	if (amount > 0) {
		p->lastColor = color;
	}
	if (!onBag) {
		amount = 16;
		color = p->lastColor;
	}
	if (p->decision.showing && p->hasShownView && (amount != p->shownAmount || color != p->shownColor)) {
		/* if (shownAmount == -1 || amount == 0): the game's frame counter logged (android.util.Log.d "drawn: game
		 * frame .., fade .."), for timing the Bag against the game: left out (the core has no log for it yet) */
		MenuFade_apply(p->base, PIXELS, amount, color, p->faded);
		memcpy(p->bitmap, p->faded, PIXELS * sizeof(uint32_t)); /* bitmap.setPixels(faded, ..) */
		p->shownAmount = amount;
		p->shownColor = color;
		p->dirty = true;
	}
	return p->decision.showing;
}

/* drawTo's lambda { draw(it, width, height, scale) }: its captures */
struct DrawContext {
	struct BagPanel* p;
	int32_t width;
	int32_t height;
	int32_t scale;
};

static void draw(struct BagPanel* p, const struct Canvas* c, int32_t width, int32_t height, int32_t scale);

static void drawBlock(void* context, const struct Canvas* canvas) {
	struct DrawContext* d = context;
	draw(d->p, canvas, d->width, d->height, d->scale);
}

void BagPanel_drawTo(struct BagPanel* p, const struct BottomTarget* target, int32_t width, int32_t height, int32_t scale) {
	struct DrawContext d = { p, width, height, scale };
	if (target->draw(target->self, drawBlock, &d)) {
		p->dirty = false;
	}
}

static void blit(struct BagPanel* p, const struct Canvas* c, int32_t sl, int32_t st, int32_t sr, int32_t sb, int32_t dl,
                 int32_t dt, int32_t dr, int32_t db);

static void draw(struct BagPanel* p, const struct Canvas* c, int32_t width, int32_t height, int32_t scale) {
	struct Placement at = BottomFit_place(WIDTH, HEIGHT, width, height, scale);
	Canvas_drawColor(c, 0xFF000000u); /* android.graphics.Color.BLACK */
	// The spare columns either side take the picture's own edge columns.
	blit(p, c, 0, 0, 1, HEIGHT, 0, at.top, at.left, at.bottom);
	blit(p, c, WIDTH - 1, 0, WIDTH, HEIGHT, at.right, at.top, width, at.bottom);
	blit(p, c, 0, 0, WIDTH, HEIGHT, at.left, at.top, at.right, at.bottom);
}

/* C: Android scales src onto dst. In game pixels (scale 1) dst is src's size, or, for the spare columns, src's one
 * column across dst's width: src copied unscaled again and again across dst (cut at dst's right and bottom edges) is
 * both. Where BottomFit shrinks the picture (a canvas smaller than it) this copies its top-left part instead. */
static void blit(struct BagPanel* p, const struct Canvas* c, int32_t sl, int32_t st, int32_t sr, int32_t sb, int32_t dl,
                 int32_t dt, int32_t dr, int32_t db) {
	if (dr <= dl || db <= dt) {
		return;
	}
	int32_t sw = sr - sl;
	int32_t sh = sb - st;
	if (sw <= 0 || sh <= 0) {
		return;
	}
	for (int32_t y = dt; y < db; y += sh) {
		for (int32_t x = dl; x < dr; x += sw) {
			int32_t w = dr - x < sw ? dr - x : sw;
			int32_t h = db - y < sh ? db - y : sh;
			Canvas_drawBitmap(c, p->bitmap, WIDTH, HEIGHT, sl, st, sl + w, st + h, x, y);
		}
	}
}

void BagPanel_prepare(struct BagPanel* p, const struct Gen3Battle* battle) {
	if (p->loadingFor == battle) {
		return;
	}
	p->loadingFor = battle;
	/* Thread({ .. }, "gen3-bag-art").start(): C: at once (BagPanel.h) */
	if (p->hasLoaded && p->forBattle == p->loaded.battle) {
		/* C: the Loaded take took points into it: forget it before it goes */
		p->forBattle = NULL;
		p->reader = NULL;
		p->screen = NULL;
		p->popups = NULL;
	}
	freeLoaded(&p->loaded);
	p->hasLoaded = false;
	const struct Gen3Game* game = battle->game;
	const struct BagRelease* release = BagRelease_of(game->name);
	const struct Gen3UiAddresses* ui = game->ui;
	struct BagArt* art = release && ui ? BagArt_load(release, ui, p->rom) : NULL;
	struct BagPanel_Loaded* l = &p->loaded;
	l->battle = battle;
	if (art && release) {
		l->art = art;
		// One picture built here, so the first real one (on the render thread) is as quick as the rest.
		if (BagScreen_init(&l->screen, art)) {
			l->hasScreen = true;
			struct BagView first;
			BagView_init(&first, 0, 0, 0, 0, false, 0);
			BagScreen_build(&l->screen, &first);
		}
		BagReader_init(&l->reader, release, game->gMain, game->menus ? game->menus->paletteFade : 0);
		l->hasReader = true;
	} /* else Loaded(battle, null, null) */
	/* C: the Popups take makes (BagPanel_Loaded) */
	const struct WindowRelease* windows = WindowRelease_of(game->name);
	if (windows) {
		l->hasPopups = Popups_init(&l->popups, windows);
	}
	p->hasLoaded = true;
}

/** Takes the art loaded for [battle]; null while it is still loading (the mirror meanwhile). C: false for null. */
static bool take(struct BagPanel* p, const struct Gen3Battle* battle) {
	BagPanel_prepare(p, battle);
	if (!p->hasLoaded || p->loaded.battle != battle) {
		return false;
	}
	struct BagPanel_Loaded* l = &p->loaded;
	p->forBattle = battle;
	p->reader = l->hasReader ? &l->reader : NULL;
	p->screen = l->hasScreen ? &l->screen : NULL;
	p->windows = WindowRelease_of(battle->game->name);
	p->popups = p->windows && l->hasPopups ? &l->popups : NULL;
	const struct BagRelease* release = BagRelease_of(battle->game->name);
	if (!release) {
		p->parent = NULL;
	} else if (release->kind == BagRelease_Kind_FRLG) {
		p->parent = &PopupParents_FRLG_BAG;
	} else {
		p->parent = &PopupParents_EMERALD_BAG;
	}
	BagPanel_reset(p);
	return true;
}

void BagPanel_restart(struct BagPanel* p) {
	p->forBattle = NULL;
	p->reader = NULL;
	p->screen = NULL;
	p->hasShownView = false;
	p->popups = NULL;
	p->windows = NULL;
	p->parent = NULL;
	p->shownPopups = NULL;
	p->between = 0;
	Steady_init(&p->steady, 2);
	memset(p->bitmap, 0, PIXELS * sizeof(uint32_t));
	BagShowing_init(&p->decision);
	p->dirty = false;
	memset(p->base, 0, PIXELS * sizeof(uint32_t));
	memset(p->built, 0, PIXELS * sizeof(uint32_t));
	memset(p->faded, 0, PIXELS * sizeof(uint32_t));
	p->shownAmount = -1;
	p->shownColor = 0;
	p->lastColor = 0;
}

bool BagPanel_greyCursor(const struct WindowRelease* release, const struct PopupParent* parent,
                         const struct Gen3Mem* snapshot) {
	struct GameWindows g;
	GameWindows_init(&g, release, snapshot);
	const struct GameWindow* list = NULL; /* g.all.firstOrNull { parent.own.first().matches(it) } ?: return false */
	for (int32_t i = 0; i < g.allSize && !list; ++i) {
		if (WindowKey_matches(&parent->own[0], &g.all[i])) {
			list = &g.all[i];
		}
	}
	if (!list) {
		return false;
	}
	int32_t count[16] = { 0 };
	for (int32_t y = 0; y < list->height * 8; ++y) {
		for (int32_t x = 0; x < CURSOR_COLUMNS; ++x) {
			count[GameWindows_index(&g, list, x, y) & 15]++; /* an index is 0..15 */
		}
	}
	return parent == &PopupParents_EMERALD_BAG ? count[6] > 0 : count[3] > count[2];
}
