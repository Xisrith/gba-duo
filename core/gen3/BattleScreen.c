/* BattleScreen.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/BattleScreen.kt (the comments on the type
 * are in BattleScreen.h). */
#include "BattleScreen.h"

#include "kotlin.h"

#include <stdbool.h>

#define TILE 8 /* the companion's TILE, here before its use */

void BattleScreen_initSize(struct BattleScreen* screen, const struct BattleWindows* windows, int32_t width,
                           int32_t height) {
	bool wide = width >= Gen3BattleLayout_WIDE_WIDTH && height >= Gen3BattleLayout_WIDE_HEIGHT;
	screen->windows = windows;
	screen->width = wide ? Gen3BattleLayout_WIDE_WIDTH : Gen3BattleLayout_WIDTH;
	screen->height = wide ? Gen3BattleLayout_WIDE_HEIGHT : Gen3BattleLayout_HEIGHT;
	for (int32_t i = 0; i < screen->width * screen->height; ++i) {
		screen->pixels[i] = 0;
	}
	screen->top = Gen3BattleLayout_topBoxFor(windows, screen->width, screen->height);
	screen->lower = Gen3BattleLayout_lowerAreaFor(windows, screen->width, screen->height);
	Gen3BattleLayout_cellsFor(windows, screen->width, screen->height, screen->cells);
	Gen3BattleLayout_yesNoCellsFor(windows, screen->width, screen->height, screen->yesNoCells);
}

void BattleScreen_init(struct BattleScreen* screen, const struct BattleWindows* windows) {
	BattleScreen_initSize(screen, windows, Gen3BattleLayout_WIDTH, Gen3BattleLayout_HEIGHT);
}

static void frame(struct BattleScreen* screen, const uint32_t* src, const struct WindowDraw* d);
static void bandInside(struct BattleScreen* screen, const uint32_t* src, const struct WindowDraw* d);
static void put(struct BattleScreen* screen, const uint32_t* src, int32_t sw, int32_t l, int32_t t, int32_t r,
                int32_t b, int32_t x, int32_t y, const struct WindowDraw* d);
static void dim(struct BattleScreen* screen, const struct Box* box, uint32_t backdrop);

/* pixels.fill(color) */
static void fillAll(struct BattleScreen* screen, uint32_t color) {
	int32_t n = screen->width * screen->height;
	for (int32_t i = 0; i < n; ++i) {
		screen->pixels[i] = color;
	}
}

