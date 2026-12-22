/* Gen3Menus.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3Menus.kt (the comments on the types are in
 * Gen3Menus.h).
 *
 * The companion's MenuScreens values are each three lists here (<name>_callbacks, <name>_battleCommands,
 * <name>_startMenuCallbacks), and MenuScreens.plus a macro that puts two of them one after the other: a constant
 * table, the same as the Kotlin's sum because no key or item is in both parts (a Map's plus would keep the first
 * place and take the second value; a Set's plus would drop the second copy). */
#include "Gen3Menus.h"

#include "kotlin.h"

#include <stddef.h>

/* A collection field and its Size from the items, in their order. */
#define ITEMS(field, type, ...) \
	.field = (const type[]) { __VA_ARGS__ }, \
	.field##Size = (int32_t) (sizeof((const type[]) { __VA_ARGS__ }) / sizeof(type))

/* MenuScreens' operator fun plus. */
#define MenuScreens_plus(a, b) \
	{ \
		ITEMS(callbacks, struct MenuScreensEntry, a##_callbacks, b##_callbacks), \
		ITEMS(battleCommands, int32_t, a##_battleCommands, b##_battleCommands), \
		ITEMS(startMenuCallbacks, int64_t, a##_startMenuCallbacks, b##_startMenuCallbacks), \
	}

#define FADE_ACTIVE 0x80000000LL /* declared after fadeSettled in the Kotlin; a macro must come first */

/* fadeSettled's (fade4 shr 6) is an arithmetic shift; masked to 5 bits it is the same as this logical one for every
 * fade4, without C's implementation-defined shift of a negative number. */
bool Gen3Menus_fadeSettled(int64_t fade4) {
	return (fade4 & FADE_ACTIVE) == 0 && (((uint64_t) fade4 >> 6) & 0x1F) == 0;
}

// ---- The Bag ----------------------------------------------------------------------------------------------

// The screen: CB2_BagMenuRun, the same from a battle and from the start menu (its setup, CB2_OpenBagMenu /
// CB2_Bag, is black and not mirrored on its own). Padding: FR / LG the dark blue of the bottom bar (colour 29),
// Emerald the purple of its stripes (colour 12), both along the frame's own edge. The way in: the battle's
// CONTROLLER_OPENBAG (21), the start menu's StartMenuBagCallback.
// The screens the Bag opens from its item menu that nothing rebuilds yet, mirrored too (the Bag hands over to
// the mirror on a mirrored screen; it closes through its exit fade first, as when going home): FR / LG the TM
// Case (CB2_SetUpTMCaseUI_Blocking, CB2_Idle) and the Berry Pouch (CB2_InitBerryPouch, CB2_BerryPouchIdle),
// Emerald the Pokéblock case (CB2_InitPokeblockMenu, CB2_PokeblockMenu); padding the backdrop.
#define FIRERED_11_BAG_callbacks \
	{ 0x08107F59LL, 29 }, { 0x0813190DLL, Gen3Menus_BACKDROP }, { 0x081318DDLL, Gen3Menus_BACKDROP }, \
	{ 0x0813CEA9LL, Gen3Menus_BACKDROP }, { 0x0813CE79LL, Gen3Menus_BACKDROP }
#define FIRERED_11_BAG_battleCommands 21
#define FIRERED_11_BAG_startMenuCallbacks 0x0806F495LL
#define LEAFGREEN_11_BAG_callbacks \
	{ 0x08107F31LL, 29 }, { 0x081318E5LL, Gen3Menus_BACKDROP }, { 0x081318B5LL, Gen3Menus_BACKDROP }, \
	{ 0x0813CE81LL, Gen3Menus_BACKDROP }, { 0x0813CE51LL, Gen3Menus_BACKDROP }
#define LEAFGREEN_11_BAG_battleCommands 21
#define LEAFGREEN_11_BAG_startMenuCallbacks 0x0806F495LL
#define EMERALD_BAG_callbacks \
	{ 0x081AAD5DLL, 12 }, { 0x0813594DLL, Gen3Menus_BACKDROP }, { 0x0813591DLL, Gen3Menus_BACKDROP }
#define EMERALD_BAG_battleCommands 21
#define EMERALD_BAG_startMenuCallbacks 0x0809FC25LL

// ---- The party menu and the Pokémon summary ----------------------------------------------------------------

// The party menu (CB2_InitPartyMenu, CB2_UpdatePartyMenu), the summary opened from it (FR / LG CB2_SetUpPSS,
// CB2_RunPokemonSummaryScreen; Emerald CB2_InitSummaryScreen, MainCB2) and the one-frame steps between them
// (CB2_PartyMenuFromStartMenu, CB2_ShowPokemonSummaryScreen, CB2_ReturnToPartyMenuFromSummaryScreen), so the
// mirror never drops out between the party and the summary. The battle's way back (the reshow screens) and the
// switch-out animation run outside these and are not mirrored. Padding: the party menu's border colour (BG
// colour 19 in all three); the summary's border (FR / LG colour 15, Emerald colour 14, the same on every page).
// Ways in: CONTROLLER_CHOOSEPOKEMON (22) in battle, StartMenuPokemonCallback from the start menu.

#define CHOOSE_POKEMON 22
#define PARTY_PADDING 19

#define FIRERED_11_PARTY_callbacks \
	{ 0x08126F29LL, PARTY_PADDING }, { 0x0811EC49LL, PARTY_PADDING }, { 0x0811EC19LL, PARTY_PADDING }, \
	{ 0x08122DF1LL, PARTY_PADDING }, { 0x08135CADLL, 15 }, { 0x08137F61LL, 15 }, { 0x08122E35LL, PARTY_PADDING }
#define FIRERED_11_PARTY_battleCommands CHOOSE_POKEMON
#define FIRERED_11_PARTY_startMenuCallbacks 0x0806F461LL
#define LEAFGREEN_11_PARTY_callbacks \
	{ 0x08126F01LL, PARTY_PADDING }, { 0x0811EC21LL, PARTY_PADDING }, { 0x0811EBF1LL, PARTY_PADDING }, \
	{ 0x08122DC9LL, PARTY_PADDING }, { 0x08135C85LL, 15 }, { 0x08137F39LL, 15 }, { 0x08122E0DLL, PARTY_PADDING }
#define LEAFGREEN_11_PARTY_battleCommands CHOOSE_POKEMON
#define LEAFGREEN_11_PARTY_startMenuCallbacks 0x0806F461LL
#define EMERALD_PARTY_callbacks \
	{ 0x081B7F35LL, PARTY_PADDING }, { 0x081B01E1LL, PARTY_PADDING }, { 0x081B01B1LL, PARTY_PADDING }, \
	{ 0x081B3829LL, PARTY_PADDING }, { 0x081BFAE5LL, 14 }, { 0x081BFAB5LL, 14 }, { 0x081B3895LL, PARTY_PADDING }
#define EMERALD_PARTY_battleCommands CHOOSE_POKEMON
#define EMERALD_PARTY_startMenuCallbacks 0x0809FBF1LL

// ---- Scenes the menus lead to (the top screen shows them) ----------------------------------------------------

// FR / LG: CB2_DoUseItemAnim and CB2_PSA (a medicine used from the field: the Pokémon on its own screen),
// CB2_BeginEvolutionScene / CB2_EvolutionSceneLoadGraphics / CB2_EvolutionSceneUpdate, CB2_OpenRegionMap /
// CB2_RegionMap (the Town Map and the Fly map), MainCB2_LoadFameChecker / MainCB2_FameCheckerMain,
// TeachyTvMainCallback / TeachyTvCallback, CB2_InitMailView / CB2_RunShowMailCB, CB2_EasyChatScreen.
#define FIRERED_11_SCENES \
	0x08124E59LL, 0x0811C775LL, 0x080CDD2DLL, 0x080CE0FDLL, 0x080CE725LL, 0x080C0115LL, 0x080C08C9LL, 0x0812C471LL, \
	0x0812C40DLL, 0x0815ACA5LL, 0x0815AC0DLL, 0x080BF125LL, 0x080BF37DLL, 0x080FEC85LL
#define LEAFGREEN_11_SCENES \
	0x08124E31LL, 0x0811C74DLL, 0x080CDD01LL, 0x080CE0D1LL, 0x080CE6F9LL, 0x080C00E9LL, 0x080C089DLL, 0x0812C449LL, \
	0x0812C3E5LL, 0x0815AC81LL, 0x0815ABE9LL, 0x080BF0F9LL, 0x080BF351LL, 0x080FEC5DLL
// Emerald: the evolution's three, CB2_OpenFlyMap / CB2_FlyMap, MCB2_InitRegionMapRegisters /
// MCB2_FieldUpdateRegionMap, CB2_InitBerryTagScreen / CB2_BerryTagScreen, CB2_InitMailRead / CB2_MailRead,
// CB2_EasyChatScreen.
#define EMERALD_SCENES \
	0x0813D9B1LL, 0x0813DD7DLL, 0x0813E3A5LL, 0x08124691LL, 0x081248D5LL, 0x081701C5LL, 0x08170275LL, 0x08177C85LL, \
	0x08177C55LL, 0x081219F1LL, 0x08121C65LL, 0x0811A279LL

// ---- Per release --------------------------------------------------------------------------------------------

const struct Gen3Menus Gen3Menus_FIRERED_11 = {
	.paletteFade = 0x02037AB8, .overworldCb2 = 0x080565C9, .startMenuCallback = 0x020370F0,
	.screens = MenuScreens_plus(FIRERED_11_BAG, FIRERED_11_PARTY), ITEMS(scenes, int64_t, FIRERED_11_SCENES),
	.helpActive = 0x0203F177,
};
const struct Gen3Menus Gen3Menus_LEAFGREEN_11 = {
	.paletteFade = 0x02037AB8, .overworldCb2 = 0x080565C9, .startMenuCallback = 0x020370F0,
	.screens = MenuScreens_plus(LEAFGREEN_11_BAG, LEAFGREEN_11_PARTY), ITEMS(scenes, int64_t, LEAFGREEN_11_SCENES),
	.helpActive = 0x0203F177,
};
const struct Gen3Menus Gen3Menus_EMERALD = {
	.paletteFade = 0x02037FD4, .overworldCb2 = 0x08085E5D, .startMenuCallback = 0x03005DF4,
	.screens = MenuScreens_plus(EMERALD_BAG, EMERALD_PARTY), ITEMS(scenes, int64_t, EMERALD_SCENES),
	.helpActive = 0,
};

// ---- Ruby / Sapphire 1.2 (pokeruby_rev2 / pokesapphire_rev2; gba-duo-research pret/rs-party-menus.md A) ----------
//
// The Bag: sub_80A3118, the Bag running from the field and from a battle (its setups are black); padding colour 12,
// along the top and bottom of its picture (the player's colour). The Pokéblock case (sub_810B96C, sub_810B674),
// opened from the Bag. Its way in: StartMenu_BagCallback (Sapphire's 4 bytes further on). The party menu: the start
// menu's step into it (sub_8089A70), CB2_InitPartyMenu and CB2_PartyMenuMain (Sapphire's 4 bytes further on), the
// summary (sub_809DE44, sub_809D844) and the steps back from it in the field and in a battle; padding colour 23 (the
// party's dark band), the summary's 15. Battle commands 21 and 22 as in the other releases. Scenes: the evolution's
// three, the Fly map's two, the berry tag's, a letter's and Easy Chat's (R/S have no item-use scene: the party menu
// shows the HP bar fill itself). R/S have no Help System.
#define RS_PARTY_PADDING 23
#define RS_SUMMARY_PADDING 15

#define RUBY_12_BAG_callbacks \
	{ 0x080A3139LL, 12 }, { 0x0810B98DLL, Gen3Menus_BACKDROP }, { 0x0810B695LL, Gen3Menus_BACKDROP }
#define RUBY_12_BAG_battleCommands 21
#define RUBY_12_BAG_startMenuCallbacks 0x08071499LL
#define SAPPHIRE_12_BAG_callbacks RUBY_12_BAG_callbacks
#define SAPPHIRE_12_BAG_battleCommands 21
#define SAPPHIRE_12_BAG_startMenuCallbacks 0x0807149DLL

#define RS_PARTY_STEPS_callbacks \
	{ 0x08089A91LL, RS_PARTY_PADDING }, { 0x0809DE65LL, RS_SUMMARY_PADDING }, { 0x0809D865LL, RS_SUMMARY_PADDING }, \
	{ 0x08089F35LL, RS_PARTY_PADDING }, { 0x08089EDDLL, RS_PARTY_PADDING }, { 0x0809537DLL, RS_PARTY_PADDING }, \
	{ 0x080953ADLL, RS_PARTY_PADDING }
#define RUBY_12_PARTY_callbacks \
	{ 0x0806B481LL, RS_PARTY_PADDING }, { 0x0806AEFDLL, RS_PARTY_PADDING }, RS_PARTY_STEPS_callbacks
#define RUBY_12_PARTY_battleCommands CHOOSE_POKEMON
#define RUBY_12_PARTY_startMenuCallbacks 0x0807146DLL
#define SAPPHIRE_12_PARTY_callbacks \
	{ 0x0806B485LL, RS_PARTY_PADDING }, { 0x0806AF01LL, RS_PARTY_PADDING }, RS_PARTY_STEPS_callbacks
#define SAPPHIRE_12_PARTY_battleCommands CHOOSE_POKEMON
#define SAPPHIRE_12_PARTY_startMenuCallbacks 0x08071471LL

#define RS_SCENES \
	0x081118B5LL, 0x08111CB1LL, 0x08112291LL, 0x080FC095LL, 0x080FC249LL, 0x0814627DLL, 0x08146035LL, 0x080F8D71LL, \
	0x080F8F4DLL, 0x080E6319LL, 0x080E6AA9LL

// The party menu's screens whose margins on the widened top are its BG1, the striped background (its first box starts
// at the screen's edge): CB2_InitPartyMenu, CB2_PartyMenuMain, and the rebuilds after the summary (field, battle).
#define RS_PARTY_REBUILD 0x08089EDDLL, 0x080953ADLL

const struct Gen3Menus Gen3Menus_RUBY_12 = {
	.paletteFade = 0x0202F388, .overworldCb2 = 0x080543C5, .startMenuCallback = 0x03004AE8,
	.screens = MenuScreens_plus(RUBY_12_BAG, RUBY_12_PARTY), ITEMS(scenes, int64_t, RS_SCENES),
	.helpActive = 0,
	ITEMS(bg1Screens, int64_t, 0x0806B481LL, 0x0806AEFDLL, RS_PARTY_REBUILD),
};
const struct Gen3Menus Gen3Menus_SAPPHIRE_12 = {
	.paletteFade = 0x0202F388, .overworldCb2 = 0x080543C9, .startMenuCallback = 0x03004AE8,
	.screens = MenuScreens_plus(SAPPHIRE_12_BAG, SAPPHIRE_12_PARTY), ITEMS(scenes, int64_t, RS_SCENES),
	.helpActive = 0,
	ITEMS(bg1Screens, int64_t, 0x0806B485LL, 0x0806AF01LL, RS_PARTY_REBUILD),
};

/* ---- MenuScreens ---- */

bool MenuScreens_callbacksGet(const struct MenuScreens* screens, int64_t key, int32_t* value) {
	for (int32_t i = 0; i < screens->callbacksSize; ++i) {
		if (screens->callbacks[i].key == key) {
			if (value) {
				*value = screens->callbacks[i].value;
			}
			return true;
		}
	}
	return false;
}

/* ---- MenuMirror ---- */

void MenuMirror_init(struct MenuMirror* m) {
	m->mirror = false;
	m->hold = false;
	m->keep = false;
	m->menuStreak = 0;
	m->homeStreak = 0;
	m->settledStreak = 0;
	m->mirrored = false;
	m->popupGone = MenuMirror_OFF_LOOPS;
	m->sceneStreak = 0;
	m->help = false;
	m->helpSavedMirror = false;
	m->helpSavedHold = false;
}

static int32_t min_int(int32_t a, int32_t b) {
	return a <= b ? a : b;
}

void MenuMirror_step(struct MenuMirror* m, bool menu, bool opening, bool home, bool settled, bool popup, bool scene) {
	m->popupGone = popup ? 0 : min_int(kt_inc(m->popupGone), MenuMirror_OFF_LOOPS);
	m->sceneStreak = scene ? kt_inc(m->sceneStreak) : 0;
	m->menuStreak = menu ? kt_inc(m->menuStreak) : 0;
	// On the way back the way in can still read as set (the battle command ends after the fade back in): once a
	// menu has been mirrored it no longer keeps the game from being home.
	m->homeStreak = !menu && (!opening || m->mirrored) && home ? kt_inc(m->homeStreak) : 0;
	m->settledStreak = m->homeStreak > 0 && settled ? kt_inc(m->settledStreak) : 0;
	if (!m->mirror && m->menuStreak >= MenuMirror_ON_LOOPS) {
		m->mirror = true;
		m->mirrored = true;
		m->hold = true;
	} else if (opening || popup) {
		m->hold = true;
	}
	if (m->homeStreak >= MenuMirror_OFF_LOOPS) {
		m->mirror = false;
	}
	if (m->sceneStreak >= MenuMirror_ON_LOOPS) {
		m->mirror = false;
		m->hold = false;
	}
	if (m->settledStreak >= MenuMirror_OFF_LOOPS && m->popupGone >= MenuMirror_OFF_LOOPS) {
		m->hold = false;
		m->mirrored = false;
	}
	m->keep = !m->hold && m->settledStreak >= MenuMirror_KEEP_LOOPS;
}

void MenuMirror_stepHelp(struct MenuMirror* m, bool help) {
	if (help) {
		if (!m->help) {
			m->help = true;
			m->helpSavedMirror = m->mirror;
			m->helpSavedHold = m->hold;
		}
		m->mirror = true;
		m->hold = true;
		m->keep = false;
	} else if (m->help) {
		m->help = false;
		m->mirror = m->helpSavedMirror;
		m->hold = m->helpSavedHold;
	}
}

void MenuMirror_reset(struct MenuMirror* m) {
	m->mirror = false;
	m->hold = false;
	m->keep = false;
	m->menuStreak = 0;
	m->homeStreak = 0;
	m->settledStreak = 0;
	m->mirrored = false;
	m->popupGone = MenuMirror_OFF_LOOPS;
	m->sceneStreak = 0;
	m->help = false;
	m->helpSavedMirror = false;
	m->helpSavedHold = false;
}
