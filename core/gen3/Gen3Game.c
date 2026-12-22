/* Gen3Game.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3Game.kt (the comments on the types are in
 * Gen3Game.h). The companion's private functions frlg and rs are macros here, so KNOWN is a constant table built the
 * same way. */
#include "Gen3Game.h"

#include <stdio.h>
#include <string.h>

/* ---- Gen3Game's companion object ---- */

#define frlg(name_, moveNames_, battleMoves_, ui_, menus_, levelUpScript, transitionTask_) \
	{ \
		.name = (name_), .gMain = 0x030030F0, .inBattleOffset = 0x439, .battleMainCb2 = 0x08011115, \
		.battleMons = 0x02023BE4, .bufferA = 0x02022BC4, .execFlags = 0x02023BC8, .actionCursor = 0x02023FF8, \
		.moveCursor = 0x02023FFC, .battleCommunication = 0x02023E82, .yesNoCursor = 0, .battleText = 0x0202298C, \
		.moveNames = (moveNames_), .battleMoves = (battleMoves_), \
		.windows = &BattleWindows_FRLG, .ui = (ui_), .menus = (menus_), \
		.levelUp = &(const struct Gen3LevelUp) { .scriptInstr = 0x02023D74, .script = (levelUpScript), \
			.battleScripting = 0x02023FC4, .battleStruct = 0x02023FE8, .battleResources = 0x02023FF4, .party = 0x02024284 }, \
		.battleTop = &BattleTop_FRLG, \
		.battleTransition = &(const struct Gen3BattleTransition) { .tasks = 0x03005090, \
			.transitionTask = (transitionTask_), .battleTypeFlags = 0x02022B4C }, \
		.overworldTop = &OverworldTop_FRLG, .titleTop = &TitleTop_FRLG, \
	}

/* Ruby / Sapphire 1.2: Task_BattleTransitionMain is at the same place in both (pokeruby_rev2 / pokesapphire_rev2). [release]
 * names the tables of the release (OverworldTop_RUBY_12, ...). */
static const struct Gen3LevelUpFixed RS_LEVEL_UP_FIXED = {
	.boxState = 0x0201609C, .learnMoveState = 0x0201601A, .expGetter = 0x02016018, .statsBefore = 0x02017180,
	.shownFirst = 1, .shownLast = 2, .page2 = 2,
};

#define rs(name_, moveNames_, battleMoves_, levelUpScript, release) \
	{ \
		.name = (name_), .gMain = 0x03001770, .inBattleOffset = 0x43D, .battleMainCb2 = 0x0800F809, \
		.battleMons = 0x02024A80, .bufferA = 0x02023A60, .execFlags = 0x02024A64, .actionCursor = 0x02024E60, \
		.moveCursor = 0x02024E64, .battleCommunication = 0x02024D1E, .yesNoCursor = 0, .battleText = 0x020238CC, \
		.moveNames = (moveNames_), .battleMoves = (battleMoves_), \
		.windows = &BattleWindows_RS, .ui = &Gen3UiAddresses_##release, .menus = &Gen3Menus_##release, \
		.levelUp = &(const struct Gen3LevelUp) { .scriptInstr = 0x02024C10, .script = (levelUpScript), \
			.battleScripting = 0, .battleStruct = 0, .battleResources = 0, .party = 0x03004360, \
			.fixed = &RS_LEVEL_UP_FIXED }, \
		.battleTop = &BattleTop_RS, \
		.battleTransition = &(const struct Gen3BattleTransition) { .tasks = 0x03004B20, \
			.transitionTask = 0x0811AB71, .battleTypeFlags = 0x020239F8 }, \
		.overworldTop = &OverworldTop_##release, .titleTop = &TitleTop_##release, \
	}

