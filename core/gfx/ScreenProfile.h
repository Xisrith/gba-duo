/* ScreenProfile.h: translated from app/src/main/java/com/khumam/gbaduo/screens/ScreenProfile.kt. */
#ifndef GFX_SCREEN_PROFILE_H
#define GFX_SCREEN_PROFILE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** One display as Android reports it: real pixels, the OEM's dots per inch, refresh rate. */
struct ScreenInfo {
	int32_t displayId;
	int32_t widthPx;
	int32_t heightPx;
	float xdpi;
	float ydpi;
	float refreshHz;
};

/** A size counted in GBA pixels. */
struct GbaSize {
	int32_t width;
	int32_t height;
};

/* The data class's ==: every field. */
bool GbaSize_equals(const struct GbaSize* a, const struct GbaSize* b);

/** Where [ScreenProfile.bottomScale] came from, for the log line. */
enum BottomScaleSource {
	/** The user's pixel size setting. */
	BottomScaleSource_OVERRIDE,

	/** Both screens' dpi, which say the screens differ in height by more than [ScreenProfile.SAME_HEIGHT_TOLERANCE]. */
	BottomScaleSource_DPI,

	/** Both screens taken as the same physical height: a dpi is missing or wrong, or the two dpi values nearly agree. */
	BottomScaleSource_SAME_HEIGHT,
};

/* The entry's name (Kotlin's toString). */
const char* BottomScaleSource_name(enum BottomScaleSource source);

/**
 * Sizes of the two screens, in GBA pixels, so that one GBA pixel has the same physical size on both.
 *
 * The top shows the game at its normal size: 240x160 as big as it fits, any fraction ([topScale], 6.75 on the
 * Retroid Pocket Duo Lite, 2.667 on 640x480). The bottom uses the exact physical matching scale ([bottomScale],
 * 6.0 on the Duo Lite, 2.667 on 640x480) so one GBA pixel has the exact same physical size on both screens; the
 * renderer smooths fractional scales with the area-average shader and draws whole-number scales nearest-neighbour.
 *
 * The physical sizes come from the OEM's xdpi/ydpi, which are often off. On the Duo Lite (GammaOS) both screens report
 * about 320 dpi, which makes the top 86 mm tall and the bottom 76 mm, while the panels are the same height. So the dpi
 * is used only when it is a plausible number and says the heights differ by more than [SAME_HEIGHT_TOLERANCE];
 * otherwise the screens are taken as the same height ([BottomScaleSource.SAME_HEIGHT]). [bottomScaleOverride] (the
 * user's setting) beats both.
 *
 * C: a nullable field is its value and a has<Field> flag after it (false: null, the value 0).
 */
struct ScreenProfile {
	struct ScreenInfo top;
	struct ScreenInfo bottom;
	bool hasBottom;
	int32_t bottomScaleOverride;
	bool hasBottomScaleOverride;

	/** Top pixels per GBA pixel: 240x160 fit inside the top screen, the same box as `ScreenFit` ORIGINAL. */
	float topScale;

	/**
	 * The top screen in GBA pixels at [topScale]: the picture an extended battle scene fills. Never smaller than
	 * 240x160. 16:9 gives 284x160, 4:3 gives 240x180, 3:2 gives 240x160.
	 */
	struct GbaSize topCanvas;

	/** Bottom pixels per GBA pixel before rounding, from the dpi or the same-height rule. Null without a bottom. */
	float bottomScaleExact;
	bool hasBottomScaleExact;

	enum BottomScaleSource bottomScaleSource;
	bool hasBottomScaleSource;

	/**
	 * Bottom pixels per GBA pixel, at least 1.0 (matches physical pixel size with top unless overridden). Null without
	 * a bottom screen.
	 * DEPARTURE from Kotlin: kept as float (bottomScaleExact) rather than rounded to Int so dual 4:3 displays share
	 * identical physical GBA pixel scaling (smoothed by the area-average shader when fractional).
	 */
	float bottomScale;
	bool hasBottomScale;

	/** The bottom screen in whole GBA pixels at [bottomScale]; any leftover sub-pixel fraction is the margin. */
	struct GbaSize bottomCanvas;
	bool hasBottomCanvas;
};

/* The constructor and its init block: bottom and bottomScaleOverride NULL for null (bottomScaleOverride's default). */
void ScreenProfile_init(struct ScreenProfile* profile, const struct ScreenInfo* top, const struct ScreenInfo* bottom,
                        const int32_t* bottomScaleOverride);

/* The most bytes describe writes, its 0 included: the line with a bottom screen, every Int at 11 characters and
 * every Float at 15 ("-1.17549435E-38"), is 272 bytes; with room over. */
#define ScreenProfile_DESCRIBE_MAX 320

/** One line for the log. C: into out (outSize bytes, ScreenProfile_DESCRIBE_MAX is enough), 0-terminated, cut short
 * if it does not fit; returns its length. */
size_t ScreenProfile_describe(const struct ScreenProfile* profile, char* out, size_t outSize);

/* ---- companion object ---- */

#define ScreenProfile_GBA_WIDTH 240
#define ScreenProfile_GBA_HEIGHT 160

/**
 * How far the dpi may put the two screens' heights apart and still be read as "the same height". OEM dpi on a
 * dual-screen handheld is off by this much (the Duo Lite reports 13%); a real difference is bigger.
 */
#define ScreenProfile_SAME_HEIGHT_TOLERANCE 0.15f

#endif
