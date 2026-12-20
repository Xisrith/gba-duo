/* PartyScreen.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/party/PartyScreen.kt (the comments on the
 * type and its public functions are in PartyScreen.h). */
#include "party/PartyScreen.h"

#include "BottomFit.h"
#include "kotlin.h"
#include "popup/GameWindows.h"
#include "popup/PopupParents.h"

#include <stdlib.h>
#include <string.h>

/* ---- the companion's constants (here before their use) ---- */

/** The steadiness key of the menu with nothing over it.
 * C: the String's characters, 4 bytes: a List<WindowKey> key is a whole number of WindowKeys (20 bytes each, 0 for
 * none), so no key of popups is ever these bytes, as no List equals a String. */
static const char MENU[4] = { 'm', 'e', 'n', 'u' };

/** Snapshots this far apart are two visits to the menu. */
#define NEW_SESSION_FRAMES 30

/** A party that keeps failing its checksums is the game's own (a bad egg): drawn after this many snapshots. */
#define TORN_SNAPSHOTS 3

#define WIDTH PartyScreenBuilder_WIDTH
#define HEIGHT PartyScreenBuilder_HEIGHT
#define PIXELS PartyScreen_PIXELS

bool PartyScreen_init(struct PartyScreen* p, const struct Gen3Mem* rom) {
	memset(p, 0, sizeof(*p));
	p->rom = rom;
	p->bitmap = calloc(PIXELS, sizeof(uint32_t));
	Steady_init(&p->steady, 2); /* Steady<Any>(): snapshots' default */
	p->base = calloc(PIXELS, sizeof(uint32_t));
	p->composed = calloc(PIXELS, sizeof(uint32_t));
	p->showing = false;
	p->involved = false;
	p->lastFrame = -1;
	p->shownFade = MenuFade_CLEAR;
	p->hasFillShown = false;
	p->filled = false;
	p->torn = 0;
	p->edge = 0;
	p->hasIdleView = false;
	p->idleTorn = 0;
	GameLoaded_init(&p->loaded);
	p->placeholderShown = false;
	p->scale = 1;
	bool shown0 = Popups_Shown_init(&p->shownStorage[0]);
	bool shown1 = Popups_Shown_init(&p->shownStorage[1]);
	if (!p->bitmap || !p->base || !p->composed || !shown0 || !shown1) {
		if (shown0) {
			Popups_Shown_free(&p->shownStorage[0]);
		}
		if (shown1) {
			Popups_Shown_free(&p->shownStorage[1]);
		}
		free(p->bitmap);
		free(p->base);
		free(p->composed);
		return false;
	}
	return true;
}

/* The C's frees of what readerFor made (the Kotlin's garbage collector). */
static void freeBuilder(struct PartyScreen* p) {
	if (p->builder) {
		PartyScreenBuilder_free(p->builder);
		p->builder = NULL;
	}
}

static void freeArt(struct PartyScreen* p) {
	PartyArt_free(p->art);
	p->art = NULL;
}

static void freePopups(struct PartyScreen* p) {
	if (p->popups) {
		Popups_free(p->popups);
		p->popups = NULL;
	}
}

void PartyScreen_free(struct PartyScreen* p) {
	freeBuilder(p);
	freeArt(p);
	freePopups(p);
	p->reader = NULL;
	Popups_Shown_free(&p->shownStorage[0]);
	Popups_Shown_free(&p->shownStorage[1]);
	free(p->bitmap);
	free(p->base);
	free(p->composed);
	p->bitmap = p->base = p->composed = NULL;
}

static struct PartyReader* readerFor(struct PartyScreen* p, const struct Gen3Battle* battle);
static void draw(void* context, const struct Canvas* c);
static bool renderPlaceholder(struct PartyScreen* p, const struct Gen3Battle* battle, const struct Gen3Mem* buffer,
                              bool redraw, PartyScreen_Paint* paint, void* paintContext);

/* battle.game.menus?.let { MenuFade.of(buffer, it.paletteFade) } ?: MenuFade.CLEAR */
static struct MenuFade fadeOf(const struct Gen3Battle* battle, const struct Gen3Mem* buffer) {
	const struct Gen3Menus* menus = battle->game->menus;
	return menus ? MenuFade_of(buffer, menus->paletteFade, false) : MenuFade_CLEAR;
}

/* over != shownPopups (Shown? against Shown?) */
static bool shownDiffers(const struct Popups_Shown* a, const struct Popups_Shown* b) {
	if (!a || !b) {
		return a != b;
	}
	return a != b && !Popups_Shown_equals(a, b);
}

