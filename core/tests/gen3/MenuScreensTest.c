/* MenuScreensTest.c: unit tests for the rebuilt 213x160 bottom-screen menu painters (MenuLayers, HelpScreen,
 * CaseScreen, SummaryScreen). */
#include "t.h"

#include "Gen3Battle.h"
#include "Gen3Game.h"
#include "Snapshot.h"
#include "menu/CaseScreen.h"
#include "menu/HelpScreen.h"
#include "menu/MenuLayers.h"
#include "menu/SummaryScreen.h"

#include <string.h>

static void ramSet32(struct T_Capture* cap, int64_t addr, int64_t value) {
	int32_t off = Snapshot_ramOffset(addr);
	ASSERT_TRUE(off >= 0);
	uint8_t* at = cap->bytes + off;
	for (int k = 0; k < 4; ++k) {
		at[k] = (uint8_t) ((uint64_t) value >> (8 * k));
	}
}

TEST(menuLayersMapXMapsSpansAndGaps) {
	struct MenuLayout layout = {
		.bandsSize = 1,
		.bands = {
			{ .y0 = 0, .y1 = 160, .spansSize = 2, .spans = { { 4, 0, 80 }, { 111, 80, 133 } } },
		},
	};
	ASSERT_EQ_INT(0, MenuLayers_mapX(&layout, 4, 50));
	ASSERT_EQ_INT(40, MenuLayers_mapX(&layout, 44, 50));
	ASSERT_EQ_INT(80, MenuLayers_mapX(&layout, 111, 50));
	ASSERT_EQ_INT(169, MenuLayers_mapX(&layout, 200, 50));
	/* Gap between 84 and 111 snaps cleanly to boundary 80. */
	ASSERT_EQ_INT(80, MenuLayers_mapX(&layout, 90, 50));
	ASSERT_EQ_INT(80, MenuLayers_mapX(&layout, 105, 50));
}

TEST(caseScreenDetectsTmCaseBerryPouchAndPokeblockCase) {
	struct T_Capture* cap = t_capture_blank();

	const struct Gen3Game* fr = Gen3Game_detect("BPRE", 1);
	const struct Gen3Game* lg = Gen3Game_detect("BPGE", 1);
	const struct Gen3Game* em = Gen3Game_detect("BPEE", 0);
	ASSERT_NOT_NULL(fr);
	ASSERT_NOT_NULL(lg);
	ASSERT_NOT_NULL(em);

	struct Gen3Battle* frB = Gen3Battle_load(fr, &cap->mem, NULL);
	struct Gen3Battle* lgB = Gen3Battle_load(lg, &cap->mem, NULL);
	struct Gen3Battle* emB = Gen3Battle_load(em, &cap->mem, NULL);
	ASSERT_NOT_NULL(frB);
	ASSERT_NOT_NULL(lgB);
	ASSERT_NOT_NULL(emB);

	ramSet32(cap, fr->gMain + 4, 0x081318DDLL); /* FR TM Case idle */
	ASSERT_EQ_INT(CaseScreen_TM_CASE, CaseScreen_detect(frB, &cap->mem));
	ramSet32(cap, fr->gMain + 4, 0x0813CE79LL); /* FR Berry Pouch idle */
	ASSERT_EQ_INT(CaseScreen_BERRY_POUCH, CaseScreen_detect(frB, &cap->mem));
	ramSet32(cap, fr->gMain + 4, fr->menus->overworldCb2);
	ASSERT_EQ_INT(CaseScreen_NONE, CaseScreen_detect(frB, &cap->mem));

	ramSet32(cap, lg->gMain + 4, 0x081318B5LL); /* LG TM Case idle */
	ASSERT_EQ_INT(CaseScreen_TM_CASE, CaseScreen_detect(lgB, &cap->mem));
	ramSet32(cap, lg->gMain + 4, 0x0813CE51LL); /* LG Berry Pouch idle */
	ASSERT_EQ_INT(CaseScreen_BERRY_POUCH, CaseScreen_detect(lgB, &cap->mem));

	ramSet32(cap, em->gMain + 4, 0x0813591DLL); /* Emerald Pokeblock Case idle */
	ASSERT_EQ_INT(CaseScreen_POKEBLOCK_CASE, CaseScreen_detect(emB, &cap->mem));
	ramSet32(cap, em->gMain + 4, em->menus->overworldCb2);
	ASSERT_EQ_INT(CaseScreen_NONE, CaseScreen_detect(emB, &cap->mem));

	Gen3Battle_free(frB);
	Gen3Battle_free(lgB);
	Gen3Battle_free(emB);
}

TEST(summaryScreenDetectsFrLgAndEmerald) {
	struct T_Capture* cap = t_capture_blank();

	const struct Gen3Game* fr = Gen3Game_detect("BPRE", 1);
	const struct Gen3Game* lg = Gen3Game_detect("BPGE", 1);
	const struct Gen3Game* em = Gen3Game_detect("BPEE", 0);
	ASSERT_NOT_NULL(fr);
	ASSERT_NOT_NULL(lg);
	ASSERT_NOT_NULL(em);

	struct Gen3Battle* frB = Gen3Battle_load(fr, &cap->mem, NULL);
	struct Gen3Battle* lgB = Gen3Battle_load(lg, &cap->mem, NULL);
	struct Gen3Battle* emB = Gen3Battle_load(em, &cap->mem, NULL);

	ramSet32(cap, fr->gMain + 4, 0x08137F61LL);
	ASSERT_EQ_INT(SummaryScreen_FRLG, SummaryScreen_detect(frB, &cap->mem));
	ramSet32(cap, lg->gMain + 4, 0x08137F39LL);
	ASSERT_EQ_INT(SummaryScreen_FRLG, SummaryScreen_detect(lgB, &cap->mem));
	ramSet32(cap, em->gMain + 4, 0x081BFAB5LL);
	ASSERT_EQ_INT(SummaryScreen_EMERALD, SummaryScreen_detect(emB, &cap->mem));
	ramSet32(cap, em->gMain + 4, em->menus->overworldCb2);
	ASSERT_EQ_INT(SummaryScreen_NONE, SummaryScreen_detect(emB, &cap->mem));

	Gen3Battle_free(frB);
	Gen3Battle_free(lgB);
	Gen3Battle_free(emB);
}

TEST(helpScreenBuilds213x160FromVramAndLivePalette) {
	struct T_Capture* cap = t_capture_blank();
	/* Set backdrop (pal 0) to blue (BGR555: B=24, G=12, R=0 -> 0x6180) and color 1 to white (0x7FFF). */
	cap->bytes[Snapshot_OFF_PALETTE + 0] = 0x80;
	cap->bytes[Snapshot_OFF_PALETTE + 1] = 0x61;
	cap->bytes[Snapshot_OFF_PALETTE + 2] = 0xFF;
	cap->bytes[Snapshot_OFF_PALETTE + 3] = 0x7F;

	struct HelpScreen hs;
	ASSERT_TRUE(HelpScreen_init(&hs));
	HelpScreen_build(&hs, &cap->mem);
	/* Every pixel should be opaque backdrop blue. */
	ASSERT_EQ_HEX(GameWindows_rgb(0x6180), hs.pixels[0]);
	ASSERT_EQ_HEX(GameWindows_rgb(0x6180), hs.pixels[MenuLayers_PIXELS - 1]);
	HelpScreen_restart(&hs);
	HelpScreen_free(&hs);
}
