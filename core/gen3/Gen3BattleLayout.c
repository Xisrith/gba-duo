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
#define TEXT_ROWS Gen3BattleLayout_TEXT_ROWS

struct Box Gen3BattleLayout_topBox(const struct BattleWindows* windows) {
	const struct BandWindow* w = &windows->messageAlone;
	return (struct Box) { MARGIN, MARGIN, WIDTH - MARGIN, MARGIN + w->borderTop + TEXT_ROWS + w->borderBottom };
}

struct Box Gen3BattleLayout_lowerArea(const struct BattleWindows* windows) {
	return (struct Box) { MARGIN, Gen3BattleLayout_topBox(windows).bottom + GAP, WIDTH - MARGIN, HEIGHT - MARGIN };
}

void Gen3BattleLayout_cells(const struct BattleWindows* windows, struct Box out[4]) {
	struct Box area = Gen3BattleLayout_lowerArea(windows);
	int32_t w = (Box_width(&area) - GAP) / 2;
	int32_t h = (Box_height(&area) - GAP) / 2;
	for (int32_t i = 0; i < 4; ++i) {
		int32_t x = area.left + (i & 1) * (w + GAP);
		int32_t y = area.top + (i >> 1) * (h + GAP);
		out[i] = (struct Box) { x, y, x + w, y + h };
	}
}

void Gen3BattleLayout_yesNoCells(const struct BattleWindows* windows, struct Box out[2]) {
	struct Box area = Gen3BattleLayout_lowerArea(windows);
	int32_t h = (Box_height(&area) - GAP) / 2;
	for (int32_t i = 0; i < 2; ++i) {
		int32_t y = area.top + i * (h + GAP);
		out[i] = (struct Box) { area.left, y, area.right, y + h };
	}
}

/* live's local functions top(w) and bottom(w), split = MARGIN + BandWindow.BAND_ROWS */
static struct WindowDraw top(const struct BandWindow* w, int32_t split) {
	return (struct WindowDraw) { *w, MARGIN, MARGIN, WIDTH - MARGIN, split, false, false };
}

static struct WindowDraw bottom(const struct BandWindow* w, int32_t split) {
	return (struct WindowDraw) { *w, MARGIN, split + GAP, WIDTH - MARGIN, HEIGHT - MARGIN, false, false };
}

int32_t Gen3BattleLayout_live(enum BattleMode mode, const struct BattleWindows* windows,
                              struct WindowDraw out[Gen3BattleLayout_LIVE_MAX]) {
	int32_t split = MARGIN + BandWindow_BAND_ROWS;
	switch (mode) {
	case BattleMode_ACTION:
		out[0] = top(&windows->messageBeside, split);
		out[1] = bottom(&windows->actions, split);
		return 2;
	case BattleMode_MOVES:
		out[0] = top(&windows->moveInfo, split);
		out[1] = bottom(&windows->moves, split);
		return 2;
	case BattleMode_MESSAGE:
	case BattleMode_LEVEL_UP:
	case BattleMode_YES_NO:
		break;
	}
	out[0] = top(&windows->messageAlone, split);
	/* bottom(windows.actions).copy(fromCommands = true, dimmed = true) */
	out[1] = bottom(&windows->actions, split);
	out[1].fromCommands = true;
	out[1].dimmed = true;
	return 2;
}
