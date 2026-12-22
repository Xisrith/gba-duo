/* The picture paths: what the top screen shows of each frame, and what is cut from it for the bottom screen.
 *
 * Moved from the old app's app/src/main/cpp/core.c with the same behaviour: GbaDuoState's split, battle top, mirror,
 * hold and kept-picture fields, split_frame, mirror_frame, and the JNI functions setSplit, setBattleTop, splitOn,
 * setMirror, holdTop, keepTop, videoWidth and videoHeight (here emu_set_split and so on). What changed on the way:
 *   - no JNI, no Android log (the battle top's timing line went with it), no snapshot channel: the Gen III frontend
 *     reads the band in place, with the hold and mirror flags the snapshot carried (picture_band, for emu_memory);
 *   - mGBA always draws into the stage buffer (spec 6.5, step 1), so route_video is gone: where mGBA drew straight
 *     into the picture (nothing split, mirrored or held), emu_compose copies the whole frame (whole_frame);
 *   - the picture is XRGB8888: a pixel is swapped from mGBA's order once, on its way out of the stage buffer.
 *     battle_top.c stays in mGBA's order (it compares the frame's pixels with colours it converts the way mGBA does),
 *     so the widened picture is swapped where it lies, after it is composed. The band stays in mGBA's order, made
 *     opaque, as the old app's snapshot slot held it (gen3_mem.h): the frontend reads it as the Kotlin read the slot;
 *   - GBA only: the checks of the platform are gone;
 *   - the buffers are static: nothing is allocated. */
#include "emu.h"

#include "internal.h"

#include <string.h>

#if DUO_BATTLE_WIDE
#include "battle_top.h"
#include "overworld_top.h"

_Static_assert(EMU_PICTURE_W == BATTLE_TOP_W && EMU_PICTURE_H == BATTLE_TOP_H, "emu.h's picture is battle_top.h's");
_Static_assert(EMU_PICTURE_W == OVERWORLD_TOP_W && EMU_PICTURE_H == OVERWORLD_TOP_H, "emu.h's picture is overworld_top.h's");
_Static_assert(sizeof(color_t) == sizeof(uint32_t), "mGBA draws 32-bit pixels");
#endif

/* Ring buffer for keeping the top battle screen animating during battle Bag/Party/Summary menus.
 * Gen III's idle HP-bar / Pokemon bob cycle is 256 / 7 = 36.57 frames (4 states of ~9 frames each) in FR/LG and
 * Emerald. Storing 36 frames as 15-bit RGB555 (lossless for GBA's 5-bit channels) takes ~3.12 MiB of static BSS. */
#define BATTLE_LOOP_FRAMES 36
/* Grace frames when BattleMode_ACTION exits before hold turns on (1-3 frames between CHOOSE_ACTION completing and
 * CONTROLLER_OPENBAG / CONTROLLER_CHOOSEPOKEMON starting its palette fade). */
#define BATTLE_LOOP_DROP_GRACE 6

struct GbaDuoState {
	/* The picture: videoWidth x videoHeight pixels, videoWidth to a row, XRGB8888. It has room for a widened battle
	 * picture; the frame itself stays 240x160 until a split. */
	uint32_t videoBuffer[EMU_PICTURE_W * EMU_PICTURE_H];
	unsigned videoWidth;
	unsigned videoHeight;
	/* Split (see emu_set_split): the picture is the frame's rows [0, splitY); rows [splitY, splitY + splitH) go to
	 * g_splitBand for the other screen. 0 = off. */
	unsigned splitY;
	unsigned splitH;
#if DUO_BATTLE_WIDE
	/* Battle top (see emu_set_battle_top): how the next Gen III battle split widens its picture (period 0 = not);
	 * battleTop: the split in effect is widened (BATTLE_TOP_W x topHeight, see battle_top.h).
	 * titleTop: widened title screen / Main Menu mode (enum TitleTopMode; 0 = off).
	 * topHeight: target height for extended top pictures (FRAME_H..EMU_PICTURE_H).
	 * overworldWide: the last frame emu_compose made was the widened overworld (whole_frame). */
	struct BattleTopLook battleLook;
	bool battleTop;
	int titleTop;
	unsigned topHeight;
	bool overworldWide;
#endif
	/* Mirror (see emu_set_mirror): the whole frame goes to g_splitBand for the other screen, the picture is left as
	 * it is. Hold (see emu_hold_top): the picture is left as it is (the band, if split, still goes out). */
	bool mirror;
	bool hold;
	/* emu_keep_top's copy of the picture, put back when a hold starts (a picture from before a fade to black). */
	uint32_t topKept[EMU_PICTURE_W * EMU_PICTURE_H];
	unsigned keptWidth;
	unsigned keptHeight;
	/* Battle idle loop ring buffer state (pixels live in g_battleLoop). */
	unsigned loopWidth;
	unsigned loopHeight;
	unsigned loopWrite;
	unsigned loopCount;
	unsigned loopPlay;
	unsigned loopDropStreak;
	bool loopPlaying;
};

