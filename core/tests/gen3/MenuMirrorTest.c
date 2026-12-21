/* MenuMirrorTest.c: app/src/test/java/com/khumam/gbaduo/gen3/MenuMirrorTest.kt translated (steps A and B).
 *
 * The class's fields are made again for each test (setUp), as JUnit makes a new instance for each. The map `ram`
 * (address to value; read8 its low byte, read32 the value, 0 where nothing is) is a zeroed slot here, each value
 * written as four little-endian bytes at its address: read8 and read32 (gen3_read8, gen3_read32) then give what the
 * map gives, as no two of the addresses the tests set are closer than four bytes. */
#include "t.h"

#include "Gen3Battle.h"
#include "Gen3Game.h"
#include "Gen3Menus.h"

/** When a full-screen menu goes to the bottom screen and the top holds its picture. */

static struct MenuMirror m;

static void setUpBattle(void);

static void setUp(void) {
	MenuMirror_init(&m);
	setUpBattle();
}

static void home(int n) {
	for (int it = 0; it < n; ++it) MenuMirror_step(&m, false, false, true, true, false, false);
}

static void menu(int n) {
	for (int it = 0; it < n; ++it) MenuMirror_step(&m, true, false, false, true, false, false);
}

static void between(int n) {
	for (int it = 0; it < n; ++it) MenuMirror_step(&m, false, false, false, false, false, false);
}

static void scene(int n) {
	for (int it = 0; it < n; ++it) MenuMirror_step(&m, false, false, false, true, false, true);
}

TEST(aSceneAMenuLeadsToIsTheTopScreensPictureAndTheMenuAfterItHoldsAgain) {
	setUp();
	home(5);
	menu(5);
	between(10); // the Bag fading out to the item-use animation
	ASSERT_TRUE(m.mirror && m.hold);
	scene(1);
	t_context("one loop of it is not yet the scene");
	ASSERT_TRUE(m.mirror && m.hold);
	t_context(NULL);
	scene(1);
	ASSERT_FALSE(m.mirror);
	ASSERT_FALSE(m.hold);
	scene(20);
	ASSERT_FALSE(m.mirror || m.hold || m.keep);
	between(5); // fading back to the Bag
	ASSERT_FALSE(m.mirror);
	menu(2);
	ASSERT_TRUE(m.mirror && m.hold);
}

TEST(aMenuMustHoldForTwoLoopsBeforeItIsMirrored) {
	setUp();
	home(5);
	menu(1);
	ASSERT_FALSE(m.mirror);
	ASSERT_FALSE(m.hold);
	menu(1);
	ASSERT_TRUE(m.mirror);
	ASSERT_TRUE(m.hold);
}

TEST(aSingleMenuLoopNeverMirrors) {
	setUp();
	home(3);
	menu(1);
	home(1);
	menu(1);
	home(1);
	ASSERT_FALSE(m.mirror);
	ASSERT_FALSE(m.hold);
}

static void fadingIn(void) {
	MenuMirror_step(&m, false, false, true, false, false, false);
}

TEST(theMirrorEndsOnceHomeForThreeLoopsAndTheHoldOnceSettled) {
	setUp();
	menu(2);
	between(10); // the menu's way back: a setup screen, black
	ASSERT_TRUE(m.mirror);
	fadingIn();
	fadingIn();
	ASSERT_TRUE(m.mirror);
	fadingIn();
	ASSERT_FALSE(m.mirror);
	ASSERT_TRUE(m.hold);
	for (int it = 0; it < 10; ++it) fadingIn();
	ASSERT_TRUE(m.hold);
	home(2);
	ASSERT_TRUE(m.hold);
	home(1);
	ASSERT_FALSE(m.mirror);
	ASSERT_FALSE(m.hold);
}

TEST(aSecondMenuOpenedFromTheFirstStaysMirrored) {
	setUp();
	menu(2);
	between(3);
	menu(5);
	ASSERT_TRUE(m.mirror);
	home(3);
	ASSERT_FALSE(m.mirror);
}

TEST(aBattleCommandHoldsTheTopAtOnceButMirrorsNothingYet) {
	setUp();
	home(5);
	MenuMirror_step(&m, false, true, true, true, false, false);
	ASSERT_TRUE(m.hold);
	ASSERT_FALSE(m.mirror);
	for (int it = 0; it < 8; ++it) MenuMirror_step(&m, false, true, true, false, false, false); // the fade to black
	ASSERT_TRUE(m.hold);
	menu(2);
	ASSERT_TRUE(m.mirror);
}

