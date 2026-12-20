/* GameWindows.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/popup/GameWindows.kt. */
#ifndef GEN3_POPUP_GAME_WINDOWS_H
#define GEN3_POPUP_GAME_WINDOWS_H

#include "gen3_mem.h"

#include <stdbool.h>
#include <stdint.h>

/**
 * Where the game's window engine lives in one release (pret window.c, bg.c, palette.c), from the pret symbol files of
 * the exact releases; each checked in a headless mGBA against the popups of the Bag and the party (gba-duo-research
 * POPUPS.md, tools/popups: the windows, their tilemap buffers and their frames against the game's own frames).
 */
struct WindowRelease {
	/** gWindows: 32 x {WindowTemplate (bg, left, top, width, height, paletteNum, u16 baseBlock), u8 *tileData}. */
	int64_t windows;
	/** sGpuBgConfigs: 4 x {u16 visible:1 .. priority:2 (bits 4-5) .. charBase:2 (bits 8-9), mapBase:5, ..; 2 bytes}. */
	int64_t bgConfigs;
	/** sGpuBgConfigs2: 4 x 16 bytes, baseTile:10 at +0, the BG's tilemap buffer (EWRAM) at +4. */
	int64_t bgConfigs2;
	/** gPlttBufferUnfaded: the palettes as they are when no fade is under way (the bottom screen fades by itself). */
	int64_t unfaded;
};

/* ---- companion object ---- */

extern const struct WindowRelease WindowRelease_FRLG;
extern const struct WindowRelease WindowRelease_EMERALD;

/** By the game's name in [com.khumam.gbaduo.gen3.Gen3Game.name]; null: no popups drawn (the mirror). C: NULL for null. */
const struct WindowRelease* WindowRelease_of(const char* gameName);

/** One of the game's windows: its template (tiles), its id in gWindows and its pixel buffer (EWRAM). */
struct GameWindow {
	int32_t id;
	int32_t bg;
	int32_t left;
	int32_t top;
	int32_t width;
	int32_t height;
	int32_t palette;
	int32_t baseBlock;
	int64_t data;
};

/* The data class's ==. */
bool GameWindow_equals(const struct GameWindow* a, const struct GameWindow* b);

/**
 * A picture in GBA pixels, ARGB, 0 transparent.
 * C: a view on argb, storage of the caller's (Pixels_init zeroes width * height of it: IntArray(width * height)).
 */
struct Pixels {
	int32_t width;
	int32_t height;
	uint32_t* argb;
};

/* The constructor with its default argb: IntArray(width * height), here argb zeroed. */
void Pixels_init(struct Pixels* p, int32_t width, int32_t height, uint32_t* argb);

/* operator get(x, y) */
static inline uint32_t Pixels_get(const struct Pixels* p, int32_t x, int32_t y) {
	return p->argb[y * p->width + x];
}

/* C: Sprite, Strip and Frame are declared below, in the Kotlin's order; GameWindows' functions take them by pointer. */
struct Sprite;
struct Strip;
struct Frame;

/* ---- companion object (here before the class: its bounds size the class's lists) ---- */

#define GameWindows_MAX_WINDOWS 32

/* C: the side of a BG's tilemap (32 x 32 tiles; pret bg.c), which every window of the game's fits in (pret window.c
 * AddWindow: its template places it on its BG's map). The bound of a window's picture: GameWindows_MAX_PIXELS. */
#define GameWindows_MAX_TILES 32
#define GameWindows_MAX_PIXELS (GameWindows_MAX_TILES * 8 * GameWindows_MAX_TILES * 8)

/* C: OAM's 128 sprites, each at most 64 x 64 (SIZES): the bounds of sprites()' list and of its pixels' storage. */
#define GameWindows_MAX_SPRITES 128
#define GameWindows_SPRITE_PIXELS (64 * 64)

/** BGR555 to ARGB, as mGBA widens it. */
uint32_t GameWindows_rgb(int32_t c);

/**
 * The game's windows as one snapshot has them (render thread, cheap): which are on the screen ([shown]), what the
 * game printed in each ([pixels], [usedWidth]) and the frame it drew around it ([frame]), in the game's colours with
 * no fade (gPlttBufferUnfaded). Every popup of the Bag and the party is one of these: the text, the cursor, the digits
 * and YES / NO are pixels in the window's buffer; the frame is 9 tiles in the window's BG tilemap around it.
 */
struct GameWindows {
	const struct WindowRelease* release;

	/* C: the snapshot (Kotlin: a ByteBuffer duplicate, little-endian; read with Snapshot_get). */
	const struct Gen3Mem* b;

	/**
	 * The live windows (a free slot has bg 0xFF), in id order.
	 * C: a window wider or taller than GameWindows_MAX_TILES is left out (no game has one; the Kotlin keeps it), so
	 * every picture of a window has that bound.
	 */
	struct GameWindow all[GameWindows_MAX_WINDOWS];
	int32_t allSize;

	/** The windows on the screen: their BG's tilemap holds the window's first tile at its corner (PutWindowTilemap). */
	struct GameWindow shown[GameWindows_MAX_WINDOWS];
	int32_t shownSize;
};

/* The constructor: reads all and shown from the snapshot. release and snapshot stay the caller's while g is used. */
void GameWindows_init(struct GameWindows* g, const struct WindowRelease* release, const struct Gen3Mem* snapshot);

