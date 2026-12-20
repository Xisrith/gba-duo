/* Frontends.h: translated from app/src/main/java/com/khumam/gbaduo/frontend/Frontends.kt. */
#ifndef GEN3_FRONTENDS_H
#define GEN3_FRONTENDS_H

#include "Frontend.h"
#include "Gen3Frontend.h"

/** Picks the frontend for a loaded game: the Gen III one for a release it knows, else the plain one.
 * C: the Gen III frontend is made in gen3 (the caller's, for as long as the frontend is used). */
const struct Frontend* Frontends_forGame(const struct LoadedGame* game, struct Gen3Frontend* gen3);

#endif
