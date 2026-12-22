/* PartyScreen.c: live overworld party HUD and placeholder screen (see PartyScreen.h). */
#include "party/PartyScreen.h"

#include "BottomFit.h"
#include "kotlin.h"

#include <stdlib.h>
#include <string.h>

/** A party that keeps failing its checksums is the game's own (a bad egg): drawn after this many snapshots. */
#define TORN_SNAPSHOTS 3

#define WIDTH PartyScreenBuilder_WIDTH
#define HEIGHT PartyScreenBuilder_HEIGHT
#define PIXELS PartyScreen_PIXELS

bool PartyScreen_init(struct PartyScreen* p, const struct Gen3Mem* rom) {
	memset(p, 0, sizeof(*p));
	p->rom = rom;
	p->bitmap = calloc(PIXELS, sizeof(uint32_t));
	p->shownFade = MenuFade_CLEAR;
	p->edge = 0;
	p->hasIdleView = false;
	p->idleTorn = 0;
	GameLoaded_init(&p->loaded);
	p->placeholderShown = false;
	p->scale = 1;
	p->layoutWidth = WIDTH;
	p->layoutHeight = HEIGHT;
	if (!p->bitmap) {
		return false;
	}
	return true;
}

void PartyScreen_resize(struct PartyScreen* p, int32_t widthPx, int32_t heightPx, int32_t scale) {
	p->scale = scale;
	bool wide = widthPx >= PartyScreenBuilder_WIDE_WIDTH && heightPx >= PartyScreenBuilder_WIDE_HEIGHT;
	int32_t w = wide ? PartyScreenBuilder_WIDE_WIDTH : WIDTH;
	int32_t h = wide ? PartyScreenBuilder_WIDE_HEIGHT : HEIGHT;
	if (w != p->layoutWidth || h != p->layoutHeight) {
		p->layoutWidth = w;
		p->layoutHeight = h;
		if (p->builder) {
			PartyScreenBuilder_setSize(p->builder, w, h);
		}
		p->hasIdleView = false;
		p->placeholderShown = false;
	}
}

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

void PartyScreen_free(struct PartyScreen* p) {
	freeBuilder(p);
	freeArt(p);
	p->reader = NULL;
	free(p->bitmap);
	p->bitmap = NULL;
}

static struct PartyReader* readerFor(struct PartyScreen* p, const struct Gen3Battle* battle);
static void draw(void* context, const struct Canvas* c);
static bool renderPlaceholder(struct PartyScreen* p, const struct Gen3Battle* battle, const struct Gen3Mem* buffer,
                              int32_t minDim, bool redraw, PartyScreen_Paint* paint, void* paintContext);

static struct MenuFade fadeOf(const struct Gen3Battle* battle, const struct Gen3Mem* buffer) {
	const struct Gen3Menus* menus = battle->game->menus;
	return menus ? MenuFade_of(buffer, menus->paletteFade, false) : MenuFade_CLEAR;
}

static struct MenuFade applyDim(struct MenuFade fade, int32_t minDim) {
	if (minDim > 0 && !fade.white && fade.level < minDim) {
		fade.level = minDim;
	}
	return fade;
}

static bool viewDiffers(const struct PartyView* view, bool hasShown, const struct PartyView* shown) {
	return !hasShown || (view != shown && !PartyView_equals(view, shown));
}

void PartyScreen_idleHidden(struct PartyScreen* p) {
	p->hasIdleView = false;
	p->placeholderShown = false;
}

