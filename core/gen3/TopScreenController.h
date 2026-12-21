/* TopScreenController.h: translated from app/src/main/java/com/khumam/gbaduo/frontend/TopScreenController.kt. */
#ifndef GEN3_TOP_SCREEN_CONTROLLER_H
#define GEN3_TOP_SCREEN_CONTROLLER_H

#include "AspectRatio.h"
#include "Frontend.h"
#include "Gen3Game.h"
#include "SplitGate.h"

#include <stdbool.h>
#include <stdint.h>

/* The interfaces come first here (the Kotlin declares them after the class): C needs them to declare its fields.
 * An interface is a struct of function pointers, each called with self, the implementation's own state. */

/** The core's calls [TopScreenController] makes ([NativeCore] on the device). */
struct TopScreenCore {
	void* self;
	void (*setBattleTop)(void* self, int32_t period, int32_t dx, int32_t dy);
	void (*setSplit)(void* self, int32_t y, int32_t h);
	bool (*splitOn)(void* self);
	void (*setMirror)(void* self, bool on);
	void (*holdTop)(void* self, bool on);
	void (*keepTop)(void* self);
	int32_t (*videoWidth)(void* self);
	int32_t (*videoHeight)(void* self);
	void (*recordTop)(void* self, bool active); /* optional: NULL when unused */
	/* Optional (may be NULL): widen title screen / Main Menu to 284x160 without a split (TitleTop_NONE = off). */
	void (*setTitleTop)(void* self, int32_t mode);
};

/** The top screen's view ([com.khumam.gbaduo.emu.GameView] on the device). */
struct TopScreenView {
	void* self;
	void (*setVideoSize)(void* self, int32_t width, int32_t height);
	/* aspect: NULL for null */
	void (*setAspectOverride)(void* self, const enum AspectRatio* aspect);
};

/**
 * Applies the frontend's [TopRequest]s to the core and the top screen's view, emu thread only. Each loop:
 * [apply] before the frames (the menu's mirror and hold first, then the split), [step] after them with what the frontend
 * asks for next. The split goes through a [SplitGate] (a band must be asked for 2 loops in a row, and dropped for 3);
 * hold and mirror come already steadied by the frontend. While the top holds, the split waits; while mirrored, the core
 * refuses it and it is asked again next loop. This order is what keeps every screen change free of a flash.
 */
struct TopScreenController {
	const struct TopScreenCore* core;
	const struct TopScreenView* view;

	struct SplitGate splitGate;
	int32_t splitApplied;
	bool hold;
	bool mirror;
	bool holdApplied;
	bool mirrorApplied;

	/** The widened picture asked for with [widenBand], the last band asked for. */
	const struct BattleTop* widen;
	int32_t widenBand;

	/** Widened title screen / Main Menu mode (TitleTop_NONE when off). */
	int32_t titleMode;
	int32_t titleModeApplied;
};

/* The constructor: core and view stay the caller's, for as long as the controller is used. */
void TopScreenController_init(struct TopScreenController* controller, const struct TopScreenCore* core,
                              const struct TopScreenView* view);

/** Between frames: what the last [step]s settled on, applied to the core and the view. */
void TopScreenController_apply(struct TopScreenController* controller);

/** After the frames of one loop: the frontend's [request] for the next loops. */
void TopScreenController_step(struct TopScreenController* controller, const struct TopRequest* request);

/* NativeTopScreenCore (TopScreenCore on the loaded core) is in libretro/frontend_run.c, on emu_*: duo_gen3 links no
 * emulator, so the Gen III tests run without the core. */

#endif
