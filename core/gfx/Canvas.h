/* Canvas.h: the core's stand-in for the Android drawing calls the Kotlin frontends make (android.graphics.Canvas:
 * drawColor, drawBitmap), in game pixels (docs/rewrite-spec.md 7.1; decision D24). Not a Kotlin source file: each
 * function says which call it stands for and what of that call it does. The core never scales (the frontend does):
 * a picture is copied pixel for pixel. Step D added it for BagPanel; steps E and F draw through the same calls. */
#ifndef GFX_CANVAS_H
#define GFX_CANVAS_H

#include <stdint.h>

/** A picture to draw on: width x height pixels, 0xAARRGGBB, row by row (the Kotlin's IntArrays' layout). */
struct Canvas {
	uint32_t* pixels;
	int32_t width;
	int32_t height;
};

/**
 * Canvas.drawColor(color): every pixel of the canvas becomes color.
 * Android blends the colour over the canvas (SRC_OVER): for an opaque colour, as every caller here gives, that is this
 * fill. A colour with less alpha is not blended here: Canvas_drawColorOver blends (MenuFade.paint's overlay).
 * Canvas.drawColor(color, PorterDuff.Mode.SRC) (PartyScreen's: the picture's edge colour, the fade's black or white) is
 * this fill exactly for any colour: SRC puts the source in place of the destination, its alpha too.
 */
void Canvas_drawColor(const struct Canvas* canvas, uint32_t color);

/**
 * Canvas.drawColor(color) with a translucent colour (step E, for MenuFade.paint: black or white at alpha level * 255 /
 * 16): the colour blended over every pixel of the canvas (SRC_OVER, decision D18), each of red, green and blue
 * (dst * (255 - a) + src * a + 127) / 255 with a the colour's alpha, the result opaque (alpha 0xFF). Android's own
 * rounding is not known to a bit (no JVM test can draw it): this formula is the decision, and CanvasTest checks it.
 * Alpha 0 leaves each colour channel as it was (the alpha still becomes opaque); alpha 255 is the colour.
 */
void Canvas_drawColorOver(const struct Canvas* canvas, uint32_t color);

/**
 * Canvas.drawBitmap(bitmap, src, dst, paint) at one canvas pixel a bitmap pixel: the rectangle [sl, sr) x [st, sb) of
 * bitmap (bitmapWidth x bitmapHeight, the same layout) copied with its top-left corner at (dl, dt). What lies outside
 * the bitmap or the canvas is left out (both clipped, as Android clips). Pixels are copied, not blended: Android
 * blends the bitmap over the canvas (SRC_OVER), which for the opaque pictures the frontends draw is this copy.
 * An empty or inverted rectangle draws nothing.
 */
void Canvas_drawBitmap(const struct Canvas* canvas, const uint32_t* bitmap, int32_t bitmapWidth, int32_t bitmapHeight,
                       int32_t sl, int32_t st, int32_t sr, int32_t sb, int32_t dl, int32_t dt);

#endif
