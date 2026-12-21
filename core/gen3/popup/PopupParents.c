/* PopupParents.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/popup/PopupParents.kt (the comments on
 * the screens are in PopupParents.h). */
#include "popup/PopupParents.h"

/* The lists and maps of each parent, before it (C: a constant table's items are named arrays). */

static const struct WindowKey FRLG_BAG_OWN[] = { { 0, 11, 1, 18, 12 }, { 0, 5, 14, 25, 6 }, { 0, 1, 1, 9, 2 } };
static const struct PopupParentMessagesEntry FRLG_BAG_MESSAGES[] = { { { 0, 2, 15, 26, 4 }, { .side = 2 } } };

const struct PopupParent PopupParents_FRLG_BAG = {
	.own = FRLG_BAG_OWN,
	.ownSize = 3,
	.messages = FRLG_BAG_MESSAGES,
	.messagesSize = 1,
	.carrySprites = true,
};

static const struct WindowKey EMERALD_BAG_OWN[] = { { 0, 14, 2, 15, 16 }, { 0, 4, 1, 8, 2 } };
static const struct PopupParentSlotsEntry EMERALD_BAG_SLOTS[] = {
	{ { 0, 0, 13, 14, 6 }, { .x = 6, .y = 122, .room = 199, .lines = 2, .pitch = 16, .reflow = true } },
};
static const struct WindowKey EMERALD_BAG_PANEL_0[] = { { 0, 1, 13, 5, 6 }, { 0, 7, 13, 4, 6 } };
static const struct Panel EMERALD_BAG_PANELS[] = { { EMERALD_BAG_PANEL_0, 2, .x = 8, .y = 104 } };
static const struct PopupParentMessagesEntry EMERALD_BAG_MESSAGES[] = { { { 1, 2, 15, 27, 4 }, { .side = 2 } } };

const struct PopupParent PopupParents_EMERALD_BAG = {
	.own = EMERALD_BAG_OWN,
	.ownSize = 2,
	.slots = EMERALD_BAG_SLOTS,
	.slotsSize = 1,
	.panels = EMERALD_BAG_PANELS,
	.panelsSize = 1,
	.messages = EMERALD_BAG_MESSAGES,
	.messagesSize = 1,
};

static const struct WindowKey PARTY_OWN[] = { { 0, 1, 3, 10, 7 }, { 0, 12, -1, 18, 3 }, { 0, 24, 17, 6, 2 } };
static const struct PopupParentSlotsEntry PARTY_SLOTS[] = {
	{ { 2, 1, 17, -1, 2 }, { .x = 8, .y = 136, .room = 136, .lines = 1, .pitch = 16, .reflow = false } },
};
static const struct PopupParentMessagesEntry PARTY_MESSAGES[] = { { { 2, 1, 15, 28, 4 }, { .side = 1 } } };

const struct PopupParent PopupParents_PARTY = {
	.own = PARTY_OWN,
	.ownSize = 3,
	.slots = PARTY_SLOTS,
	.slotsSize = 1,
	.messages = PARTY_MESSAGES,
	.messagesSize = 1,
};
