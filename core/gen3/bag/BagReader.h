/* BagReader.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/bag/BagReader.kt. */
#ifndef GEN3_BAG_BAG_READER_H
#define GEN3_BAG_BAG_READER_H

#include "bag/BagRelease.h"
#include "gen3_mem.h"

#include <stdbool.h>
#include <stdint.h>

/** One item row of a pocket: the item and how many. */
struct BagRow {
	int32_t item;
	int32_t quantity;
};

/* The data class's ==. */
bool BagRow_equals(const struct BagRow* a, const struct BagRow* b);

/* C: the most rows a BagView holds: a pocket's capacity is the u8 its gBagPockets entry has (the games' pockets hold
 * 13 to 64), so 255 holds every pocket a snapshot can give, none left out. */
#define BagView_MAX_ROWS 255

/**
 * Everything the rebuilt Bag screen shows; equal values draw the same picture. [pocket] in the game's pocket order
 * (FR / LG: ITEMS, KEY ITEMS, POKé BALLS; Emerald: ITEMS, POKé BALLS, TMs & HMs, BERRIES, KEY ITEMS), [rows] the
 * pocket's items (the CANCEL / CLOSE BAG row after them is the screen's own), [scroll] the first row shown and
 * [cursor] the cursor's place among the rows shown, as the game's own list has them.
 * C: rows is an array of BagView_MAX_ROWS and rowsSize; a BagView is a value (copied whole by =).
 */
struct BagView {
	int32_t pocket;
	struct BagRow rows[BagView_MAX_ROWS];
	int32_t rowsSize;
	int32_t scroll;
	int32_t cursor;
	/** Where the Bag was opened (the game's ITEMMENULOCATION_*). */
	int32_t location;
	bool female;
	/** The item on SELECT (FR / LG / E registeredItem), 0 for none. */
	int32_t registered;
	/**
	 * A popup is up over the list (the item menu, a quantity, a message): the game greys the list's cursor, takes the
	 * arrows away and empties the description meanwhile.
	 */
	bool popup; /* default false */
	/** The list's cursor as the game reprinted it under a popup: grey (the Bag reads it from the game's list window). */
	bool greyCursor; /* default false */
};

/* The constructor with no rows (popup and greyCursor at their defaults, false); a caller adds rows to rows and
 * rowsSize. */
void BagView_init(struct BagView* v, int32_t pocket, int32_t scroll, int32_t cursor, int32_t location, bool female,
                  int32_t registered);

/** The rows of the list: the items, then CANCEL / CLOSE BAG. */
int32_t BagView_total(const struct BagView* v);

/** The row the cursor is on (rows.size: CANCEL / CLOSE BAG). */
int32_t BagView_selected(const struct BagView* v);

/* The data class's ==: every field, the rows' contents (List.equals). */
bool BagView_equals(const struct BagView* a, const struct BagView* b);

/* C: the nested enum, declared before the class (BagShowing takes it too). */
enum BagReader_Phase {
	/** The item list, taking the player's buttons (or switching pockets): rebuilt. */
	BagReader_Phase_LIST,
	/** On the way out (the Bag fading out, the screens after it): whatever shows stays. */
	BagReader_Phase_KEEP,
	/**
	 * On the Bag's screen, its list not taking the buttons (no list task): something is up over it (the item menu, a
	 * quantity, a message), drawn with the game's popups (gen3/popup) when there are some.
	 */
	BagReader_Phase_POPUP,
	/** Something the rebuild doesn't draw (another screen, another place the Bag is opened from): the mirror. */
	BagReader_Phase_OTHER,
};

const char* BagReader_Phase_name(enum BagReader_Phase phase);

/**
 * Reads the Bag from a snapshot of the game's RAM (render thread, cheap): whether the game is on the Bag's item list
 * ([phase]) and what it shows ([view]). The game keeps the list's scroll and cursor in its Bag state every frame
 * (Task_BagMenu_HandleInput copies them out of its list menu), and the pocket's items in the save's bag pockets
 * (quantities XORed with the save's key).
 * C: a snapshot is the const struct Gen3Mem* (core/gen3/README.md, "Snapshots and live reads").
 */
struct BagReader {
	const struct BagRelease* release;
	int64_t gMain;
	/** gPaletteFade (see [com.khumam.gbaduo.gen3.MenuFade]); 0: not known (no fade followed). */
	int64_t paletteFade;
	bool emerald;
	/** The places the Bag is rebuilt for: opened from the start menu or a battle (not a shop, the PC, a party Give). */
	int32_t shownLocations[2];
	int32_t shownLocationsSize;
};

/* The constructor; paletteFade's default was 0. release stays the caller's. */
void BagReader_init(struct BagReader* r, const struct BagRelease* release, int64_t gMain, int64_t paletteFade);

/** The game is on the Bag's screen (its list or anything over it). */
bool BagReader_onBagScreen(const struct BagReader* r, const struct Gen3Mem* snapshot);

/** The u32 at gPaletteFade + 4 (the fade's amount and colour), 0 when not known. */
int64_t BagReader_fade(const struct BagReader* r, const struct Gen3Mem* snapshot);

enum BagReader_Phase BagReader_phase(const struct BagReader* r, const struct Gen3Mem* snapshot);

/**
 * The Bag's item list as [snapshot] has it; null when the game isn't on it ([phase] not LIST or POPUP). Under a
 * popup ([BagView.popup]) the list is as the player left it: the Bag's state keeps its pocket, scroll and cursor.
 * C: false for null, else true and the view in out.
 */
bool BagReader_view(const struct BagReader* r, const struct Gen3Mem* snapshot, struct BagView* out);

/* ---- companion object ---- */

/** Rows the game's list shows at most (FR / LG 6, Emerald MAX_ITEMS_SHOWN 8). */
#define BagReader_FRLG_SHOWN 6
#define BagReader_EMERALD_SHOWN 8

#endif
