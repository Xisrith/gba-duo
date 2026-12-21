/* Gen3BattleLayoutTest.c: app/src/test/java/com/khumam/gbaduo/gen3/Gen3BattleLayoutTest.kt translated. */
#include "t.h"

#include "BattleBand.h"
#include "BattleScreen.h"
#include "Gen3BattleLayout.h"
#include "ScreenProfile.h"

/** The bottom screen's battle layout, in GBA pixels at the top screen's size (6 bottom pixels each). */

static const struct BattleWindows* const all[] = { &BattleWindows_FRLG, &BattleWindows_EMERALD, &BattleWindows_RS };
#define ALL_SIZE 3

TEST(theLayoutIsTheRetroidsBottomCanvas) {
	// the Retroid Pocket Duo Lite: 1080 top rows and 960 bottom rows are the same height, 160 GBA rows on top
	struct ScreenInfo top = { 0, 1920, 1080, 320.0f, 320.0f, 60.0f };
	struct ScreenInfo bottom = { 2, 1280, 960, 320.0f, 320.0f, 60.0f };
	struct ScreenProfile profile;
	ScreenProfile_init(&profile, &top, &bottom, NULL);
	ASSERT_TRUE(profile.hasBottomScale);
	ASSERT_TRUE(profile.bottomScale == 6.0f);
	struct GbaSize canvas = { Gen3BattleLayout_WIDTH, Gen3BattleLayout_HEIGHT };
	ASSERT_TRUE(profile.hasBottomCanvas);
	ASSERT_TRUE(GbaSize_equals(&canvas, &profile.bottomCanvas));
}

TEST(theTextBoxIsTwoLinesInTheGamesFrame) {
	for (int k = 0; k < ALL_SIZE; ++k) {
		const struct BattleWindows* w = all[k];
		struct Box box = Gen3BattleLayout_topBox(w);
		ASSERT_EQ_INT(BandWindow_BAND_ROWS, Box_height(&box));
		ASSERT_TRUE(Box_height(&box) >=
		            w->messageAlone.borderTop + Gen3BattleLayout_TEXT_ROWS + w->messageAlone.borderBottom);
		ASSERT_EQ_INT(Gen3BattleLayout_WIDTH - 2 * Gen3BattleLayout_MARGIN, Box_width(&box));
		ASSERT_EQ_INT(Gen3BattleLayout_MARGIN, box.top);
	}
	struct Box frlg = Gen3BattleLayout_topBox(&BattleWindows_FRLG);
	ASSERT_EQ_INT(48, Box_height(&frlg));
	int32_t frlgInner = Box_height(&frlg) - BattleWindows_FRLG.messageAlone.borderTop -
	                    BattleWindows_FRLG.messageAlone.borderBottom;
	ASSERT_EQ_INT(1, (frlgInner - Gen3BattleLayout_TEXT_ROWS) / 2);

	struct Box emerald = Gen3BattleLayout_topBox(&BattleWindows_EMERALD);
	ASSERT_EQ_INT(48, Box_height(&emerald));
	int32_t emeraldInner = Box_height(&emerald) - BattleWindows_EMERALD.messageAlone.borderTop -
	                       BattleWindows_EMERALD.messageAlone.borderBottom;
	ASSERT_EQ_INT(3, (emeraldInner - Gen3BattleLayout_TEXT_ROWS) / 2);
}

