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

TEST(rubyAndSapphireUseTheirOwnOverworldLayout) {
	const struct OverworldTop* ru = detect("AXVE", 2)->overworldTop;
	const struct OverworldTop* sa = detect("AXPE", 2)->overworldTop;
	ASSERT_TRUE(ru == &OverworldTop_RUBY_12);
	ASSERT_TRUE(sa == &OverworldTop_SAPPHIRE_12);
	for (int i = 0; i < 2; ++i) {
		const struct OverworldTop* rs = i == 0 ? ru : sa;
		ASSERT_FALSE(rs->isFrlg);
		ASSERT_EQ_INT(512, (int) rs->primaryMetatiles);
		ASSERT_EQ_INT(0, (int) rs->saveBlock1Ptr); // gSaveBlock1 is not behind a pointer
		ASSERT_EQ_INT((int) 0x02025734u, (int) rs->saveBlock1);
		ASSERT_EQ_INT((int) 0x03004870u, (int) rs->backupMapLayout);
		ASSERT_EQ_INT((int) 0x0202E828u, (int) rs->mapHeader);
		ASSERT_EQ_INT((int) 0x030048A0u, (int) rs->objectEvents);
		ASSERT_EQ_INT((int) 0x030024D0u, (int) rs->spriteCoordOffsetX);
		ASSERT_EQ_INT((int) 0x030027E0u, (int) rs->spriteCoordOffsetY);
	}
	// CB2_Overworld is 4 bytes further on in Sapphire.
	ASSERT_EQ_INT((int) 0x080543C5u, (int) ru->overworldCb2);
	ASSERT_EQ_INT((int) 0x080543C9u, (int) sa->overworldCb2);
}

TEST(pointerReleasesKeepSaveBlock1Ptr) {
	ASSERT_EQ_INT((int) 0x03005008u, (int) OverworldTop_FRLG.saveBlock1Ptr);
	ASSERT_EQ_INT((int) 0x03005D8Cu, (int) OverworldTop_EMERALD.saveBlock1Ptr);
	ASSERT_EQ_INT((int) OverworldTop_EMERALD.spriteCoordOffsetX + 2, (int) OverworldTop_EMERALD.spriteCoordOffsetY);
	ASSERT_EQ_INT((int) OverworldTop_FRLG.spriteCoordOffsetX + 2, (int) OverworldTop_FRLG.spriteCoordOffsetY);
}
