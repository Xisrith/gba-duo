/* SummaryScreen.c: Pokemon Summary Screen (FR/LG & Emerald — all pages, move details, move-replace) at 213x160. */
#include "menu/SummaryScreen.h"

#include "MenuFade.h"
#include "Snapshot.h"

#include <stdlib.h>
#include <string.h>

#define BLACK 0xFF000000u
#define W MenuLayers_WIDTH
#define H MenuLayers_HEIGHT

/* Callback2 addresses from Gen3Menus.c (FR 1.1, LG 1.1, Emerald). */
#define FR_SUM_SETUP 0x08135CADLL
#define FR_SUM_RUN 0x08137F61LL
#define LG_SUM_SETUP 0x08135C85LL
#define LG_SUM_RUN 0x08137F39LL
#define EM_SUM_SETUP 0x081BFAE5LL
#define EM_SUM_RUN 0x081BFAB5LL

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

enum SummaryScreen_Family SummaryScreen_detect(const struct Gen3Battle* battle, const struct Gen3Mem* snapshot) {
	if (!battle || !snapshot) {
		return SummaryScreen_NONE;
	}
	int64_t cb2 = readCb2(battle, snapshot);
	if (cb2 == FR_SUM_SETUP || cb2 == FR_SUM_RUN || cb2 == LG_SUM_SETUP || cb2 == LG_SUM_RUN) {
		return SummaryScreen_FRLG;
	}
	if (cb2 == EM_SUM_SETUP || cb2 == EM_SUM_RUN) {
		return SummaryScreen_EMERALD;
	}
	return SummaryScreen_NONE;
}

bool SummaryScreen_init(struct SummaryScreen* s) {
	memset(s, 0, sizeof(*s));
	s->pixels = calloc(MenuLayers_PIXELS, sizeof(uint32_t));
	s->faded = calloc(MenuLayers_PIXELS, sizeof(uint32_t));
	bool okScratch = MenuLayers_Scratch_init(&s->scratch);
	if (!s->pixels || !s->faded || !okScratch) {
		SummaryScreen_free(s);
		return false;
	}
	return true;
}

void SummaryScreen_free(struct SummaryScreen* s) {
	free(s->pixels);
	free(s->faded);
	MenuLayers_Scratch_free(&s->scratch);
	s->pixels = NULL;
	s->faded = NULL;
}

void SummaryScreen_prepare(struct SummaryScreen* s, const struct Gen3Battle* battle) {
	if (!battle) {
		return;
	}
	s->release = WindowRelease_of(battle->game->name);
}

void SummaryScreen_restart(struct SummaryScreen* s) {
	s->active = false;
	if (s->pixels) {
		memset(s->pixels, 0, MenuLayers_PIXELS * sizeof(uint32_t));
	}
	if (s->faded) {
		memset(s->faded, 0, MenuLayers_PIXELS * sizeof(uint32_t));
	}
}

/* ---- FR/LG Summary Screen layouts (240px -> 213px) ---- */

/* Page 1: POKeMON INFO */
static const struct MenuLayout FRLG_PAGE1_LAYOUT = {
	.bandsSize = 5,
	.bands = {
		/* Header (0..16): title (2..86 -> 0..84), 3 page dots (104..148 -> 84..128), button hints (155..240 -> 128..213) */
		{ .y0 = 0, .y1 = 16, .spansSize = 3, .spans = {
			{ 2, 0, 84 },
			{ 104, 84, 44 },
			{ 155, 128, 85 },
		} },
		/* Name bar + right top (16..32): Lv (2..28 -> 0..26), Name+Gender (40..118 -> 26..104), Right col (131..240 -> 104..213) */
		{ .y0 = 16, .y1 = 32, .spansSize = 3, .spans = {
			{ 2, 0, 26 },
			{ 40, 26, 78 },
			{ 131, 104, 109 },
		} },
		/* Sprite box + right info (32..112): Left box narrowed 120->104, Right col 131..240 -> 104..213 */
		{ .y0 = 32, .y1 = 112, .spansSize = 4, .spans = {
			{ 0, 0, 16 },
			{ 24, 16, 72 },
			{ 104, 88, 16 },
			{ 131, 104, 109 },
		} },
		/* Trainer Memo header pill (112..128) */
		{ .y0 = 112, .y1 = 128, .spansSize = 2, .spans = {
			{ 0, 0, 110 },
			{ 137, 110, 103 },
		} },
		/* Trainer Memo text body (128..160) */
		{ .y0 = 128, .y1 = 160, .spansSize = 1, .spans = {
			{ 4, 0, 213 },
		} },
	},
};

