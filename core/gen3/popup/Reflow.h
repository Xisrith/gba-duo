/* Reflow.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/popup/Reflow.kt. */
#ifndef GEN3_POPUP_REFLOW_H
#define GEN3_POPUP_REFLOW_H

#include "popup/GameWindows.h"

#include <stdbool.h>
#include <stdint.h>

/**
 * A message the game printed in a window, re-wrapped to a narrower (or wider) box from the game's own printed pixels
 * (pure logic): each printed line of [pitch] rows is cut into words where [GAP] or more columns are empty (the font's
 * shadow fills the space between letters; a space leaves 3 (Emerald) to 7 (FireRed) columns), and the words are laid
 * out again. A line that fits keeps the game's own break and spacing; one too wide breaks before the word that passes,
 * the rest going in front of the next line. While the game types, only a line wider than the box can change as its
 * last word grows.
 */

#define Reflow_GAP 3

/** A printed word: its pixels and the empty columns the game left before it on its line. */
struct Reflow_Word {
	struct Pixels pixels;
	int32_t before;
};

/* C: the bound of the words of one message: a window's picture is at most GameWindows_MAX_TILES * 8 = 256 columns,
 * and a word and the GAP empty columns that end it take at least 4 of them, so a line has at most 65 words; at the
 * 16-row pitch every caller gives (PopupParents' slots, Popups' message boxes), the 256 rows are 16 lines. Words past
 * this (a smaller pitch: no caller) are left out. */
#define Reflow_MAX_WORDS (65 * 16)

/* A List<List<Word>>: line i is words[starts[i]] .. words[starts[i + 1] - 1], size lines. */
struct Reflow_Lines {
	struct Reflow_Word words[Reflow_MAX_WORDS];
	int32_t starts[Reflow_MAX_WORDS + 1];
	int32_t size;
};

/* A (x, word) pair of wrap's result, and wrap's List<List<Pair<Int, Word>>> as Reflow_Lines is. */
struct Reflow_Pair {
	int32_t first;
	struct Reflow_Word second;
};

struct Reflow_Wrapped {
	struct Reflow_Pair pairs[Reflow_MAX_WORDS];
	int32_t starts[Reflow_MAX_WORDS + 1];
	int32_t size;
};

/* C: what the object's functions allocate on a call (the words' pixels, the lists), made once by Reflow_init
 * (wordPixels allocated there, freed by Reflow_free); the lists lines, wrap and render give are kept here. */
struct Reflow {
	uint32_t* wordPixels; /* GameWindows_MAX_PIXELS: every word of a window's picture, each pixel in one at most */
	int32_t wordPixelsUsed;
	struct Reflow_Lines printed;
	struct Reflow_Lines flat;
	struct Reflow_Wrapped wrapped;
	/* wrap's own: the words of a line (the carried ones in front), the line being laid out, the words carried */
	struct Reflow_Word words[Reflow_MAX_WORDS];
	struct Reflow_Pair current[Reflow_MAX_WORDS];
	struct Reflow_Word carried[Reflow_MAX_WORDS];
};

/* False when the storage cannot be allocated (nothing to free then). */
bool Reflow_init(struct Reflow* reflow);
void Reflow_free(struct Reflow* reflow);

/**
 * The printed words of [px] (window pixels, [fill] its background), line by line; empty lines dropped.
 * C: into out (the words' pixels in reflow's storage, valid until the next lines or render); pitch's default was 16.
 * px is a window's picture (GameWindows_pixels): at most GameWindows_MAX_TILES * 8 columns.
 */
void Reflow_lines(struct Reflow* reflow, const struct Pixels* px, uint32_t fill, int32_t pitch, struct Reflow_Lines* out);

/**
 * [lines] laid out within [width] pixels from [margin] (the game's own left margin): a list of lines, each a list of
 * (x, word).
 * C: into out.
 */
void Reflow_wrap(struct Reflow* reflow, const struct Reflow_Lines* lines, int32_t width, int32_t margin,
                 struct Reflow_Wrapped* out);

/**
 * The re-wrapped message as one picture [width] x (at most [maxLines] lines of [pitch] rows): the last lines when
 * there are more (the newest, as the game scrolls).
 * C: into argb, width * maxLines * pitch of room (the Kotlin's fresh Pixels); pitch's default was 16.
 */
struct Pixels Reflow_render(struct Reflow* reflow, const struct Pixels* px, uint32_t fill, int32_t width, int32_t maxLines,
                            int32_t pitch, uint32_t* argb);

#endif
