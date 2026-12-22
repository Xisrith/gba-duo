/* BattleTopTest.c: app/src/test/java/com/khumam/gbaduo/gen3/BattleTopTest.kt translated. */
#include "t.h"

#include "Gen3Game.h"

/** Which releases widen the battle's top screen, and with what (battle_top.c draws it). */

/* Gen3Game.detect(code, revision)!! */
static const struct Gen3Game* detect(const char* code, int32_t revision) {
	const struct Gen3Game* game = Gen3Game_detect(code, revision);
	if (!game) {
		FAIL("Gen3Game.detect(\"%s\", %d) is null", code, (int) revision);
	}
	return game;
}

TEST(fireRedAndLeafGreenRepeatEveryFourRows) {
	ASSERT_TRUE(BattleTop_equals(&BattleTop_FRLG, detect("BPRE", 1)->battleTop));
	ASSERT_TRUE(BattleTop_equals(&BattleTop_FRLG, detect("BPGE", 1)->battleTop));
	ASSERT_EQ_INT(4, BattleTop_FRLG.period);
}

TEST(emeraldRepeatsEveryEightRows) {
	ASSERT_TRUE(BattleTop_equals(&BattleTop_EMERALD, detect("BPEE", 0)->battleTop));
	ASSERT_EQ_INT(8, BattleTop_EMERALD.period);
}

TEST(rubyAndSapphireDrawEmeraldsTerrains) {
	// Emerald took over Ruby and Sapphire's battle terrains: the same stripes and platforms.
	ASSERT_TRUE(detect("AXVE", 2)->battleTop == &BattleTop_RS);
	ASSERT_TRUE(detect("AXPE", 2)->battleTop == &BattleTop_RS);
	ASSERT_TRUE(BattleTop_equals(&BattleTop_EMERALD, &BattleTop_RS));
}

TEST(theMovedPlatformFitsThePicture) {
	// The foe's platform (map rows 45-79, columns 112-239 in every terrain) moved to the player's place must sit in
	// the 284x160 picture: below the scene there are 36 rows (to row 147), beside it 22 columns.
	const struct BattleTop* tops[] = { &BattleTop_FRLG, &BattleTop_EMERALD, &BattleTop_RS };
	for (int i = 0; i < 3; ++i) {
		const struct BattleTop* top = tops[i];
		ASSERT_TRUE(79 - top->dy <= 147);
		ASSERT_TRUE(112 - top->dx >= -22);
		ASSERT_TRUE(239 - top->dx < 240);
		// and it lands where the player's is: its bottom half below row 111, its top above it
		ASSERT_TRUE(45 - top->dy < 112 && 79 - top->dy > 111);
	}
}
