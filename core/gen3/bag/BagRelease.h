/* BagRelease.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/bag/BagRelease.kt. */
#ifndef GEN3_BAG_BAG_RELEASE_H
#define GEN3_BAG_BAG_RELEASE_H

#include <stdint.h>

/* C: the nested enum, declared before the class that holds it. */
enum BagRelease_Kind { BagRelease_Kind_FRLG, BagRelease_Kind_EMERALD };

/**
 * Where the Bag lives in one ROM release: its state in RAM and its art in the ROM. From the pret symbol files of the
 * exact releases (pokefirered_rev1, pokeleafgreen_rev1, pokeemerald), each checked in a headless mGBA against the
 * game's own Bag screen (gba-duo-research/tools/bagui: the RAM while the Bag is open, its frames).
 */
struct BagRelease {
	enum BagRelease_Kind kind;
	/** CB2_BagMenuRun (| 1): gMain.callback2 while the Bag screen runs (from a battle or the start menu). */
	int64_t bagRun;
	/** gTasks: 16 tasks of 0x28 bytes (func at +0, isActive at +4, data[16] at +8). */
	int64_t tasks;
	/**
	 * FR / LG gBagMenuState (pocket u16 at +6, itemsAbove[3] = the cursor's row at +8, cursorPos[3] = the scroll at
	 * +0xE); Emerald gBagPosition (location at +4, pocket at +5, cursorPosition[5] at +8, scrollPosition[5] at +0x12).
	 * FR / LG: location at +4 too.
	 */
	int64_t state;
	/** gBagPockets: {ItemSlot *itemSlots; u8 capacity} per pocket, the game's pocket order. */
	int64_t pockets;
	/** gSaveBlock1Ptr (registeredItem at [registeredOffset]) and gSaveBlock2Ptr (playerGender at +8, the key at [keyOffset]). */
	int64_t saveBlock1Ptr;
	int64_t saveBlock2Ptr;
	int32_t registeredOffset;
	int32_t keyOffset;
	/** Task_BagMenu_HandleInput (| 1): the item list taking the player's buttons. */
	int64_t listTask;
	/** FR / LG Task_AnimateSwitchPockets, Emerald Task_SwitchBagPocket (| 1): a pocket switch under way (direction in data[11]). */
	int64_t switchTask;
	/** The tasks that fade the Bag out once closed (| 1): whatever shows stays meanwhile.
	 * C: the Set's items in its order, and their count. */
	const int64_t* exitTasks;
	int32_t exitTasksSize;
	/** gItems (0x2C bytes each: name[14], description pointer at +0x14, importance at +0x18). */
	int64_t items;
	/** The item icon table: {tiles, palette} pointers per item, the last entry the return arrow (CANCEL / CLOSE BAG). */
	int64_t iconTable;
	int32_t iconCount;
	/** The Bag's background: tiles, tilemap, palettes (LZ77), and the female player's palettes. */
	int64_t bgTiles;
	int64_t bgMap;
	int64_t bgPalette;
	int64_t bgPaletteFemale;
	/** The bag's sprite sheet (64x64 frames, LZ77) for each player, and its palette (LZ77). */
	int64_t bagMale;
	int64_t bagFemale;
	int64_t bagPalette;
	/** FR / LG sBagWindowPalF: BG palette 15, the windows' text colours (raw); 0 in Emerald (palette 1 of the background). */
	int64_t windowPalette;
	/** The red scroll / pocket arrows: a 16x16 sprite sheet (LZ77, left then up) and its palette (raw). */
	int64_t arrowTiles;
	int64_t arrowPalette;
	/** The pocket names (a pointer per pocket). */
	int64_t pocketNames;
	int32_t pocketCount;
	/** The list's last row (FR / LG "CANCEL", Emerald "CLOSE BAG") and its description (FR / LG "CLOSE BAG"). */
	int64_t cancelLabel;
	int64_t cancelDescription;
	/** "×{STR_VAR_1}" for the quantities, and the list cursor "▶". */
	int64_t times;
	int64_t selector;
	/** The SELECT button picture shown on the registered key item (24x16, 4bpp tiles, window palette). */
	int64_t selectIcon;
	/**
	 * gSprites (0x44 bytes each: animNum at +0x2A, data[0] at +0x2E) and where the bag sprite's id is: FR / LG
	 * sItemMenuIconSpriteIds[0]; Emerald gBagMenu->spriteIds[0] ([bagMenuPtr] points to gBagMenu, ids at +0x804).
	 * During a pocket switch the bag sprite already shows the pocket it goes to (FR / LG its animNum, Emerald its
	 * data[0] - 1), while the game moves its own pocket index some frames later.
	 */
	int64_t sprites;
	int64_t bagSpriteId; /* default 0 */
	int64_t bagMenuPtr;  /* default 0 */
	// Emerald only.
	/** gText_ReturnToVar1 and gBagMenu_ReturnToStrings: CLOSE BAG's description by where the Bag was opened. */
	int64_t returnTo;       /* default 0 */
	int64_t returnToPlaces; /* default 0 */
	/** sTMHMMoves (u16 per TM / HM), gMoveNames (13 bytes each), the "No.xx" formats, the HM icon (16x16 4bpp). */
	int64_t tmhmMoves; /* default 0 */
	int64_t moveNames; /* default 0 */
	int64_t tmFormat;  /* default 0 */
	int64_t hmFormat;  /* default 0 */
	int64_t hmIcon;    /* default 0 */
	/** The Poké Ball by the pocket name (16x16 4bpp, raw) and its palette. */
	int64_t ballTiles;   /* default 0 */
	int64_t ballPalette; /* default 0 */
};

/* ---- companion object ---- */

extern const struct BagRelease BagRelease_FIRERED_11;
extern const struct BagRelease BagRelease_LEAFGREEN_11;
extern const struct BagRelease BagRelease_EMERALD;

/** The Bag of a release by its name in [com.khumam.gbaduo.gen3.Gen3Game]; null: not rebuilt (the mirror then).
 * C: NULL for null. */
const struct BagRelease* BagRelease_of(const char* gameName);

#endif
