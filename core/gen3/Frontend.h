/* Frontend.h: translated from app/src/main/java/com/khumam/gbaduo/frontend/Frontend.kt.
 *
 * Step A has only what TopScreenController needs: TopRequest; step D added BottomTarget (BagPanel draws on it). Step F
 * translates the rest of the file here, in its order (LoadedGame, Frontend, FrontendSession and TopFit before
 * TopRequest; BottomPainter between TopRequest and BottomTarget). */
#ifndef GEN3_FRONTEND_H
#define GEN3_FRONTEND_H

#include "Gen3Game.h"
#include "SplitGate.h"

#include <stdbool.h>
#include <stdint.h>

/** What the top screen should show; [TopScreenController] gates it and applies it in a fixed order. */
struct TopRequest {
	/** Rows of the frame cut to the bottom screen ([SplitGate.pack]); [SplitGate.NONE]: the whole frame on the top. */
	int32_t band; /* default SplitGate_NONE */
	/** While [band] is cut: the battle scene widened with its background (native battle_top.c); null: not widened. */
	const struct BattleTop* widen; /* default NULL */
	/** The top keeps its picture as it is (a menu on its way in or out, a popup the top shouldn't show). */
	bool hold; /* default false */
	/** The whole frame goes to the bottom screen (a full-screen menu); the top keeps its picture meanwhile. */
	bool mirror; /* default false */
	/** Copy the top's picture now, for a later [hold] (one from before a fade to black). */
	bool keepTop; /* default false */
};

/* Step D: BagPanel.drawTo takes BottomTarget (BottomPainter, before it in the Kotlin, comes with step F). */

/** The bottom screen's surface.
 * C: an interface (called with self); the Kotlin's Canvas is the core's (gfx/Canvas.h, in game pixels), and the block
 * a function with one context (core/gen3/README.md, "Lambdas"). */
struct Canvas;

struct BottomTarget {
	void* self;
	/** Draws [block] on the whole surface and shows it; false (nothing drawn) when the surface is gone or busy. */
	bool (*draw)(void* self, void (*block)(void* context, const struct Canvas* canvas), void* context);
};

#endif