TEST(aSettledHomeLoopWhileTheCommandIsPendingDoesNotLetGo) {
	setUp();
	home(5);
	for (int it = 0; it < 5; ++it) MenuMirror_step(&m, false, true, true, true, false, false);
	ASSERT_TRUE(m.hold);
}

TEST(thePictureIsKeptOnlyWhenSteadyAtHomeAndNotHeld) {
	setUp();
	home(1);
	ASSERT_FALSE(m.keep);
	home(1);
	ASSERT_TRUE(m.keep);
	MenuMirror_step(&m, false, false, true, false, false, false);
	ASSERT_FALSE(m.keep);
	menu(2);
	ASSERT_FALSE(m.keep);
	home(3);
	ASSERT_FALSE(m.hold);
	ASSERT_TRUE(m.keep);
}

TEST(resetLetsGo) {
	setUp();
	menu(2);
	MenuMirror_reset(&m);
	ASSERT_FALSE(m.mirror);
	ASSERT_FALSE(m.hold);
	ASSERT_FALSE(m.keep);
}

TEST(fadeSettledReadsTheGamesFadeStruct) {
	setUp();
	// u32 at gPaletteFade + 4, as read in FireRed 1.1 and Emerald (bytes 4..7 little-endian)
	ASSERT_FALSE(Gen3Menus_fadeSettled(0x80008200LL)); // fading to black, y = 8
	ASSERT_FALSE(Gen3Menus_fadeSettled(0x80008400LL)); // y = 16, still active
	ASSERT_FALSE(Gen3Menus_fadeSettled(0x00008400LL)); // done, left black
	ASSERT_FALSE(Gen3Menus_fadeSettled(0x80000000LL)); // active, y = 0 (its last step)
	ASSERT_TRUE(Gen3Menus_fadeSettled(0x00000000LL));
	ASSERT_TRUE(Gen3Menus_fadeSettled(0x40000000LL)); // other flags only
}

#define screen 0x08000101LL
#define startMenuBag 0x0806F495LL

/* game = Gen3Game.detect("BPRE", 1)!!.copy(menus = Gen3Menus(...)) */
static const struct MenuScreensEntry screenCallbacks[] = { { screen, 29 } };
static const int32_t screenCommands[] = { 21 };
static const int64_t screenStartMenu[] = { startMenuBag };
static const struct Gen3Menus menus = {
	.paletteFade = 0x02037AB8, .overworldCb2 = 0x080565C9, .startMenuCallback = 0x020370F0,
	.screens = { screenCallbacks, 1, screenCommands, 1, screenStartMenu, 1 },
	.scenes = NULL, .scenesSize = 0, .helpActive = 0x0203F177,
};
static struct Gen3Game gameCopy;
static const struct Gen3Game* game;
static struct Gen3Battle* battle;
static struct T_Capture* ram;
#define fade (0x02037AB8LL + 4)

/* ram[address] = value */
static void ramSet(int64_t address, int64_t value) {
	uint8_t* at = address >= 0x03000000 ? ram->bytes + T_SNAPSHOT_OFF_IWRAM + (address - 0x03000000)
	                                    : ram->bytes + T_SNAPSHOT_OFF_EWRAM + (address - 0x02000000);
	for (int k = 0; k < 4; ++k) {
		at[k] = (uint8_t) ((uint64_t) value >> (8 * k));
	}
}

static void setUpBattle(void) {
	const struct Gen3Game* fireRed = Gen3Game_detect("BPRE", 1);
	ASSERT_NOT_NULL(fireRed);
	gameCopy = *fireRed;
	gameCopy.menus = &menus;
	game = &gameCopy;
	ram = t_capture_blank();
	Gen3Battle_free(battle);
	battle = Gen3Battle_load(game, &ram->mem, NULL); /* read8 = { 0 }: ram has no ROM */
	ASSERT_NOT_NULL(battle);
}

static void loops(int n, struct MenuMirror* mirror) {
	for (int it = 0; it < n; ++it) Gen3Battle_stepMenus(battle, mirror, &ram->mem);
}