static struct GbaDuoState g_state;

/* Battle idle loop frames, stored as RGB555 (lossless for GBA's 5-bit channels). Kept outside g_state so
 * picture_reset() does not fault pages until a battle actually records frames. */
static uint16_t g_battleLoop[BATTLE_LOOP_FRAMES][EMU_PICTURE_W * EMU_PICTURE_H];

/* While split: the band cut off the bottom of the frame, FRAME_W wide, opaque, in mGBA's order (0xFFBBGGRR). While
 * mirrored: the whole frame. */
static uint32_t g_splitBand[FRAME_W * FRAME_H];

/* A pixel from mGBA's order (0x00BBGGRR) to XRGB8888; the top byte stays. */
static inline uint32_t xrgb(uint32_t pixel) {
	return (pixel & 0xFF00FF00u) | ((pixel & 0x000000FFu) << 16) | ((pixel & 0x00FF0000u) >> 16);
}

/* n pixels from mGBA's order to XRGB8888; to may be from. */
static void to_xrgb(uint32_t* to, const uint32_t* from, size_t n) {
	for (size_t i = 0; i < n; i++) {
		to[i] = xrgb(from[i]);
	}
}

static inline uint16_t pack_rgb555(uint32_t px) {
	return (uint16_t) (((px >> 9) & 0x7C00u) | ((px >> 6) & 0x03E0u) | ((px >> 3) & 0x001Fu));
}

static inline uint32_t unpack_rgb555(uint16_t px) {
	uint32_t r = (px >> 10) & 0x1Fu;
	uint32_t g = (px >> 5) & 0x1Fu;
	uint32_t b = px & 0x1Fu;
	uint32_t rgb = (r << 19) | (g << 11) | (b << 3);
	return rgb | ((rgb >> 5) & 0x070707u);
}

void picture_reset_loop(void) {
	g_state.loopWidth = 0;
	g_state.loopHeight = 0;
	g_state.loopWrite = 0;
	g_state.loopCount = 0;
	g_state.loopPlay = 0;
	g_state.loopDropStreak = 0;
	g_state.loopPlaying = false;
}

static void loop_play_frame(void) {
	const uint16_t* src = g_battleLoop[g_state.loopPlay];
	size_t n = (size_t) g_state.loopWidth * g_state.loopHeight;
	for (size_t i = 0; i < n; i++) {
		g_state.videoBuffer[i] = unpack_rgb555(src[i]);
	}
	g_state.loopPlay = (g_state.loopPlay + 1) % BATTLE_LOOP_FRAMES;
}

void picture_reset(void) {
	memset(&g_state, 0, sizeof(g_state));
	memset(g_splitBand, 0, sizeof(g_splitBand));
	g_state.videoWidth = FRAME_W;
	g_state.videoHeight = FRAME_H;
#if DUO_BATTLE_WIDE
	g_state.topHeight = FRAME_H;
	battle_top_set_mask_yesno(false);
	overworld_top_set_config(NULL);
#endif
}

/* After each emulated frame while split: the top of the frame (in the staging buffer) into the picture, the band into
 * g_splitBand, made opaque. */
