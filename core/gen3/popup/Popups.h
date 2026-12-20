/* Popups.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/popup/Popups.kt. */
#ifndef GEN3_POPUP_POPUPS_H
#define GEN3_POPUP_POPUPS_H

#include "gen3_mem.h"
#include "popup/GameWindows.h"
#include "popup/PopupLayout.h"
#include "popup/Reflow.h"

#include <stdbool.h>
#include <stdint.h>

/**
 * A window of the game's, by its template: bg, left and top, width and height (tiles; -1: any).
 */
struct WindowKey {
	int32_t bg;
	int32_t left;
	int32_t top;
	int32_t width;
	int32_t height;
};

bool WindowKey_matches(const struct WindowKey* key, const struct GameWindow* w);

/* The data class's ==, and its hashCode (Kotlin's: each field's, 31 times the one before plus the next). */
bool WindowKey_equals(const struct WindowKey* a, const struct WindowKey* b);
int32_t WindowKey_hashCode(const struct WindowKey* key);

/**
 * A box of the rebuilt screen's own that one of the game's windows prints into: the window's lines go there as the
 * game printed them ([x], [y]: where the window's top-left pixel goes), as much of each as fits [room] pixels across
 * (less where a popup covers the box's rows), at most [lines] lines of [pitch] rows; the window's fill left out, so
 * the box shows through.
 * C: pitch's default was 16, reflow's false.
 */
struct Slot {
	int32_t x;
	int32_t y;
	int32_t room;
	int32_t lines;
	int32_t pitch;
	bool reflow;
};

/**
 * A message window wider than the canvas (the party's message box, the Bag's): drawn across the whole canvas in the
 * frame the game drew around it ([side] tiles at each end: 1 the player's frame, 2 the dialog frame; where the game's
 * screen cut its right end off, the left end turned over: [GameWindows.strip]), on its rows, the message re-wrapped to it from the game's printed words ([Reflow]).
 */
struct MessageBox {
	int32_t side;
};

/* C: the most windows a Panel of PopupParents has (EMERALD_BAG's two): the bound of the pictures read puts side by
 * side. */
#define Panel_MAX_WINDOWS 2

/**
 * Windows the game shows in a box of its screen's own art, which the rebuilt screen has no room for: drawn side by side
 * (in order, no gaps) at [x], [y] (the first window's top-left pixel), on the popup's fill colour in the popup's frame
 * (the frame of the popup up with them).
 */
struct Panel {
	const struct WindowKey* windows;
	int32_t windowsSize;
	int32_t x;
	int32_t y;
};

/* Entries of PopupParent.slots (a Map<WindowKey, Slot>) and .messages (a Map<WindowKey, MessageBox>), in their order. */
struct PopupParentSlotsEntry {
	struct WindowKey key;
	struct Slot value;
};

struct PopupParentMessagesEntry {
	struct WindowKey key;
	struct MessageBox value;
};

/**
 * What a rebuilt screen (the Bag, the party) tells the popup layer: its own windows (drawn by the screen itself, left
 * alone), the windows that print into one of its boxes ([slots]), windows put together in a box of their own
 * ([panels]), and whether sprites the game shows with a popup (FR / LG's quantity arrows) move with it.
 * C: each collection is its items in the Kotlin's order and their count; the defaults were empty and false.
 */
struct PopupParent {
	const struct WindowKey* own;
	int32_t ownSize;
	const struct PopupParentSlotsEntry* slots;
	int32_t slotsSize;
	const struct Panel* panels;
	int32_t panelsSize;
	const struct PopupParentMessagesEntry* messages;
	int32_t messagesSize;
	bool carrySprites;
};

/* ---- Popups ---- */

/* C: the bounds of a Shown (a read's result, kept by the caller):
 * - its key: the windows it found (slots, panels, message boxes, popups), each one of GameWindows' at most 32 shown;
 * - its layers: one a slot window, a panel, a message box and a popup each, and the sprites carried with each popup
 *   (OAM's 128 at most);
 * - its layers' pixels, which the Kotlin allocates as it goes: room for 4 screens of the game's (240 x 160), the
 *   windows of one screen (on its 4 BGs) in their frames. No capture needs a tenth of it (core/gen3/README.md); a
 *   layer that does not fit is left out (Kotlin: allocates), and a popup's carried sprites with it. */
#define Popups_MAX_KEY (4 * GameWindows_MAX_WINDOWS)
#define Popups_MAX_LAYERS (4 * GameWindows_MAX_WINDOWS + GameWindows_MAX_WINDOWS * GameWindows_MAX_SPRITES)
#define Popups_SHOWN_PIXELS (4 * 240 * 160)

/** One window's picture where it goes. C: pixels points into the Shown's own storage. */
struct Popups_Layer {
	int32_t x;
	int32_t y;
	const uint32_t* pixels;
	int32_t width;
	int32_t height;
};