static const struct {
	const char* key;
	struct Gen3Game value;
} KNOWN[] = {
	{ "BPRE/1", frlg("FireRed 1.1", /* moveNames = */ 0x08247104, /* battleMoves = */ 0x08250C74,
	                 &Gen3UiAddresses_FIRERED_11, &Gen3Menus_FIRERED_11, /* levelUpScript = */ 0x081D8A65,
	                 /* transitionTask = */ 0x080D098D) },
	{ "BPGE/1", frlg("LeafGreen 1.1", 0x082470E0, 0x08250C50, &Gen3UiAddresses_LEAFGREEN_11, &Gen3Menus_LEAFGREEN_11,
	                 0x081D8A41, 0x080D0961) },
	{ "BPEE/0", {
		.name = "Emerald", .gMain = 0x030022C0, .inBattleOffset = 0x439, .battleMainCb2 = 0x08038421,
		.battleMons = 0x02024084,
		.bufferA = 0x02023064, .execFlags = 0x02024068, .actionCursor = 0x020244AC, .moveCursor = 0x020244B0,
		.battleCommunication = 0x02024332, .yesNoCursor = 0x02024064,
		.battleText = 0x02022E2C, .moveNames = 0x0831977C, .battleMoves = 0x0831C898, .windows = &BattleWindows_EMERALD,
		.ui = &Gen3UiAddresses_EMERALD,
		.menus = &Gen3Menus_EMERALD,
		.levelUp = &(const struct Gen3LevelUp) { .scriptInstr = 0x02024214, .script = 0x082DABBD,
			.battleScripting = 0x02024474, .battleStruct = 0x0202449C, .battleResources = 0x020244A8, .party = 0x020244EC },
		.battleTop = &BattleTop_EMERALD,
		.battleTransition = &(const struct Gen3BattleTransition) { .tasks = 0x03005E00,
			.transitionTask = 0x08145FA9, .battleTypeFlags = 0x02022FEC },
		.overworldTop = &OverworldTop_EMERALD, .titleTop = &TitleTop_EMERALD,
	} },
	{ "AXVE/2", rs("Ruby 1.2", /* moveNames = */ 0x081F8338, /* battleMoves = */ 0x081FB144,
	               /* levelUpScript = */ 0x081D8F0B, RUBY_12) },
	{ "AXPE/2", rs("Sapphire 1.2", 0x081F82C8, 0x081FB0D4, 0x081D8E9B, SAPPHIRE_12) },
};

/* KNOWN["$gameCode/$revision"] */
const struct Gen3Game* Gen3Game_detect(const char* gameCode, int32_t revision) {
	char key[64];
	int n = snprintf(key, sizeof(key), "%s/%d", gameCode, (int) revision);
	if (n < 0 || (size_t) n >= sizeof(key)) {
		return NULL; /* longer than any key */
	}
	for (size_t i = 0; i < sizeof(KNOWN) / sizeof(KNOWN[0]); ++i) {
		if (strcmp(KNOWN[i].key, key) == 0) {
			return &KNOWN[i].value;
		}
	}
	return NULL;
}

/* ---- BattleTop ---- */

bool BattleTop_equals(const struct BattleTop* a, const struct BattleTop* b) {
	if (a == NULL || b == NULL) {
		return a == b;
	}
	return a->period == b->period && a->dx == b->dx && a->dy == b->dy;
}

/* ---- BattleTop's companion object ---- */

const struct BattleTop BattleTop_FRLG = { .period = 4, .dx = 108, .dy = -46 };
const struct BattleTop BattleTop_EMERALD = { .period = 8, .dx = 112, .dy = -53 };
/* Ruby / Sapphire: the battle terrains Emerald took over, laid out the same way (BG3CNT 0x5A0B, 8-row stripes). */
const struct BattleTop BattleTop_RS = { .period = 8, .dx = 112, .dy = -53 };

const struct OverworldTop OverworldTop_FRLG = {
	.gMain = 0x030030F0u,
	.inBattleOffset = 0x439u,
	.overworldCb2 = 0x080565C9u,
	.backupMapLayout = 0x03005040u,
	.mapHeader = 0x02036DFCu,
	.saveBlock1Ptr = 0x03005008u,
	.saveBlock1 = 0,
	.objectEvents = 0x02036E38u,
	.sprites = 0x0202063Cu,
	.spriteCoordOffsetX = 0x02021BC8u,
	.spriteCoordOffsetY = 0x02021BCAu,
	.primaryMetatiles = 640u,
	.isFrlg = true,
};

