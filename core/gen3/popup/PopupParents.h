/* PopupParents.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/popup/PopupParents.kt. */
#ifndef GEN3_POPUP_POPUP_PARENTS_H
#define GEN3_POPUP_POPUP_PARENTS_H

#include "popup/Popups.h"

/**
 * The rebuilt screens the popups go over, per release family: which of the game's windows each screen draws itself
 * (pret InitWindows of the Bag and the party menu; checked in a headless mGBA, tools/popups/winlist.py), and which
 * print into one of its boxes.
 */

/**
 * FR / LG Bag (sDefaultBagWindowsStd): the list, the description (hidden while a popup is up), the pocket name. Its
 * popups have windows of their own, messages too; the quantity's arrows are sprites that go with it.
 */
extern const struct PopupParent PopupParents_FRLG_BAG;

/**
 * Emerald Bag (sDefaultBagWindows): the list, the pocket name. The description window takes the Bag's messages
 * ("X is selected.", "Toss out how many…"), printed into the rebuilt description box (its text at the box's 3, 3 as
 * the rebuilt description's: the window prints at 3, 1). A TM's item menu shows TYPE / POWER / ACCURACY / PP (the
 * WIN_TMHM_INFO_ICONS and WIN_TMHM_INFO pair, 48 rows: more than the description box holds) in place of the
 * description: a box of its own where the game has it, over the icon box.
 */
extern const struct PopupParent PopupParents_EMERALD_BAG;

/**
 * The party menu, single layout (both families): the six slots, CANCEL; the one-line prompt (its width by the
 * message) prints into the rebuilt prompt box (17 tiles at 1, 17: inside 8..144).
 */
extern const struct PopupParent PopupParents_PARTY;

#endif