/* The data class's == (contentEquals on the pixels) and its hashCode. */
bool Popups_Layer_equals(const struct Popups_Layer* a, const struct Popups_Layer* b);
int32_t Popups_Layer_hashCode(const struct Popups_Layer* l);

/**
 * The popups of one snapshot: equal values draw the same picture.
 * C: the caller's, made once by Popups_Shown_init (layers and pixels allocated there, freed by Popups_Shown_free) and
 * filled by Popups_read; a caller may keep two (the one shown and a new one) and compare them.
 */
struct Popups_Shown {
	/** Which windows (by template): a change of this is a popup opening or closing. */
	struct WindowKey key[Popups_MAX_KEY];
	int32_t keySize;
	struct Popups_Layer* layers; /* Popups_MAX_LAYERS of room */
	int32_t layersSize;
	int32_t hash;
	/* C: the layers' pixels, Popups_SHOWN_PIXELS of room, pixelsUsed of them taken. */
	uint32_t* pixels;
	int32_t pixelsUsed;
};

/* False when the storage cannot be allocated (nothing to free then). An empty Shown until read fills it. */
bool Popups_Shown_init(struct Popups_Shown* shown);
void Popups_Shown_free(struct Popups_Shown* shown);

/* val isEmpty */
bool Popups_Shown_isEmpty(const struct Popups_Shown* shown);

/* equals and hashCode */
bool Popups_Shown_equals(const struct Popups_Shown* a, const struct Popups_Shown* b);
int32_t Popups_Shown_hashCode(const struct Popups_Shown* shown);

/* C: what read needs on each call that the Kotlin allocates there (its lists, the windows' pictures, the frames,
 * the sprites, the re-wrapped text), made once by Popups_init (Popups.c). */
struct Popups_Scratch;

/**
 * The game's popups over a rebuilt screen, drawn from the game's own pixels (render thread). [read] finds them in a
 * snapshot: every window on the screen that isn't the parent's own; [draw] puts them into the rebuilt picture (ARGB,
 * [width] x [height], one GBA pixel each) where [PopupLayout] places them, each in the frame the game drew around it,
 * the slot windows into their boxes. Colours are the game's unfaded ones: the parent fades the whole picture.
 */
struct Popups {
	const struct WindowRelease* release;
	struct Popups_Scratch* scratch;
};

/* The constructor. False when the scratch cannot be allocated (nothing to free then). release stays the caller's. */
bool Popups_init(struct Popups* popups, const struct WindowRelease* release);
void Popups_free(struct Popups* popups);

/* C: the most a canvas is wide (the game's screen; the Bag's and the party's are 213): read's width at most this. */
#define Popups_MAX_WIDTH 240

/* C: the popups of snapshot into out (Kotlin: a new Shown); width at most Popups_MAX_WIDTH. */
void Popups_read(struct Popups* popups, const struct Gen3Mem* snapshot, const struct PopupParent* parent, int32_t width,
                 struct Popups_Shown* out);

/** Draws [shown] into [picture] ([width] x [height] ARGB), transparent pixels left as they are. */
void Popups_draw(const struct Popups* popups, const struct Popups_Shown* shown, uint32_t* picture, int32_t width,
                 int32_t height);

/* ---- Steady ---- */

/* C: the generic key T is its bytes, compared as ==: a List<WindowKey> is its items (sizeof(struct WindowKey) each,
 * at most Popups_MAX_KEY), a String its characters. A key that stands for a value of another type (BagPanel's LIST,
 * PartyScreen's MENU) must be given as bytes no List<WindowKey> has. */
#define Steady_KEY_BYTES (Popups_MAX_KEY * (int32_t) sizeof(struct WindowKey))

/**
 * Steadiness for popups opening and closing (pure logic): a new [key] shows once it has held for [snapshots] snapshots
 * in a row, so no picture mixes the screen before and after; what changes within the same key shows at once.
 */
struct Steady {
	int32_t snapshots;
	/* var shown: T? (private set): hasShown false for null. */
	uint8_t shown[Steady_KEY_BYTES];
	int32_t shownSize;
	bool hasShown;
	/* candidate: T?, hasCandidate false for null. */
	uint8_t candidate[Steady_KEY_BYTES];
	int32_t candidateSize;
	bool hasCandidate;
	int32_t count;
	bool started;
};

/* The constructor; snapshots' default was 2. */
void Steady_init(struct Steady* s, int32_t snapshots);

/**
 * One snapshot's [key]: true when it is the one to show now.
 * C: key is size bytes (at most Steady_KEY_BYTES; a longer key counts as its first Steady_KEY_BYTES).
 */
bool Steady_step(struct Steady* s, const void* key, int32_t size);

/** Forget what showed: the next key waits again. */
void Steady_reset(struct Steady* s);

#endif