const struct OverworldTop OverworldTop_EMERALD = {
	.gMain = 0x030022C0u,
	.inBattleOffset = 0x439u,
	.overworldCb2 = 0x08085E5Du,
	.backupMapLayout = 0x03005DC0u,
	.mapHeader = 0x02037318u,
	.saveBlock1Ptr = 0x03005D8Cu,
	.saveBlock1 = 0,
	.objectEvents = 0x02037350u,
	.sprites = 0x02020630u,
	.spriteCoordOffsetX = 0x02021BBCu,
	.spriteCoordOffsetY = 0x02021BBEu,
	.primaryMetatiles = 512u,
	.isFrlg = false,
};

/* Ruby / Sapphire 1.2 (pokeruby_rev2 / pokesapphire_rev2): gSaveBlock1 at a fixed address (no pointer),
 * gSpriteCoordOffsetX / Y two variables, u16 metatile attributes and 512 primary metatiles as Emerald. Only
 * CB2_Overworld differs between the two. */
#define rsOverworld(overworldCb2_) \
	{ \
		.gMain = 0x03001770u, .inBattleOffset = 0x43Du, .overworldCb2 = (overworldCb2_), \
		.backupMapLayout = 0x03004870u, .mapHeader = 0x0202E828u, .saveBlock1Ptr = 0, .saveBlock1 = 0x02025734u, \
		.objectEvents = 0x030048A0u, .sprites = 0x02020004u, .spriteCoordOffsetX = 0x030024D0u, \
		.spriteCoordOffsetY = 0x030027E0u, .primaryMetatiles = 512u, .isFrlg = false, \
	}

const struct OverworldTop OverworldTop_RUBY_12 = rsOverworld(0x080543C5u);
const struct OverworldTop OverworldTop_SAPPHIRE_12 = rsOverworld(0x080543C9u);

/* ---- TitleTop's companion object ---- */

/* FR 1.1 and LG 1.1 share the exact same title_screen.c and main_menu.c callback addresses:
 * CB2_InitTitleScreen = 0x08078929, MainCB2 = 0x08078BB1, CB2_InitMainMenu = 0x0800C315, MainCB2_MainMenu = 0x0800C2E9. */
const struct TitleTop TitleTop_FRLG = {
	.titleMode = TitleTop_FRLG_MODE,
	.titleInitCb2 = 0x08078929,
	.titleMainCb2 = 0x08078BB1,
	.titleExitCb2 = 0,
	.menuInitCb2 = 0x0800C315,
	.menuMainCb2 = 0x0800C2E9,
};

/* Emerald: CB2_InitTitleScreen = 0x080AA7A5, MainCB2 = 0x080AAB2D, CB2_GoToMainMenu = 0x080AAEB9,
 * CB2_InitMainMenu = 0x0802F6DD, MainCB2_MainMenu = 0x0802F6B1. */
const struct TitleTop TitleTop_EMERALD = {
	.titleMode = TitleTop_EMERALD_MODE,
	.titleInitCb2 = 0x080AA7A5,
	.titleMainCb2 = 0x080AAB2D,
	.titleExitCb2 = 0x080AAEB9,
	.menuInitCb2 = 0x0802F6DD,
	.menuMainCb2 = 0x0802F6B1,
};

/* Ruby / Sapphire 1.2: the title screen is laid out as Emerald's (mode 1: BG0 and BG1 the backdrop art, BG2 the
 * affine logo). CB2_InitTitleScreen, MainCB2 and CB2_GoToMainMenu are four bytes further on in Sapphire;
 * CB2_InitMainMenu = 0x080096F1 and CB2_MainMenu = 0x080096C5 in both. */
#define rsTitle(titleInitCb2_, titleMainCb2_, titleExitCb2_) \
	{ \
		.titleMode = TitleTop_EMERALD_MODE, .titleInitCb2 = (titleInitCb2_), .titleMainCb2 = (titleMainCb2_), \
		.titleExitCb2 = (titleExitCb2_), .menuInitCb2 = 0x080096F1, .menuMainCb2 = 0x080096C5, \
	}

const struct TitleTop TitleTop_RUBY_12 = rsTitle(0x0807C111, 0x0807C475, 0x0807C795);
const struct TitleTop TitleTop_SAPPHIRE_12 = rsTitle(0x0807C115, 0x0807C479, 0x0807C799);

/* ---- Gen3LevelUp ---- */

int64_t Gen3LevelUp_drawBox(const struct Gen3LevelUp* levelUp) {
	return levelUp->script + 12;
}