static void split_frame(bool top) {
#if DUO_BATTLE_WIDE
	if (top && g_state.battleTop) {
		unsigned h = g_state.topHeight;
		g_state.videoWidth = BATTLE_TOP_W;
		g_state.videoHeight = h;
		battle_top_compose(&g_state.battleLook, g_stage, FRAME_W, g_state.videoBuffer, 0, h);
		to_xrgb(g_state.videoBuffer, g_state.videoBuffer, (size_t) BATTLE_TOP_W * h);
	} else
#endif
	if (top) {
		to_xrgb(g_state.videoBuffer, g_stage, (size_t) FRAME_W * g_state.splitY);
	}
	const uint32_t* from = g_stage + (size_t) FRAME_W * g_state.splitY;
	size_t n = (size_t) FRAME_W * g_state.splitH;
	for (size_t i = 0; i < n; i++) {
		g_splitBand[i] = from[i] | 0xFF000000u;
	}
}

/* After each emulated frame while mirrored: the whole frame (in the staging buffer) into g_splitBand, opaque. The
 * picture is not touched. */
static void mirror_frame(void) {
	size_t n = (size_t) FRAME_W * FRAME_H;
	for (size_t i = 0; i < n; i++) {
		g_splitBand[i] = g_stage[i] | 0xFF000000u;
	}
}

/* The whole frame (in the staging buffer) into the picture: after each emulated frame while nothing else needs the
 * frame first (a split, a mirror or a hold), where the old app had mGBA draw straight into the picture; and when a
 * split ends. When Gen III overworld widening is active and ready, composes the widened 284x160 overworld picture. */
#if DUO_BATTLE_WIDE
static void edge_extend_frame(void);
#endif

static void whole_frame(void) {
#if DUO_BATTLE_WIDE
	bool wasWide = g_state.overworldWide;
	g_state.overworldWide = false;
	if (overworld_top_ready()) {
		unsigned h = g_state.topHeight;
		overworld_top_compose(g_stage, FRAME_W, g_state.videoBuffer, h);
		to_xrgb(g_state.videoBuffer, g_state.videoBuffer, (size_t) OVERWORLD_TOP_W * h);
		g_state.videoWidth = OVERWORLD_TOP_W;
		g_state.videoHeight = h;
		g_state.overworldWide = true;
		return;
	}
	if (wasWide) {
		/* The first frame the overworld cannot be widened (a battle's transition starts, the Help System or a menu
		 * opens): the frontend asks for the edge-extended top only after this frame, so without this the top would
		 * drop to 240x160 for one frame, black side bars flashing between two widened pictures. */
		edge_extend_frame();
		return;
	}
#endif
	g_state.videoWidth = FRAME_W;
	g_state.videoHeight = FRAME_H;
	to_xrgb(g_state.videoBuffer, g_stage, (size_t) FRAME_W * FRAME_H);
}

#if DUO_BATTLE_WIDE
/* The frame widened to BATTLE_TOP_W x topHeight by repeating its edge pixels (TITLE_TOP_EDGE_EXTEND). Some native
 * menus (e.g. FR/LG L/R Help System) draw full-height black side margins or full-width black top/bottom margins
 * inside the 240x160 GBA frame: up to 16px of solid-black borders on each side are detected and the real edge pixels
 * extended across both those margins and the extended borders. */
