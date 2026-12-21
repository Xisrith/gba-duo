/* Gen3BattleLayout.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3BattleLayout.kt (the comments on
 * the types are in Gen3BattleLayout.h). BattleWindows' private functions are macros here, so its three values are
 * constants built the same way. */
#include "Gen3BattleLayout.h"

/* ---- BandWindow ---- */

int32_t BandWindow_interiorLeft(const struct BandWindow* w) {
	return w->left + w->borderX;
}

int32_t BandWindow_interiorTop(const struct BandWindow* w) {
	return w->borderTop;
}

int32_t BandWindow_interiorBottom(const struct BandWindow* w) {
	return BandWindow_BAND_ROWS - w->borderBottom;
}

int32_t BandWindow_interiorWidth(const struct BandWindow* w) {
	return w->interiorRight - BandWindow_interiorLeft(w);
}

int32_t BandWindow_interiorHeight(const struct BandWindow* w) {
	return BandWindow_interiorBottom(w) - BandWindow_interiorTop(w);
}

/* ---- BattleWindows' companion object ---- */

/* BandWindow(left, right, borderX, borderTop, borderBottom), interiorRight and mirrorRight at their defaults. */
#define BandWindow(left, right, borderX, borderTop, borderBottom) \
	{ (left), (right), (borderX), (borderTop), (borderBottom), (right) - (borderX), false }

/* menus(split, movesSplit): Triple(actions, moves, info), here the three fields. */
#define menus(split, movesSplit) \
	.actions = BandWindow((split), 240, 6, 6, 6), \
	.moves = BandWindow(0, (movesSplit), 6, 6, 6), \
	.moveInfo = BandWindow((movesSplit), 240, 6, 6, 6)

#define of(messageBorderY, split, movesSplit) \
	{ \
		.messageBeside = { 0, 240, 8, (messageBorderY), (messageBorderY), (split), true }, \
		.messageAlone = BandWindow(0, 240, 8, (messageBorderY), (messageBorderY)), \
		menus((split), (movesSplit)), \
	}

const struct BattleWindows BattleWindows_FRLG = of(7, 120, 160);
const struct BattleWindows BattleWindows_EMERALD = of(5, 120, 160);
const struct BattleWindows BattleWindows_RS = of(5, 136, 176);

/* ---- Box ---- */

int32_t Box_width(const struct Box* box) {
	return box->right - box->left;
}

int32_t Box_height(const struct Box* box) {
	return box->bottom - box->top;
}

bool Box_equals(const struct Box* a, const struct Box* b) {
	return a->left == b->left && a->top == b->top && a->right == b->right && a->bottom == b->bottom;
}

/* ---- WindowDraw ---- */

int32_t WindowDraw_insideLeft(const struct WindowDraw* d) {
	return d->left + d->source.borderX;
}

int32_t WindowDraw_insideTop(const struct WindowDraw* d) {
	return d->top + d->source.borderTop;
}

int32_t WindowDraw_insideRight(const struct WindowDraw* d) {
	return d->right - d->source.borderX;
}

int32_t WindowDraw_insideBottom(const struct WindowDraw* d) {
	return d->bottom - d->source.borderBottom;
}

/* ---- Gen3BattleLayout ---- */

#define WIDTH Gen3BattleLayout_WIDTH
#define HEIGHT Gen3BattleLayout_HEIGHT
#define MARGIN Gen3BattleLayout_MARGIN
#define GAP Gen3BattleLayout_GAP
#define WIDE_W Gen3BattleLayout_WIDE_WIDTH
#define WIDE_H Gen3BattleLayout_WIDE_HEIGHT
#define WIDE_MARGIN Gen3BattleLayout_WIDE_MARGIN
#define WIDE_GAP Gen3BattleLayout_WIDE_GAP

static bool isWide(int32_t width, int32_t height) {
	return width >= WIDE_W && height >= WIDE_H;
}

struct Box Gen3BattleLayout_topBoxFor(const struct BattleWindows* windows, int32_t width, int32_t height) {
	(void) windows;
	if (isWide(width, height)) {
		return (struct Box) { 0, 0, WIDE_W, BandWindow_BAND_ROWS };
	}
	return (struct Box) { MARGIN, MARGIN, WIDTH - MARGIN, MARGIN + BandWindow_BAND_ROWS };
}

