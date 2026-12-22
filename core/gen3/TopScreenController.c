/* TopScreenController.c: translated from app/src/main/java/com/khumam/gbaduo/frontend/TopScreenController.kt (the
 * comments on the class and the public functions are in TopScreenController.h). The Kotlin's Log.i lines are left
 * out, each where it was: the core has no log for the frontend yet (step F). */
#include "TopScreenController.h"

static void applySplit(struct TopScreenController* c);
static void applyMirror(struct TopScreenController* c);
static void applyTitle(struct TopScreenController* c);

void TopScreenController_init(struct TopScreenController* controller, const struct TopScreenCore* core,
                              const struct TopScreenView* view) {
	controller->core = core;
	controller->view = view;
	SplitGate_init(&controller->splitGate);
	controller->splitApplied = SplitGate_NONE;
	controller->hold = false;
	controller->mirror = false;
	controller->holdApplied = false;
	controller->mirrorApplied = false;
	controller->widen = NULL;
	controller->widenBand = SplitGate_NONE;
	controller->titleMode = TitleTop_NONE;
	controller->titleModeApplied = TitleTop_NONE;
}

void TopScreenController_apply(struct TopScreenController* controller) {
	applyMirror(controller);
	applySplit(controller);
	applyTitle(controller);
}

void TopScreenController_step(struct TopScreenController* controller, const struct TopRequest* request) {
	if (request->band != SplitGate_NONE) {
		controller->widenBand = request->band;
		controller->widen = request->widen;
	}
	SplitGate_step(&controller->splitGate, request->band);
	controller->hold = request->hold;
	controller->mirror = request->mirror;
	controller->titleMode = request->titleMode;
	if (request->keepTop) {
		controller->core->keepTop(controller->core->self);
	}
	if (controller->core->recordTop) {
		controller->core->recordTop(controller->core->self, request->recordTop);
	}
}

/** Between frames: the split [splitGate] settled on, applied to the core and both screens. */
static void applySplit(struct TopScreenController* c) {
	const struct TopScreenCore* core = c->core;
	if (c->holdApplied) {
		return; // the picture keeps its size (and the split its state) while a menu holds it
	}
	int32_t wanted = c->splitGate.band;
	/* A battle's split asked for while the top is widened without one (the Help System or a menu closing back to a
	 * battle, a transition's last frame): taken at once, not after the gate's loops, which would show the whole frame,
	 * the battle's own windows in it, on the top meanwhile. The gate still steadies every other change. */
	if (wanted == SplitGate_NONE && c->splitApplied == SplitGate_NONE && c->titleModeApplied != TitleTop_NONE) {
		wanted = c->splitGate.candidate;
	}
	if (wanted == c->splitApplied) {
		return;
	}
	// A Gen III battle's scene is widened with its own background to fill the screen (native battle_top.c).
	const struct BattleTop* top = wanted != SplitGate_NONE && wanted == c->widenBand ? c->widen : NULL;
	core->setBattleTop(core->self, top ? top->period : 0, top ? top->dx : 0, top ? top->dy : 0);
	core->setSplit(core->self, SplitGate_y(wanted), SplitGate_rows(wanted));
	// Refused (the core is mirroring): asked again next loop.
	c->splitApplied = wanted != SplitGate_NONE && !core->splitOn(core->self) ? SplitGate_NONE : wanted;
	bool on = c->splitApplied != SplitGate_NONE;
	int32_t width = core->videoWidth(core->self); /* the Kotlin's arguments, left to right (C leaves the order open) */
	int32_t height = core->videoHeight(core->self);
	c->view->setVideoSize(c->view->self, width, height);
	static const enum AspectRatio original = AspectRatio_ORIGINAL;
	c->view->setAspectOverride(c->view->self, on ? &original : NULL);
	/* Log.i(TAG, "split: ...") */
}

/**
 * Between frames, before the split: the menu's mirror and hold, applied to the core. While it holds, the top
 * picture stays as it is (split or not, at its size) and the split waits; while it mirrors, the bottom screen draws
 * the game's whole frame from the snapshot channel. Mirroring wins over the battle split.
 */
static void applyMirror(struct TopScreenController* c) {
	const struct TopScreenCore* core = c->core;
	bool hold = c->hold;
	bool mirror = c->mirror;
	if (hold == c->holdApplied && mirror == c->mirrorApplied) {
		return;
	}
	if (hold && !c->holdApplied) {
		core->holdTop(core->self, true);
	}
	if (mirror != c->mirrorApplied) {
		core->setMirror(core->self, mirror);
	}
	if (!hold && c->holdApplied) {
		core->holdTop(core->self, false);
	}
	c->holdApplied = hold;
	c->mirrorApplied = mirror;
	/* Log.i(TAG, "menu: mirror=$mirror hold=$hold") */
}

/** Between frames: widened title screen / Main Menu mode (284x160 without a split). */
static void applyTitle(struct TopScreenController* c) {
	const struct TopScreenCore* core = c->core;
	if (!core->setTitleTop) {
		return;
	}
	int32_t wanted = (c->holdApplied || c->mirrorApplied || c->splitApplied != SplitGate_NONE) ? TitleTop_NONE
	                                                                                          : c->titleMode;
	if (wanted == c->titleModeApplied) {
		return;
	}
	core->setTitleTop(core->self, wanted);
	c->titleModeApplied = wanted;
	int32_t width = core->videoWidth(core->self);
	int32_t height = core->videoHeight(core->self);
	c->view->setVideoSize(c->view->self, width, height);
}