static void edge_extend_frame(void) {
	unsigned h = g_state.topHeight;
	g_state.videoWidth = BATTLE_TOP_W;
	g_state.videoHeight = h;
	unsigned padL = 0;
	unsigned padR = 0;
	const unsigned maxPad = 16;
	while (padL < maxPad) {
		bool allBlack = true;
		for (unsigned y = 0; y < FRAME_H; y++) {
			if ((g_stage[(size_t) y * FRAME_W + padL] & 0xFFFFFFu) != 0) {
				allBlack = false;
				break;
			}
		}
		if (!allBlack) {
			break;
		}
		padL++;
	}
	while (padR < maxPad) {
		bool allBlack = true;
		for (unsigned y = 0; y < FRAME_H; y++) {
			if ((g_stage[(size_t) y * FRAME_W + (FRAME_W - 1 - padR)] & 0xFFFFFFu) != 0) {
				allBlack = false;
				break;
			}
		}
		if (!allBlack) {
			break;
		}
		padR++;
	}
	if (padL >= maxPad) {
		padL = 0;
	}
	if (padR >= maxPad) {
		padR = 0;
	}
	unsigned padT = 0;
	unsigned padB = 0;
	if (h > FRAME_H) {
		while (padT < maxPad) {
			bool allBlack = true;
			for (unsigned x = padL; x < FRAME_W - padR; x++) {
				if ((g_stage[(size_t) padT * FRAME_W + x] & 0xFFFFFFu) != 0) {
					allBlack = false;
					break;
				}
			}
			if (!allBlack) {
				break;
			}
			padT++;
		}
		while (padB < maxPad) {
			bool allBlack = true;
			for (unsigned x = padL; x < FRAME_W - padR; x++) {
				if ((g_stage[(size_t) (FRAME_H - 1 - padB) * FRAME_W + x] & 0xFFFFFFu) != 0) {
					allBlack = false;
					break;
				}
			}
			if (!allBlack) {
				break;
			}
			padB++;
		}
		if (padT >= maxPad) {
			padT = 0;
		}
		if (padB >= maxPad) {
			padB = 0;
		}
	}
	unsigned topBar = (h - FRAME_H) / 2;
	for (unsigned outY = 0; outY < h; outY++) {
		unsigned sy;
		if (outY < topBar + padT) {
			sy = padT;
		} else if (outY >= topBar + FRAME_H - padB) {
			sy = FRAME_H - 1 - padB;
		} else {
			sy = outY - topBar;
		}
		const uint32_t* src = g_stage + (size_t) sy * FRAME_W;
		uint32_t* dst = g_state.videoBuffer + (size_t) outY * BATTLE_TOP_W;
		uint32_t left = xrgb(src[padL]);
		uint32_t right = xrgb(src[FRAME_W - 1 - padR]);
		unsigned leftEnd = BATTLE_TOP_LEFT + padL;
		unsigned rightStart = BATTLE_TOP_LEFT + FRAME_W - padR;
		for (unsigned x = 0; x < leftEnd; x++) {
			dst[x] = left;
		}
		for (unsigned x = padL; x < FRAME_W - padR; x++) {
			dst[BATTLE_TOP_LEFT + x] = xrgb(src[x]);
		}
		for (unsigned x = rightStart; x < BATTLE_TOP_W; x++) {
			dst[x] = right;
		}
	}
}

static void title_frame(void) {
	if (g_state.titleTop == TITLE_TOP_EDGE_EXTEND) {
		edge_extend_frame();
		return;
	}
	unsigned h = g_state.topHeight;
	g_state.videoWidth = BATTLE_TOP_W;
	g_state.videoHeight = h;
	title_top_compose((enum TitleTopMode) g_state.titleTop, g_stage, FRAME_W, g_state.videoBuffer, 0, h);
	to_xrgb(g_state.videoBuffer, g_state.videoBuffer, (size_t) BATTLE_TOP_W * h);
}
#endif

void emu_compose(void) {
	if (g_state.hold && g_state.loopPlaying) {
		loop_play_frame();
	}
#if DUO_BATTLE_WIDE
	if (g_state.mirror || g_state.splitY > 0 || g_state.hold || g_state.titleTop) {
		g_state.overworldWide = false; /* only whole_frame, frame after frame, bridges its widened overworld */
	}
#endif
	if (g_state.mirror) {
		mirror_frame();
	} else if (g_state.splitY > 0) {
		split_frame(!g_state.hold);
	} else if (!g_state.hold) {
#if DUO_BATTLE_WIDE
		if (g_state.titleTop) {
			title_frame();
		} else
#endif
		{
			whole_frame();
		}
	}
}

const uint32_t* emu_picture(void) {
	return g_state.videoBuffer;
}

unsigned emu_video_width(void) {
	return g_state.videoWidth;
}

unsigned emu_video_height(void) {
	return g_state.videoHeight;
}

