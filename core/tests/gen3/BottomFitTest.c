/* BottomFitTest.c: app/src/test/java/com/khumam/gbaduo/screens/BottomFitTest.kt translated. */
#include "t.h"

#include "BottomFit.h"

/* assertEquals(Placement(...), actual): the data class's ==, every field shown on a failure. */
static void assert_placement(struct Placement expected, struct Placement actual) {
	if (!Placement_equals(&expected, &actual)) {
		FAIL("expected Placement(%d, %d, %d, %d), actual Placement(%d, %d, %d, %d)", (int) expected.left,
		     (int) expected.top, (int) expected.right, (int) expected.bottom, (int) actual.left, (int) actual.top,
		     (int) actual.right, (int) actual.bottom);
	}
}

#define Placement(left, top, right, bottom) ((struct Placement) { (left), (top), (right), (bottom) })

TEST(retroidPocketDuoLiteAtSix) {
	// 213x160 at 6 is 1278x960: one spare column each side, as the drawing code has always put it
	assert_placement(Placement(1, 0, 1279, 960), BottomFit_place(213, 160, 1280, 960, 6));
}

TEST(aBiggerCanvasCentresThePicture) {
	// a manual scale of 4 on the Retroid: a 320x240 canvas, the 213x160 picture in its middle at 4
	assert_placement(Placement(214, 160, 1066, 800), BottomFit_place(213, 160, 1280, 960, 4));
}

TEST(aScaleTooBigForTheSurfaceTakesTheBiggestThatFits) {
	assert_placement(Placement(1, 0, 1279, 960), BottomFit_place(213, 160, 1280, 960, 8));
	assert_placement(Placement(107, 0, 533, 320), BottomFit_place(213, 160, 640, 320, 3));
}

TEST(aSurfaceSmallerThanThePictureShrinksIt) {
	struct Placement at = BottomFit_place(213, 160, 200, 100, 6);
	ASSERT_TRUE(at.left >= 0 && at.top >= 0 && at.right <= 200 && at.bottom <= 100);
	ASSERT_EQ_INT(100, Placement_height(&at));
}

TEST(nothingToPlaceIsEmpty) {
	assert_placement(Placement(0, 0, 0, 0), BottomFit_place(213, 160, 0, 0, 6));
}

TEST(scaleZeroOrLessIsOne) {
	assert_placement(Placement(533, 400, 746, 560), BottomFit_place(213, 160, 1280, 960, 0));
}