static int64_t startMenuCallbackForTest(const struct Gen3Game* g);

TEST(stepMenusFollowsTheBagFromABattle) {
	setUp();
	struct MenuMirror mirror;
	MenuMirror_init(&mirror);
	ramSet(game->gMain + 4, game->battleMainCb2);
	ramSet(game->gMain + game->inBattleOffset, 2);
	loops(2, &mirror);
	ASSERT_TRUE(mirror.keep);

	ramSet(game->bufferA, 21);
	ramSet(game->execFlags, 1);
	ramSet(fade, 0x80000000LL); // BAG chosen: the battle starts fading out
	loops(1, &mirror);
	ASSERT_TRUE(mirror.hold);
	ASSERT_FALSE(mirror.mirror);

	ramSet(game->gMain + 4, screen);
	loops(2, &mirror);
	ASSERT_TRUE(mirror.mirror);

	ramSet(game->gMain + 4, game->battleMainCb2);
	ramSet(fade, 0x80000400LL); // fading back in, CONTROLLER_OPENBAG still busy
	loops(3, &mirror);
	ASSERT_FALSE(mirror.mirror); // the battle's own screen is back on the bottom
	ASSERT_TRUE(mirror.hold); // the top still holds the scene from before the fade
	ramSet(game->execFlags, 0);
	ramSet(fade, 0);
	loops(3, &mirror);
	ASSERT_EQ_INT(false, mirror.hold);

	ramSet(game->execFlags, 1); // BAG again: the next way in holds again
	ramSet(fade, 0x80000000LL);
	loops(1, &mirror);
	ASSERT_TRUE(mirror.hold);
	ASSERT_FALSE(mirror.mirror);
}

TEST(aStartMenuChoiceHoldsOnlyWhileItsFadeRuns) {
	setUp();
	struct MenuMirror mirror;
	MenuMirror_init(&mirror);
	ramSet(game->gMain + 4, game->menus->overworldCb2);
	ramSet(startMenuCallbackForTest(game), startMenuBag);
	loops(5, &mirror); // still set once back home and settled (Emerald keeps it a moment): not a way in
	ASSERT_FALSE(mirror.hold);
	ramSet(fade, 0x80000200LL);
	loops(1, &mirror);
	ASSERT_TRUE(mirror.hold);
}

TEST(theLevelUpWindowHoldsTheTopFromItsMessageUntilGone) {
	setUp();
	struct MenuMirror mirror;
	MenuMirror_init(&mirror);
	const struct Gen3LevelUp* lu = game->levelUp;
	ASSERT_NOT_NULL(lu);
	ramSet(game->gMain + 4, game->battleMainCb2);
	ramSet(game->gMain + game->inBattleOffset, 2);
	loops(3, &mirror);
	ASSERT_TRUE(mirror.keep);
	ramSet(lu->scriptInstr, lu->script + 6); // "X grew to LV. n!" printing, then waiting for A
	loops(1, &mirror);
	ASSERT_TRUE(mirror.hold);
	ASSERT_FALSE(mirror.keep);
	ASSERT_FALSE(mirror.mirror);
	ramSet(lu->scriptInstr, Gen3LevelUp_drawBox(lu)); // the window and its banner
	loops(40, &mirror);
	ASSERT_TRUE(mirror.hold);
	ramSet(lu->scriptInstr, Gen3LevelUp_drawBox(lu) + 1); // gone: the next command
	loops(2, &mirror);
	ASSERT_TRUE(mirror.hold);
	loops(1, &mirror);
	ASSERT_FALSE(mirror.hold);
	ASSERT_TRUE(mirror.keep);
}

TEST(aPopupOnlyHoldsWhileItIsThere) {
	setUp();
	home(3);
	MenuMirror_step(&m, false, false, true, true, true, false);
	ASSERT_TRUE(m.hold);
	home(2);
	ASSERT_TRUE(m.hold);
	home(1);
	ASSERT_FALSE(m.hold);
	ASSERT_FALSE(m.mirror);
}

static int64_t startMenuCallbackForTest(const struct Gen3Game* g) {
	return g->menus->startMenuCallback;
}

static void ramSet8(int64_t address, uint8_t value) {
	uint8_t* at = address >= 0x03000000 ? ram->bytes + T_SNAPSHOT_OFF_IWRAM + (address - 0x03000000)
	                                    : ram->bytes + T_SNAPSHOT_OFF_EWRAM + (address - 0x02000000);
	*at = value;
}