/* What the old app's runFrame published with each snapshot (gbaduo_snapshot_publish's band, rows and flags): while
 * mirrored the whole frame (FRAME_H rows), while split the band, else none; the flags SNAP_FLAG_HOLD (2) while held and
 * SNAP_FLAG_MIRROR (1) while mirrored. */
void picture_band(const uint32_t** band, unsigned* rows, uint32_t* flags) {
	*flags = g_state.hold ? 2u : 0u;
	if (g_state.mirror) {
		*band = g_splitBand;
		*rows = FRAME_H;
		*flags |= 1u;
	} else if (g_state.splitY > 0) {
		*band = g_splitBand;
		*rows = g_state.splitH;
	} else {
		*band = NULL;
		*rows = 0;
	}
}

/* Between frames: split the picture (only while it is the game's own 240x160): the game's screen gets the frame's
 * rows [0, y), the band [y, y + h) goes to g_splitBand for the other screen. y = 0 ends the split. Returns the
 * picture's height now in effect (read the width with emu_video_width). */
unsigned emu_set_split(int y, int h) {
	bool want = y >= SPLIT_MIN_Y && h >= SPLIT_MIN_H && y + h <= FRAME_H;
	if (g_state.mirror || g_state.hold) {
		return g_state.videoHeight; /* the picture keeps its size while held (the frontend asks again after) */
	}
	if (want) {
#if DUO_BATTLE_WIDE
		g_state.titleTop = 0;
		if (g_state.splitY == 0) {
			/* A battle's scene widened with its background, if asked for and the frame is a Gen III battle's. */
			g_state.battleTop = g_state.battleLook.period > 0 && y == BATTLE_TOP_SCENE_H && battle_top_ready();
			if (g_state.battleTop) {
				battle_top_restart();
			}
		}
		bool wide = g_state.battleTop;
		battle_top_set_mask_yesno(wide);
#else
		bool wide = false;
#endif
		g_state.splitY = (unsigned) y;
		g_state.splitH = (unsigned) h;
		g_state.videoWidth = wide ? EMU_PICTURE_W : FRAME_W;
#if DUO_BATTLE_WIDE
		g_state.videoHeight = wide ? g_state.topHeight : (unsigned) y;
#else
		g_state.videoHeight = (unsigned) y;
#endif
	} else if (g_state.splitY > 0) {
		g_state.splitY = 0;
		g_state.splitH = 0;
#if DUO_BATTLE_WIDE
		g_state.battleTop = false;
		battle_top_set_mask_yesno(false);
#endif
		picture_reset_loop();
		g_state.videoWidth = FRAME_W;
		g_state.videoHeight = FRAME_H;
		/* The last frame, whole, so the picture is right until the next one is drawn. */
		whole_frame();
	}
	return g_state.videoHeight;
}

void emu_set_top_height(unsigned height) {
#if DUO_BATTLE_WIDE
	if (height < FRAME_H) {
		height = FRAME_H;
	}
	if (height > EMU_PICTURE_H) {
		height = EMU_PICTURE_H;
	}
	if (height == g_state.topHeight) {
		return;
	}
	g_state.topHeight = height;
	if (!g_state.hold && !g_state.mirror) {
		if ((g_state.splitY > 0 && g_state.battleTop) || g_state.titleTop != TITLE_TOP_NONE) {
			g_state.videoHeight = height;
		}
	}
#else
	(void) height;
#endif
}

/* Between frames: how the next split widens a Gen III battle's picture (see battle_top.h): the stripes' period and
 * the player's platform's offset (dx, dy); period 0 = not widened. Takes effect when a split starts. */
void emu_set_battle_top(int period, int dx, int dy) {
#if DUO_BATTLE_WIDE
	g_state.battleLook.period = period > 0 ? period : 0;
	g_state.battleLook.dx = dx;
	g_state.battleLook.dy = dy;
#else
	(void) period;
	(void) dx;
	(void) dy;
#endif
}

void emu_set_overworld_top(const struct EmuOverworldTop* config) {
#if DUO_BATTLE_WIDE
	overworld_top_set_config(config);
#else
	(void) config;
#endif
}