/* view != shown (PartyView against PartyView?) */
static bool viewDiffers(const struct PartyView* view, bool hasShown, const struct PartyView* shown) {
	return !hasShown || (view != shown && !PartyView_equals(view, shown));
}

/* render's FILL lambda { c -> c.drawColor(if (fade.white) Color.WHITE else Color.BLACK, PorterDuff.Mode.SRC) }: its
 * capture (the colour). */
static void fillBlock(void* context, const struct Canvas* c) {
	const uint32_t* color = context;
	Canvas_drawColor(c, *color); /* SRC: the colour in place of every pixel */
}

bool PartyScreen_render(struct PartyScreen* p, const struct Gen3Battle* battle, const struct Gen3Mem* buffer, bool redraw,
                        PartyScreen_Paint* paint, void* paintContext) {
	struct PartyReader* reader = readerFor(p, battle);
	if (!reader) {
		return false;
	}
	p->hasIdleView = false; // whatever the mirror session draws, the idle party (or the placeholder) is drawn afresh after it
	p->placeholderShown = false;
	if (!buffer) {
		if (p->showing && redraw) {
			paint(paintContext, draw, p);
		}
		return p->showing;
	}
	// A new mirror session (the menu was closed for a while): nothing of the last one stays.
	int64_t frame = PartyReader_frame(reader, buffer);
	if (p->lastFrame >= 0 && (frame - p->lastFrame > NEW_SESSION_FRAMES || frame < p->lastFrame)) {
		p->showing = false;
		p->hasShown = false;
		p->shownPopups = NULL;
		Steady_reset(&p->steady);
		p->involved = false;
		p->torn = 0;
	}
	p->lastFrame = frame;
	enum PartyMode mode = PartyReader_mode(reader, buffer);
	struct PartyScene scene = PartyReader_scene(reader, buffer);
	if (mode != PartyMode_NONE || scene.inMenu) {
		p->involved = true;
	}
	struct MenuFade fade = fadeOf(battle, buffer);
	switch (PartyPolicy_decide(mode, scene, p->showing, p->involved, fade.level)) {
	case PartyAction_DRAW: {
		p->filled = false;
		// The party as the game has it now; while it closes, as it was last (the game no longer redraws it).
		bool live = mode == PartyMode_SHOW || mode == PartyMode_POPUP;
		// Over it the game's popups; a popup opening or closing shows once steady (what shows stays meanwhile).
		struct Popups_Shown* pops = NULL;
		if (mode == PartyMode_POPUP && p->popups) {
			/* C: into the storage that is not shownPopups (the Kotlin's new Shown) */
			pops = p->shownPopups == &p->shownStorage[0] ? &p->shownStorage[1] : &p->shownStorage[0];
			Popups_read(p->popups, buffer, &PopupParents_PARTY, WIDTH, pops);
		}
		if (live) {
			bool steady = pops ? Steady_step(&p->steady, pops->key, pops->keySize * (int32_t) sizeof(struct WindowKey))
			                   : Steady_step(&p->steady, MENU, (int32_t) sizeof(MENU));
			if (!steady) {
				return p->showing;
			}
		}
		const struct PartyView* view = NULL;
		if (live) {
			if (PartyReader_read(reader, buffer, p->torn >= TORN_SNAPSHOTS, mode == PartyMode_POPUP, &p->view)) {
				view = &p->view;
			}
		} else if (p->hasShown) {
			view = &p->shown;
		}
		if (live) {
			p->torn = !view ? kt_inc(p->torn) : 0;
		}
		if (!view) { // a torn read: what shows stays
			if (!p->hasShown) {
				return p->showing;
			}
			view = &p->shown;
		}
		struct Popups_Shown* over = live ? pops : p->shownPopups;
		bool viewChanged = viewDiffers(view, p->hasShown, &p->shown);
		bool overChanged = shownDiffers(over, p->shownPopups);
		if (viewChanged || overChanged || !MenuFade_equals(&fade, &p->shownFade) || redraw || !p->showing) {
			struct PartyScreenBuilder* b = p->builder;
			if (!b) {
				return false;
			}
			if (viewChanged || !p->showing) {
				memcpy(p->base, PartyScreenBuilder_build(b, view), PIXELS * sizeof(uint32_t));
				p->edge = b->pixels[0];
			}
			if (viewChanged || overChanged || !p->showing) {
				memcpy(p->composed, p->base, PIXELS * sizeof(uint32_t));
				if (over && p->popups) {
					Popups_draw(p->popups, over, p->composed, WIDTH, HEIGHT);
				}
				memcpy(p->bitmap, p->composed, PIXELS * sizeof(uint32_t)); /* bitmap.setPixels(composed, ..) */
			}
			p->shownFade = fade;
			paint(paintContext, draw, p);
			if (view != &p->shown) {
				p->shown = *view;
			}
			p->hasShown = true;
			p->shownPopups = over;
		}
		p->showing = true;
		return true;
	}
	case PartyAction_FILL: {
		Steady_reset(&p->steady);
		p->shownPopups = NULL;
		if (!p->filled || !p->hasFillShown || !MenuFade_equals(&p->fillShown, &fade) || redraw) {
			p->fillShown = fade;
			p->hasFillShown = true;
			uint32_t color = fade.white ? 0xFFFFFFFFu : 0xFF000000u; /* Color.WHITE, Color.BLACK */
			paint(paintContext, fillBlock, &color);
		}
		p->filled = true;
		p->showing = false;
		p->hasShown = false;
		return true;
	}
	case PartyAction_MIRROR:
		p->filled = false;
		p->showing = false;
		p->hasShown = false;
		p->shownPopups = NULL;
		Steady_reset(&p->steady);
		return false;
	}
	return false;
}

