/* PopupLayoutTest.c: app/src/test/java/com/khumam/gbaduo/gen3/popup/PopupLayoutTest.kt translated. */
#include "t.h"

#include "popup/PopupLayout.h"
#include "popup/Popups.h"

#include <string.h>

/* Box(x, y, width, height, used) with its default framed = true */
static struct PopupLayout_Box box(int32_t x, int32_t y, int32_t width, int32_t height, int32_t used) {
	struct PopupLayout_Box b = { x, y, width, height, used, true };
	return b;
}

/* assertEquals(expected, actual) of two Placed (the data class's ==: each field) */
static void assertPlaced(struct PopupLayout_Placed expected, struct PopupLayout_Placed actual) {
	ASSERT_EQ_INT(expected.x, actual.x);
	ASSERT_EQ_INT(expected.width, actual.width);
	ASSERT_EQ_INT(expected.under, actual.under);
	ASSERT_TRUE(PopupLayout_Placed_equals(&expected, &actual));
}

TEST(aPopupAtTheRightKeepsItsDistanceToTheRightEdge) {
	// FR's YES / NO {23, 15, 6x4}: its frame ends at the game's 240, here at 213.
	struct PopupLayout_Box boxes[] = { box(184, 120, 48, 32, 40) };
	struct PopupLayout_Placed out[1];
	PopupLayout_place(boxes, 1, 213, out);
	assertPlaced((struct PopupLayout_Placed) { 184 - 27, 48, false }, out[0]);
}

TEST(aPopupAtTheLeftKeepsItsPlace) {
	struct PopupLayout_Box boxes[] = { box(48, 120, 112, 32, 60) };
	struct PopupLayout_Placed out[1];
	PopupLayout_place(boxes, 1, 213, out);
	assertPlaced((struct PopupLayout_Placed) { 48, 112, false }, out[0]);
}

TEST(overlappingPopupsAreCutToWhatTheyPrintRightOneFirst) {
	// FR's item menu {22, 11, 7x8} beside "POTION is selected." {6, 15, 14x4}.
	struct PopupLayout_Box menu = box(176, 88, 56, 64, 44);
	struct PopupLayout_Box message = box(48, 120, 112, 32, 60);
	struct PopupLayout_Box boxes[] = { menu, message };
	struct PopupLayout_Placed out[2];
	PopupLayout_place(boxes, 2, 213, out);
	struct PopupLayout_Placed m = out[0];
	struct PopupLayout_Placed msg = out[1];
	t_context("the menu's right edge stays");
	ASSERT_EQ_INT(176 + 56 - 27, m.x + m.width);
	t_context(NULL);
	ASSERT_EQ_INT(44, m.width);
	// the message reaches under the menu: its right frame under the menu's inside, no gap
	assertPlaced((struct PopupLayout_Placed) { 48, m.x - 48, true }, msg);
}

TEST(popupsClearOfEachOtherKeepTheirWidth) {
	struct PopupLayout_Box boxes[] = { box(176, 8, 56, 32, 20), box(48, 120, 112, 32, 60) };
	struct PopupLayout_Placed out[2];
	PopupLayout_place(boxes, 2, 213, out);
	ASSERT_EQ_INT(56, out[0].width);
	ASSERT_EQ_INT(112, out[1].width);
}

TEST(aWidePopupAtTheLeftIsCutToItsText) {
	// FR's 23-tile "Threw away…" {6, 15}: it keeps its place (the icon beside it), cut to its text.
	struct PopupLayout_Box boxes[] = { box(48, 120, 184, 32, 150) };
	struct PopupLayout_Placed out[1];
	PopupLayout_place(boxes, 1, 213, out);
	assertPlaced((struct PopupLayout_Placed) { 48, 150, false }, out[0]);
	// Its text too wide even so: moved in.
	struct PopupLayout_Box wide[] = { box(48, 120, 184, 32, 180) };
	struct PopupLayout_Placed p[1];
	PopupLayout_place(wide, 1, 213, p);
	ASSERT_EQ_INT(213, p[0].x + p[0].width + 8);
}

/* s.step(key) on a String key: its characters */
static bool step(struct Steady* s, const char* key) {
	return Steady_step(s, key, (int32_t) strlen(key));
}

TEST(theSteadinessWaitsTwoSnapshotsForANewKey) {
	struct Steady s;
	Steady_init(&s, 2); /* Steady<String>() */
	ASSERT_FALSE(step(&s, "list"));
	ASSERT_TRUE(step(&s, "list"));
	ASSERT_TRUE(step(&s, "list"));
	t_context("a popup opening: one snapshot keeps the list");
	ASSERT_FALSE(step(&s, "menu"));
	t_context(NULL);
	ASSERT_TRUE(step(&s, "menu"));
	ASSERT_FALSE(step(&s, "list"));
	t_context("back to the key shown: at once");
	ASSERT_TRUE(step(&s, "menu"));
}
