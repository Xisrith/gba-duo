/* frontend_run.c: the Gen III frontend inside retro_run (frontend_run.h).
 *
 * Not a translation of one Kotlin file: it does, in the order the old app did it, the parts of these that concern the
 * two pictures (the rest of them is Android's or the APK's):
 *   - emu/EmuThread.kt: play() picks the frontend (Frontends.forGame) and starts it with the screens; its loop gives
 *     the frontend a changed ScreenProfile, runs topScreen.apply() before the frames and
 *     topScreen.step(frontend.afterFrames()) after them; frontend.stop() at the end;
 *   - screens/BottomSurface.kt: for each bottom screen opened, the session's newBottomPainter(), resize() with the
 *     surface's size and then frame(target) each vsync, the target drawing the block on the whole surface;
 *   - frontend/TopScreenController.kt's NativeTopScreenCore (the controller's TopScreenCore on the core's calls: here
 *     emu.h's), translated below as it is; and EmuThread's TopScreenView, which gave the top picture's size and the
 *     aspect to the GameView: here nothing, since the top frame carries its size every retro_run (duo.h's rule 2) and
 *     the aspect setting is a dropped feature (docs/duoboy-decisions.md D20);
 *   - cpp/snapshot.c's publishing after each frame: Gen3Native_snapshotPublish of the memory core/emu describes.
 *
 * Differences from the old app's threads (core/README.md): the bottom screen is painted on the emulation thread right
 * after the frame whose memory it reads, so it is never a frame or more behind the top as the render thread was; a
 * bottom screen that goes away takes the split, the mirror and the hold with it at once (the old app's controller let
 * the split go after its gate's 3 loops). */
#include "frontend_run.h"

#include "Frontend.h"
#include "Frontends.h"
#include "Gen3Native.h"
#include "ScreenProfile.h"
#include "TopScreenController.h"
#include "emu.h"
#include "gen3_mem.h"
#include "plain/PlainFrontend.h"

#include "Canvas.h"
#include "Snapshot.h"

#include <string.h>

_Static_assert(FRONTEND_FRAME_W == Snapshot_BAND_WIDTH && FRONTEND_FRAME_H == Snapshot_BAND_MAX_ROWS,
               "frontend_paint's frame is the mirrored frame Gen3Bottom draws");

/* The game's memory as the frontend reads it, filled by core/emu after each frame. The frontend keeps a pointer to it
 * from the load on (its read8, read32, ROM and snapshot), so it is one struct that stays. */
static struct Gen3Mem g_mem;
static struct LoadedGame g_game;
static struct Gen3Frontend g_gen3; /* Frontends.forGame's Gen III frontend, when the game is one */
static const struct FrontendSession* g_session;

/* The bottom screen as the frontend was last told, and its painter (NULL: black). */
static bool g_bottom;
static const struct BottomPainter* g_painter;
static bool g_resized; /* the painter is to be given the canvas's size before its next frame */

/* ---- NativeTopScreenCore: TopScreenCore on the loaded core (TopScreenController.kt) ---- */

static void nativeSetBattleTop(void* self, int32_t period, int32_t dx, int32_t dy) {
	(void) self;
	emu_set_battle_top(period, dx, dy);
}

static void nativeSetSplit(void* self, int32_t y, int32_t h) {
	(void) self;
	emu_set_split(y, h);
}

static bool nativeSplitOn(void* self) {
	(void) self;
	return emu_split_on();
}

static void nativeSetMirror(void* self, bool on) {
	(void) self;
	emu_set_mirror(on);
}

static void nativeHoldTop(void* self, bool on) {
	(void) self;
	emu_hold_top(on);
}

static void nativeKeepTop(void* self) {
	(void) self;
	emu_keep_top();
}

static int32_t nativeVideoWidth(void* self) {
	(void) self;
	return (int32_t) emu_video_width();
}

static int32_t nativeVideoHeight(void* self) {
	(void) self;
	return (int32_t) emu_video_height();
}

static const struct TopScreenCore NativeTopScreenCore = {
	NULL, nativeSetBattleTop, nativeSetSplit, nativeSplitOn, nativeSetMirror, nativeHoldTop, nativeKeepTop,
	nativeVideoWidth, nativeVideoHeight,
};

/* EmuThread's TopScreenView: nothing to do in the core (see the top of this file). */
static void viewSetVideoSize(void* self, int32_t width, int32_t height) {
	(void) self;
	(void) width;
	(void) height;
}

static void viewSetAspectOverride(void* self, const enum AspectRatio* aspect) {
	(void) self;
	(void) aspect;
}

static const struct TopScreenView g_view = { NULL, viewSetVideoSize, viewSetAspectOverride };

/** The top screen: the whole frame, or what the frontend asks for (the battle split, a menu's hold). */
static struct TopScreenController g_topScreen;

/* ---- the screens ---- */

/* The two canvases as a ScreenProfile with what the frontends read of it (Frontend.h). */
static struct ScreenProfile profile(unsigned topW, unsigned topH, bool bottom, unsigned bottomW, unsigned bottomH) {
	struct ScreenProfile screens;
	memset(&screens, 0, sizeof(screens));
	screens.topScale = 1;
	screens.topCanvas = (struct GbaSize) { (int32_t) topW, (int32_t) topH };
	if (bottom) {
		screens.hasBottom = true;
		screens.bottomScaleExact = 1;
		screens.hasBottomScaleExact = true;
		screens.bottomScale = 1;
		screens.hasBottomScale = true;
		screens.bottomCanvas = (struct GbaSize) { (int32_t) bottomW, (int32_t) bottomH };
		screens.hasBottomCanvas = true;
	}
	return screens;
}

