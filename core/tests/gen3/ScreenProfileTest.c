/* ScreenProfileTest.c: app/src/test/java/com/khumam/gbaduo/screens/ScreenProfileTest.kt translated. */
#include "t.h"

#include "ScreenFit.h"
#include "ScreenProfile.h"
#include "kotlin.h"

#include <math.h>
#include <string.h>

/* JUnit's assertEquals(float expected, float actual, float delta): equal as Float.compare has it, or no further apart
 * than delta. */
static void assert_float(float expected, float actual, float delta) {
	bool same = (isnan(expected) && isnan(actual)) || (expected == actual && signbit(expected) == signbit(actual));
	if (!same && !(fabsf(expected - actual) <= delta)) {
		FAIL("expected %.9g, actual %.9g (delta %g)", (double) expected, (double) actual, (double) delta);
	}
}

/* assertEquals(GbaSize(w, h), actual), actual a GbaSize? (has false: null). */
static void assert_size(int32_t width, int32_t height, struct GbaSize actual, bool has) {
	struct GbaSize expected = { width, height };
	if (!has) {
		FAIL("expected GbaSize(%d, %d), actual null", (int) width, (int) height);
	}
	if (!GbaSize_equals(&expected, &actual)) {
		FAIL("expected GbaSize(%d, %d), actual GbaSize(%d, %d)", (int) width, (int) height, (int) actual.width,
		     (int) actual.height);
	}
}

/* assertEquals(source, actual), actual a BottomScaleSource?. */
static void assert_source(enum BottomScaleSource expected, const struct ScreenProfile* p) {
	if (!p->hasBottomScaleSource) {
		FAIL("expected %s, actual null", BottomScaleSource_name(expected));
	}
	ASSERT_EQ_STR(BottomScaleSource_name(expected), BottomScaleSource_name(p->bottomScaleSource));
}

/* assertEquals(scale, actual), actual a Float?. */
static void assert_scale(float expected, const struct ScreenProfile* p) {
	if (!p->hasBottomScale) {
		FAIL("expected %.9g, actual null", (double) expected);
	}
	assert_float(expected, p->bottomScale, 1e-5f);
}

static struct ScreenInfo screen(int32_t id, int32_t w, int32_t h, float xdpi, float ydpi) {
	return (struct ScreenInfo) { id, w, h, xdpi, ydpi, 60.0f };
}

/* screen(id, w, h, xdpi), ydpi = xdpi */
static struct ScreenInfo screen1(int32_t id, int32_t w, int32_t h, float xdpi) {
	return screen(id, w, h, xdpi, xdpi);
}

/* ScreenProfile(top, bottom, override): NULL for null, the defaults. */
static struct ScreenProfile profile(struct ScreenInfo top, const struct ScreenInfo* bottom, const int32_t* override) {
	struct ScreenProfile p;
	ScreenProfile_init(&p, &top, bottom, override);
	return p;
}

static const int32_t* override(int32_t value) {
	int32_t* at = t_alloc(sizeof(*at));
	*at = value;
	return at;
}

// As `adb shell dumpsys display` reports them on the Retroid Pocket Duo Lite (GammaOS Next Lite).
#define duoTop screen(0, 1920, 1080, 320.842f, 318.976f)
#define duoBottom screen(1, 1280, 960, 318.745f, 320.842f)

TEST(retroidPocketDuoLite) {
	struct ScreenInfo bottom = duoBottom;
	struct ScreenProfile p = profile(duoTop, &bottom, NULL);
	assert_float(6.75f, p.topScale, 0.0f);
	assert_size(284, 160, p.topCanvas, true);
	assert_scale(6, &p);
	assert_size(213, 160, p.bottomCanvas, p.hasBottomCanvas);
	// Its dpi says the top is 13% taller (6.79), inside the tolerance: the panels are the same height.
	assert_source(BottomScaleSource_SAME_HEIGHT, &p);
	ASSERT_TRUE(p.hasBottomScaleExact); /* p.bottomScaleExact!! */
	assert_float(6.0f, p.bottomScaleExact, 1e-4f);
}

