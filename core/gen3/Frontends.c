/* Frontends.c: translated from app/src/main/java/com/khumam/gbaduo/frontend/Frontends.kt (the comment is in
 * Frontends.h). */
#include "Frontends.h"

#include "plain/PlainFrontend.h"

const struct Frontend* Frontends_forGame(const struct LoadedGame* game, struct Gen3Frontend* gen3) {
	/* Gen3Frontend.detect(game) ?: PlainFrontend */
	return Gen3Frontend_detect(game, gen3) ? &gen3->frontend : &PlainFrontend;
}
