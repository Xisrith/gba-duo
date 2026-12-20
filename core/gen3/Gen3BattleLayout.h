/* Gen3BattleLayout.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3BattleLayout.kt.
 *
 * Step A has only what Gen3Game needs: BandWindow's fields and BAND_ROWS, BattleWindows and its three values. Step B
 * translates the rest of the file here, in its order (BandWindow's interior getters, Box, WindowDraw,
 * Gen3BattleLayout). */
#ifndef GEN3_BATTLE_LAYOUT_H
#define GEN3_BATTLE_LAYOUT_H

#include <stdbool.h>
#include <stdint.h>

/**
 * A window of the game's battle UI inside the split band (the frame's bottom 48 rows), in band pixels: its frame is
 * [left]..[right) x 0..48 with borders [borderX] (left and right) and [borderTop] / [borderBottom]. With [mirrorRight]
 * the band has no right border here (another window covers it) and the left one, mirrored, stands in (the game's
 * frames are symmetric). [interiorRight] ends the inside (exclusive): the text and cursor the game drew.
 */
struct BandWindow {
	int32_t left;
	int32_t right;
	int32_t borderX;
	int32_t borderTop;
	int32_t borderBottom;
	int32_t interiorRight; /* default right - borderX */
	bool mirrorRight;      /* default false */
};

#define BandWindow_BAND_ROWS 48

/** The battle's windows for one engine, measured from its own pixels in a headless mGBA (FR/LG, Emerald, R/S). */
struct BattleWindows {
	/** The message box while the command menu covers its right part, and alone (both its borders showing). */
	struct BandWindow messageBeside;
	struct BandWindow messageAlone;
	struct BandWindow actions;
	struct BandWindow moves;
	struct BandWindow moveInfo;
};

extern const struct BattleWindows BattleWindows_FRLG;
extern const struct BattleWindows BattleWindows_EMERALD;
extern const struct BattleWindows BattleWindows_RS;

#endif