/* Page 2: POKeMON SKILLS */
static const struct MenuLayout FRLG_PAGE2_LAYOUT = {
	.bandsSize = 5,
	.bands = {
		{ .y0 = 0, .y1 = 16, .spansSize = 3, .spans = {
			{ 2, 0, 84 },
			{ 104, 84, 44 },
			{ 155, 128, 85 },
		} },
		{ .y0 = 16, .y1 = 32, .spansSize = 4, .spans = {
			{ 2, 0, 26 },
			{ 40, 26, 78 },
			{ 120, 104, 48 },
			{ 179, 152, 61 },
		} },
		/* Sprite box (0..104) + Stats (fixed in second pass to drop 11px white gap) */
		{ .y0 = 32, .y1 = 112, .spansSize = 4, .spans = {
			{ 0, 0, 16 },
			{ 24, 16, 72 },
			{ 104, 88, 16 },
			{ 120, 104, 109 },
		} },
		/* EXP / NEXT LV / ABILITY (112..144): drop 27px empty white gap between EXP. POINTS and numbers */
		{ .y0 = 112, .y1 = 144, .spansSize = 2, .spans = {
			{ 0, 0, 136 },
			{ 163, 136, 77 },
		} },
		/* Ability description (144..160) */
		{ .y0 = 144, .y1 = 160, .spansSize = 1, .spans = {
			{ 4, 0, 213 },
		} },
	},
};

static const struct MenuLayout FRLG_PAGE2_STATS_FIX = {
	.bandsSize = 1,
	.bands = {
		{ .y0 = 16, .y1 = 112, .spansSize = 2, .spans = {
			{ 120, 104, 48 },
			{ 179, 152, 61 },
		} },
	},
};

/* Page 3: KNOWN MOVES (normal view) */
static const struct MenuLayout FRLG_PAGE3_LAYOUT = {
	.bandsSize = 4,
	.bands = {
		{ .y0 = 0, .y1 = 16, .spansSize = 3, .spans = {
			{ 2, 0, 84 },
			{ 104, 84, 44 },
			{ 155, 128, 85 },
		} },
		{ .y0 = 16, .y1 = 32, .spansSize = 4, .spans = {
			{ 2, 0, 24 },
			{ 40, 24, 76 },
			{ 120, 100, 36 },
			{ 163, 136, 77 },
		} },
		{ .y0 = 32, .y1 = 112, .spansSize = 4, .spans = {
			{ 0, 0, 12 },
			{ 22, 12, 76 },
			{ 108, 88, 12 },
			{ 120, 100, 113 },
		} },
		{ .y0 = 112, .y1 = 160, .spansSize = 3, .spans = {
			{ 0, 0, 100 },
			{ 120, 100, 36 },
			{ 163, 136, 77 },
		} },
	},
};

static const struct MenuLayout FRLG_PAGE3_MOVES_FIX = {
	.bandsSize = 1,
	.bands = {
		{ .y0 = 16, .y1 = 160, .spansSize = 2, .spans = {
			{ 120, 100, 36 },
			{ 163, 136, 77 },
		} },
	},
};

