/* Gen3Frontend.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3Frontend.kt.
 *
 * Step A put the companion's BAND and the class TopRequests here (TopScreenControllerTest needs them); step F the rest
 * of the file, in its order but for TopRequests, which the Session holds and so comes before it (C needs a type
 * declared before a field of it). android.util.Log lines are left out where they stood. */
#ifndef GEN3_FRONTEND_GEN3_H
#define GEN3_FRONTEND_GEN3_H

#include "Frontend.h"
#include "Gen3Battle.h"
#include "Gen3Bottom.h"
#include "Gen3Game.h"
#include "Gen3Menus.h"
#include "ScreenProfile.h"

#include <stdbool.h>

/* ---- companion object (its BAND first: TopRequests uses it) ---- */

/** Gen III battles: the text box and command menus are the frame's bottom 48 rows.
 * C: SplitGate.pack(112, 48) worked out, so that it is a constant ((y shl 16) or (rows and 0xFFFF)). */
#define Gen3Frontend_BAND ((int32_t) ((112 << 16) | 48))

/**
 * The top screen's request for one loop: the battle scene cut at [BAND] (widened by [widen]), and what [MenuMirror]
 * settled on. Each of the 32 is made once, so a loop allocates nothing.
 */
struct Gen3Frontend_TopRequests {
	struct TopRequest all[32];
	struct TopRequest title[4]; /* indexed by titleMode - 1 (FRLG title, Emerald title, Main Menu, Edge Extend) */
};

/* The constructor: TopRequests(widen), widen NULL for null. */
void Gen3Frontend_TopRequests_init(struct Gen3Frontend_TopRequests* requests, const struct BattleTop* widen);

const struct TopRequest* Gen3Frontend_TopRequests_of(const struct Gen3Frontend_TopRequests* requests, bool scene,
                                                     const struct MenuMirror* menus);

const struct TopRequest* Gen3Frontend_TopRequests_ofBattle(const struct Gen3Frontend_TopRequests* requests, bool scene,
                                                           const struct MenuMirror* menus, bool battleAction);

/** Widened title screen or Main Menu request (titleMode 1..3), or whole frame for TitleTop_NONE. */
const struct TopRequest* Gen3Frontend_TopRequests_title(const struct Gen3Frontend_TopRequests* requests,
                                                        int32_t titleMode);

/** The whole frame on the top: no split, no hold, no mirror. */
const struct TopRequest* Gen3Frontend_TopRequests_whole(const struct Gen3Frontend_TopRequests* requests);

/**
 * The Gen III frontend (FireRed, LeafGreen, Emerald; Ruby and Sapphire's battle band): in a battle the top screen shows
 * the scene and the bottom screen the battle's windows rebuilt from the ROM's art; the Bag and the party on the bottom
 * screen while the top holds its picture; the idle party outside them ([Gen3Bottom]). The top screen fits the game at
 * its own pixel size ([TopFit.FIT_HEIGHT]), the size the bottom screen's pixels match.
 *
 * C: a Frontend (frontend, its self the Gen3Frontend), made by Gen3Frontend_detect in the caller's storage (the
 * Kotlin's private constructor). It owns nothing: start allocates the session, whose stop frees it.
 */
struct Gen3Frontend {
	struct Frontend frontend;
	const struct Gen3Game* game;
};

/**
 * [Gen3Bottom] from the first frame the art is there: a bottom screen that comes on opens before the emu thread has
 * read the art. Black (nothing drawn) until then.
 * C: a BottomPainter (painter, its self the LateBottom). The Kotlin's battle lambda is the session it reads it from;
 * the Gen3Bottom it makes is the session's (made in start: "new Gen3Bottom(battle)" is Gen3Bottom_restart on it).
 */
struct Gen3Frontend_Session;

struct Gen3Frontend_LateBottom {
	struct BottomPainter painter;
	struct Gen3Frontend_Session* battle; /* () -> Gen3Battle?: the session's battle */
	struct Gen3Bottom* painterMade; /* the Kotlin's painter: NULL for null */
	int32_t width;
	int32_t height;
	int32_t scale;
};

/**
 * While there is no bottom screen the game is whole on the top, as any other game; the art is read from the ROM the
 * first time there is one (at the start, or when the bottom screen comes on).
 *
 * C: the art is read in start, whether or not there is a bottom screen yet: nothing may be allocated once the game has
 * loaded (docs/rewrite-spec.md 6.5), so it cannot wait for a bottom screen that comes on later. The session is a
 * FrontendSession (session, its self the Session), allocated by start, freed by stop.
 */
struct Gen3Frontend_Session {
	struct FrontendSession session;
	const struct Gen3Game* game;
	/* read8, read32: gen3_read8 / gen3_read32 on this memory */
	const struct Gen3Mem* mem;
	/** Written on the emu thread, read by the bottom screen's painter. C: NULL for null. */
	struct Gen3Battle* battle;
	bool bottom;

	/** The game's full-screen menus on the bottom screen while the top holds. */
	struct MenuMirror menuMirror;
	struct Gen3Frontend_TopRequests requests;
	bool snapshots;

	/* C: what newBottomPainter makes (a LateBottom, and the Gen3Bottom it makes), made in start. */
	struct Gen3Frontend_LateBottom late;
	struct Gen3Bottom* bottomPainter; /* NULL when there is no battle */
};

/* ---- the rest of the companion object ---- */

/** The frontend for a Gen III release it knows; null for any other game.
 * C: into out (the caller's, for as long as the frontend is used); false for null. */
bool Gen3Frontend_detect(const struct LoadedGame* game, struct Gen3Frontend* out);

/**
 * The battle scene widened ([look]) when the widened picture fits the top screen at the game's pixel size
 * ([topCanvas]); else null, the scene alone (native battle_top.c draws [BattleTop.WIDTH] x [BattleTop.HEIGHT]
 * only). A wider top shows the widened picture with black at its sides.
 * C (decision D11, a deliberate departure from the Kotlin): [look] on any top canvas, null only for a null [look]: the
 * core shows the middle columns of the widened picture that fit a top canvas narrower than [BattleTop.WIDTH]
 * (docs/rewrite-spec.md 6.6), so the picture is widened on every top screen.
 */
const struct BattleTop* Gen3Frontend_widenFor(const struct BattleTop* look, const struct GbaSize* topCanvas);

#endif
