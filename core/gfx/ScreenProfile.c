/* ScreenProfile.c: translated from app/src/main/java/com/khumam/gbaduo/screens/ScreenProfile.kt (the comments on the
 * types are in ScreenProfile.h). The arithmetic is Kotlin's Float, here float: each operation rounded to 32 bits, in
 * the Kotlin's order. */
#include "ScreenProfile.h"

#include "kotlin.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool GbaSize_equals(const struct GbaSize* a, const struct GbaSize* b) {
	return a->width == b->width && a->height == b->height;
}

const char* BottomScaleSource_name(enum BottomScaleSource source) {
	switch (source) {
	case BottomScaleSource_OVERRIDE:
		return "OVERRIDE";
	case BottomScaleSource_DPI:
		return "DPI";
	case BottomScaleSource_SAME_HEIGHT:
		return "SAME_HEIGHT";
	}
	return "?";
}

/* ---- companion object (private) ---- */

/** Outside this a reported dpi is a placeholder, not a measurement. */
#define MIN_DPI 72.0f
#define MAX_DPI 1200.0f

/** Pixels are square, so x and y dpi that disagree by more than this mean neither is right. */
#define MAX_XY_DPI_GAP 0.1f

static bool plausible(float dpi);

/** The screen's dpi for heights, or null when the reported values can't be trusted. C: false for null. */
static bool dpi(const struct ScreenInfo* screen, float* out) {
	float x = screen->xdpi;
	float y = screen->ydpi;
	if (!plausible(y)) {
		return false;
	}
	if (plausible(x) && fabsf(x / y - 1.0f) > MAX_XY_DPI_GAP) {
		return false;
	}
	*out = y;
	return true;
}

static bool plausible(float dpi) {
	return isfinite(dpi) && dpi >= MIN_DPI && dpi <= MAX_DPI;
}

/** Whole GBA pixels in [px] screen pixels; the small epsilon keeps 1080 / 6.75 at 160, not 159. */
static int32_t wholeGbaPixels(int32_t px, float scale) {
	return kt_float_to_int(floorf((float) px / scale + 1e-3f));
}

static int32_t max_int(int32_t a, int32_t b) {
	return a >= b ? a : b;
}

static int32_t min_int(int32_t a, int32_t b) {
	return a <= b ? a : b;
}

/* ---- the constructor and init ---- */

void ScreenProfile_init(struct ScreenProfile* profile, const struct ScreenInfo* top, const struct ScreenInfo* bottom,
                        const int32_t* bottomScaleOverride) {
	memset(profile, 0, sizeof(*profile));
	profile->top = *top;
	if (bottom) {
		profile->bottom = *bottom;
		profile->hasBottom = true;
	}
	if (bottomScaleOverride) {
		profile->bottomScaleOverride = *bottomScaleOverride;
		profile->hasBottomScaleOverride = true;
	}

	profile->topScale = kt_min_float((float) top->widthPx / (float) ScreenProfile_GBA_WIDTH,
	                                 (float) top->heightPx / (float) ScreenProfile_GBA_HEIGHT);

	profile->topCanvas = (struct GbaSize) {
		max_int(ScreenProfile_GBA_WIDTH, wholeGbaPixels(top->widthPx, profile->topScale)),
		max_int(ScreenProfile_GBA_HEIGHT, wholeGbaPixels(top->heightPx, profile->topScale)),
	};

	if (bottom == NULL) {
		profile->hasBottomScaleExact = false;
		profile->hasBottomScaleSource = false;
		profile->hasBottomScale = false;
		profile->hasBottomCanvas = false;
	} else {
		float sameHeight = profile->topScale * (float) bottom->heightPx / (float) top->heightPx;
		float topDpi = 0.0f;
		float bottomDpi = 0.0f;
		bool hasTopDpi = dpi(top, &topDpi);
		bool hasBottomDpi = dpi(bottom, &bottomDpi);
		bool hasByDpi = hasTopDpi && hasBottomDpi;
		float byDpi = hasByDpi ? profile->topScale * bottomDpi / topDpi : 0.0f;
		bool dpiDiffers = hasByDpi && fabsf(byDpi / sameHeight - 1.0f) > ScreenProfile_SAME_HEIGHT_TOLERANCE;
		profile->bottomScaleExact = dpiDiffers ? byDpi : sameHeight;
		profile->hasBottomScaleExact = true;
		float largest = (float) max_int(1, min_int(bottom->widthPx, bottom->heightPx));
		bool hasOverride = bottomScaleOverride != NULL && *bottomScaleOverride >= 1;
		if (hasOverride) {
			profile->bottomScaleSource = BottomScaleSource_OVERRIDE;
		} else if (dpiDiffers) {
			profile->bottomScaleSource = BottomScaleSource_DPI;
		} else {
			profile->bottomScaleSource = BottomScaleSource_SAME_HEIGHT;
		}
		profile->hasBottomScaleSource = true;
		float scale = hasOverride ? (float) *bottomScaleOverride : profile->bottomScaleExact;
		if (scale < 1.0f) {
			scale = 1.0f;
		}
		if (scale > largest) {
			scale = largest;
		}
		profile->bottomScale = scale;
		profile->hasBottomScale = true;
		profile->bottomCanvas = (struct GbaSize) {
			wholeGbaPixels(bottom->widthPx, scale),
			wholeGbaPixels(bottom->heightPx, scale),
		};
		profile->hasBottomCanvas = true;
	}
}

