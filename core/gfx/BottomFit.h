/* BottomFit.h: translated from app/src/main/java/com/khumam/gbaduo/screens/BottomFit.kt. */
#ifndef GFX_BOTTOM_FIT_H
#define GFX_BOTTOM_FIT_H

#include <stdbool.h>
#include <stdint.h>

/** Where a picture goes on a surface, in surface pixels: [left]..[right) x [top]..[bottom). */
struct Placement {
	int32_t left;
	int32_t top;
	int32_t right;
	int32_t bottom;
};

int32_t Placement_width(const struct Placement* placement);
int32_t Placement_height(const struct Placement* placement);

/* The data class's ==: every field. */
bool Placement_equals(const struct Placement* a, const struct Placement* b);

/**
 * Where a bottom-screen picture of a fixed size in GBA pixels goes: at the profile's [ScreenProfile.bottomScale],
 * centred, so it has the top screen's pixel size. A picture laid out for another canvas never goes off the surface:
 * when it doesn't fit at that scale it takes the biggest whole scale that fits, and when it doesn't fit even at 1 it
 * is shrunk to fit (not whole pixels, the one way out left). A smaller one is centred, the rest left to the painter.
 */
struct Placement BottomFit_place(int32_t pictureWidth, int32_t pictureHeight, int32_t surfaceWidth, int32_t surfaceHeight,
                                 int32_t scale);

#endif