TEST(theButtonsShareOneGridInTheGamesCursorOrder) {
	for (int k = 0; k < ALL_SIZE; ++k) {
		const struct BattleWindows* w = all[k];
		struct Box top = Gen3BattleLayout_topBox(w);
		struct Box cells[4];
		Gen3BattleLayout_cells(w, cells);
		const struct Box* a = &cells[0];
		const struct Box* b = &cells[1];
		const struct Box* c = &cells[2];
		const struct Box* d = &cells[3];
		// FIGHT / move 1 top left, BAG / move 2 top right, POKéMON / move 3 bottom left, RUN / move 4 bottom right
		ASSERT_TRUE(a->left < b->left && a->top == b->top && c->left == a->left && c->top > a->top &&
		            d->left == b->left && d->top == c->top);
		for (int i = 0; i < 4; ++i) {
			/* assertEquals(a.width to a.height, cell.width to cell.height) */
			ASSERT_EQ_INT(Box_width(a), Box_width(&cells[i]));
			ASSERT_EQ_INT(Box_height(a), Box_height(&cells[i]));
		}
		int32_t g = Gen3BattleLayout_GAP;
		int32_t m = Gen3BattleLayout_MARGIN;
		ASSERT_EQ_INT(top.bottom + g, a->top);
		ASSERT_EQ_INT(a->right + g, b->left);
		ASSERT_EQ_INT(a->bottom + g, c->top);
		ASSERT_EQ_INT(m, a->left);
		ASSERT_EQ_INT(Gen3BattleLayout_WIDTH - m, b->right);
		ASSERT_EQ_INT(Gen3BattleLayout_HEIGHT - m, d->bottom);
		// two lines of the game's font and the box's frame fit a cell
		ASSERT_TRUE(Box_height(a) >= 2 * 16 + 8 && Box_width(a) >= 96);
	}
}

TEST(theLevelUpStatsTakeTheWholeGrid) {
	for (int k = 0; k < ALL_SIZE; ++k) {
		const struct BattleWindows* w = all[k];
		struct Box area = Gen3BattleLayout_lowerArea(w);
		struct Box cells[4];
		Gen3BattleLayout_cells(w, cells);
		struct Box expected = { cells[0].left, cells[0].top, cells[3].right, cells[3].bottom };
		ASSERT_TRUE(Box_equals(&expected, &area));
	}
}

TEST(theYesNoButtonsStackFullWidthInLowerArea) {
	for (int k = 0; k < ALL_SIZE; ++k) {
		const struct BattleWindows* w = all[k];
		struct Box area = Gen3BattleLayout_lowerArea(w);
		struct Box cells[2];
		Gen3BattleLayout_yesNoCells(w, cells);
		ASSERT_EQ_INT(area.left, cells[0].left);
		ASSERT_EQ_INT(area.right, cells[0].right);
		ASSERT_EQ_INT(area.left, cells[1].left);
		ASSERT_EQ_INT(area.right, cells[1].right);
		ASSERT_EQ_INT(area.top, cells[0].top);
		ASSERT_EQ_INT(cells[0].bottom + Gen3BattleLayout_GAP, cells[1].top);
		ASSERT_EQ_INT(area.bottom, cells[1].bottom);
		ASSERT_EQ_INT(Box_height(&cells[0]), Box_height(&cells[1]));
		ASSERT_TRUE(Box_height(&cells[0]) >= 16 + 8);
	}
}

TEST(theLiveWindowsAreOnTheCanvas) {
	static const enum BattleMode values[] = { BattleMode_MESSAGE, BattleMode_ACTION, BattleMode_MOVES,
		                                      BattleMode_LEVEL_UP, BattleMode_YES_NO };
	for (int k = 0; k < ALL_SIZE; ++k) {
		const struct BattleWindows* windows = all[k];
		for (int m = 0; m < 5; ++m) {
			struct WindowDraw live[Gen3BattleLayout_LIVE_MAX];
			int32_t count = Gen3BattleLayout_live(values[m], windows, live);
			for (int32_t i = 0; i < count; ++i) {
				const struct WindowDraw* d = &live[i];
				ASSERT_TRUE(d->left >= 0 && d->top >= 0 && d->right <= Gen3BattleLayout_WIDTH &&
				            d->bottom <= Gen3BattleLayout_HEIGHT);
				ASSERT_TRUE(WindowDraw_insideRight(d) - WindowDraw_insideLeft(d) >= 16 &&
				            WindowDraw_insideBottom(d) - WindowDraw_insideTop(d) >= 16);
			}
		}
	}
	struct WindowDraw message[Gen3BattleLayout_LIVE_MAX];
	int32_t count = Gen3BattleLayout_live(BattleMode_MESSAGE, &BattleWindows_RS, message);
	/* assertEquals(listOf(false, true), message.map { it.dimmed }) */
	int dimmed[Gen3BattleLayout_LIVE_MAX];
	for (int32_t i = 0; i < count; ++i) {
		dimmed[i] = message[i].dimmed;
	}
	ASSERT_EQ_INTS(T_INTS(0, 1), dimmed, count);
}

