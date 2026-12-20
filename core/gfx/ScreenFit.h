/* ScreenFit.h: translated from app/src/main/java/com/khumam/gbaduo/emu/ScreenFit.kt, the piece ScreenProfileTest uses
 * (ViewportSize and viewport). Not translated: prescale and isWholeNumber (the old app's GameView alone calls them). */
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

#endif