TEST(helpSystemMirrorsAndHoldsInOverworldAndRestoresOnClose) {
	setUp();
	struct MenuMirror mirror;
	MenuMirror_init(&mirror);
	ramSet(game->gMain + 4, game->menus->overworldCb2);
	loops(2, &mirror);
	ASSERT_TRUE(mirror.keep);
	ASSERT_FALSE(mirror.hold);
	ASSERT_FALSE(mirror.mirror);

	ramSet8(game->menus->helpActive, 1);
	loops(1, &mirror);
	ASSERT_TRUE(Gen3Battle_helpActive(battle, &ram->mem));
	ASSERT_EQ_INT(Gen3Menus_BACKDROP, Gen3Battle_mirrorPadding(battle, &ram->mem));
	ASSERT_TRUE(mirror.hold);
	ASSERT_TRUE(mirror.mirror);
	ASSERT_FALSE(mirror.keep);

	ramSet8(game->menus->helpActive, 0);
	loops(1, &mirror);
	ASSERT_FALSE(Gen3Battle_helpActive(battle, &ram->mem));
	ASSERT_FALSE(mirror.hold);
	ASSERT_FALSE(mirror.mirror);
}

TEST(helpSystemKeepsMirrorAndHoldWhenOpenedFromAMenu) {
	setUp();
	struct MenuMirror mirror;
	MenuMirror_init(&mirror);
	ramSet(game->gMain + 4, screen);
	loops(2, &mirror);
	ASSERT_TRUE(mirror.mirror);
	ASSERT_TRUE(mirror.hold);
	ASSERT_EQ_INT(29, Gen3Battle_mirrorPadding(battle, &ram->mem));

	ramSet8(game->menus->helpActive, 1);
	loops(5, &mirror);
	ASSERT_TRUE(mirror.mirror);
	ASSERT_TRUE(mirror.hold);
	ASSERT_EQ_INT(Gen3Menus_BACKDROP, Gen3Battle_mirrorPadding(battle, &ram->mem));

	ramSet8(game->menus->helpActive, 0);
	loops(1, &mirror);
	ASSERT_TRUE(mirror.mirror);
	ASSERT_TRUE(mirror.hold);
	ASSERT_EQ_INT(29, Gen3Battle_mirrorPadding(battle, &ram->mem));
}

TEST(helpSystemRestoresUnmirroredScreenSuchAsPokedex) {
	setUp();
	struct MenuMirror mirror;
	MenuMirror_init(&mirror);
	ramSet(game->gMain + 4, 0x080BB001LL); // neither home, nor mirrored menu, nor scene
	loops(2, &mirror);
	ASSERT_FALSE(mirror.mirror);
	ASSERT_FALSE(mirror.hold);

	ramSet8(game->menus->helpActive, 1);
	loops(3, &mirror);
	ASSERT_TRUE(mirror.mirror);
	ASSERT_TRUE(mirror.hold);

	ramSet8(game->menus->helpActive, 0);
	loops(1, &mirror);
	ASSERT_FALSE(mirror.mirror);
	ASSERT_FALSE(mirror.hold);
}

TEST(helpSystemAddressMatchesReleaseSupport) {
	setUp();
	const struct Gen3Game* fr = Gen3Game_detect("BPRE", 1);
	const struct Gen3Game* lg = Gen3Game_detect("BPGE", 1);
	const struct Gen3Game* em = Gen3Game_detect("BPEE", 0);
	ASSERT_NOT_NULL(fr);
	ASSERT_NOT_NULL(lg);
	ASSERT_NOT_NULL(em);
	ASSERT_EQ_HEX(0x0203F177LL, fr->menus->helpActive);
	ASSERT_EQ_HEX(0x0203F177LL, lg->menus->helpActive);
	ASSERT_EQ_HEX(0, em->menus->helpActive);

	struct Gen3Battle* emBattle = Gen3Battle_load(em, &ram->mem, NULL);
	ASSERT_NOT_NULL(emBattle);
	ramSet8(0x0203F177LL, 1);
	ASSERT_FALSE(Gen3Battle_helpActive(emBattle, &ram->mem));
	Gen3Battle_free(emBattle);
}