void PartyScreen_idleHidden(struct PartyScreen* p) {
	p->hasIdleView = false;
	p->placeholderShown = false;
}

bool PartyScreen_renderIdle(struct PartyScreen* p, const struct Gen3Battle* battle, const struct Gen3Mem* buffer,
                            bool redraw, PartyScreen_Paint* paint, void* paintContext) {
	struct PartyReader* reader = readerFor(p, battle);
	if (!reader) {
		return false;
	}
	if (!buffer) {
		bool any = p->hasIdleView || p->placeholderShown;
		if (any && redraw) {
			paint(paintContext, draw, p);
		}
		return any;
	}
	GameLoaded_step(&p->loaded, PartyReader_stage(reader, buffer));
	// A battle setting up or ending (in a battle, not on its scene): what shows stays, this picture or the battle
	// UI as it faded out (the game's screen is black meanwhile, its palettes not always).
	if (PartyReader_inBattle(reader, buffer)) {
		if ((p->hasIdleView || p->placeholderShown) && redraw) {
			paint(paintContext, draw, p);
		}
		return true;
	}
	// Before the game proper (boot, intro, title, its menus; after a soft reset) or before the first Pokémon.
	if (!p->loaded.loaded || !PartyReader_idle(reader, buffer)) {
		return renderPlaceholder(p, battle, buffer, redraw, paint, paintContext);
	}
	p->placeholderShown = false;
	const struct PartyView* view = NULL;
	if (PartyReader_readIdle(reader, buffer, p->idleTorn >= TORN_SNAPSHOTS, &p->view)) {
		view = &p->view;
	}
	p->idleTorn = !view ? kt_inc(p->idleTorn) : 0;
	if (!view) { // caught mid-copy: what shows stays
		if (!p->hasIdleView) {
			return false;
		}
		view = &p->idleView;
	}
	struct MenuFade fade = fadeOf(battle, buffer);
	bool fresh = viewDiffers(view, p->hasIdleView, &p->idleView);
	if (fresh || !MenuFade_equals(&fade, &p->shownFade) || redraw) {
		struct PartyScreenBuilder* b = p->builder;
		if (!b) {
			return false;
		}
		if (fresh) {
			memcpy(p->bitmap, PartyScreenBuilder_build(b, view), PIXELS * sizeof(uint32_t)); /* bitmap.setPixels(..) */
			p->edge = b->pixels[0];
		}
		p->shownFade = fade;
		paint(paintContext, draw, p);
		if (view != &p->idleView) {
			p->idleView = *view;
		}
		p->hasIdleView = true;
	}
	// The picture is the idle party's now: the menu's next one is drawn afresh.
	p->hasShown = false;
	p->showing = false;
	return true;
}

/**
 * The placeholder (option B: the party menu's background with its closed Poké Ball in the middle), faded as the
 * game's screen is: the bottom screen is in use, with nothing to show yet. Built once; drawn again only when the
 * game's fade changes (or [redraw]).
 */
