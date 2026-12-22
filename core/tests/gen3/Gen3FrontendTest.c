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
	ASSERT_NULL(Gen3Frontend_widenFor(NULL, &wide)); // a release with no battle look: never widened
}

static void write_u32_le(uint8_t* dst, uint32_t v) {
	dst[0] = (uint8_t) (v & 0xFF);
	dst[1] = (uint8_t) ((v >> 8) & 0xFF);
	dst[2] = (uint8_t) ((v >> 16) & 0xFF);
	dst[3] = (uint8_t) ((v >> 24) & 0xFF);
}

TEST(titleTopModeDetectsTitleAndMainMenuCallbacks) {
	struct T_Capture* cap = t_capture_blank();
	struct Gen3Battle battle = { 0 };

	/* FireRed 1.1 & LeafGreen 1.1 */
	const char* frlgCodes[2] = { "BPRE", "BPGE" };
	for (int i = 0; i < 2; ++i) {
		battle.game = Gen3Game_detect(frlgCodes[i], 1);
		ASSERT_NOT_NULL(battle.game);
		uint8_t* cb2 = cap->bytes + T_SNAPSHOT_OFF_IWRAM + (battle.game->gMain - 0x03000000) + 4;
		write_u32_le(cb2, 0x080EC9E9u); /* boot intro */
		ASSERT_EQ_INT(TitleTop_NONE, Gen3Battle_titleTopMode(&battle, &cap->mem));
		write_u32_le(cb2, 0x08078929u); /* CB2_InitTitleScreen */
		ASSERT_EQ_INT(TitleTop_FRLG_MODE, Gen3Battle_titleTopMode(&battle, &cap->mem));
		write_u32_le(cb2, 0x08078BB1u); /* title MainCB2 */
		ASSERT_EQ_INT(TitleTop_FRLG_MODE, Gen3Battle_titleTopMode(&battle, &cap->mem));
		write_u32_le(cb2, 0x0800C315u); /* CB2_InitMainMenu */
		ASSERT_EQ_INT(TitleTop_MAIN_MENU_MODE, Gen3Battle_titleTopMode(&battle, &cap->mem));
		write_u32_le(cb2, 0x0800C2E9u); /* MainCB2_MainMenu */
		ASSERT_EQ_INT(TitleTop_MAIN_MENU_MODE, Gen3Battle_titleTopMode(&battle, &cap->mem));
	}

	/* Emerald */
	battle.game = Gen3Game_detect("BPEE", 0);
	ASSERT_NOT_NULL(battle.game);
	uint8_t* emCb2 = cap->bytes + T_SNAPSHOT_OFF_IWRAM + (battle.game->gMain - 0x03000000) + 4;
	write_u32_le(emCb2, 0x0816CC01u); /* boot intro */
	ASSERT_EQ_INT(TitleTop_NONE, Gen3Battle_titleTopMode(&battle, &cap->mem));
	write_u32_le(emCb2, 0x080AA7A5u); /* CB2_InitTitleScreen */
	ASSERT_EQ_INT(TitleTop_EMERALD_MODE, Gen3Battle_titleTopMode(&battle, &cap->mem));
	write_u32_le(emCb2, 0x080AAB2Du); /* title MainCB2 */
	ASSERT_EQ_INT(TitleTop_EMERALD_MODE, Gen3Battle_titleTopMode(&battle, &cap->mem));
	write_u32_le(emCb2, 0x080AAEB9u); /* CB2_GoToMainMenu */
	ASSERT_EQ_INT(TitleTop_EMERALD_MODE, Gen3Battle_titleTopMode(&battle, &cap->mem));
	write_u32_le(emCb2, 0x0802F6DDu); /* CB2_InitMainMenu */
	ASSERT_EQ_INT(TitleTop_MAIN_MENU_MODE, Gen3Battle_titleTopMode(&battle, &cap->mem));
	write_u32_le(emCb2, 0x0802F6B1u); /* MainCB2_MainMenu */
	ASSERT_EQ_INT(TitleTop_MAIN_MENU_MODE, Gen3Battle_titleTopMode(&battle, &cap->mem));

	/* Ruby / Sapphire: Emerald's title layout at their own callbacks (Sapphire's title 4 bytes further on) */
	static const struct {
		const char* code;
		uint32_t init, main, exit;
	} rs[] = { { "AXVE", 0x0807C111u, 0x0807C475u, 0x0807C795u }, { "AXPE", 0x0807C115u, 0x0807C479u, 0x0807C799u } };
	for (int i = 0; i < 2; ++i) {
		battle.game = Gen3Game_detect(rs[i].code, 2);
		ASSERT_NOT_NULL(battle.game);
		uint8_t* rsCb2 = cap->bytes + T_SNAPSHOT_OFF_IWRAM + (battle.game->gMain - 0x03000000) + 4;
		write_u32_le(rsCb2, 0x0813BAA9u); /* the copyright screen */
		ASSERT_EQ_INT(TitleTop_NONE, Gen3Battle_titleTopMode(&battle, &cap->mem));
		write_u32_le(rsCb2, rs[i].init); /* CB2_InitTitleScreen */
		ASSERT_EQ_INT(TitleTop_EMERALD_MODE, Gen3Battle_titleTopMode(&battle, &cap->mem));
		write_u32_le(rsCb2, rs[i].main); /* MainCB2 */
		ASSERT_EQ_INT(TitleTop_EMERALD_MODE, Gen3Battle_titleTopMode(&battle, &cap->mem));
		write_u32_le(rsCb2, rs[i].exit); /* CB2_GoToMainMenu */
		ASSERT_EQ_INT(TitleTop_EMERALD_MODE, Gen3Battle_titleTopMode(&battle, &cap->mem));
		write_u32_le(rsCb2, 0x080096F1u); /* CB2_InitMainMenu */
		ASSERT_EQ_INT(TitleTop_MAIN_MENU_MODE, Gen3Battle_titleTopMode(&battle, &cap->mem));
		write_u32_le(rsCb2, 0x080096C5u); /* CB2_MainMenu */
		ASSERT_EQ_INT(TitleTop_MAIN_MENU_MODE, Gen3Battle_titleTopMode(&battle, &cap->mem));
	}
}
