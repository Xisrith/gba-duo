/* Gen3FrontendTest.c: translated from app/src/test/java/com/khumam/gbaduo/gen3/Gen3FrontendTest.kt.
 *
 * Decision D11: the C's widenFor widens on every top canvas (the core shows the middle columns that fit a narrower
 * one), a deliberate departure from the Kotlin; aNarrowerTopShowsTheSceneAlone's first two assertions assert the C's
 * answer and say what the Kotlin's was. */
#include "t.h"

#include "Gen3Frontend.h"
#include "ScreenProfile.h"

/* ScreenProfile(ScreenInfo(0, w, h, 320f, 320f, 60f), null).topCanvas */
static struct GbaSize topCanvas(int32_t w, int32_t h) {
	struct ScreenInfo top = { 0, w, h, 320.0f, 320.0f, 60.0f };
	struct ScreenProfile profile;
	ScreenProfile_init(&profile, &top, NULL, NULL);
	return profile.topCanvas;
}

TEST(theBattleSceneIsWidenedWhereThePictureFits) {
	struct GbaSize wide = topCanvas(1920, 1080); // 284x160
	ASSERT_TRUE(BattleTop_equals(&BattleTop_FRLG, Gen3Frontend_widenFor(&BattleTop_FRLG, &wide)));
	struct GbaSize wider = topCanvas(2400, 1080); // 355x160
	ASSERT_TRUE(BattleTop_equals(&BattleTop_EMERALD, Gen3Frontend_widenFor(&BattleTop_EMERALD, &wider)));
}

TEST(aNarrowerTopShowsTheSceneAlone) {
	struct GbaSize fourThree = topCanvas(640, 480); // 240x180
	/* Kotlin: assertNull. C (D11): the look, the core shows the widened picture's middle 240 columns */
	ASSERT_TRUE(BattleTop_equals(&BattleTop_FRLG, Gen3Frontend_widenFor(&BattleTop_FRLG, &fourThree)));
	struct GbaSize threeTwo = topCanvas(1920, 1280); // 3:2, 240x160
	/* Kotlin: assertNull. C (D11): the look, as above */
	ASSERT_TRUE(BattleTop_equals(&BattleTop_FRLG, Gen3Frontend_widenFor(&BattleTop_FRLG, &threeTwo)));
	struct GbaSize wide = topCanvas(1920, 1080);
	ASSERT_NULL(Gen3Frontend_widenFor(NULL, &wide)); // Ruby / Sapphire: never widened
}