bool PartyScreen_renderIdle(struct PartyScreen* p, const struct Gen3Battle* battle, const struct Gen3Mem* buffer,
                            int32_t minDim, bool redraw, PartyScreen_Paint* paint, void* paintContext) {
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
		return renderPlaceholder(p, battle, buffer, minDim, redraw, paint, paintContext);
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
	struct MenuFade fade = applyDim(fadeOf(battle, buffer), minDim);
	bool fresh = viewDiffers(view, p->hasIdleView, &p->idleView);
	if (fresh || !MenuFade_equals(&fade, &p->shownFade) || redraw) {
		struct PartyScreenBuilder* b = p->builder;
		if (!b) {
			return false;
		}
		if (fresh) {
			size_t count = (size_t) (b->width * b->height);
			memcpy(p->bitmap, PartyScreenBuilder_build(b, view), count * sizeof(uint32_t));
			p->edge = b->pixels[0];
		}
		p->shownFade = fade;
		paint(paintContext, draw, p);
		if (view != &p->idleView) {
			p->idleView = *view;
		}
		p->hasIdleView = true;
	}
	return true;
}

static bool renderPlaceholder(struct PartyScreen* p, const struct Gen3Battle* battle, const struct Gen3Mem* buffer,
                              int32_t minDim, bool redraw, PartyScreen_Paint* paint, void* paintContext) {
	struct PartyScreenBuilder* b = p->builder;
	if (!b) {
		return false;
	}
	struct MenuFade game = fadeOf(battle, buffer);
	// The intro's flashes to white are its scenes' own: before the game proper only the fades to black.
	struct MenuFade fade = applyDim(game.white && !p->loaded.loaded ? MenuFade_CLEAR : game, minDim);
	if (!p->placeholderShown || !MenuFade_equals(&fade, &p->shownFade) || redraw) {
		if (!p->placeholderShown) {
			size_t count = (size_t) (b->width * b->height);
			memcpy(p->bitmap, PartyScreenBuilder_placeholder(b, true), count * sizeof(uint32_t));
			p->edge = b->pixels[0];
		}
		p->shownFade = fade;
		paint(paintContext, draw, p);
	}
	p->placeholderShown = true;
	p->hasIdleView = false;
	return true;
}

static void draw(void* context, const struct Canvas* c) {
	struct PartyScreen* p = context;
	int32_t bw = p->layoutWidth;
	int32_t bh = p->layoutHeight;
	Canvas_drawColor(c, p->edge);
	struct Placement at = BottomFit_place(bw, bh, c->width, c->height, p->scale);
	int32_t w = Placement_width(&at) < bw ? Placement_width(&at) : bw;
	int32_t h = Placement_height(&at) < bh ? Placement_height(&at) : bh;
	Canvas_drawBitmap(c, p->bitmap, bw, bh, 0, 0, w, h, at.left, at.top);
	MenuFade_paint(&p->shownFade, c);
}

static struct PartyReader* readerFor(struct PartyScreen* p, const struct Gen3Battle* battle) {
	if (p->artFor != battle) {
		p->artFor = battle;
		freeBuilder(p);
		freeArt(p);
		p->reader = NULL;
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
		p->art = PartyArt_load(release, ui, assets, p->rom);
		struct PartyArt* a = p->art;
		if (!a) {
			return NULL;
		}
		PartyReader_init(&p->readerStorage, release, a, battle->game, ui->saveBlock2Ptr);
		p->reader = &p->readerStorage;
		p->builder = PartyScreenBuilder_initSize(&p->builderStorage, a, p->layoutWidth, p->layoutHeight)
		                 ? &p->builderStorage
		                 : NULL;
	}
	return p->reader;
}

void PartyScreen_prepare(struct PartyScreen* p, const struct Gen3Battle* battle) {
	readerFor(p, battle);
}

void PartyScreen_restart(struct PartyScreen* p) {
	memset(p->bitmap, 0, PIXELS * sizeof(uint32_t));
	p->shownFade = MenuFade_CLEAR;
	p->edge = 0;
	p->hasIdleView = false;
	p->idleTorn = 0;
	GameLoaded_init(&p->loaded);
	p->placeholderShown = false;
	p->scale = 1;
	p->layoutWidth = WIDTH;
	p->layoutHeight = HEIGHT;
	if (p->builder) {
		PartyScreenBuilder_setSize(p->builder, WIDTH, HEIGHT);
	}
}
