/* PopupLayout.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/popup/PopupLayout.kt. */
#ifndef GEN3_POPUP_POPUP_LAYOUT_H
#define GEN3_POPUP_POPUP_LAYOUT_H

#include <stdbool.h>
#include <stdint.h>

/**
 * Where the game's popups go on the bottom screen's narrower canvas (pure logic). The canvas is the game's height and
 * [SHIFT] pixels narrower, so a popup keeps its rows; across:
 *
 * 1. a popup in the right half of the game's screen and against its right part keeps its distance to the right edge
 *    (moves [SHIFT] left), any other keeps its place;
 * 2. a popup that would still pass the right edge is cut to what is printed in it ([Box.used]), then moved in;
 * 3. two popups that now overlap: the right one is cut to what it prints (its right edge stays);
 * 4. a popup with another to its right on the same rows (the Bag's "POTION is selected." beside USE / GIVE / TOSS, a
 *    quantity or YES / NO beside its question) reaches to the right under that one ([Placed.under]: drawn first, the
 *    other over it), as the party's message box sits behind its action list: no gap between them, as in the game.
 *
 * Boxes are the windows' insides (the frame is 8 pixels around).
 */

/** 240 - 213: what the bottom screen's canvas lacks of the game's width. */
#define PopupLayout_SHIFT 27

/**
 * A popup window as the game places it: inside rectangle, how much of its width it prints in, framed or not.
 * C: framed's default was true.
 */
struct PopupLayout_Box {
	int32_t x;
	int32_t y;
	int32_t width;
	int32_t height;
	int32_t used;
	bool framed;
};

/**
 * Where a box goes: its inside's left and width on the canvas (wider than the window where it reaches under the
 * popup to its right: [under], drawn before that one).
 * C: under's default was false.
 */
struct PopupLayout_Placed {
	int32_t x;
	int32_t width;
	bool under;
};

/* The data class's ==. */
bool PopupLayout_Placed_equals(const struct PopupLayout_Placed* a, const struct PopupLayout_Placed* b);

/* C: the list place gives, one Placed for each of boxesSize boxes, into out (boxesSize of room). */
void PopupLayout_place(const struct PopupLayout_Box* boxes, int32_t boxesSize, int32_t canvasWidth,
                       struct PopupLayout_Placed* out);

#define PopupLayout_FRAME 8

#endif
