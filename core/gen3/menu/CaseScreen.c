/* CaseScreen.c: FR/LG TM Case, FR/LG Berry Pouch, and Emerald Pokeblock Case rebuilt as native 213x160 screens. */
#include "menu/CaseScreen.h"

#include "MenuFade.h"
#include "Snapshot.h"

#include <stdlib.h>
#include <string.h>

#define BLACK 0xFF000000u
#define W MenuLayers_WIDTH
#define H MenuLayers_HEIGHT

/* Callback2 addresses from Gen3Menus.c (pret symbol files for FR 1.1, LG 1.1, Emerald). */
#define FR_TM_SETUP 0x0813190DLL
#define FR_TM_IDLE 0x081318DDLL
#define LG_TM_SETUP 0x081318E5LL
#define LG_TM_IDLE 0x081318B5LL

#define FR_BERRY_SETUP 0x0813CEA9LL
#define FR_BERRY_IDLE 0x0813CE79LL
#define LG_BERRY_SETUP 0x0813CE81LL
#define LG_BERRY_IDLE 0x0813CE51LL

#define EM_POKEBLOCK_SETUP 0x0813594DLL
#define EM_POKEBLOCK_IDLE 0x0813591DLL

static int64_t readCb2(const struct Gen3Battle* battle, const struct Gen3Mem* snapshot) {
	int32_t off = Snapshot_ramOffset(battle->game->gMain + 4);
	if (off < 0 || off + 3 >= Snapshot_BYTES) {
		return 0;
	}
	return (int64_t) ((uint32_t) Snapshot_get(snapshot, off) | ((uint32_t) Snapshot_get(snapshot, off + 1) << 8) |
	                  ((uint32_t) Snapshot_get(snapshot, off + 2) << 16) |
	                  ((uint32_t) Snapshot_get(snapshot, off + 3) << 24));
}

static int64_t readFade4(const struct Gen3Battle* battle, const struct Gen3Mem* snapshot) {
	const struct Gen3Menus* menus = battle->game->menus;
	if (!menus) {
		return 0;
	}
	int32_t off = Snapshot_ramOffset(menus->paletteFade + 4);
	if (off < 0 || off + 3 >= Snapshot_BYTES) {
		return 0;
	}
	return (int64_t) ((uint32_t) Snapshot_get(snapshot, off) | ((uint32_t) Snapshot_get(snapshot, off + 1) << 8) |
	                  ((uint32_t) Snapshot_get(snapshot, off + 2) << 16) |
	                  ((uint32_t) Snapshot_get(snapshot, off + 3) << 24));
}

enum CaseScreen_Kind CaseScreen_detect(const struct Gen3Battle* battle, const struct Gen3Mem* snapshot) {
	if (!battle || !snapshot) {
		return CaseScreen_NONE;
	}
	int64_t cb2 = readCb2(battle, snapshot);
	if (cb2 == FR_TM_SETUP || cb2 == FR_TM_IDLE || cb2 == LG_TM_SETUP || cb2 == LG_TM_IDLE) {
		return CaseScreen_TM_CASE;
	}
	if (cb2 == FR_BERRY_SETUP || cb2 == FR_BERRY_IDLE || cb2 == LG_BERRY_SETUP || cb2 == LG_BERRY_IDLE) {
		return CaseScreen_BERRY_POUCH;
	}
	if (cb2 == EM_POKEBLOCK_SETUP || cb2 == EM_POKEBLOCK_IDLE) {
		return CaseScreen_POKEBLOCK_CASE;
	}
	return CaseScreen_NONE;
}

bool CaseScreen_init(struct CaseScreen* s) {
	memset(s, 0, sizeof(*s));
	s->pixels = calloc(MenuLayers_PIXELS, sizeof(uint32_t));
	s->faded = calloc(MenuLayers_PIXELS, sizeof(uint32_t));
	bool okScratch = MenuLayers_Scratch_init(&s->scratch);
	bool okShown = Popups_Shown_init(&s->shownPopups);
	if (!s->pixels || !s->faded || !okScratch || !okShown) {
		CaseScreen_free(s);
		return false;
	}
	return true;
}

void CaseScreen_free(struct CaseScreen* s) {
	free(s->pixels);
	free(s->faded);
	MenuLayers_Scratch_free(&s->scratch);
	if (s->hasPopups) {
		Popups_free(&s->popups);
		s->hasPopups = false;
	}
	Popups_Shown_free(&s->shownPopups);
	s->pixels = NULL;
	s->faded = NULL;
}

void CaseScreen_prepare(struct CaseScreen* s, const struct Gen3Battle* battle) {
	if (!battle) {
		return;
	}
	const struct WindowRelease* rel = WindowRelease_of(battle->game->name);
	if (!rel || (s->hasPopups && s->release == rel)) {
		return;
	}
	if (s->hasPopups) {
		Popups_free(&s->popups);
		s->hasPopups = false;
	}
	s->release = rel;
	s->hasPopups = Popups_init(&s->popups, rel);
}

