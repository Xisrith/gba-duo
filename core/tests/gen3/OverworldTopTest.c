/* OverworldTopTest.c: verifies Gen III overworld top-screen widening configs (overworld_top.c). */
#include "t.h"

#include "Gen3Game.h"

static const struct Gen3Game* detect(const char* code, int32_t revision) {
	const struct Gen3Game* game = Gen3Game_detect(code, revision);
	if (!game) {
		FAIL("Gen3Game_detect(\"%s\", %d) is null", code, (int) revision);
	}
	return game;
}

TEST(fireRedAndLeafGreenShareFrlgOverworldLayout) {
	const struct OverworldTop* fr = detect("BPRE", 1)->overworldTop;
	const struct OverworldTop* lg = detect("BPGE", 1)->overworldTop;
	ASSERT_TRUE(fr == &OverworldTop_FRLG);
	ASSERT_TRUE(lg == &OverworldTop_FRLG);
	ASSERT_TRUE(fr->isFrlg);
	ASSERT_EQ_INT(640, (int) fr->primaryMetatiles);
	ASSERT_EQ_INT((int) 0x080565C9u, (int) fr->overworldCb2);
	ASSERT_EQ_INT((int) 0x03005040u, (int) fr->backupMapLayout);
	ASSERT_EQ_INT((int) 0x02036DFCu, (int) fr->mapHeader);
	ASSERT_EQ_INT((int) 0x02036E38u, (int) fr->objectEvents);
}

TEST(emeraldUsesEmeraldOverworldLayout) {
	const struct OverworldTop* em = detect("BPEE", 0)->overworldTop;
	ASSERT_TRUE(em == &OverworldTop_EMERALD);
	ASSERT_FALSE(em->isFrlg);
	ASSERT_EQ_INT(512, (int) em->primaryMetatiles);
	ASSERT_EQ_INT((int) 0x08085E5Du, (int) em->overworldCb2);
	ASSERT_EQ_INT((int) 0x03005DC0u, (int) em->backupMapLayout);
	ASSERT_EQ_INT((int) 0x02037318u, (int) em->mapHeader);
	ASSERT_EQ_INT((int) 0x02037350u, (int) em->objectEvents);
}

TEST(rubyAndSapphireDoNotWidenOverworld) {
	ASSERT_NULL(detect("AXVE", 2)->overworldTop);
	ASSERT_NULL(detect("AXPE", 2)->overworldTop);
}