static bool renderPlaceholder(struct PartyScreen* p, const struct Gen3Battle* battle, const struct Gen3Mem* buffer,
                              bool redraw, PartyScreen_Paint* paint, void* paintContext) {
	struct PartyScreenBuilder* b = p->builder;
	if (!b) {
		return false;
	}
	struct MenuFade game = fadeOf(battle, buffer);
	// The intro's flashes to white are its scenes' own: before the game proper only the fades to black.
	struct MenuFade fade = game.white && !p->loaded.loaded ? MenuFade_CLEAR : game;
	if (!p->placeholderShown || !MenuFade_equals(&fade, &p->shownFade) || redraw) {
		if (!p->placeholderShown) {
			memcpy(p->bitmap, PartyScreenBuilder_placeholder(b, true), PIXELS * sizeof(uint32_t)); /* setPixels(..) */
			p->edge = b->pixels[0];
		}
		p->shownFade = fade;
		paint(paintContext, draw, p);
	}
	p->placeholderShown = true;
	p->hasIdleView = false;
	p->hasShown = false;
	p->showing = false;
	return true;
}

/**
 * The picture at [scale], centred ([BottomFit]), the rest in its edge colour, faded as the game's screen is.
 * C: the block render and renderIdle give paint (::draw), the screen its context. The picture is copied unscaled
 * where BottomFit places it (in game pixels, scale 1, that is Android's copy exactly); where BottomFit shrinks it (a
 * canvas smaller than 213 x 160) its top-left part as large as the place.
 */
static void draw(void* context, const struct Canvas* c) {
	struct PartyScreen* p = context;
	Canvas_drawColor(c, p->edge); /* c.drawColor(edge, PorterDuff.Mode.SRC) */
	struct Placement at = BottomFit_place(WIDTH, HEIGHT, c->width, c->height, p->scale);
	/* dst.set(at.left, at.top, at.right, at.bottom); c.drawBitmap(bitmap, src, dst, pixels) */
	int32_t w = Placement_width(&at) < WIDTH ? Placement_width(&at) : WIDTH;
	int32_t h = Placement_height(&at) < HEIGHT ? Placement_height(&at) : HEIGHT;
	Canvas_drawBitmap(c, p->bitmap, WIDTH, HEIGHT, 0, 0, w, h, at.left, at.top);
	MenuFade_paint(&p->shownFade, c);
}

static struct PartyReader* readerFor(struct PartyScreen* p, const struct Gen3Battle* battle) {
	if (p->artFor != battle) {
		p->artFor = battle;
		freeBuilder(p); /* C: the builder draws from the art: freed first */
		freeArt(p);
		p->reader = NULL;
		p->showing = false;
		p->hasShown = false;
		const struct PartyRelease* release = PartyRelease_of(battle->game->name);
		if (!release) {
			return NULL;
		}
		const struct Gen3UiAddresses* ui = battle->game->ui;
		if (!ui) {
			return NULL;
		}
		const struct Gen3Assets* assets = battle->assets;
		if (!assets) {
			return NULL;
		}
		p->art = PartyArt_load(release, ui, assets, p->rom); /* { a, n -> Gen3Native.romBytes(a, n) } */
		struct PartyArt* a = p->art;
		if (!a) {
			return NULL;
		}
		PartyReader_init(&p->readerStorage, release, a, battle->game, ui->saveBlock2Ptr);
		p->reader = &p->readerStorage;
		/* builder = PartyScreenBuilder(a): C: NULL when its buffers cannot be allocated */
		p->builder = PartyScreenBuilder_init(&p->builderStorage, a) ? &p->builderStorage : NULL;
		/* popups = WindowRelease.of(battle.game.name)?.let { Popups(it) } */
		freePopups(p);
		const struct WindowRelease* windows = WindowRelease_of(battle->game->name);
		if (windows && Popups_init(&p->popupsStorage, windows)) {
			p->popups = &p->popupsStorage;
		}
	}
	return p->reader;
}

void PartyScreen_prepare(struct PartyScreen* p, const struct Gen3Battle* battle) {
	readerFor(p, battle);
}

void PartyScreen_restart(struct PartyScreen* p) {
	memset(p->bitmap, 0, PIXELS * sizeof(uint32_t));
	memset(p->base, 0, PIXELS * sizeof(uint32_t));
	memset(p->composed, 0, PIXELS * sizeof(uint32_t));
	p->hasShown = false;
	p->shownPopups = NULL;
	Steady_init(&p->steady, 2);
	p->showing = false;
	p->involved = false;
	p->lastFrame = -1;
	p->shownFade = MenuFade_CLEAR;
	p->hasFillShown = false;
	p->filled = false;
	p->torn = 0;
	p->edge = 0;
	p->hasIdleView = false;
	p->idleTorn = 0;
	GameLoaded_init(&p->loaded);
	p->placeholderShown = false;
	p->scale = 1;
}
