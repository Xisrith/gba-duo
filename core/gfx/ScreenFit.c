/* ScreenFit.c: translated from app/src/main/java/com/khumam/gbaduo/emu/ScreenFit.kt (the comments are in ScreenFit.h). */
#include "ScreenFit.h"

#include "kotlin.h"

#include <math.h>

bool ViewportSize_equals(const struct ViewportSize* a, const struct ViewportSize* b) {
	return a->width == b->width && a->height == b->height;
}

static int32_t max_int(int32_t a, int32_t b) {
	return a >= b ? a : b;
}

struct ViewportSize ScreenFit_viewport(int32_t surfaceWidth, int32_t surfaceHeight, int32_t videoWidth, int32_t videoHeight,
                                       enum AspectRatio aspect, bool integer) {
	float shape = 0.0f;
	switch (aspect) {
	case AspectRatio_ORIGINAL:
		shape = (float) videoWidth / (float) videoHeight;
		break;
	case AspectRatio_STRETCH:
		shape = (float) surfaceWidth / (float) surfaceHeight;
		break;
	default:
		AspectRatio_ratio(aspect, &shape); /* aspect.ratio!!: every other entry has one */
		break;
	}
	// Largest box of that shape inside the surface.
	struct ViewportSize box;
	if ((float) surfaceWidth / shape <= (float) surfaceHeight) {
		box = (struct ViewportSize) { surfaceWidth, kt_round_float((float) surfaceWidth / shape) };
	} else {
		box = (struct ViewportSize) { kt_round_float((float) surfaceHeight * shape), surfaceHeight };
	}
	if (!integer) {
		return box;
	}
	// Each axis on its own, so every game pixel is the same size even when the shape isn't the game's.
	int32_t scaleX = max_int(1, kt_float_to_int(floorf((float) box.width / (float) videoWidth)));
	int32_t scaleY = max_int(1, kt_float_to_int(floorf((float) box.height / (float) videoHeight)));
	return (struct ViewportSize) { videoWidth * scaleX, videoHeight * scaleY };
}

int32_t ScreenFit_prescale(const struct ViewportSize* viewport, int32_t videoWidth, int32_t videoHeight) {
	float x = (float) viewport->width / (float) videoWidth;
	float y = (float) viewport->height / (float) videoHeight;
	return max_int(1, kt_float_to_int(ceilf(x >= y ? x : y)));
}

bool ScreenFit_isWholeNumber(const struct ViewportSize* viewport, int32_t videoWidth, int32_t videoHeight) {
	return viewport->width % videoWidth == 0 && viewport->height % videoHeight == 0;
}