/* Page 3: KNOWN MOVES (Move Details / Move Replace) */
static const struct MenuLayout FRLG_PAGE3_DETAILS_LAYOUT = {
	.bandsSize = 4,
	.bands = {
		{ .y0 = 0, .y1 = 16, .spansSize = 3, .spans = {
			{ 2, 0, 84 },
			{ 104, 84, 44 },
			{ 155, 128, 85 },
		} },
		/* Top-left mini icon + nickname + types (16..56 -> 0..100), right move list (120..240 -> 100..213) */
		{ .y0 = 16, .y1 = 56, .spansSize = 4, .spans = {
			{ 0, 0, 32 },
			{ 34, 32, 68 },
			{ 120, 100, 36 },
			{ 163, 136, 77 },
		} },
		/* Middle-left POWER / ACCURACY (56..96 -> 0..100): keep both digits of 35 / 95 */
		{ .y0 = 56, .y1 = 96, .spansSize = 4, .spans = {
			{ 2, 0, 52 },
			{ 60, 52, 48 },
			{ 120, 100, 36 },
			{ 163, 136, 77 },
		} },
		/* Bottom-left EFFECT + description (96..160 -> 0..100), right move list */
		{ .y0 = 96, .y1 = 160, .spansSize = 3, .spans = {
			{ 2, 0, 100 },
			{ 120, 100, 36 },
			{ 163, 136, 77 },
		} },
	},
};

/* ---- Emerald Summary Screen layouts (240px -> 213px) ----
 * In Emerald, the left Pokemon card is srcX 0..87 (88px) and the right panel starts at srcX 88..239 (152px).
 * We map left card to dstX 0..82 (82px) and right panel to dstX 82..213 (131px, saving 21px). */

/* Emerald Page 1 (INFO) */
static const struct MenuLayout EM_PAGE1_LAYOUT = {
	.bandsSize = 5,
	.bands = {
		{ .y0 = 0, .y1 = 16, .spansSize = 3, .spans = {
			{ 2, 0, 84 },
			{ 92, 84, 60 },
			{ 171, 144, 69 },
		} },
		/* Card top (No004 + markings) + PROFILE / OT / IDNo (16..52): drop 21px blank gap between OT/ASH and IDNo */
		{ .y0 = 16, .y1 = 52, .spansSize = 4, .spans = {
			{ 4, 0, 34 },
			{ 40, 34, 48 },
			{ 88, 82, 66 },
			{ 175, 148, 65 },
		} },
		/* Sprite box (52..112) + TYPE / ABILITY */
		{ .y0 = 52, .y1 = 112, .spansSize = 2, .spans = {
			{ 4, 0, 82 },
			{ 88, 82, 131 },
		} },
		/* Card bottom (nickname / species) + TRAINER MEMO (112..140) */
		{ .y0 = 112, .y1 = 140, .spansSize = 2, .spans = {
			{ 4, 0, 82 },
			{ 88, 82, 131 },
		} },
		/* Card bottom (ball + Lv + gender) + TRAINER MEMO (140..160) */
		{ .y0 = 140, .y1 = 160, .spansSize = 3, .spans = {
			{ 2, 0, 44 },
			{ 48, 44, 38 },
			{ 88, 82, 131 },
		} },
	},
};