void emu_set_title_top(int mode) {
#if DUO_BATTLE_WIDE
	int next = mode >= TITLE_TOP_NONE && mode <= TITLE_TOP_EDGE_EXTEND ? mode : TITLE_TOP_NONE;
	if (g_state.mirror || g_state.hold || g_state.splitY > 0) {
		g_state.titleTop = TITLE_TOP_NONE;
		return;
	}
	if (next == g_state.titleTop) {
		return;
	}
	bool wasWide = g_state.titleTop != TITLE_TOP_NONE;
	bool isWide = next != TITLE_TOP_NONE;
	g_state.titleTop = next;
	g_state.videoWidth = isWide ? EMU_PICTURE_W : FRAME_W;
	g_state.videoHeight = isWide ? g_state.topHeight : FRAME_H;
	if (isWide) {
		title_frame();
	} else if (wasWide) {
		whole_frame();
	}
#else
	(void) mode;
#endif
}

/* Whether a split is in effect (emu_set_split's answer is the picture's height, which a refused split can share). */
bool emu_split_on(void) {
	return g_state.splitY > 0;
}

/* Between frames: mirror on or off. While on, the whole frame goes to g_splitBand for the other screen, and the
 * picture is not touched: it stays as it was, at its size. */
void emu_set_mirror(bool on) {
	g_state.mirror = on;
}

/* Between frames: hold the picture: while on it is not touched (a split band still goes out). Turning it on plays
 * back the recorded battle idle loop if full, else puts back emu_keep_top's copy when it has the picture's size. */
void emu_hold_top(bool on) {
	if (on && !g_state.hold) {
		if (g_state.loopCount == BATTLE_LOOP_FRAMES && g_state.loopWidth == g_state.videoWidth &&
		    g_state.loopHeight == g_state.videoHeight) {
			g_state.loopPlaying = true;
			g_state.loopPlay = g_state.loopWrite;
		} else {
			g_state.loopPlaying = false;
			if (g_state.keptWidth == g_state.videoWidth && g_state.keptHeight == g_state.videoHeight) {
				memcpy(g_state.videoBuffer, g_state.topKept,
				       (size_t) g_state.keptWidth * g_state.keptHeight * sizeof(uint32_t));
			}
		}
	} else if (!on && g_state.hold) {
		picture_reset_loop();
	}
	g_state.hold = on;
}

/* Between frames, while not held: copy the picture as it is now, for emu_hold_top to put back. */
void emu_keep_top(void) {
	if (g_state.hold || g_state.mirror) {
		return;
	}
	memcpy(g_state.topKept, g_state.videoBuffer, (size_t) g_state.videoWidth * g_state.videoHeight * sizeof(uint32_t));
	g_state.keptWidth = g_state.videoWidth;
	g_state.keptHeight = g_state.videoHeight;
}

/* Between frames, while not held or mirrored: record settled BattleMode_ACTION frames into the idle loop ring buffer,
 * or drop the buffer once inactive past the menu-transition grace window. */
void emu_record_top(bool active) {
	if (g_state.hold || g_state.mirror) {
		return;
	}
	if (!active || g_state.splitY == 0) {
		if (g_state.splitY == 0 || ++g_state.loopDropStreak >= BATTLE_LOOP_DROP_GRACE) {
			picture_reset_loop();
		}
		return;
	}
	if (g_state.loopDropStreak > 0 || g_state.loopWidth != g_state.videoWidth ||
	    g_state.loopHeight != g_state.videoHeight) {
		picture_reset_loop();
		g_state.loopWidth = g_state.videoWidth;
		g_state.loopHeight = g_state.videoHeight;
	}
	uint16_t* dst = g_battleLoop[g_state.loopWrite];
	size_t n = (size_t) g_state.videoWidth * g_state.videoHeight;
	for (size_t i = 0; i < n; i++) {
		dst[i] = pack_rgb555(g_state.videoBuffer[i]);
	}
	g_state.loopWrite = (g_state.loopWrite + 1) % BATTLE_LOOP_FRAMES;
	if (g_state.loopCount < BATTLE_LOOP_FRAMES) {
		g_state.loopCount++;
	}
}