struct Box Gen3BattleLayout_topBox(const struct BattleWindows* windows) {
	return Gen3BattleLayout_topBoxFor(windows, WIDTH, HEIGHT);
}

struct Box Gen3BattleLayout_lowerAreaFor(const struct BattleWindows* windows, int32_t width, int32_t height) {
	struct Box top = Gen3BattleLayout_topBoxFor(windows, width, height);
	if (isWide(width, height)) {
		return (struct Box) { WIDE_MARGIN, top.bottom + WIDE_GAP, WIDE_W - WIDE_MARGIN, WIDE_H - WIDE_MARGIN };
	}
	return (struct Box) { MARGIN, top.bottom + GAP, WIDTH - MARGIN, HEIGHT - MARGIN };
}

struct Box Gen3BattleLayout_lowerArea(const struct BattleWindows* windows) {
	return Gen3BattleLayout_lowerAreaFor(windows, WIDTH, HEIGHT);
}

void Gen3BattleLayout_cellsFor(const struct BattleWindows* windows, int32_t width, int32_t height, struct Box out[4]) {
	int32_t gap = isWide(width, height) ? WIDE_GAP : GAP;
	struct Box area = Gen3BattleLayout_lowerAreaFor(windows, width, height);
	int32_t w = (Box_width(&area) - gap) / 2;
	int32_t h = (Box_height(&area) - gap) / 2;
	for (int32_t i = 0; i < 4; ++i) {
		int32_t x = area.left + (i & 1) * (w + gap);
		int32_t y = area.top + (i >> 1) * (h + gap);
		out[i] = (struct Box) { x, y, x + w, y + h };
	}
}

void Gen3BattleLayout_cells(const struct BattleWindows* windows, struct Box out[4]) {
	Gen3BattleLayout_cellsFor(windows, WIDTH, HEIGHT, out);
}

void Gen3BattleLayout_yesNoCellsFor(const struct BattleWindows* windows, int32_t width, int32_t height,
                                    struct Box out[2]) {
	int32_t gap = isWide(width, height) ? WIDE_GAP : GAP;
	struct Box area = Gen3BattleLayout_lowerAreaFor(windows, width, height);
	int32_t h = (Box_height(&area) - gap) / 2;
	for (int32_t i = 0; i < 2; ++i) {
		int32_t y = area.top + i * (h + gap);
		out[i] = (struct Box) { area.left, y, area.right, y + h };
	}
}

void Gen3BattleLayout_yesNoCells(const struct BattleWindows* windows, struct Box out[2]) {
	Gen3BattleLayout_yesNoCellsFor(windows, WIDTH, HEIGHT, out);
}

static struct WindowDraw liveWindow(const struct BandWindow* w, const struct Box* box) {
	return (struct WindowDraw) { *w, box->left, box->top, box->right, box->bottom, false, false };
}

int32_t Gen3BattleLayout_liveFor(enum BattleMode mode, const struct BattleWindows* windows, int32_t width,
                                 int32_t height, struct WindowDraw out[Gen3BattleLayout_LIVE_MAX]) {
	struct Box top = Gen3BattleLayout_topBoxFor(windows, width, height);
	struct Box lower = Gen3BattleLayout_lowerAreaFor(windows, width, height);
	switch (mode) {
	case BattleMode_ACTION:
		out[0] = liveWindow(&windows->messageBeside, &top);
		out[1] = liveWindow(&windows->actions, &lower);
		return 2;
	case BattleMode_MOVES:
		out[0] = liveWindow(&windows->moveInfo, &top);
		out[1] = liveWindow(&windows->moves, &lower);
		return 2;
	case BattleMode_MESSAGE:
	case BattleMode_LEVEL_UP:
	case BattleMode_YES_NO:
		break;
	}
	out[0] = liveWindow(&windows->messageAlone, &top);
	out[1] = liveWindow(&windows->actions, &lower);
	out[1].fromCommands = true;
	out[1].dimmed = true;
	return 2;
}

int32_t Gen3BattleLayout_live(enum BattleMode mode, const struct BattleWindows* windows,
                              struct WindowDraw out[Gen3BattleLayout_LIVE_MAX]) {
	return Gen3BattleLayout_liveFor(mode, windows, WIDTH, HEIGHT, out);
}