/* Emerald Page 2 (SKILLS) */
static const struct MenuLayout EM_PAGE2_LAYOUT = {
	.bandsSize = 5,
	.bands = {
		{ .y0 = 0, .y1 = 16, .spansSize = 3, .spans = {
			{ 2, 0, 84 },
			{ 92, 84, 60 },
			{ 171, 144, 69 },
		} },
		/* Card top + ITEM / RIBBON (16..56): drop 21px blank gap between ITEM and RIBBON */
		{ .y0 = 16, .y1 = 56, .spansSize = 4, .spans = {
			{ 4, 0, 34 },
			{ 40, 34, 48 },
			{ 88, 82, 66 },
			{ 175, 148, 65 },
		} },
		/* Sprite box + 2-column STATS (56..112): left card 82, left labels 40, left vals + right labels 68, right vals 23 */
		{ .y0 = 56, .y1 = 112, .spansSize = 4, .spans = {
			{ 4, 0, 82 },
			{ 88, 82, 40 },
			{ 138, 122, 68 },
			{ 217, 190, 23 },
		} },
		/* Card bottom + EXP. POINTS / NEXT LV. (112..140): drop 21px empty white gap */
		{ .y0 = 112, .y1 = 140, .spansSize = 3, .spans = {
			{ 4, 0, 82 },
			{ 88, 82, 64 },
			{ 171, 146, 67 },
		} },
		/* Card bottom + EXP bar (140..160) */
		{ .y0 = 140, .y1 = 160, .spansSize = 4, .spans = {
			{ 2, 0, 44 },
			{ 48, 44, 38 },
			{ 88, 82, 64 },
			{ 171, 146, 67 },
		} },
	},
};

/* Emerald Page 3 & 4 (BATTLE MOVES / CONTEST MOVES — normal & Move Details / Move Replace) */
static const struct MenuLayout EM_MOVES_LAYOUT = {
	.bandsSize = 4,
	.bands = {
		{ .y0 = 0, .y1 = 16, .spansSize = 3, .spans = {
			{ 2, 0, 84 },
			{ 92, 84, 60 },
			{ 171, 144, 69 },
		} },
		/* Card top + Move list (16..52): drop 21px between move name and PP 35/35 */
		{ .y0 = 16, .y1 = 52, .spansSize = 4, .spans = {
			{ 4, 0, 34 },
			{ 40, 34, 48 },
			{ 88, 82, 84 },
			{ 193, 166, 47 },
		} },
		/* Sprite box + Move list (52..108) */
		{ .y0 = 52, .y1 = 108, .spansSize = 3, .spans = {
			{ 4, 0, 82 },
			{ 88, 82, 84 },
			{ 193, 166, 47 },
		} },
		/* Card bottom (Lv/gender OR EFFECT/POWER/ACCURACY) + Move description (108..160) */
		{ .y0 = 108, .y1 = 160, .spansSize = 3, .spans = {
			{ 2, 0, 44 },
			{ 50, 44, 38 },
			{ 88, 82, 131 },
		} },
	},
};

/* Measures pixel luminance (0..765) of an ARGB color. */
static int32_t luma(uint32_t c) {
	return (int32_t) (((c >> 16) & 0xFF) + ((c >> 8) & 0xFF) + (c & 0xFF));
}

/* Detects which page (0, 1, 2, or 3) is active from the bright active page-indicator dot in the header (y=8). */
static int32_t maxDotLuma(const uint32_t* pixels, int32_t cx) {
	int32_t best = -1;
	for (int32_t dy = -1; dy <= 1; ++dy) {
		for (int32_t dx = -1; dx <= 1; ++dx) {
			int32_t l = luma(pixels[(8 + dy) * W + (cx + dx)]);
			if (l > best) {
				best = l;
			}
		}
	}
	return best;
}

static int32_t detectPageFromHeader(const uint32_t* pixels, enum SummaryScreen_Family family) {
	if (family == SummaryScreen_FRLG) {
		int32_t xs[3] = { 90, 102, 118 };
		/* In FR/LG Move Details / Move Replace, the 3rd page dot turns bright orange (high R, low B). */
		for (int32_t x = 112; x <= 124; ++x) {
			uint32_t dot2 = pixels[8 * W + x];
			int32_t r2 = (int32_t) ((dot2 >> 16) & 0xFF);
			int32_t b2 = (int32_t) (dot2 & 0xFF);
			if (r2 > 220 && (r2 - b2) > 140) {
				return 2;
			}
		}
		int32_t best = 0;
		int32_t bestLuma = -1;
		for (int32_t i = 0; i < 3; ++i) {
			int32_t l = maxDotLuma(pixels, xs[i]);
			if (l > bestLuma) {
				bestLuma = l;
				best = i;
			}
		}
		return best;
	}
	/* Emerald: 4 dots in srcX 92..152 -> dstX 84..144, centered at dstX 90, 103, 116, 129. */
	int32_t xs[4] = { 90, 103, 116, 129 };
	int32_t best = 0;
	int32_t bestLuma = -1;
	for (int32_t i = 0; i < 4; ++i) {
		int32_t l = maxDotLuma(pixels, xs[i]);
		if (l > bestLuma) {
			bestLuma = l;
			best = i;
		}
	}
	return best;
}

