/* Gen3Frontend.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3Frontend.kt (the comments on the types
 * and the public functions are in Gen3Frontend.h). */
#include "Gen3Frontend.h"

#include "Gen3Native.h"
#include "kotlin.h"

#include <stdlib.h>

/* TAG = "EmuThread": for the Log lines, left out. */

static void sessionScreensChanged(void* self, const struct ScreenProfile* screens);

static void lateResize(void* self, int32_t widthPx, int32_t heightPx, int32_t scale);
static void lateFrame(void* self, const struct BottomTarget* target);

static const struct TopRequest* sessionAfterFrames(void* self);
static const struct BottomPainter* sessionNewBottomPainter(void* self);
static void sessionStop(void* self);

static const struct FrontendSession* start(void* self, const struct LoadedGame* game, const struct ScreenProfile* screens) {
	struct Gen3Frontend* frontend = self;
	const struct BattleTop* widen = Gen3Frontend_widenFor(frontend->game->battleTop, &screens->topCanvas);
	/* if (this.game.battleTop != null && widen == null) Log.i(..., "narrower than the widened picture: the scene
	 * alone"): C: never (widenFor, D11). if (screens.bottom == null) Log.i(..., "no bottom screen yet"): left out. */
	/* Session(this.game, widen, game.read8, game.read32) */
	struct Gen3Frontend_Session* s = calloc(1, sizeof(*s));
	if (!s) {
		return NULL;
	}
	s->session = (struct FrontendSession) {
		s, TopFit_FIT_HEIGHT, sessionAfterFrames, sessionNewBottomPainter, sessionScreensChanged, sessionStop,
	};
	s->game = frontend->game;
	s->mem = game->mem;
	s->battle = NULL;
	s->bottom = false;
	MenuMirror_init(&s->menuMirror);
	Gen3Frontend_TopRequests_init(&s->requests, widen);
	s->snapshots = false;
	// The battle UI's art, read from the ROM once now: the bottom screen builds every picture from it.
	/* C: here in start, with or without a bottom screen (Gen3Frontend.h); the Kotlin's screensChanged reads it the
	 * first time there is one. Its timing Log line is left out. And what the bottom screen's painter makes on its first
	 * frames (Gen3Bottom_prepare: the band builder, the Bag's and the party's art) is made with it. */
	s->battle = Gen3Battle_load(s->game, s->mem, s->mem); /* { address, length -> Gen3Native.romBytes(..) } */
	s->bottomPainter = s->battle ? Gen3Bottom_new(s->battle, s->mem) : NULL;
	if (!s->battle || !s->bottomPainter) {
		Gen3Battle_free(s->battle);
		free(s);
		return NULL;
	}
	Gen3Bottom_prepare(s->bottomPainter);
	s->late = (struct Gen3Frontend_LateBottom) { { &s->late, lateResize, lateFrame }, s, NULL, 0, 0, 1 };
	/* .also { it.screensChanged(screens) } */
	sessionScreensChanged(s, screens);
	return &s->session;
}

/* ---- Session ---- */

static void snapshot(struct Gen3Frontend_Session* s, bool on);

static void sessionScreensChanged(void* self, const struct ScreenProfile* screens) {
	struct Gen3Frontend_Session* s = self;
	s->bottom = screens->hasBottom;
	/* if (bottom && battle == null) { battle = Gen3Battle.load(..) }: C: loaded in start, so battle is never null
	 * here. */
	if (!s->bottom) {
		snapshot(s, false);
	}
}

/**
 * After the frames of one loop: whether the last frame is a battle scene (the split), and the full-screen
 * menus, into [menuMirror]. The snapshot channel runs while there is a bottom screen.
 */
static const struct TopRequest* sessionAfterFrames(void* self) {
	struct Gen3Frontend_Session* s = self;
	const struct Gen3Battle* battle = s->battle;
	if (!s->bottom || !battle) {
		return Gen3Frontend_TopRequests_whole(&s->requests);
	}
	snapshot(s, true);
	bool scene = Gen3Battle_isBattleScene(battle, s->mem);
	Gen3Battle_stepMenus(battle, &s->menuMirror, s->mem);
	if (!scene && !s->menuMirror.hold && !s->menuMirror.mirror) {
		int32_t titleMode = Gen3Battle_titleTopMode(battle, s->mem);
		if (titleMode == TitleTop_NONE && battle->game->titleTop && battle->game->menus) {
			bool help = Gen3Battle_helpActive(battle, s->mem);
			bool inBattle = (gen3_read8(s->mem, battle->game->gMain + battle->game->inBattleOffset) & 0x02) != 0;
			int64_t cb2 = gen3_read32(s->mem, battle->game->gMain + 4);
			bool inGameMenu = cb2 != 0 && cb2 != battle->game->menus->overworldCb2 &&
			                  s->bottomPainter && s->bottomPainter->party.loaded.loaded;
			if (help || (inBattle && cb2 != battle->game->battleMainCb2) || inGameMenu) {
				// A menu whose edge column is not its background (Ruby / Sapphire's party menu): the margins from BG1.
				const struct Gen3Menus* menus = battle->game->menus;
				titleMode = kt_contains_i64(menus->bg1Screens, menus->bg1ScreensSize, cb2) ? TitleTop_BG1_MODE
				                                                                           : TitleTop_EDGE_EXTEND_MODE;
			}
		}
		if (titleMode != TitleTop_NONE) {
			return Gen3Frontend_TopRequests_title(&s->requests, titleMode);
		}
	}
	enum BattleMode mode;
	bool battleAction = scene && Gen3Battle_mode(battle, s->mem, &mode) && mode == BattleMode_ACTION;
	return Gen3Frontend_TopRequests_ofBattle(&s->requests, scene, &s->menuMirror, battleAction);
}

