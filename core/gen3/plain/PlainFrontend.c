/* PlainFrontend.c: translated from app/src/main/java/com/khumam/gbaduo/frontend/plain/PlainFrontend.kt (the comment on
 * the object is in PlainFrontend.h). */
#include "plain/PlainFrontend.h"

#include "SplitGate.h"

#include <stddef.h>

/* private val whole = TopRequest() */
static const struct TopRequest whole = { SplitGate_NONE, NULL, false, false, false, false, TitleTop_NONE };

static const struct FrontendSession* start(void* self, const struct LoadedGame* game, const struct ScreenProfile* screens) {
	(void) self;
	(void) game;
	(void) screens;
	return &PlainFrontend_session;
}

static const struct TopRequest* afterFrames(void* self) {
	(void) self;
	return &whole;
}

static const struct BottomPainter* newBottomPainter(void* self) {
	(void) self;
	return NULL;
}

static void screensChanged(void* self, const struct ScreenProfile* screens) {
	(void) self;
	(void) screens;
}

static void stop(void* self) {
	(void) self;
}

const struct Frontend PlainFrontend = { NULL, start };

/* override val topFit = TopFit.USER_SETTINGS */
const struct FrontendSession PlainFrontend_session = {
	NULL, TopFit_USER_SETTINGS, afterFrames, newBottomPainter, screensChanged, stop,
};