/* On FR/LG Page 3, detects whether Move Details / Move Replace is open by checking for bright white EFFECT/POWER box
 * pixels in the bottom-left (x=12..72, y=120..150) vs purple stripes in normal Page 3. */
static bool detectFrlgMoveDetails(const uint32_t* pixels) {
	int32_t bright = 0;
	for (int32_t y = 120; y < 150; ++y) {
		for (int32_t x = 12; x < 72; ++x) {
			if (luma(pixels[y * W + x]) > 680) {
				bright++;
			}
		}
	}
	return bright > 60;
}

/* Keeps the 64x64 Pokemon sprite centered in the narrowed left card regardless of vertical animation bounce. */
static bool summarySpritePlace(void* context, const struct Sprite* sp, int32_t* dstX, int32_t* dstY) {
	enum SummaryScreen_Family family = *(const enum SummaryScreen_Family*) context;
	(void) dstY;
	if (sp->pixels.width == 64 && sp->pixels.height == 64) {
		if (family == SummaryScreen_EMERALD) {
			*dstX = sp->x - 6;
		} else {
			*dstX = sp->x - 8;
		}
	}
	return true;
}

static void redrawRegionBgs(const struct Gen3Mem* snapshot, const struct WindowRelease* release,
                            const struct MenuLayout* region, uint32_t skipBgMask, int32_t rx0, int32_t rx1, int32_t ry0,
                            int32_t ry1, uint32_t* pixels) {
	uint32_t bgPal[256], objPal[256];
	MenuLayers_readUnfadedPalette(snapshot, release, bgPal, objPal);
	struct MenuBgConfig bgs[4];
	for (int32_t bg = 0; bg < 4; ++bg) {
		MenuLayers_readBgConfig(snapshot, release, bg, &bgs[bg]);
	}
	for (int32_t y = ry0; y < ry1; ++y) {
		for (int32_t x = rx0; x < rx1; ++x) {
			pixels[(size_t) y * W + x] = bgPal[0];
		}
	}
	for (int32_t prio = 3; prio >= 0; --prio) {
		for (int32_t bg = 3; bg >= 0; --bg) {
			if ((skipBgMask & (1u << bg)) == 0 && bgs[bg].visible && bgs[bg].priority == prio) {
				MenuLayers_renderBg(snapshot, &bgs[bg], bgPal, region, true, NULL, 0, bg, pixels);
			}
		}
	}
}