const uint32_t* BattleScreen_compose(struct BattleScreen* screen, const struct BandState* state, uint32_t backdrop,
                                     const uint32_t* band, const uint32_t* commands, struct BattleBandBuilder* builder,
                                     const struct BandState* prompt) {
	const struct BattleWindows* windows = screen->windows;
	fillAll(screen, backdrop);
	const uint32_t* src = band;
	const struct BandWindow* win = &windows->messageAlone;
	switch (state->mode) {
	case BattleMode_ACTION:
		src = band;
		win = &windows->messageBeside;
		break;
	case BattleMode_MOVES:
		src = commands;
		win = &windows->messageBeside;
		break;
	case BattleMode_MESSAGE:
	case BattleMode_LEVEL_UP:
	case BattleMode_YES_NO:
		src = band;
		win = &windows->messageAlone;
		break;
	}
	struct WindowDraw box = { *win, screen->top.left, screen->top.top, screen->top.right, screen->top.bottom, false,
		                      false };
	frame(screen, src, &box);
	struct BattleBandBuilder_TextBlock text = BattleBandBuilder_topText(
		builder, state->mode == BattleMode_MOVES ? (prompt ? prompt : state) : state,
		WindowDraw_insideRight(&box) - WindowDraw_insideLeft(&box),
		WindowDraw_insideBottom(&box) - WindowDraw_insideTop(&box), screen->block);
	put(screen, text.pixels, text.width, 0, 0, text.width, text.height, WindowDraw_insideLeft(&box),
	    WindowDraw_insideTop(&box), &box);
	const struct BattleButtons* buttons = &builder->buttons;
	switch (state->mode) {
	case BattleMode_ACTION:
		for (int32_t i = 0; i < 4; ++i) {
			BattleButtons_command(buttons, screen->pixels, screen->width, &screen->cells[i], i, i == state->actionCursor);
		}
		break;
	case BattleMode_MOVES:
		for (int32_t i = 0; i < 4; ++i) {
			BattleButtons_move(buttons, screen->pixels, screen->width, &screen->cells[i], state, i, i == state->moveCursor);
		}
		break;
	// The commands stay in place, dimmed, while the battle talks: the screen doesn't jump between turns.
	case BattleMode_MESSAGE:
		for (int32_t i = 0; i < 4; ++i) {
			BattleButtons_command(buttons, screen->pixels, screen->width, &screen->cells[i], i, false);
		}
		dim(screen, &screen->lower, backdrop);
		break;
	// The level-up stats over the whole grid, in the command box's frame.
	case BattleMode_LEVEL_UP: {
		const struct Box* lower = &screen->lower;
		struct WindowDraw d = { windows->actions, lower->left, lower->top, lower->right, lower->bottom, false, false };
		frame(screen, commands, &d);
		struct BattleBandBuilder_TextBlock panel = BattleBandBuilder_levelUpPanel(
			builder, state, WindowDraw_insideRight(&d) - WindowDraw_insideLeft(&d),
			WindowDraw_insideBottom(&d) - WindowDraw_insideTop(&d), screen->block);
		put(screen, panel.pixels, panel.width, 0, 0, panel.width, panel.height, WindowDraw_insideLeft(&d),
		    WindowDraw_insideTop(&d), &d);
		break;
	}
	case BattleMode_YES_NO:
		for (int32_t i = 0; i < 2; ++i) {
			BattleButtons_yesNo(buttons, screen->pixels, screen->width, &screen->yesNoCells[i], i, i == state->yesNoCursor);
		}
		break;
	}
	return screen->pixels;
}

const uint32_t* BattleScreen_composeLive(struct BattleScreen* screen, enum BattleMode mode, uint32_t backdrop,
                                         const uint32_t* band, const uint32_t* commands) {
	fillAll(screen, backdrop);
	struct WindowDraw live[Gen3BattleLayout_LIVE_MAX];
	int32_t count = Gen3BattleLayout_liveFor(mode, screen->windows, screen->width, screen->height, live);
	for (int32_t k = 0; k < count; ++k) {
		const struct WindowDraw* d = &live[k];
		const uint32_t* src = band;
		if (d->fromCommands) {
			if (!commands) {
				continue; /* commands ?: continue */
			}
			src = commands;
		}
		frame(screen, src, d);
		bandInside(screen, src, d);
		if (d->dimmed) {
			struct Box box = { d->left, d->top, d->right, d->bottom };
			dim(screen, &box, backdrop);
		}
	}
	return screen->pixels;
}

static void fill(struct BattleScreen* screen, int32_t l, int32_t t, int32_t r, int32_t b, uint32_t color);