TEST(theBlendIsTheGamesPaletteFade) {
	uint32_t white = BattleBandBuilder_rgb(0x7FFF);
	uint32_t black = BattleBandBuilder_rgb(0);
	ASSERT_EQ_HEX(white, BattleScreen_blend(white, black, 0));
	ASSERT_EQ_HEX(black, BattleScreen_blend(white, black, 16));
	// 31 + ((0 - 31) * 8 >> 4) = 15 on each channel
	ASSERT_EQ_HEX(BattleBandBuilder_rgb(15 | (15 << 5) | (15 << 10)), BattleScreen_blend(white, black, 8));
}

TEST(theWideLayoutHasFullWidthTextBoxAndRoomierButtons) {
	const int32_t W = Gen3BattleLayout_WIDE_WIDTH;
	const int32_t H = Gen3BattleLayout_WIDE_HEIGHT;
	ASSERT_EQ_INT(240, W);
	ASSERT_EQ_INT(180, H);
	for (int k = 0; k < ALL_SIZE; ++k) {
		const struct BattleWindows* w = all[k];
		struct Box top = Gen3BattleLayout_topBoxFor(w, W, H);
		ASSERT_EQ_INT(0, top.left);
		ASSERT_EQ_INT(0, top.top);
		ASSERT_EQ_INT(240, top.right);
		ASSERT_EQ_INT(BandWindow_BAND_ROWS, top.bottom);

		struct Box area = Gen3BattleLayout_lowerAreaFor(w, W, H);
		struct Box cells[4];
		Gen3BattleLayout_cellsFor(w, W, H, cells);
		struct Box expectedArea = { cells[0].left, cells[0].top, cells[3].right, cells[3].bottom };
		ASSERT_TRUE(Box_equals(&expectedArea, &area));

		struct Box smallCells[4];
		Gen3BattleLayout_cells(w, smallCells);
		ASSERT_TRUE(Box_width(&cells[0]) > Box_width(&smallCells[0]));
		ASSERT_TRUE(Box_height(&cells[0]) > Box_height(&smallCells[0]));
		for (int i = 0; i < 4; ++i) {
			ASSERT_EQ_INT(Box_width(&cells[0]), Box_width(&cells[i]));
			ASSERT_EQ_INT(Box_height(&cells[0]), Box_height(&cells[i]));
		}
		ASSERT_EQ_INT(top.bottom + Gen3BattleLayout_WIDE_GAP, cells[0].top);
		ASSERT_EQ_INT(Gen3BattleLayout_WIDE_MARGIN, cells[0].left);
		ASSERT_EQ_INT(W - Gen3BattleLayout_WIDE_MARGIN, cells[1].right);
		ASSERT_EQ_INT(H - Gen3BattleLayout_WIDE_MARGIN, cells[3].bottom);

		struct Box yn[2];
		Gen3BattleLayout_yesNoCellsFor(w, W, H, yn);
		ASSERT_EQ_INT(area.left, yn[0].left);
		ASSERT_EQ_INT(area.right, yn[0].right);
		ASSERT_EQ_INT(area.top, yn[0].top);
		ASSERT_EQ_INT(yn[0].bottom + Gen3BattleLayout_WIDE_GAP, yn[1].top);
		ASSERT_EQ_INT(area.bottom, yn[1].bottom);
		ASSERT_EQ_INT(Box_height(&yn[0]), Box_height(&yn[1]));

		struct WindowDraw live[Gen3BattleLayout_LIVE_MAX];
		int32_t count = Gen3BattleLayout_liveFor(BattleMode_ACTION, w, W, H, live);
		ASSERT_EQ_INT(2, count);
		ASSERT_EQ_INT(0, live[0].left);
		ASSERT_EQ_INT(240, live[0].right);
		ASSERT_EQ_INT(H - Gen3BattleLayout_WIDE_MARGIN, live[1].bottom);
	}
}