void SummaryScreen_build(struct SummaryScreen* s, const struct Gen3Battle* battle, const struct Gen3Mem* snapshot,
                         enum SummaryScreen_Family family) {
	SummaryScreen_prepare(s, battle);
	if (!s->release) {
		memset(s->faded, 0, MenuLayers_PIXELS * sizeof(uint32_t));
		return;
	}

	/* Probe header to detect active page (0=Info, 1=Skills, 2=Moves, 3=Contest Moves). */
	const struct MenuLayout* probe = (family == SummaryScreen_FRLG) ? &FRLG_PAGE1_LAYOUT : &EM_PAGE1_LAYOUT;
	MenuLayers_compositeScene(snapshot, s->release, probe, 0, true, NULL, 0, summarySpritePlace, &family, &s->scratch,
	                          s->pixels);

	int32_t page = detectPageFromHeader(s->pixels, family);
	const struct MenuLayout* layout = probe;
	/* In FR/LG Summary Screen, BG1/BG2/BG3 hold different page templates (BG1=Info, BG2=Skills, BG3=Moves/Base)
	 * that ShowBg/HideBg toggle in REG_DISPCNT while sGpuBgConfigs.visible stays 1; mask out inactive page BGs. */
	uint32_t skipBgMask = 0;
	bool needFrlgStatsRightFix = false;
	bool needFrlgMovesRightFix = false;

	if (family == SummaryScreen_FRLG) {
		/* BG0 (text) & BG3 (purple card + blue header) are always on; BG2 holds Info/Moves, BG1 holds Skills
		 * (and Move Details left panel). Mask out only the inactive page BG. */
		if (page == 0) {
			layout = &FRLG_PAGE1_LAYOUT;
			skipBgMask = 0;
		} else if (page == 1) {
			layout = &FRLG_PAGE2_LAYOUT;
			skipBgMask = (1u << 2);
			needFrlgStatsRightFix = true;
		} else {
			MenuLayers_compositeScene(snapshot, s->release, &FRLG_PAGE3_LAYOUT, 0, true, NULL, 0, summarySpritePlace,
			                          &family, &s->scratch, s->pixels);
			if (detectFrlgMoveDetails(s->pixels)) {
				layout = &FRLG_PAGE3_DETAILS_LAYOUT;
				skipBgMask = 0;
			} else {
				layout = &FRLG_PAGE3_LAYOUT;
				skipBgMask = (1u << 1);
				needFrlgMovesRightFix = true;
			}
		}
	} else {
		if (page == 0) {
			layout = &EM_PAGE1_LAYOUT;
		} else if (page == 1) {
			layout = &EM_PAGE2_LAYOUT;
		} else {
			layout = &EM_MOVES_LAYOUT;
		}
	}

	if (!(family == SummaryScreen_FRLG && page == 0)) {
		MenuLayers_compositeScene(snapshot, s->release, layout, skipBgMask, true, NULL, 0, summarySpritePlace, &family,
		                          &s->scratch, s->pixels);
	}

	if (needFrlgStatsRightFix) {
		redrawRegionBgs(snapshot, s->release, &FRLG_PAGE2_STATS_FIX, skipBgMask, 104, W, 16, 112, s->pixels);
	}
	if (needFrlgMovesRightFix) {
		redrawRegionBgs(snapshot, s->release, &FRLG_PAGE3_MOVES_FIX, skipBgMask, 100, W, 16, H, s->pixels);
	}

	/* Apply the game's palette fade (including black setup frames when palette RAM is all black). */
	const struct Gen3Menus* menus = battle->game->menus;
	struct MenuFade mf = menus ? MenuFade_of(snapshot, menus->paletteFade, false) : MenuFade_CLEAR;
	int64_t fade4 = readFade4(battle, snapshot);
	int32_t fadeAmount = mf.level;
	int32_t fadeColor = mf.white ? 0x7FFF : MenuFade_color(fade4);
	MenuFade_apply(s->pixels, MenuLayers_PIXELS, fadeAmount, fadeColor, s->faded);
}

bool SummaryScreen_render(struct SummaryScreen* s, const struct Gen3Battle* battle, const struct Gen3Mem* buffer,
                          const struct BottomTarget* target, int32_t surfaceW, int32_t surfaceH, int32_t scale,
                          bool redraw) {
	enum SummaryScreen_Family family =
	    buffer ? SummaryScreen_detect(battle, buffer) : (s->active ? SummaryScreen_FRLG : SummaryScreen_NONE);
	if (family == SummaryScreen_NONE) {
		s->active = false;
		return false;
	}
	s->active = true;
	if (buffer) {
		SummaryScreen_build(s, battle, buffer, family);
	} else if (!redraw) {
		return true;
	}
	MenuLayers_drawToTarget(target, s->faded, surfaceW, surfaceH, scale, BLACK);
	return true;
}
