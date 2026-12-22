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

/* Ruby / Sapphire 1.2 (pokeruby_rev2 / pokesapphire_rev2; gba-duo-research pret/rs-party-menus.md D): the RAM is at the
 * same places in both, the party menu's code 4 bytes further on in Sapphire, its data at places of each's own. */
#define rsParty(initCb2_, updateCb2_, heldItemGfx_, heldItemPal_, iconTable_, iconPaletteIndices_, iconPaletteTable_, \
                speciesNames_, speciesInfo_, eggNickname_, titleInit, titleMain, rs_) \
	{ \
		.party = 0x03004360, .partyCount = 0x03004350, .sprites = 0x02020004, .tasks = 0x03004B20, \
		.stringVar4 = 0x020234CC, .initCb2 = (initCb2_), .updateCb2 = (updateCb2_), \
		.bgGfx = 0x08E71354, .bgPal = 0x08E716A0, .bgTilemap = 0x08E71788, \
		.statusGfx = 0x08E72860, .statusPal = 0x08E72A50, .heldItemGfx = (heldItemGfx_), .heldItemPal = (heldItemPal_), \
		.iconTable = (iconTable_), .iconPaletteIndices = (iconPaletteIndices_), .iconPaletteTable = (iconPaletteTable_), \
		.speciesNames = (speciesNames_), .speciesInfo = (speciesInfo_), .eggNickname = (eggNickname_), \
		.userFrame = true, .numberPad = 0x00, \
		SET(preGameCb2s, 0x0813BA65LL, 0x0813BAA9LL, (titleInit), (titleMain), 0x080096F1LL, 0x080096C5LL), \
		.rs = (rs_), \
	}

static const struct PartyReleaseRs RUBY_12_RS = {
	.slotMain = 0x083769F0, .slotWide = 0x08376A3D, .slotWideEmpty = 0x08376A76, .hpBarGfx = 0x08E71894,
	.orderTextGfx = 0x08E71934, .font4Glyphs = 0x08EA6BC4, .font4Map = 0x081E6008, .font4Widths = 0x081E63D2,
	.fontPalette = 0x081E66CA,
};
static const struct PartyReleaseRs SAPPHIRE_12_RS = {
	.slotMain = 0x08376980, .slotWide = 0x083769CD, .slotWideEmpty = 0x08376A06, .hpBarGfx = 0x08E71894,
	.orderTextGfx = 0x08E71934, .font4Glyphs = 0x08EA6D70, .font4Map = 0x081E5F98, .font4Widths = 0x081E6362,
	.fontPalette = 0x081E665A,
};

const struct PartyRelease PartyRelease_RUBY_12 = rsParty(0x0806B481, 0x0806AEFD, 0x08376594, 0x083765D4, 0x083BBD3C,
	0x083BC41C, 0x083BC5D4, 0x081F7184, 0x081FEC30, 0x0842CC48, 0x0807C111LL, 0x0807C475LL, &RUBY_12_RS);
const struct PartyRelease PartyRelease_SAPPHIRE_12 = rsParty(0x0806B485, 0x0806AF01, 0x08376524, 0x08376564,
	0x083BBD98, 0x083BC478, 0x083BC630, 0x081F7114, 0x081FEBC0, 0x0842CCA8, 0x0807C115LL, 0x0807C479LL,
	&SAPPHIRE_12_RS);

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
	if (strcmp(gameName, "Ruby 1.2") == 0) {
		return &PartyRelease_RUBY_12;
	}
	if (strcmp(gameName, "Sapphire 1.2") == 0) {
		return &PartyRelease_SAPPHIRE_12;
	}
	return NULL;
}
