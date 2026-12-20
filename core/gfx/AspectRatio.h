/* AspectRatio.h: the enum AspectRatio of app/src/main/java/com/khumam/gbaduo/emu/AspectRatio.kt, the part ScreenFit
 * and TopScreenController use (the entries, their ratio and their names). Not translated: id, displayName, byId and
 * AspectSettings (the old app's settings, which the spec drops). */
#ifndef GFX_ASPECT_RATIO_H
#define GFX_ASPECT_RATIO_H

#include <stdbool.h>

/**
 * The shape of the game picture (Settings > Aspect ratio). [ratio] is width / height; null means
 * "the game's own" for [ORIGINAL]; the screen's own for [STRETCH], which fills it edge to edge.
 */
enum AspectRatio {
	AspectRatio_ORIGINAL,
	AspectRatio_FOUR_THREE,
	AspectRatio_SIXTEEN_NINE,
	AspectRatio_STRETCH,
};

/* ratio: false where the Kotlin's is null. */
static inline bool AspectRatio_ratio(enum AspectRatio aspect, float* ratio) {
	switch (aspect) {
	case AspectRatio_FOUR_THREE:
		*ratio = 4.0f / 3.0f;
		return true;
	case AspectRatio_SIXTEEN_NINE:
		*ratio = 16.0f / 9.0f;
		return true;
	default:
		return false;
	}
}

/* The entry's name (Kotlin's toString). */
static inline const char* AspectRatio_name(enum AspectRatio aspect) {
	switch (aspect) {
	case AspectRatio_ORIGINAL:
		return "ORIGINAL";
	case AspectRatio_FOUR_THREE:
		return "FOUR_THREE";
	case AspectRatio_SIXTEEN_NINE:
		return "SIXTEEN_NINE";
	case AspectRatio_STRETCH:
		return "STRETCH";
	}
	return "?";
}

#endif