static void snapshot(struct Gen3Frontend_Session* s, bool on) {
	if (s->snapshots == on) {
		return;
	}
	s->snapshots = on;
	Gen3Native_snapshotEnable(on);
}

/* LateBottom { battle }: C: the session's LateBottom, as a new one is. */
static const struct BottomPainter* sessionNewBottomPainter(void* self) {
	struct Gen3Frontend_Session* s = self;
	s->late.painterMade = NULL;
	s->late.width = 0;
	s->late.height = 0;
	s->late.scale = 1;
	return &s->late.painter;
}

static void sessionStop(void* self) {
	struct Gen3Frontend_Session* s = self;
	snapshot(s, false);
	/* C: what start allocated (the Kotlin's garbage collector) */
	Gen3Bottom_free(s->bottomPainter);
	Gen3Battle_free(s->battle);
	free(s);
}

/* ---- LateBottom ---- */

static void lateResize(void* self, int32_t widthPx, int32_t heightPx, int32_t scale) {
	struct Gen3Frontend_LateBottom* l = self;
	l->width = widthPx;
	l->height = heightPx;
	l->scale = scale;
	if (l->painterMade) {
		Gen3Bottom_resize(l->painterMade, widthPx, heightPx, scale);
	}
}

static void lateFrame(void* self, const struct BottomTarget* target) {
	struct Gen3Frontend_LateBottom* l = self;
	struct Gen3Bottom* p = l->painterMade;
	if (!p) {
		/* Gen3Bottom(battle() ?: return).also { it.resize(width, height, scale); painter = it } */
		if (!l->battle->battle) {
			return;
		}
		p = l->battle->bottomPainter;
		Gen3Bottom_restart(p);
		Gen3Bottom_resize(p, l->width, l->height, l->scale);
		l->painterMade = p;
	}
	Gen3Bottom_frame(p, target);
}

/* ---- companion object ---- */

bool Gen3Frontend_detect(const struct LoadedGame* game, struct Gen3Frontend* out) {
	const struct Gen3Game* release = Gen3Game_detect(game->gameCode, game->revision);
	if (!release) {
		return false;
	}
	out->frontend = (struct Frontend) { out, start };
	out->game = release;
	return true;
}

const struct BattleTop* Gen3Frontend_widenFor(const struct BattleTop* look, const struct GbaSize* topCanvas) {
	/* look?.takeIf { topCanvas.width >= BattleTop.WIDTH && topCanvas.height >= BattleTop.HEIGHT }
	 * C (decision D11): DEPARTURE from the Kotlin: no width test, the widened picture on any top canvas (its middle
	 * columns where the canvas is narrower: core/emu). */
	(void) topCanvas;
	return look;
}

/* ---- TopRequests ---- */

/* TopRequests' private companion */
#define SCENE 1
#define HOLD 2
#define MIRROR 4
#define KEEP 8
#define RECORD 16

void Gen3Frontend_TopRequests_init(struct Gen3Frontend_TopRequests* requests, const struct BattleTop* widen) {
	for (int i = 0; i < 32; ++i) {
		requests->all[i] = (struct TopRequest) {
			.band = (i & SCENE) != 0 ? Gen3Frontend_BAND : SplitGate_NONE,
			.widen = widen,
			.hold = (i & HOLD) != 0,
			.mirror = (i & MIRROR) != 0,
			.keepTop = (i & KEEP) != 0,
			.recordTop = (i & RECORD) != 0,
			.titleMode = TitleTop_NONE,
		};
	}
	for (int i = 0; i < 5; ++i) {
		requests->title[i] = (struct TopRequest) {
			.band = SplitGate_NONE,
			.widen = NULL,
			.hold = false,
			.mirror = false,
			.keepTop = false,
			.recordTop = false,
			.titleMode = i + 1,
		};
	}
}

const struct TopRequest* Gen3Frontend_TopRequests_ofBattle(const struct Gen3Frontend_TopRequests* requests, bool scene,
                                                           const struct MenuMirror* menus, bool battleAction) {
	bool record = scene && battleAction && menus->keep;
	return &requests->all[(scene ? SCENE : 0) | (menus->hold ? HOLD : 0) | (menus->mirror ? MIRROR : 0) |
	                      (menus->keep ? KEEP : 0) | (record ? RECORD : 0)];
}

const struct TopRequest* Gen3Frontend_TopRequests_of(const struct Gen3Frontend_TopRequests* requests, bool scene,
                                                     const struct MenuMirror* menus) {
	return Gen3Frontend_TopRequests_ofBattle(requests, scene, menus, false);
}

const struct TopRequest* Gen3Frontend_TopRequests_title(const struct Gen3Frontend_TopRequests* requests,
                                                        int32_t titleMode) {
	if (titleMode >= TitleTop_FRLG_MODE && titleMode <= TitleTop_BG1_MODE) {
		return &requests->title[titleMode - 1];
	}
	return &requests->all[0];
}

const struct TopRequest* Gen3Frontend_TopRequests_whole(const struct Gen3Frontend_TopRequests* requests) {
	return &requests->all[0];
}
