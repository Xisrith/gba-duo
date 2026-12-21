/* Frontend.h: translated from app/src/main/java/com/khumam/gbaduo/frontend/Frontend.kt.
 *
 * C: an interface is a struct of function pointers, each called with self (core/gen3/README.md, "Classes"). The Kotlin's
 * ScreenProfile is the core's two canvases in game pixels (see LoadedGame below); the Kotlin's Canvas is gfx/Canvas.h's
 * (in game pixels). Order: the Kotlin's, but the interfaces that others take come before them (BottomTarget before
 * BottomPainter, BottomPainter and TopRequest before FrontendSession, FrontendSession before Frontend): C needs a type
 * declared before a pointer to a function that takes it is. */
#ifndef GEN3_FRONTEND_H
#define GEN3_FRONTEND_H

#include "Gen3Game.h"
#include "ScreenProfile.h"
#include "SplitGate.h"
#include "gen3_mem.h"

#include <stdbool.h>
#include <stdint.h>

/** The game as the core loaded it, for picking and starting a frontend. Emu thread.
 * C: read8 and read32 are gen3_read8 and gen3_read32 on mem (the running game's memory, gen3_mem.h), which stays the
 * caller's for as long as the game is loaded; its ROM is the ROM the Kotlin read through Gen3Native.romBytes. */
struct LoadedGame {
	/** The GBA header's game code ("BPRE"); empty for GB / GBC.
	 * C: 4 characters and a 0. */
	char gameCode[5];
	/** The GBA header's version byte (which release of a game). */
	int32_t revision;
	/** Live game memory, any bus address. */
	const struct Gen3Mem* mem;
};

/** How the top screen fits the picture. */
enum TopFit {
	/** The player's aspect and whole-number scaling settings. */
	TopFit_USER_SETTINGS,

	/**
	 * The game's own shape as big as it fits, any fraction ([ScreenProfile.topScale]): one GBA pixel the same size on
	 * both screens, whatever the aspect and integer settings say. On a wide screen that is the full height.
	 */
	TopFit_FIT_HEIGHT,
};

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
	/** Widened title sequence / Main Menu mode (TitleTop_NONE = 0, else 1..3; 284x160 without a split). */
	int32_t titleMode; /* default TitleTop_NONE */
};

/** The bottom screen's surface.
 * C: the block is a function with one context (core/gen3/README.md, "Lambdas"); the canvas is gfx/Canvas.h's, the
 * bottom canvas in game pixels. */
struct Canvas;

struct BottomTarget {
	void* self;
	/** Draws [block] on the whole surface and shows it; false (nothing drawn) when the surface is gone or busy. */
	bool (*draw)(void* self, void (*block)(void* context, const struct Canvas* canvas), void* context);
	/* C only (step F, the coordinator's decision on mirrored menus): draws block on a surface of the game's whole frame
	 * (Snapshot.BAND_WIDTH x BAND_MAX_ROWS, 240x160), which the frontend shows scaled to fit the bottom screen, as the
	 * Kotlin's mirror scaled the frame itself (the core never scales). NULL, or false (nothing drawn), when the bottom
	 * canvas holds that frame whole at one canvas pixel a game pixel: the caller then draws on the canvas with draw. */
	bool (*drawFitted)(void* self, void (*block)(void* context, const struct Canvas* canvas), void* context);
};

/** Draws the bottom screen. Bottom render thread only.
 * C: the core has no render thread: retro_run calls frame on the emulation thread, after the frame has run. */
struct BottomPainter {
	void* self;
	/**
	 * A new surface, or a new size: everything is drawn again on the next [frame]. [scale]: bottom pixels per GBA
	 * pixel ([ScreenProfile.bottomScale]); the surface is [widthPx] / [scale] x [heightPx] / [scale] GBA pixels.
	 * C: the core is given the bottom canvas in game pixels and scale 1 (it never scales: the frontend does).
	 */
	void (*resize)(void* self, int32_t widthPx, int32_t heightPx, int32_t scale);

	/** Once a vsync. Draws only when the picture changed, and never a picture that mixes two of the game's states.
	 * C: once a retro_run. */
	void (*frame)(void* self, const struct BottomTarget* target);
};

/** One game's frontend while it runs. */
struct FrontendSession {
	void* self;

	/** How the top screen fits the game's picture while this session runs. */
	enum TopFit topFit;

	/**
	 * Emu thread, after the frames of each loop: what the top screen should show from the next loop on, before
	 * [TopScreenController]'s gates. Cheap: a few reads of game memory, nothing allocated.
	 */
	const struct TopRequest* (*afterFrames)(void* self);

	/** Bottom render thread, once for each bottom screen opened: what draws it; null leaves it black.
	 * C: NULL for null. The painter is the session's own (made in start, so that nothing is allocated after the game
	 * has loaded): a new one in the Kotlin, the same one started afresh here. */
	const struct BottomPainter* (*newBottomPainter)(void* self);

	/**
	 * Emu thread, between loops: the bottom screen appeared, went away or was switched off; [screens] is how both are
	 * now. Without a bottom screen the game goes whole on the top (nothing may be cut to a screen that isn't there).
	 */
	void (*screensChanged)(void* self, const struct ScreenProfile* screens);

	/** Emu thread, after the last frame.
	 * C: also frees what start allocated (the Kotlin's garbage collector): the session is not used after it. */
	void (*stop)(void* self);
};

/** What draws the two screens for a game beyond the game's own picture on the top: see [Frontends]. */
struct Frontend {
	void* self;
	/**
	 * Emu thread, after the game is loaded and before its first frame; one-time heavy work (ROM art) belongs here.
	 * [screens]: both screens' sizes in GBA pixels; without a bottom screen ([ScreenProfile.bottom] null) the game
	 * stays whole on the top.
	 * C: screens is a ScreenProfile with only what the frontends read of it: topCanvas, and with a bottom screen
	 * hasBottom, hasBottomCanvas and bottomCanvas (the core knows the two canvases in game pixels, not the displays;
	 * bottomScale is 1). NULL when memory for the session runs out (the core then runs the plain frontend).
	 */
	const struct FrontendSession* (*start)(void* self, const struct LoadedGame* game, const struct ScreenProfile* screens);
};

#endif
