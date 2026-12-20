/* PartyRelease.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/party/PartyRelease.kt (the comments on the
 * fields are in PartyRelease.h). */
#include "party/PartyRelease.h"

#include <string.h>

/* setOf(a, b, ..): the Set's items in their order, and their count (a constant table). */
#define SET(field, ...) \
	.field = (const int64_t[]) { __VA_ARGS__ }, \
	.field##Size = (int32_t) (sizeof((const int64_t[]) { __VA_ARGS__ }) / sizeof(int64_t))

const struct PartyRelease PartyRelease_FIRERED_11 = {
	.party = 0x02024284, .partyCount = 0x02024029, .partyMenu = 0x0203B0A0, .partyMenuInternal = 0x0203B09C, .partyMenuBoxes = 0x0203B0B4,
	.sprites = 0x0202063C, .tasks = 0x03005090, .stringVar4 = 0x02021D18,
	.chooseMonTask = 0x0811FBA1, .closeTask = 0x0811FB2D, .initCb2 = 0x0811EC49, .updateCb2 = 0x0811EC19,
	.bgGfx = 0x08E82700, .bgPal = 0x08E829C8, .bgTilemap = 0x08E82AB0,
	.pokeballGfx = 0x08E82BE8, .pokeballPal = 0x08E82E7C, .statusGfx = 0x08E82EA0, .statusPal = 0x08E830A4,
	.heldItemGfx = 0x0845A40C, .heldItemPal = 0x0845A44C,
	.slotMain = 0x0845A1E0, .slotMainNoHp = 0x0845A226, .slotWide = 0x0845A26C, .slotWideNoHp = 0x0845A2A2,
	.slotWideEmpty = 0x0845A2D8, .cancelTilemap = 0x0845A040, .infoRects = 0x08459F24, .spriteCoords = 0x08459F64,
	.iconTable = 0x083D3810, .iconPaletteIndices = 0x083D3EF0, .iconPaletteTable = 0x083D40A8,
	.speciesNames = 0x08245F50, .speciesInfo = 0x082547F4,
	.eggNickname = 0x08415AD2, .levelText = 0x08416293, .slashText = 0x0841627C, .maleText = 0x0841628F,
	.femaleText = 0x08416291, .cancelText = 0x08416231, .actionStrings = 0x0845A348,
	.stdFrameGfx = 0x08471AAC, .hasStdFrameGfx = true, .messagePalette = 0x08471E4C + 3 * 32, .userFrame = false, .messageY = 2,
	.numberPad = 0x00, .letterSpacing = false, .noMonPalette = false,
	SET(preGameCb2s, 0x080EC835LL, 0x080EC879LL, 0x08078929LL, 0x08078BB1LL, 0x0800C315LL, 0x0800C2E9LL),
};

const struct PartyRelease PartyRelease_LEAFGREEN_11 = {
	.party = 0x02024284, .partyCount = 0x02024029, .partyMenu = 0x0203B0A0, .partyMenuInternal = 0x0203B09C, .partyMenuBoxes = 0x0203B0B4,
	.sprites = 0x0202063C, .tasks = 0x03005090, .stringVar4 = 0x02021D18,
	.chooseMonTask = 0x0811FB79, .closeTask = 0x0811FB05, .initCb2 = 0x0811EC21, .updateCb2 = 0x0811EBF1,
	.bgGfx = 0x08E82780, .bgPal = 0x08E82A48, .bgTilemap = 0x08E82B30,
	.pokeballGfx = 0x08E82C68, .pokeballPal = 0x08E82EFC, .statusGfx = 0x08E82F20, .statusPal = 0x08E83124,
	.heldItemGfx = 0x08459E3C, .heldItemPal = 0x08459E7C,
	.slotMain = 0x08459C10, .slotMainNoHp = 0x08459C56, .slotWide = 0x08459C9C, .slotWideNoHp = 0x08459CD2,
	.slotWideEmpty = 0x08459D08, .cancelTilemap = 0x08459A70, .infoRects = 0x08459954, .spriteCoords = 0x08459994,
	.iconTable = 0x083D364C, .iconPaletteIndices = 0x083D3D2C, .iconPaletteTable = 0x083D3EE4,
	.speciesNames = 0x08245F2C, .speciesInfo = 0x082547D0,
	.eggNickname = 0x0841590E, .levelText = 0x084160CF, .slashText = 0x084160B8, .maleText = 0x084160CB,
	.femaleText = 0x084160CD, .cancelText = 0x0841606D, .actionStrings = 0x08459D78,
	.stdFrameGfx = 0x08471398, .hasStdFrameGfx = true, .messagePalette = 0x08471738 + 3 * 32, .userFrame = false, .messageY = 2,
	.numberPad = 0x00, .letterSpacing = false, .noMonPalette = false,
	SET(preGameCb2s, 0x080EC80DLL, 0x080EC851LL, 0x08078929LL, 0x08078BB1LL, 0x0800C315LL, 0x0800C2E9LL),
};

const struct PartyRelease PartyRelease_EMERALD = {
	.party = 0x020244EC, .partyCount = 0x020244E9, .partyMenu = 0x0203CEC8, .partyMenuInternal = 0x0203CEC4, .partyMenuBoxes = 0x0203CEDC,
	.sprites = 0x02020630, .tasks = 0x03005E00, .stringVar4 = 0x02021FC4,
	.chooseMonTask = 0x081B1371, .closeTask = 0x081B12F9, .initCb2 = 0x081B01E1, .updateCb2 = 0x081B01B1,
	.bgGfx = 0x08D967EC, .bgPal = 0x08D96AB4, .bgTilemap = 0x08D96BA0,
	.pokeballGfx = 0x08D96CD8, .pokeballPal = 0x08D96F6C, .statusGfx = 0x08D96F90, .statusPal = 0x08D97188,
	.heldItemGfx = 0x08615E30, .heldItemPal = 0x08615E70,
	.slotMain = 0x08615988, .slotMainNoHp = 0x086159CE, .slotWide = 0x08615A14, .slotWideNoHp = 0x08615A4A,
	.slotWideEmpty = 0x08615A80, .cancelTilemap = 0x086157E0, .infoRects = 0x086156C4, .spriteCoords = 0x08615704,
	.iconTable = 0x0857BCA8, .iconPaletteIndices = 0x0857C388, .iconPaletteTable = 0x0857C540,
	.speciesNames = 0x083185C8, .speciesInfo = 0x083203CC,
	.eggNickname = 0x085E8264, .levelText = 0x085E8D4D, .slashText = 0x085E8D3E, .maleText = 0x085E8D49,
	.femaleText = 0x085E8D4B, .cancelText = 0x085E8CF0, .actionStrings = 0x08615AF4,
	.stdFrameGfx = 0, .hasStdFrameGfx = false, .messagePalette = 0x0860F074, .userFrame = true, .messageY = 1,
	.numberPad = 0x77, .letterSpacing = true, .noMonPalette = true,
	SET(preGameCb2s, 0x0816CEADLL, 0x0816CF0DLL, 0x080AA7A5LL, 0x080AAB2DLL, 0x0802F6DDLL, 0x0802F6B1LL),
};

const struct PartyRelease* PartyRelease_of(const char* gameName) {
	if (strcmp(gameName, "FireRed 1.1") == 0) {
		return &PartyRelease_FIRERED_11;
	}
	if (strcmp(gameName, "LeafGreen 1.1") == 0) {
		return &PartyRelease_LEAFGREEN_11;
	}
	if (strcmp(gameName, "Emerald") == 0) {
		return &PartyRelease_EMERALD;
	}
	return NULL;
}