/* ---- describe ---- */

/* Kotlin's (Java's) Float.toString, as a string template prints a Float: the shortest decimal that reads back as the
 * same float, of one or two digits when one would do (the closer of the two), "6.75", "320.842", "6.0"; plain from
 * 10^-3 to under 10^7, else "1.0E10"; "NaN", "Infinity", "-Infinity", "0.0", "-0.0". Taken here as the closest
 * decimal of each length tried in turn: at a power of two, where the floats on the two sides are not the same
 * distance away, Java can choose a decimal of that length farther away, which this does not (not seen in a log line
 * so far). out has room for 32 bytes. */
static void float_string(float value, char* out) {
	if (isnan(value)) {
		strcpy(out, "NaN");
		return;
	}
	if (isinf(value)) {
		strcpy(out, value < 0 ? "-Infinity" : "Infinity");
		return;
	}
	if (value == 0.0f) {
		strcpy(out, signbit(value) ? "-0.0" : "0.0");
		return;
	}
	char scientific[32];
	int precision = 1;
	for (; precision <= 9; ++precision) {
		snprintf(scientific, sizeof(scientific), "%.*e", precision - 1, (double) value);
		if (strtof(scientific, NULL) == value) {
			break;
		}
	}
	if (precision == 1) {
		snprintf(scientific, sizeof(scientific), "%.*e", 1, (double) value); /* the closer of one or two digits */
	}
	/* scientific: [-]d[.ddd]e[+-]xx: its digits and exponent */
	const char* at = scientific;
	char* o = out;
	if (*at == '-') {
		*o++ = '-';
		++at;
	}
	char digits[16];
	int count = 0;
	for (; *at != 'e'; ++at) {
		if (*at != '.') {
			digits[count++] = *at;
		}
	}
	int exponent = atoi(at + 1);
	while (count > 1 && digits[count - 1] == '0') {
		--count;
	}
	float magnitude = fabsf(value);
	if (magnitude >= 1e-3f && magnitude < 1e7f) {
		if (exponent >= 0) {
			for (int i = 0; i <= exponent; ++i) {
				*o++ = i < count ? digits[i] : '0';
			}
			*o++ = '.';
			if (count > exponent + 1) {
				for (int i = exponent + 1; i < count; ++i) {
					*o++ = digits[i];
				}
			} else {
				*o++ = '0';
			}
		} else {
			*o++ = '0';
			*o++ = '.';
			for (int i = 0; i < -exponent - 1; ++i) {
				*o++ = '0';
			}
			for (int i = 0; i < count; ++i) {
				*o++ = digits[i];
			}
		}
		*o = 0;
	} else {
		*o++ = digits[0];
		*o++ = '.';
		if (count > 1) {
			for (int i = 1; i < count; ++i) {
				*o++ = digits[i];
			}
		} else {
			*o++ = '0';
		}
		sprintf(o, "E%d", exponent);
	}
}

/* buildString's append, into a buffer that may run out (the rest is dropped). */
struct Builder {
	char* out;
	size_t size;
	size_t length;
};

static void append(struct Builder* b, const char* format, ...) __attribute__((format(printf, 2, 3)));
static void append(struct Builder* b, const char* format, ...) {
	if (b->length + 1 >= b->size) {
		return;
	}
	va_list args;
	va_start(args, format);
	int n = vsnprintf(b->out + b->length, b->size - b->length, format, args);
	va_end(args);
	if (n > 0) {
		b->length += (size_t) n < b->size - b->length ? (size_t) n : b->size - b->length - 1;
	}
}

size_t ScreenProfile_describe(const struct ScreenProfile* profile, char* out, size_t outSize) {
	struct Builder b = { out, outSize, 0 };
	if (outSize == 0) {
		return 0;
	}
	out[0] = 0;
	char x[32];
	char y[32];
	char scale[32];
	const struct ScreenInfo* top = &profile->top;
	float_string(top->xdpi, x);
	float_string(top->ydpi, y);
	float_string(profile->topScale, scale);
	append(&b, "top %dx%d (%sx%s dpi) scale %s canvas ", (int) top->widthPx, (int) top->heightPx, x, y, scale);
	append(&b, "%dx%d", (int) profile->topCanvas.width, (int) profile->topCanvas.height);
	if (!profile->hasBottom) {
		append(&b, ", no bottom");
	} else {
		const struct ScreenInfo* bottom = &profile->bottom;
		char bscale[32];
		char exact[32];
		float_string(bottom->xdpi, x);
		float_string(bottom->ydpi, y);
		float_string(profile->bottomScale, bscale);
		float_string(profile->bottomScaleExact, exact);
		append(&b, "; bottom %dx%d (%sx%s dpi) scale ", (int) bottom->widthPx, (int) bottom->heightPx, x, y);
		append(&b, "%s (%s, exact %s) canvas ", bscale, BottomScaleSource_name(profile->bottomScaleSource),
		       exact);
		append(&b, "%dx%d", (int) profile->bottomCanvas.width, (int) profile->bottomCanvas.height);
	}
	return b.length;
}