TEST(retroidPocketDuoLiteWithOverride) {
	struct ScreenInfo bottom = duoBottom;
	struct ScreenProfile p = profile(duoTop, &bottom, override(7));
	assert_scale(7, &p);
	assert_size(182, 137, p.bottomCanvas, p.hasBottomCanvas);
	assert_source(BottomScaleSource_OVERRIDE, &p);
	assert_float(6.75f, p.topScale, 0.0f);
}

TEST(dsStyleTwoSameFourThreeScreens) {
	struct ScreenInfo bottom = screen1(1, 640, 480, 200.0f);
	struct ScreenProfile p = profile(screen1(0, 640, 480, 200.0f), &bottom, NULL);
	// 240 wide limits it: 640 / 240. Bottom matches topScale exactly so physical pixels are identical.
	assert_float(640.0f / 240.0f, p.topScale, 1e-5f);
	assert_size(240, 180, p.topCanvas, true);
	assert_scale(640.0f / 240.0f, &p);
	assert_size(240, 180, p.bottomCanvas, p.hasBottomCanvas);
}

TEST(dsStyleTwoHighResFourThreeScreens) {
	struct ScreenInfo bottom = screen1(1, 1280, 960, 320.0f);
	struct ScreenProfile p = profile(screen1(0, 1280, 960, 320.0f), &bottom, NULL);
	assert_float(1280.0f / 240.0f, p.topScale, 1e-5f);
	assert_size(240, 180, p.topCanvas, true);
	assert_scale(1280.0f / 240.0f, &p);
	assert_size(240, 180, p.bottomCanvas, p.hasBottomCanvas);
}

TEST(threeTwoTop) {
	struct ScreenInfo bottom = screen1(1, 640, 480, 250.0f);
	struct ScreenProfile p = profile(screen1(0, 720, 480, 250.0f), &bottom, NULL);
	assert_float(3.0f, p.topScale, 0.0f);
	assert_size(240, 160, p.topCanvas, true);
	assert_scale(3, &p);
	assert_size(213, 160, p.bottomCanvas, p.hasBottomCanvas);
}

TEST(fourThreeTopAtHighResolution) {
	struct ScreenProfile p = profile(screen1(0, 1440, 1080, 400.0f), NULL, NULL);
	assert_float(6.0f, p.topScale, 0.0f);
	assert_size(240, 180, p.topCanvas, true);
}

TEST(dpiThatClearlyDiffersIsUsed) {
	// A small bottom panel: same pixels as the Duo's, half again as dense, so 6.75 * 1.5 = 10.125.
	struct ScreenInfo bottom = screen1(1, 1280, 960, 600.0f);
	struct ScreenProfile p = profile(screen1(0, 1920, 1080, 400.0f), &bottom, NULL);
	assert_source(BottomScaleSource_DPI, &p);
	assert_scale(10.125f, &p);
	assert_size(126, 94, p.bottomCanvas, p.hasBottomCanvas);
}

TEST(badDpiFallsBackToSameHeight) {
	static const float bad[][2] = {
		{ 0.0f, 0.0f },
		{ NAN, NAN },
		{ INFINITY, INFINITY },
		{ 160.0f, 0.0f },   // y missing
		{ 30.0f, 30.0f },   // a placeholder, too low
		{ 5000.0f, 5000.0f }, // too high
		{ 200.0f, 600.0f }, // x and y disagree: not square pixels, neither is right
	};
	for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
		float x = bad[i][0];
		float y = bad[i][1];
		struct ScreenInfo bottoms[2] = { screen1(1, 1280, 960, 600.0f), screen(1, 1280, 960, x, y) };
		struct ScreenProfile ps[2] = {
			profile(screen(0, 1920, 1080, x, y), &bottoms[0], NULL),
			profile(screen1(0, 1920, 1080, 400.0f), &bottoms[1], NULL),
		};
		for (int k = 0; k < 2; ++k) {
			const struct ScreenProfile* p = &ps[k];
			t_context("dpi %g x %g", (double) x, (double) y);
			assert_source(BottomScaleSource_SAME_HEIGHT, p);
			assert_scale(6, p);
			assert_size(213, 160, p->bottomCanvas, p->hasBottomCanvas);
		}
	}
}