static void frame(struct BattleScreen* screen, const uint32_t* src, const struct WindowDraw* d) {
	const struct BandWindow* w = &d->source;
	int32_t rows = BandWindow_BAND_ROWS;
	int32_t dw = d->right - d->left;
	int32_t dh = d->bottom - d->top;
	// A whole tile of each edge, well inside the window (frames are tiles: their edges repeat every 8 pixels).
	int32_t edgeX = (BandWindow_interiorLeft(w) + w->interiorRight) / 2 / TILE * TILE;
	int32_t edgeY = rows / 2 / TILE * TILE;
	for (int32_t y = 0; y < dh; ++y) {
		int32_t sy = y < w->borderTop ? y : y >= dh - w->borderBottom ? rows - (dh - y) : -1;
		for (int32_t x = 0; x < dw; ++x) {
			int32_t sx = x < w->borderX         ? w->left + x
			             : x >= dw - w->borderX ? (w->mirrorRight ? w->left + (dw - 1 - x) : w->right - (dw - x))
			                                    : -1;
			if (sx < 0 && sy < 0) {
				continue;
			}
			int32_t px = sx >= 0 ? sx : edgeX + (w->left + x) % TILE;
			int32_t py = sy >= 0 ? sy : edgeY + y % TILE;
			screen->pixels[(d->top + y) * screen->width + d->left + x] = src[py * BattleBandBuilder_WIDTH + px];
		}
	}
	fill(screen, WindowDraw_insideLeft(d), WindowDraw_insideTop(d), WindowDraw_insideRight(d), WindowDraw_insideBottom(d),
	     src[(BandWindow_interiorTop(w) + 1) * BattleBandBuilder_WIDTH + (BandWindow_interiorLeft(w) + w->interiorRight) / 2]);
}

static void bandInside(struct BattleScreen* screen, const uint32_t* src, const struct WindowDraw* d) {
	const struct BandWindow* w = &d->source;
	int32_t y = WindowDraw_insideTop(d) +
	            ((WindowDraw_insideBottom(d) - WindowDraw_insideTop(d)) - BandWindow_interiorHeight(w)) / 2;
	put(screen, src, BattleBandBuilder_WIDTH, BandWindow_interiorLeft(w), BandWindow_interiorTop(w), w->interiorRight,
	    BandWindow_interiorBottom(w), WindowDraw_insideLeft(d), y, d);
}

static void put(struct BattleScreen* screen, const uint32_t* src, int32_t sw, int32_t l, int32_t t, int32_t r,
                int32_t b, int32_t x, int32_t y, const struct WindowDraw* d) {
	for (int32_t sy = t; sy < b; ++sy) {
		int32_t py = y + sy - t;
		if (py < WindowDraw_insideTop(d) || py >= WindowDraw_insideBottom(d)) {
			continue;
		}
		for (int32_t sx = l; sx < r; ++sx) {
			int32_t px = x + sx - l;
			if (px < WindowDraw_insideLeft(d) || px >= WindowDraw_insideRight(d)) {
				continue;
			}
			screen->pixels[py * screen->width + px] = src[sy * sw + sx];
		}
	}
}

static void fill(struct BattleScreen* screen, int32_t l, int32_t t, int32_t r, int32_t b, uint32_t color) {
	for (int32_t y = t; y < b; ++y) {
		for (int32_t i = y * screen->width + l; i < y * screen->width + r; ++i) {
			screen->pixels[i] = color;
		}
	}
}

static void dim(struct BattleScreen* screen, const struct Box* box, uint32_t backdrop) {
	for (int32_t y = box->top; y < box->bottom; ++y) {
		for (int32_t x = box->left; x < box->right; ++x) {
			screen->pixels[y * screen->width + x] = BattleScreen_blend(screen->pixels[y * screen->width + x], backdrop,
			                                                           BattleScreen_DIM_COEFF);
		}
	}
}

/* ---- companion object ---- */

/* blend's local function ch(shift) */
static uint32_t ch(uint32_t c, uint32_t target, int32_t coeff, int32_t shift) {
	int32_t v = (int32_t) ((c >> (shift + 3)) & 31u);
	int32_t t = (int32_t) ((target >> (shift + 3)) & 31u);
	int32_t r = v + kt_shr((t - v) * coeff, 4);
	return (uint32_t) r << 3 | (uint32_t) kt_shr(r, 2);
}

uint32_t BattleScreen_blend(uint32_t c, uint32_t target, int32_t coeff) {
	return (0xFFu << 24) | (ch(c, target, coeff, 16) << 16) | (ch(c, target, coeff, 8) << 8) | ch(c, target, coeff, 0);
}
