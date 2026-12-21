/* BattleButtons.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/BattleButtons.kt. */
#ifndef GEN3_BATTLE_BUTTONS_H
#define GEN3_BATTLE_BUTTONS_H

#include "Gen3Assets.h"
#include "Gen3BattleLayout.h"
#include "kotlin.h"

#include <stdbool.h>
#include <stdint.h>

struct BandState;

/* C: the constructor's two lambdas, `moveNames: (Int) -> List<Int>` and `moveType: (Int) -> Int`, each called with
 * the context the constructor was given (BattleBandBuilder's take the same). A move name is a ByteArray of the game's
 * bytes, valid as long as whatever context stands for. */
typedef struct ByteArray (*BattleMoveNames)(const void* context, int32_t id);
typedef int32_t (*BattleMoveType)(const void* context, int32_t id);

/* C: labels' bounds. The battle menu's string is under 64 bytes (Gen3Assets reads a string from 64, its end mark one
 * of them), so a label has at most 63 and there are at most 32 (each a byte at least, a break between two). */
#define BattleButtons_LABEL_MAX 63
#define BattleButtons_LABELS_MAX 32

/* One of labels: a List<Int> of the game's bytes. */
struct BattleButtonsLabel {
	uint8_t data[BattleButtons_LABEL_MAX];
	int32_t size;
};

/**
 * The battle's command and move buttons for the bottom screen, from the game's own art only: each button is a party
 * menu slot box (gPartyMenuBg_Gfx, the wide slot without an HP bar, stretched tile by tile) in the party menu's own box
 * colours, the one under the game's cursor in its current-selection colours (party_menu.c's palette tables). The text
 * is the battle's (the menu string, move names, PP) in its normal font, printed in the box's colours as the party menu
 * prints a name; a move's type is the summary screen's type icon. Draws into a picture [width] pixels wide.
 *
 * C: pictures (an IntArray of ARGB) are uint32_t, as the Kotlin's Ints hold them (0xAARRGGBB).
 */
struct BattleButtons {
	const struct Gen3Assets* assets;
	BattleMoveNames moveNames;
	BattleMoveType moveType;
	const void* moves; /* the context of moveNames and moveType */
	const struct Gen3Font* font;
	int32_t spacing;
	uint32_t normal[16];
	uint32_t selected[16];

	/** FIGHT, BAG, POKéMON, RUN: the battle menu's string cut at its line break and its CLEAR_TO codes. */
	struct BattleButtonsLabel labels[BattleButtons_LABELS_MAX];
	int32_t labelsSize;
	/** Yes, No: gText_BattleYesNoChoice cut at its line break. */
	struct BattleButtonsLabel yesNoLabels[2];
	int32_t yesNoLabelsSize;
};

/* The constructor. assets and what moves stands for stay the caller's, for as long as the buttons are used. */
void BattleButtons_init(struct BattleButtons* buttons, const struct Gen3Assets* assets, BattleMoveNames moveNames,
                        BattleMoveType moveType, const void* moves);

/** Command [command] (0 FIGHT, 1 BAG, 2 POKéMON, 3 RUN) in [box], [chosen] when the game's cursor is on it. */
void BattleButtons_command(const struct BattleButtons* buttons, uint32_t* out, int32_t width, const struct Box* box,
                           int32_t command, bool chosen);

/** Battle Yes/No choice [choice] (0 YES, 1 NO) in [box], [chosen] when the game's cursor is on it. */
void BattleButtons_yesNo(const struct BattleButtons* buttons, uint32_t* out, int32_t width, const struct Box* box,
                         int32_t choice, bool chosen);

/**
 * Move [i] of [state] in [box]: its name, and under it its type icon, "PP" and the PP left and maximum (in the game's
 * PP colours once it runs low); [chosen] when the game's cursor is on it. A slot without a move shows the game's "-".
 */
void BattleButtons_move(const struct BattleButtons* buttons, uint32_t* out, int32_t width, const struct Box* box,
                        const struct BandState* state, int32_t i, bool chosen);

/** The widest a move cell's two lines get (the name, or the icon, "PP" and "99/99"), padding included. */
int32_t BattleButtons_moveWidth(const struct BattleButtons* buttons, int32_t id);

int32_t BattleButtons_labelWidth(const struct BattleButtons* buttons, int32_t command);

int32_t BattleButtons_yesNoLabelWidth(const struct BattleButtons* buttons, int32_t choice);

#endif
