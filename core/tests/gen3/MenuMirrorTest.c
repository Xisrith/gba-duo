/* MenuMirrorTest.c: app/src/test/java/com/khumam/gbaduo/gen3/MenuMirrorTest.kt translated.
 *
 * Ported in step A: 11 of its 14 tests. The three that drive Gen3Battle.stepMenus (stepMenusFollowsTheBagFromABattle,
 * aStartMenuChoiceHoldsOnlyWhileItsFadeRuns, theLevelUpWindowHoldsTheTopFromItsMessageUntilGone) and the fields they
 * use (game, battle, ram, read8, read32, fade, loops) are ported by step B, with Gen3Battle, in their places below. */
#include "t.h"

#include "Gen3Menus.h"

/** When a full-screen menu goes to the bottom screen and the top holds its picture. */

static struct MenuMirror m;

static void setUp(void) {
	MenuMirror_init(&m);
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

/* Step B: the fields screen, startMenuBag, game, battle, ram, read8, read32, fade and loops, then
 * stepMenusFollowsTheBagFromABattle, aStartMenuChoiceHoldsOnlyWhileItsFadeRuns and
 * theLevelUpWindowHoldsTheTopFromItsMessageUntilGone (they need Gen3Battle.load and Gen3Battle.stepMenus). */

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

/* Step B: startMenuCallbackForTest. */
