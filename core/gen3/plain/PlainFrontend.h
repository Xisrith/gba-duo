/* PlainFrontend.h: translated from app/src/main/java/com/khumam/gbaduo/frontend/plain/PlainFrontend.kt.
 *
 * C: a Kotlin object is one instance: PlainFrontend is that object as a Frontend and, what start gives, as a
 * FrontendSession. */
#ifndef GEN3_PLAIN_PLAIN_FRONTEND_H
#define GEN3_PLAIN_PLAIN_FRONTEND_H

#include "Frontend.h"

/** Every game without a frontend of its own: the game whole on the top screen, the bottom screen black. */
extern const struct Frontend PlainFrontend;

/* C: the object as a FrontendSession (what PlainFrontend's start returns: the object itself). */
extern const struct FrontendSession PlainFrontend_session;

#endif
