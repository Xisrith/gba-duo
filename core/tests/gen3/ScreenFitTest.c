/* ScreenFitTest.c: app/src/test/java/com/khumam/gbaduo/emu/ScreenFitTest.kt translated. Not translated:
 * byIdFindsAspectAndFallsBackToOriginal (AspectRatio.byId reads the old app's setting, which the spec drops:
 * gfx/AspectRatio.h). */
#include "t.h"

#include "ScreenFit.h"

/* assertEquals(ViewportSize(...), actual): the data class's ==, both fields shown on a failure. */
static void assert_size(struct ViewportSize expected, struct ViewportSize actual) {
	if (!ViewportSize_equals(&expected, &actual)) {
		FAIL("expected ViewportSize(%d, %d), actual ViewportSize(%d, %d)", (int) expected.width, (int) expected.height,
		     (int) actual.width, (int) actual.height);
	}
}

#define ViewportSize(width, height) ((struct ViewportSize) { (width), (height) })

static struct ViewportSize fit(int32_t w, int32_t h, int32_t vw, int32_t vh, enum AspectRatio aspect, bool integer) {
	return ScreenFit_viewport(w, h, vw, vh, aspect, integer);
}

static int32_t prescale(struct ViewportSize viewport, int32_t videoWidth, int32_t videoHeight) {
	return ScreenFit_prescale(&viewport, videoWidth, videoHeight);
}

static bool isWholeNumber(struct ViewportSize viewport, int32_t videoWidth, int32_t videoHeight) {
	return ScreenFit_isWholeNumber(&viewport, videoWidth, videoHeight);
}

TEST(gbaOnTopScreenWithoutIntegerScaling) {
	assert_size(ViewportSize(1620, 1080), fit(1920, 1080, 240, 160, AspectRatio_ORIGINAL, false));
	assert_size(ViewportSize(1440, 1080), fit(1920, 1080, 240, 160, AspectRatio_FOUR_THREE, false));
	assert_size(ViewportSize(1920, 1080), fit(1920, 1080, 240, 160, AspectRatio_SIXTEEN_NINE, false));
	assert_size(ViewportSize(1920, 1080), fit(1920, 1080, 240, 160, AspectRatio_STRETCH, false));
}

TEST(gbOnTopScreenWithoutIntegerScaling) {
	assert_size(ViewportSize(1200, 1080), fit(1920, 1080, 160, 144, AspectRatio_ORIGINAL, false));
	assert_size(ViewportSize(1440, 1080), fit(1920, 1080, 160, 144, AspectRatio_FOUR_THREE, false));
	assert_size(ViewportSize(1920, 1080), fit(1920, 1080, 160, 144, AspectRatio_SIXTEEN_NINE, false));
	assert_size(ViewportSize(1920, 1080), fit(1920, 1080, 160, 144, AspectRatio_STRETCH, false));
}

TEST(integerScalingOriginalKeepsSquareWholePixels) {
	assert_size(ViewportSize(1440, 960), fit(1920, 1080, 240, 160, AspectRatio_ORIGINAL, true));
	assert_size(ViewportSize(1120, 1008), fit(1920, 1080, 160, 144, AspectRatio_ORIGINAL, true));
}

TEST(integerScalingFloorsEachAxisOnItsOwn) {
	assert_size(ViewportSize(1440, 960), fit(1920, 1080, 240, 160, AspectRatio_FOUR_THREE, true));
	assert_size(ViewportSize(1920, 960), fit(1920, 1080, 240, 160, AspectRatio_SIXTEEN_NINE, true));
}

TEST(stretchWithIntegerScalingRoundsEachAxisDownOnItsOwn) {
	assert_size(ViewportSize(1920, 960), fit(1920, 1080, 240, 160, AspectRatio_STRETCH, true));
	assert_size(ViewportSize(1200, 960), fit(1240, 1080, 240, 160, AspectRatio_STRETCH, true));
}

TEST(stretchFillsTheNarrowScreenToo) {
	assert_size(ViewportSize(1240, 1080), fit(1240, 1080, 240, 160, AspectRatio_STRETCH, false));
}

TEST(prescaleIsTheSmallestWholeFactorThatCoversTheViewport) {
	ASSERT_EQ_INT(8, prescale(ViewportSize(1920, 1080), 240, 160));
	ASSERT_EQ_INT(7, prescale(ViewportSize(1240, 1080), 240, 160));
	ASSERT_EQ_INT(12, prescale(ViewportSize(1920, 1080), 160, 144));
	ASSERT_EQ_INT(1, prescale(ViewportSize(100, 80), 240, 160));
}

TEST(wholeNumberViewportNeedsNoSharpening) {
	ASSERT_EQ_INT(true, isWholeNumber(ViewportSize(1440, 960), 240, 160));
	ASSERT_EQ_INT(false, isWholeNumber(ViewportSize(1620, 1080), 240, 160));
	ASSERT_EQ_INT(true, isWholeNumber(ViewportSize(1920, 960), 240, 160));
	ASSERT_EQ_INT(false, isWholeNumber(ViewportSize(1920, 1080), 240, 160));
}

TEST(exactFitIsTheSameWithOrWithoutIntegerScaling) {
	assert_size(ViewportSize(960, 640), fit(960, 640, 240, 160, AspectRatio_ORIGINAL, false));
	assert_size(ViewportSize(960, 640), fit(960, 640, 240, 160, AspectRatio_ORIGINAL, true));
}

TEST(narrowSurfaceLeavesBarsAboveAndBelow) {
	assert_size(ViewportSize(1240, 698), fit(1240, 1080, 240, 160, AspectRatio_SIXTEEN_NINE, false));
}

TEST(integerScalingNeverGoesBelowTheVideoSize) {
	assert_size(ViewportSize(240, 160), fit(200, 100, 240, 160, AspectRatio_ORIGINAL, true));
}