void CaseScreen_restart(struct CaseScreen* s) {
	s->active = false;
	if (s->pixels) {
		memset(s->pixels, 0, MenuLayers_PIXELS * sizeof(uint32_t));
	}
	if (s->faded) {
		memset(s->faded, 0, MenuLayers_PIXELS * sizeof(uint32_t));
	}
}

/* ---- Layout tables (240px -> 213px) ---- */

static const struct MenuLayout TM_CASE_LAYOUT = {
	.bandsSize = 2,
	.bands = {
		/* Top (0..96): left column (src 4..86 -> 0..82), cream list left (86..181 -> 82..177), x qty + right border (204..240 -> 177..213) */
		{ .y0 = 0, .y1 = 96, .spansSize = 3, .spans = {
			{ 4, 0, 82 },
			{ 86, 82, 95 },
			{ 204, 177, 36 },
		} },
		/* Bottom (96..160): stats labels (src 4..50 -> 0..46), stats values (54..96 -> 46..88), blue desc bar (96..221 -> 88..213) */
		{ .y0 = 96, .y1 = 160, .spansSize = 3, .spans = {
			{ 4, 0, 46 },
			{ 54, 46, 42 },
			{ 96, 88, 125 },
		} },
	},
};

static const struct MenuLayout BERRY_POUCH_LAYOUT = {
	.bandsSize = 2,
	.bands = {
		/* Top: left column (src 3..87 -> 0..84), cream list left (87..189 -> 84..186), qty + right border (213..240 -> 186..213) */
		{ .y0 = 0, .y1 = 112, .spansSize = 3, .spans = {
			{ 3, 0, 84 },
			{ 87, 84, 102 },
			{ 213, 186, 27 },
		} },
		/* Bottom: berry icon box (src 4..40 -> 0..36), blue desc bar (63..240 -> 36..213) */
		{ .y0 = 112, .y1 = 160, .spansSize = 2, .spans = {
			{ 4, 0, 36 },
			{ 63, 36, 177 },
		} },
	},
};

static const struct MenuLayout POKEBLOCK_LAYOUT = {
	.bandsSize = 1,
	.bands = {
		/* Keep the entire left column (banner, case, flavor box + pointer) and Pokeblock names uncut (0..171),
		 * trimming 27px only from the empty gap between names and Lv.XX (172..198), then Lv.XX + right border (199..239). */
		{ .y0 = 0, .y1 = 160, .spansSize = 2, .spans = {
			{ 0, 0, 172 },
			{ 199, 172, 41 },
		} },
	},
};

static bool isOwnWindow(enum CaseScreen_Kind kind, const struct GameWindow* w) {
	if (kind == CaseScreen_TM_CASE) {
		/* Base windows: title (left<=2, top<=2), list (top<=2, left>=9), move info labels/values (left<=10, top>=13),
		 * and description (top>=12, left>=11, width>=14). Real popups (action menu, "X is selected.", YES/NO) have
		 * smaller width or sit at different coordinates. */
		if (w->top <= 2 && w->left <= 2) {
			return true;
		}
		if (w->top <= 2 && w->left >= 9 && w->height >= 8) {
			return true;
		}
		if (w->top >= 13 && w->left <= 10 && w->width <= 7) {
			return true;
		}
		if (w->top >= 12 && w->left >= 11 && w->width >= 14) {
			return true;
		}
		return false;
	}
	if (kind == CaseScreen_BERRY_POUCH) {
		if (w->top <= 2 && w->left <= 2) {
			return true;
		}
		if (w->top <= 2 && w->left >= 9 && w->height >= 8) {
			return true;
		}
		if (w->top >= 14 && w->left >= 4 && w->width >= 18) {
			return true;
		}
		return false;
	}
	if (kind == CaseScreen_POKEBLOCK_CASE) {
		if (w->top <= 2 && w->left <= 2) {
			return true;
		}
		if (w->top <= 2 && w->left >= 12 && w->height >= 10) {
			return true;
		}
		if (w->top >= 12 && w->left <= 11 && w->width >= 8) {
			return true;
		}
		return false;
	}
	return true;
}

static bool isDescWindow(enum CaseScreen_Kind kind, const struct GameWindow* w) {
	if (kind == CaseScreen_BERRY_POUCH) {
		return w->top >= 14 && w->left >= 4 && w->width >= 18;
	}
	if (kind == CaseScreen_TM_CASE) {
		return w->top >= 12 && w->left >= 11 && w->width >= 14;
	}
	return false;
}