/** The BG's priority (0 in front .. 3 behind). */
int32_t GameWindows_priority(const struct GameWindows* g, int32_t bg);

/** A palette colour (0..511) as mGBA shows it, ARGB. */
uint32_t GameWindows_color(const struct GameWindows* g, int32_t index);

/** Colour index (0..15) of the window's pixel ([x], [y]): its buffer is width x height 4bpp tiles, row by row. */
int32_t GameWindows_index(const struct GameWindows* g, const struct GameWindow* w, int32_t x, int32_t y);

/**
 * What the game printed in [w], in its colours; colour 0 transparent.
 * C: into argb, GameWindows_MAX_PIXELS of room (the Kotlin's fresh Pixels).
 */
struct Pixels GameWindows_pixels(const struct GameWindows* g, const struct GameWindow* w, uint32_t* argb);

/** The colour index the window is filled with (the one most of its pixels have). */
int32_t GameWindows_fill(const struct GameWindows* g, const struct GameWindow* w);

/** How many of [w]'s pixels the game printed in (not its fill). */
int32_t GameWindows_printed(const struct GameWindows* g, const struct GameWindow* w);

/**
 * The width that holds what the game printed in [w]: its rightmost printed column plus as much room on the right
 * as the text has on the left (whole pixels). The whole width when nothing is printed.
 */
int32_t GameWindows_usedWidth(const struct GameWindows* g, const struct GameWindow* w);

/**
 * The 9-slice frame the game drew around [w] on its BG (one tile out on every side: corners and edges, from the
 * BG's tilemap buffer, tiles from VRAM): [Frame.TL] .. [Frame.BR]; null where there is none (all four corners
 * empty: a window without a frame).
 * C: false for null; the frame into out.
 */
bool GameWindows_frame(const struct GameWindows* g, const struct GameWindow* w, struct Frame* out);

/**
 * The frame the game drew around [w] row by row, [side] tiles wide at the left and the right (1: the standard and
 * the player's frames; 2: the message box's dialog frame), one tile above and below: for each of its rows (the
 * window's height + 2), the side tiles and, on the top and bottom rows, the edge tile (the one above / below the
 * window's first column). Null where there is none (its top row empty). A frame whose right end would pass the game's
 * 30-tile screen (Emerald's message box: the game draws its right end one tile in, over the window's last column)
 * takes its left end turned over as its right end, the game's frames being symmetric, so it closes cleanly.
 * C: false for null; the strip into out. side is at most Strip_MAX_SIDE (false for more: no caller gives it).
 */
bool GameWindows_strip(const struct GameWindows* g, const struct GameWindow* w, int32_t side, struct Strip* out);

/**
 * One 8x8 tile of a tilemap entry (tile, flips, palette) on [bg], from VRAM, colour 0 transparent.
 * C: into argb, 64 pixels (the Kotlin's fresh Pixels(8, 8)).
 */
struct Pixels GameWindows_tile(const struct GameWindows* g, int32_t bg, int32_t entry, uint32_t* argb);

/**
 * The visible sprites (OAM, 4bpp, one-dimensional tiles; affine ones as they are), each as the game shows it.
 * C: into out (GameWindows_MAX_SPRITES of room), sprite i's pixels at storage + i * GameWindows_SPRITE_PIXELS
 * (GameWindows_MAX_SPRITES * GameWindows_SPRITE_PIXELS of room); gives the count.
 */
int32_t GameWindows_sprites(const struct GameWindows* g, struct Sprite* out, uint32_t* storage);

/** A sprite as the game shows it: its corner on the screen, its pixels, its priority. */
struct Sprite {
	int32_t x;
	int32_t y;
	struct Pixels pixels;
	int32_t priority;
};

/* C: the bounds of a Strip: a window's height (GameWindows_MAX_TILES) and the frame's row above and below; side
 * tiles at each end, at most 2 (the dialog frame's, the widest a MessageBox of PopupParents has). */
#define Strip_MAX_ROWS (GameWindows_MAX_TILES + 2)
#define Strip_MAX_SIDE 2

/** A frame as the game drew it, row by row: [side] tiles at each end of every row, an edge tile on the top and bottom rows. */
struct Strip_Row {
	/* C: each tile its 64 pixels (an 8 x 8 Pixels), leftSize and rightSize of them (side). */
	uint32_t left[Strip_MAX_SIDE][64];
	int32_t leftSize;
	/* edge: hasEdge false for null. */
	uint32_t edge[64];
	bool hasEdge;
	uint32_t right[Strip_MAX_SIDE][64];
	int32_t rightSize;
};

struct Strip {
	int32_t side;
	struct Strip_Row rows[Strip_MAX_ROWS];
	int32_t rowsSize;
};

/**
 * A window's frame: 8 tiles, top-left, top, top-right, left, right, bottom-left, bottom, bottom-right.
 * C: each tile its 64 pixels (an 8 x 8 Pixels).
 */
struct Frame {
	uint32_t tiles[8][64];
};

/* ---- Frame's companion object ---- */

#define Frame_TL 0
#define Frame_T 1
#define Frame_TR 2
#define Frame_L 3
#define Frame_R 4
#define Frame_BL 5
#define Frame_B 6
#define Frame_BR 7

#endif
