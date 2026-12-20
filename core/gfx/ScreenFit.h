/* ScreenFit.h: translated from app/src/main/java/com/khumam/gbaduo/emu/ScreenFit.kt. ScreenProfileTest uses ViewportSize
 * and viewport; prescale and isWholeNumber are for the APK's top screen (android/app/src/main/c/video.c), which draws a
 * picture whose scale is not a whole number as the old app's GameView did. */
#ifndef GFX_SCREEN_FIT_H
#define GFX_SCREEN_FIT_H

#include "AspectRatio.h"

#include <stdbool.h>
#include <stdint.h>

struct ViewportSize {
	int32_t width;
	int32_t height;
};

/* The data class's ==: every field. */
bool ViewportSize_equals(const struct ViewportSize* a, const struct ViewportSize* b);

/**
 * Where the game picture goes on the screen: its shape from [AspectRatio], optionally whole-number scaled.
 * [AspectRatio.STRETCH] fills the screen edge to edge, so its pixels are not square. With [integer] on it
 * rounds each axis down on its own, so it leaves thin bars where the screen isn't a whole multiple of the game.
 */
struct ViewportSize ScreenFit_viewport(int32_t surfaceWidth, int32_t surfaceHeight, int32_t videoWidth, int32_t videoHeight,
                                       enum AspectRatio aspect, bool integer);

/**
 * Whole-number factor to draw the game at before shrinking it to [viewport]: the smallest one that is not
 * smaller than the viewport on either axis. Shrinking from it keeps every game pixel an even block.
 */
int32_t ScreenFit_prescale(const struct ViewportSize* viewport, int32_t videoWidth, int32_t videoHeight);

/** True when [viewport] is a whole multiple of the game on both axes: nothing to even out. */
bool ScreenFit_isWholeNumber(const struct ViewportSize* viewport, int32_t videoWidth, int32_t videoHeight);

#endif