TEST(onlyXdpiBadStillUsesYdpi) {
	struct ScreenInfo bottom = screen(1, 1280, 960, 0.0f, 600.0f);
	struct ScreenProfile p = profile(screen(0, 1920, 1080, 0.0f, 400.0f), &bottom, NULL);
	assert_source(BottomScaleSource_DPI, &p);
	assert_scale(10.125f, &p);
}

TEST(overrideOutOfRange) {
	struct ScreenInfo bottom = duoBottom;
	// 0 or less means Auto.
	struct ScreenProfile zero = profile(duoTop, &bottom, override(0));
	assert_scale(6, &zero);
	assert_source(BottomScaleSource_SAME_HEIGHT, &zero);
	// Larger than the screen: one GBA pixel fills it.
	struct ScreenProfile huge = profile(duoTop, &bottom, override(5000));
	assert_scale(960, &huge);
	assert_size(1, 1, huge.bottomCanvas, huge.hasBottomCanvas);
}

TEST(tinyBottomNeverGoesBelowOne) {
	struct ScreenInfo bottom = screen1(1, 100, 40, 0.0f); // same height: 40 / 160 = 0.25
	struct ScreenProfile p = profile(duoTop, &bottom, NULL);
	assert_scale(1, &p);
	assert_size(100, 40, p.bottomCanvas, p.hasBottomCanvas);
}

static bool ends_with(const char* text, const char* end) {
	size_t length = strlen(text);
	size_t endLength = strlen(end);
	return length >= endLength && strcmp(text + length - endLength, end) == 0;
}

TEST(noBottomScreen) {
	struct ScreenProfile p = profile(duoTop, NULL, NULL);
	assert_float(6.75f, p.topScale, 0.0f);
	ASSERT_FALSE(p.hasBottomScale);   /* assertNull(p.bottomScale) */
	ASSERT_FALSE(p.hasBottomCanvas);  /* assertNull(p.bottomCanvas) */
	ASSERT_FALSE(p.hasBottomScaleSource); /* assertNull(p.bottomScaleSource) */
	char line[ScreenProfile_DESCRIBE_MAX];
	ScreenProfile_describe(&p, line, sizeof(line));
	t_context("%s", line);
	ASSERT_TRUE(ends_with(line, "no bottom"));
}

TEST(topScaleAgreesWithScreenFit) {
	static const int32_t sizes[][2] = { { 1920, 1080 }, { 640, 480 }, { 720, 480 }, { 1440, 1080 }, { 1280, 960 }, { 2400, 1080 } };
	for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i) {
		int32_t w = sizes[i][0];
		int32_t h = sizes[i][1];
		struct ScreenProfile p = profile(screen1(0, w, h, 300.0f), NULL, NULL);
		struct ViewportSize fit = ScreenFit_viewport(w, h, 240, 160, AspectRatio_ORIGINAL, false);
		struct ViewportSize ours = { kt_round_float(240 * p.topScale), kt_round_float(160 * p.topScale) };
		t_context("%dx%d", (int) w, (int) h);
		if (!ViewportSize_equals(&fit, &ours)) {
			FAIL("expected ViewportSize(%d, %d), actual ViewportSize(%d, %d)", (int) fit.width, (int) fit.height,
			     (int) ours.width, (int) ours.height);
		}
	}
}

TEST(describeNamesTheNumbers) {
	struct ScreenInfo bottom = duoBottom;
	struct ScreenProfile p = profile(duoTop, &bottom, NULL);
	char line[ScreenProfile_DESCRIBE_MAX];
	ScreenProfile_describe(&p, line, sizeof(line));
	t_context("%s", line);
	ASSERT_TRUE(strstr(line, "scale 6.75 canvas 284x160") != NULL);
	ASSERT_TRUE(strstr(line, "scale 6.0 (SAME_HEIGHT") != NULL);
	ASSERT_TRUE(strstr(line, "canvas 213x160") != NULL);
}