/* BottomSurface's show(session) on a new surface: the session's painter for it, given its size before its first frame. */
static void bottom_open(void) {
	g_painter = g_session->newBottomPainter(g_session->self);
	g_resized = true;
}

static void apply_overworld_top(bool bottom) {
	const struct OverworldTop* ow = (bottom && g_gen3.game) ? g_gen3.game->overworldTop : NULL;
	if (!ow) {
		emu_set_overworld_top(NULL);
		return;
	}
	struct EmuOverworldTop cfg = {
		.gMain = ow->gMain,
		.inBattleOffset = ow->inBattleOffset,
		.overworldCb2 = ow->overworldCb2,
		.backupMapLayout = ow->backupMapLayout,
		.mapHeader = ow->mapHeader,
		.saveBlock1Ptr = ow->saveBlock1Ptr,
		.objectEvents = ow->objectEvents,
		.sprites = ow->sprites,
		.spriteCoordOffset = ow->spriteCoordOffset,
		.primaryMetatiles = ow->primaryMetatiles,
		.isFrlg = ow->isFrlg,
	};
	emu_set_overworld_top(&cfg);
}

void frontend_load(unsigned topW, unsigned topH, bool bottom, unsigned bottomW, unsigned bottomH) {
	memset(&g_gen3, 0, sizeof(g_gen3));
	emu_memory(&g_mem);
	/* LoadedGame(NativeCore.gameCode(), NativeCore.rawRead8(ROM_REVISION), ..): the header's game code at 0x080000AC
	 * and its version byte at 0x080000BC (EmuThread's ROM_REVISION). */
	const uint8_t* code = gen3_rom_bytes(&g_mem, 0x080000AC, 4);
	memset(g_game.gameCode, 0, sizeof(g_game.gameCode));
	if (code) {
		memcpy(g_game.gameCode, code, 4);
	}
	g_game.revision = gen3_read8(&g_mem, 0x080000BC);
	g_game.mem = &g_mem;

	struct ScreenProfile screens = profile(topW, topH, bottom, bottomW, bottomH);
	const struct Frontend* frontend = Frontends_forGame(&g_game, &g_gen3);
	g_session = frontend->start(frontend->self, &g_game, &screens);
	if (!g_session) {
		/* C: memory ran out for the Gen III session: the game plays as any other. */
		g_session = PlainFrontend.start(PlainFrontend.self, &g_game, &screens);
	}
	TopScreenController_init(&g_topScreen, &NativeTopScreenCore, &g_view);
	g_bottom = bottom;
	g_painter = NULL;
	if (bottom) {
		bottom_open();
	}
	apply_overworld_top(bottom);
}

void frontend_unload(void) {
	emu_set_overworld_top(NULL);
	if (!g_session) {
		return;
	}
	g_session->stop(g_session->self);
	g_session = NULL;
	g_painter = NULL;
	g_bottom = false;
	memset(&g_gen3, 0, sizeof(g_gen3));
}

void frontend_screens(unsigned topW, unsigned topH, bool bottom, unsigned bottomW, unsigned bottomH) {
	struct ScreenProfile screens = profile(topW, topH, bottom, bottomW, bottomH);
	g_session->screensChanged(g_session->self, &screens);
	g_painter = NULL;
	if (bottom) {
		bottom_open();
		apply_overworld_top(true);
	} else {
		apply_overworld_top(false);
		if (g_bottom) {
			/* The game whole on the top at once (spec 6.2), the hold and the mirror first: a split does not end under
			 * them. The controller as new, as the core is now. */
			emu_hold_top(false);
			emu_set_mirror(false);
			emu_set_split(0, 0);
			TopScreenController_init(&g_topScreen, &NativeTopScreenCore, &g_view);
		}
	}
	g_bottom = bottom;
}

void frontend_before_frame(void) {
	TopScreenController_apply(&g_topScreen);
}

void frontend_after_frame(void) {
	emu_memory(&g_mem);
	Gen3Native_snapshotPublish(&g_mem);
	TopScreenController_step(&g_topScreen, g_session->afterFrames(g_session->self));
}

/* BottomSurface's target: the block on the whole canvas, always there to draw on; and (C only) the game's frame on a
 * surface of its own, when there is one. */
struct Target {
	struct Canvas canvas;
	struct Canvas frame; /* pixels NULL: none */
	enum frontend_painted painted;
};

static bool targetDraw(void* self, void (*block)(void* context, const struct Canvas* canvas), void* context) {
	struct Target* target = self;
	block(context, &target->canvas);
	target->painted = FRONTEND_PAINTED_CANVAS;
	return true;
}

static bool targetDrawFitted(void* self, void (*block)(void* context, const struct Canvas* canvas), void* context) {
	struct Target* target = self;
	if (!target->frame.pixels) {
		return false;
	}
	block(context, &target->frame);
	target->painted = FRONTEND_PAINTED_FRAME;
	return true;
}

enum frontend_painted frontend_paint(uint32_t* canvas, unsigned width, unsigned height, uint32_t* frame) {
	if (!g_painter) {
		return FRONTEND_PAINTED_NOTHING; /* nothing to draw: the screen stays black */
	}
	if (g_resized) {
		g_resized = false;
		g_painter->resize(g_painter->self, (int32_t) width, (int32_t) height, 1);
	}
	struct Target target = {
		{ canvas, (int32_t) width, (int32_t) height },
		{ frame, FRONTEND_FRAME_W, FRONTEND_FRAME_H },
		FRONTEND_PAINTED_NOTHING,
	};
	struct BottomTarget bottomTarget = { &target, targetDraw, targetDrawFitted };
	g_painter->frame(g_painter->self, &bottomTarget);
	return target.painted;
}