void CaseScreen_build(struct CaseScreen* s, const struct Gen3Battle* battle, const struct Gen3Mem* snapshot,
                      enum CaseScreen_Kind kind) {
	CaseScreen_prepare(s, battle);
	if (!s->release) {
		memset(s->faded, 0, MenuLayers_PIXELS * sizeof(uint32_t));
		return;
	}

	const struct MenuLayout* layout = &TM_CASE_LAYOUT;
	if (kind == CaseScreen_BERRY_POUCH) {
		layout = &BERRY_POUCH_LAYOUT;
	} else if (kind == CaseScreen_POKEBLOCK_CASE) {
		layout = &POKEBLOCK_LAYOUT;
	}

	struct GameWindows gw;
	GameWindows_init(&gw, s->release, snapshot);

	/* Collect popup windows (non-own windows to render via Popups) and Berry Pouch description window (for Reflow),
	 * excluding both from the base BG0 pass so they don't bleed through. */
	struct MenuExcludeRect excludes[MenuLayers_MAX_EXCLUDES];
	int32_t excludesSize = 0;
	struct WindowKey ownKeys[GameWindows_MAX_WINDOWS];
	int32_t ownCount = 0;
	const struct GameWindow* descWin = NULL;
	bool hasPopup = false;

	for (int32_t i = 0; i < gw.shownSize; ++i) {
		const struct GameWindow* w = &gw.shown[i];
		if (!isOwnWindow(kind, w)) {
			hasPopup = true;
			if (excludesSize < MenuLayers_MAX_EXCLUDES) {
				int32_t ex = (w->left > 0 ? w->left - 1 : 0) * 8;
				int32_t ey = (w->top > 0 ? w->top - 1 : 0) * 8;
				int32_t ew = (w->width + 2) * 8;
				int32_t eh = (w->height + 2) * 8;
				excludes[excludesSize++] = (struct MenuExcludeRect) { w->bg, ex, ey, ew, eh };
			}
		} else {
			if (ownCount < GameWindows_MAX_WINDOWS) {
				ownKeys[ownCount++] = (struct WindowKey) { w->bg, w->left, w->top, w->width, w->height };
			}
			if (!descWin && isDescWindow(kind, w)) {
				descWin = w;
				if (excludesSize < MenuLayers_MAX_EXCLUDES) {
					excludes[excludesSize++] =
					    (struct MenuExcludeRect) { w->bg, w->left * 8, w->top * 8, w->width * 8, w->height * 8 };
				}
			}
		}
	}

	/* Composite visible BGs 0..2 + OAM sprites through the horizontal layout (BG3 is hidden/unused in all 3 cases). */
	MenuLayers_compositeScene(snapshot, s->release, layout, (1u << 3), false, excludes, excludesSize, NULL, NULL,
	                          &s->scratch, s->pixels);

	/* Draw reflowed bottom description text (unless hidden under a popup). */
	if (descWin && !hasPopup) {
		if (kind == CaseScreen_BERRY_POUCH) {
			MenuLayers_blitWindowReflow(&gw, descWin, 36, 115, 175, 3, 15, &s->scratch, s->pixels);
		} else if (kind == CaseScreen_TM_CASE) {
			MenuLayers_blitWindowReflow(&gw, descWin, 90, 99, 121, 4, 15, &s->scratch, s->pixels);
		}
	}

	/* Overlay any active framed popups (USE / GIVE / EXIT, messages, quantities, YES/NO) via Popups. */
	if (hasPopup && s->hasPopups) {
		struct PopupParent parent = {
			.own = ownKeys,
			.ownSize = ownCount,
			.slots = NULL,
			.slotsSize = 0,
			.panels = NULL,
			.panelsSize = 0,
			.messages = NULL,
			.messagesSize = 0,
			.carrySprites = (kind != CaseScreen_POKEBLOCK_CASE),
		};
		Popups_read(&s->popups, snapshot, &parent, W, &s->shownPopups);
		Popups_draw(&s->popups, &s->shownPopups, s->pixels, W, H);
	}

	/* Apply the game's palette fade (including black setup frames when palette RAM is all black). */
	const struct Gen3Menus* menus = battle->game->menus;
	struct MenuFade mf = menus ? MenuFade_of(snapshot, menus->paletteFade, false) : MenuFade_CLEAR;
	int64_t fade4 = readFade4(battle, snapshot);
	int32_t fadeAmount = mf.level;
	int32_t fadeColor = mf.white ? 0x7FFF : MenuFade_color(fade4);
	MenuFade_apply(s->pixels, MenuLayers_PIXELS, fadeAmount, fadeColor, s->faded);
}

bool CaseScreen_render(struct CaseScreen* s, const struct Gen3Battle* battle, const struct Gen3Mem* buffer,
                       const struct BottomTarget* target, int32_t surfaceW, int32_t surfaceH, int32_t scale,
                       bool redraw) {
	enum CaseScreen_Kind kind = buffer ? CaseScreen_detect(battle, buffer) : (s->active ? CaseScreen_TM_CASE : CaseScreen_NONE);
	if (kind == CaseScreen_NONE) {
		s->active = false;
		return false;
	}
	s->active = true;
	if (buffer) {
		CaseScreen_build(s, battle, buffer, kind);
	} else if (!redraw) {
		return true;
	}
	MenuLayers_drawToTarget(target, s->faded, surfaceW, surfaceH, scale, BLACK);
	return true;
}
