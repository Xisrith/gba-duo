/* Copyright (c) 2013-2015 Jeffrey Pfau
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

/* duoboy's libretro entry points. Started from mGBA 0.10.5's src/platform/libretro/libretro.c, with these changes:
 * no core options (the core never asks the frontend for a variable; every value is fixed in code or by the
 * target's compile definitions), GBA only, XRGB8888 only, standard RETRO_MEMORY_SAVE_RAM / SET_MEMORY_MAPS /
 * SET_GEOMETRY and in-memory ROM loading fallback, and no cheats, rumble, sensors, camera or BIOS file.
 *
 * retro_run is the per-frame flow of spec 6.5, in the old app's order (decision D12): the Gen III frontend
 * (frontend_run.h) is told of changed screens, its controller's requests are applied, the frame runs and is composed, the
 * frontend reads the frame's memory and steps its controller, and its painter paints the bottom canvas. The last step,
 * how the two pictures leave the core, is chosen here by the preprocessor (DUO_OUTPUT). */
#include <libretro.h>

#include "duo_target.h"
#include "emu.h"
#include "frontend_run.h"

#if DUO_OUTPUT == DUO_OUTPUT_TWO_FRAME
#include "duo.h"
#endif
#if DUO_SCREENS == DUO_SCREENS_RUNTIME
#include "duo_screens.h"
#endif

#include <stdio.h>
#include <string.h>
#include <time.h>

/* ---- the two canvases, in game pixels ---- */

#if DUO_SCREENS == DUO_SCREENS_FIXED
#define TOP_W DUO_TOP_W
#define TOP_H DUO_TOP_H
#define BOTTOM_W DUO_BOTTOM_W
#define BOTTOM_H DUO_BOTTOM_H
#define BOTTOM_MAX_W DUO_BOTTOM_W
#define BOTTOM_MAX_H DUO_BOTTOM_H
#else
/* Until the frontend pushes them (retro_duo_set_screens): a top canvas of the game's frame and no bottom screen. No
 * picture is taller than the game's frame, which every top canvas holds; the height is kept for the Gen III frontend,
 * which is told both canvases. */
static unsigned g_topW = FRAME_W;
static unsigned g_topH = FRAME_H;
static unsigned g_bottomW;
static unsigned g_bottomH;
#define TOP_W g_topW
#define TOP_H g_topH
#define BOTTOM_W g_bottomW
#define BOTTOM_H g_bottomH
#define BOTTOM_MAX_W DUO_BOTTOM_MAX_W
#define BOTTOM_MAX_H DUO_BOTTOM_MAX_H
#endif

/* ---- where the two pictures are put together ---- */

#if DUO_OUTPUT == DUO_OUTPUT_STACKED
/* The standard frame: the top canvas above the bottom canvas, each centred in the wider of the two. */
#define OUT_W (TOP_W > BOTTOM_W ? TOP_W : BOTTOM_W)
#define OUT_H (TOP_H + BOTTOM_H)
static uint32_t g_out[OUT_W * OUT_H]; /* XRGB8888; what neither picture covers stays black */
static unsigned g_stackedW;           /* the size of the top picture now in g_out */
static unsigned g_stackedH;
/* The bottom canvas is part of the standard frame. */
#define BOTTOM_PIXELS (g_out + TOP_H * OUT_W + (OUT_W - BOTTOM_W) / 2)
#define BOTTOM_STRIDE OUT_W
#else
/* The standard frame is the top picture as it lies in core/emu, which the frontend centres on its top canvas. The
 * bottom canvas has a buffer of its own, BOTTOM_W pixels to a row. */
static uint32_t g_bottom[BOTTOM_MAX_W * BOTTOM_MAX_H]; /* XRGB8888 */
static retro_duo_refresh_t g_bottomRefresh;
/* False until the frontend has been given the canvas at its size: the next bottom frame is then the picture, not NULL,
 * whether painting changed it or not (the first frame of a game, a new callback, a new size). */
static bool g_bottomSent;
#define BOTTOM_PIXELS g_bottom
#define BOTTOM_STRIDE BOTTOM_W
/* A full-screen menu mirrored on a bottom canvas smaller than the game's frame (the Retroid's 213x160): the bottom frame
 * is the game's whole frame, 240x160, which the frontend scales to fit its screen as the old app scaled it (the
 * coordinator's decision on mirrored menus; the core never scales). g_frame as the painter drew it, g_frameOut the one
 * out there; g_frameSent: the last bottom picture that went out was that frame, not the canvas. A canvas that holds the
 * frame gets it centred in a canvas-sized frame as anything else. */
static uint32_t g_frame[FRONTEND_FRAME_W * FRONTEND_FRAME_H];
static uint32_t g_frameOut[FRONTEND_FRAME_W * FRONTEND_FRAME_H];
static bool g_frameSent;
#define BOTTOM_TAKES_FRAME (BOTTOM_W < FRONTEND_FRAME_W || BOTTOM_H < FRONTEND_FRAME_H)
#if DUO_SCREENS == DUO_SCREENS_FIXED && (DUO_BOTTOM_W < FRONTEND_FRAME_W || DUO_BOTTOM_H < FRONTEND_FRAME_H)
/* Such a target would send 240x160 bottom frames while a menu is mirrored, where the rg-sp contract (duo.h's rule 3)
 * has a compiled-in launcher take only frames of the compiled canvas. Agree a second size with rg-sp first. */
#error "a FIXED two-frame target needs a bottom canvas of at least 240x160 (mirrored menus go out whole)"
#endif
#endif

/* The bottom canvas as the Gen III frontend's painter draws it (BOTTOM_W to a row), before it goes out: only a picture
 * that differs from the one out there (BOTTOM_PIXELS) is a new bottom frame. */
static uint32_t g_canvas[BOTTOM_MAX_W * BOTTOM_MAX_H];

/* The canvases the frontend was last told (frontend_screens). */
static unsigned g_toldTopW, g_toldTopH, g_toldBottomW, g_toldBottomH;
static bool g_toldBottom;

/* The emitted frame dimensions last announced to the frontend (RETRO_ENVIRONMENT_SET_GEOMETRY). */
static unsigned g_geomW, g_geomH;

/* What the core measures of itself, logged when the game is unloaded (stats_log): for the target of spec 6.4. */
static struct {
	unsigned runs;
	double runMs, runMsMax;
	unsigned paints;    /* retro_run calls that painted the bottom canvas (a bottom screen there) */
	double paintMs, paintMsMax;
	unsigned drawn;     /* of those, the painter drew */
	unsigned changed;   /* of those, the canvas changed: a new bottom picture */
} g_stats;

/* A clock for g_stats, in milliseconds (C11's; the wall clock, which is fine for spans this short). */
static double now_ms(void) {
	struct timespec time;
	timespec_get(&time, TIME_UTC);
	return (double) time.tv_sec * 1000.0 + (double) time.tv_nsec / 1000000.0;
}

/* Whether there is a bottom screen to cut the frame to: a canvas, and a way for its picture to leave the core. */
static bool has_bottom(void) {
#if DUO_OUTPUT == DUO_OUTPUT_STACKED
	return true;
#else
	return g_bottomRefresh && BOTTOM_W && BOTTOM_H;
#endif
}

static retro_environment_t g_environment;
static retro_video_refresh_t g_video;
static retro_audio_sample_batch_t g_audioBatch;
static retro_input_poll_t g_inputPoll;
static retro_input_state_t g_input;
static retro_log_printf_t g_log;

static bool g_bitmasks;
static int16_t g_audio[EMU_AUDIO_MAX * 2];

/* libretro's joypad button for each GBA key, in the order of the GBA's key bits (emu.h). */
static const unsigned g_keymap[] = {
	RETRO_DEVICE_ID_JOYPAD_A,
	RETRO_DEVICE_ID_JOYPAD_B,
	RETRO_DEVICE_ID_JOYPAD_SELECT,
	RETRO_DEVICE_ID_JOYPAD_START,
	RETRO_DEVICE_ID_JOYPAD_RIGHT,
	RETRO_DEVICE_ID_JOYPAD_LEFT,
	RETRO_DEVICE_ID_JOYPAD_UP,
	RETRO_DEVICE_ID_JOYPAD_DOWN,
	RETRO_DEVICE_ID_JOYPAD_R,
	RETRO_DEVICE_ID_JOYPAD_L,
};
#define KEY_COUNT (sizeof(g_keymap) / sizeof(*g_keymap))

static void log_emu(int level, const char* message) {
	if (g_log) {
		g_log((enum retro_log_level) level, "%s\n", message);
	}
}

#if DUO_OUTPUT == DUO_OUTPUT_TWO_FRAME
RETRO_API void retro_duo_set_bottom_refresh(retro_duo_refresh_t cb) {
	g_bottomRefresh = cb;
	g_bottomSent = false;
}
#endif

#if DUO_SCREENS == DUO_SCREENS_RUNTIME
RETRO_API void retro_duo_set_screens(unsigned top_w, unsigned top_h, unsigned bottom_w, unsigned bottom_h) {
	g_topW = top_w < FRAME_W ? FRAME_W : top_w;
	g_topH = top_h < FRAME_H ? FRAME_H : top_h;
	if (!bottom_w || !bottom_h) {
		bottom_w = 0;
		bottom_h = 0;
	}
	if (bottom_w > BOTTOM_MAX_W) {
		bottom_w = BOTTOM_MAX_W;
	}
	if (bottom_h > BOTTOM_MAX_H) {
		bottom_h = BOTTOM_MAX_H;
	}
	if (bottom_w != g_bottomW || bottom_h != g_bottomH) {
		g_bottomW = bottom_w;
		g_bottomH = bottom_h;
		/* A canvas of another shape: black until the next frame paints it, and sent whole then. */
		memset(g_bottom, 0, (size_t) bottom_w * bottom_h * sizeof(*g_bottom));
		g_bottomSent = false;
		g_frameSent = false;
	}
}
#endif

RETRO_API unsigned retro_api_version(void) {
	return RETRO_API_VERSION;
}

RETRO_API void retro_set_environment(retro_environment_t environment) {
	g_environment = environment;
}

RETRO_API void retro_set_video_refresh(retro_video_refresh_t video) {
	g_video = video;
}

RETRO_API void retro_set_audio_sample(retro_audio_sample_t audio) {
	(void) audio;
}

RETRO_API void retro_set_audio_sample_batch(retro_audio_sample_batch_t audioBatch) {
	g_audioBatch = audioBatch;
}

RETRO_API void retro_set_input_poll(retro_input_poll_t inputPoll) {
	g_inputPoll = inputPoll;
}

RETRO_API void retro_set_input_state(retro_input_state_t input) {
	g_input = input;
}

RETRO_API void retro_get_system_info(struct retro_system_info* info) {
	info->library_name = "duoboy";
	info->library_version = DUO_VERSION;
	info->valid_extensions = "gba";
	/* Maps from game->path when available to keep resident memory low, and falls back to game->data otherwise. */
	info->need_fullpath = false;
	info->block_extract = false;
}

static unsigned av_max_width(void) {
#if DUO_OUTPUT == DUO_OUTPUT_STACKED
	return OUT_W;
#elif DUO_SCREENS == DUO_SCREENS_FIXED
	return EMU_PICTURE_W < TOP_W ? EMU_PICTURE_W : TOP_W;
#else
	return EMU_PICTURE_W;
#endif
}

static unsigned av_max_height(void) {
#if DUO_OUTPUT == DUO_OUTPUT_STACKED
	return OUT_H;
#else
	return EMU_PICTURE_H;
#endif
}

static void geometry_update(unsigned width, unsigned height) {
	if (width == g_geomW && height == g_geomH) {
		return;
	}
	g_geomW = width;
	g_geomH = height;
	struct retro_game_geometry geometry = {
		.base_width = width,
		.base_height = height,
		.max_width = av_max_width(),
		.max_height = av_max_height(),
		.aspect_ratio = (float) width / (float) height,
	};
	g_environment(RETRO_ENVIRONMENT_SET_GEOMETRY, &geometry);
}

static void setup_memory_maps(void) {
	struct EmuMemoryRegion regions[EMU_MEMORY_MAP_COUNT];
	size_t count = emu_memory_maps(regions);
	if (!count) {
		return;
	}
	struct retro_memory_descriptor descs[EMU_MEMORY_MAP_COUNT];
	memset(descs, 0, sizeof(descs));
	for (size_t i = 0; i < count; ++i) {
		descs[i].ptr = regions[i].ptr;
		descs[i].start = regions[i].start;
		descs[i].len = regions[i].len;
		descs[i].select = regions[i].select;
		descs[i].flags = regions[i].readonly ? RETRO_MEMDESC_CONST : 0;
	}
	struct retro_memory_map mmaps = {
		.descriptors = descs,
		.num_descriptors = (unsigned) count,
	};
	bool achievements = true;
	g_environment(RETRO_ENVIRONMENT_SET_MEMORY_MAPS, &mmaps);
	g_environment(RETRO_ENVIRONMENT_SET_SUPPORT_ACHIEVEMENTS, &achievements);
}

RETRO_API void retro_get_system_av_info(struct retro_system_av_info* info) {
#if DUO_OUTPUT == DUO_OUTPUT_STACKED
	unsigned baseW = g_geomW ? g_geomW : OUT_W;
	unsigned baseH = g_geomH ? g_geomH : OUT_H;
#else
	unsigned baseW = g_geomW ? g_geomW : FRAME_W;
	unsigned baseH = g_geomH ? g_geomH : FRAME_H;
#endif
	info->geometry.base_width = baseW;
	info->geometry.base_height = baseH;
	info->geometry.max_width = av_max_width();
	info->geometry.max_height = av_max_height();
	info->geometry.aspect_ratio = (float) baseW / (float) baseH;
	info->timing.fps = emu_fps();
	info->timing.sample_rate = EMU_SAMPLE_RATE;
}

RETRO_API void retro_init(void) {
	struct retro_log_callback log;
	g_log = g_environment(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &log) ? log.log : NULL;
	emu_set_log(log_emu);
	g_bitmasks = g_environment(RETRO_ENVIRONMENT_GET_INPUT_BITMASKS, NULL);
}

RETRO_API void retro_deinit(void) {
	emu_set_log(NULL);
	g_log = NULL;
}

RETRO_API bool retro_load_game(const struct retro_game_info* game) {
	if (!game || ((!game->path || !*game->path) && (!game->data || !game->size))) {
		return false;
	}
	enum retro_pixel_format format = RETRO_PIXEL_FORMAT_XRGB8888;
	if (!g_environment(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &format)) {
		log_emu(RETRO_LOG_ERROR, "the frontend does not take XRGB8888");
		return false;
	}

	if (!emu_load(game->path, game->data, game->size)) {
		log_emu(RETRO_LOG_ERROR, "cannot open the ROM, or it is not a GBA ROM");
		return false;
	}

	struct retro_input_descriptor descriptors[] = {
		{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A, "A" },
		{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_B, "B" },
		{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_SELECT, "Select" },
		{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_START, "Start" },
		{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_RIGHT, "Right" },
		{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_LEFT, "Left" },
		{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_UP, "Up" },
		{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_DOWN, "Down" },
		{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_R, "R" },
		{ 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_L, "L" },
		{ 0, 0, 0, 0, NULL },
	};
	g_environment(RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS, descriptors);

#if DUO_OUTPUT == DUO_OUTPUT_STACKED
	memset(g_out, 0, sizeof(g_out));
	g_stackedW = 0;
	g_stackedH = 0;
	g_geomW = OUT_W;
	g_geomH = OUT_H;
#else
	memset(g_bottom, 0, (size_t) BOTTOM_W * BOTTOM_H * sizeof(*g_bottom));
	g_bottomSent = false;
	g_frameSent = false;
	g_geomW = FRAME_W;
	g_geomH = FRAME_H;
#endif
	memset(&g_stats, 0, sizeof(g_stats));
	setup_memory_maps();

	/* The game's frontend, started with the canvases as they are now (everything it needs is allocated here). */
	g_toldTopW = TOP_W;
	g_toldTopH = TOP_H;
	g_toldBottom = has_bottom();
	g_toldBottomW = BOTTOM_W;
	g_toldBottomH = BOTTOM_H;
	frontend_load(g_toldTopW, g_toldTopH, g_toldBottom, g_toldBottomW, g_toldBottomH);
	return true;
}

RETRO_API bool retro_load_game_special(unsigned type, const struct retro_game_info* info, size_t count) {
	(void) type;
	(void) info;
	(void) count;
	return false;
}

/* The core's measures of the game just played, as one info line. */
static void stats_log(void) {
	char line[320];
	snprintf(line, sizeof(line),
	         "stats: %u retro_run, average %.3f ms, longest %.3f ms; bottom painted in %u of them, average %.3f ms, "
	         "longest %.3f ms; the painter drew %u times, %u new bottom pictures",
	         g_stats.runs, g_stats.runs ? g_stats.runMs / g_stats.runs : 0.0, g_stats.runMsMax, g_stats.paints,
	         g_stats.paints ? g_stats.paintMs / g_stats.paints : 0.0, g_stats.paintMsMax, g_stats.drawn, g_stats.changed);
	log_emu(RETRO_LOG_INFO, line);
}

RETRO_API void retro_unload_game(void) {
	stats_log();
	frontend_unload();
	emu_unload();
	g_geomW = 0;
	g_geomH = 0;
}

/* The Gen III frontend adds nothing to a reset (nor to a state: retro_unserialize): it reads the game's memory again
 * on the next frames, as the old app's did. */
RETRO_API void retro_reset(void) {
	emu_reset();
	setup_memory_maps();
}

static uint16_t read_keys(void) {
	uint16_t keys = 0;
	if (g_bitmasks) {
		int16_t mask = g_input(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_MASK);
		for (unsigned i = 0; i < KEY_COUNT; ++i) {
			keys |= (uint16_t) (((mask >> g_keymap[i]) & 1) << i);
		}
	} else {
		for (unsigned i = 0; i < KEY_COUNT; ++i) {
			keys |= (uint16_t) ((g_input(0, RETRO_DEVICE_JOYPAD, 0, g_keymap[i]) ? 1 : 0) << i);
		}
	}
	return keys;
}

/* The bottom canvas as the frontend's painter leaves it this frame (frontend_paint into g_canvas), and whether that
 * is a new picture: true when the painter drew and some pixel differs from the picture out there (BOTTOM_PIXELS), which
 * then takes the new one. A painter that draws the same picture again (a mirrored menu standing still) makes no new
 * bottom frame. */
static bool paint_bottom(void) {
	double from = now_ms();
#if DUO_OUTPUT == DUO_OUTPUT_TWO_FRAME
	enum frontend_painted painted = frontend_paint(g_canvas, BOTTOM_W, BOTTOM_H, BOTTOM_TAKES_FRAME ? g_frame : NULL);
#else
	/* One frame of one size: a mirrored menu is cut to the canvas (a limit of this test-only output). */
	enum frontend_painted painted = frontend_paint(g_canvas, BOTTOM_W, BOTTOM_H, NULL);
#endif
	bool drawn = painted != FRONTEND_PAINTED_NOTHING;
	bool changed = false;
	if (painted == FRONTEND_PAINTED_CANVAS) {
		size_t rowBytes = (size_t) BOTTOM_W * sizeof(uint32_t);
		for (unsigned y = 0; y < BOTTOM_H; ++y) {
			const uint32_t* row = g_canvas + (size_t) y * BOTTOM_W;
			uint32_t* to = BOTTOM_PIXELS + (size_t) y * BOTTOM_STRIDE;
			if (memcmp(to, row, rowBytes) != 0) {
				memcpy(to, row, rowBytes);
				changed = true;
			}
		}
#if DUO_OUTPUT == DUO_OUTPUT_TWO_FRAME
		/* back from the frame: the canvas goes out, whether or not it is the one that went before the frame */
		changed = changed || g_frameSent;
		g_frameSent = false;
	} else if (painted == FRONTEND_PAINTED_FRAME) {
		changed = !g_frameSent || memcmp(g_frameOut, g_frame, sizeof(g_frame)) != 0;
		if (changed) {
			memcpy(g_frameOut, g_frame, sizeof(g_frame));
		}
		g_frameSent = true;
#endif
	}
	double took = now_ms() - from;
	++g_stats.paints;
	g_stats.paintMs += took;
	if (took > g_stats.paintMsMax) {
		g_stats.paintMsMax = took;
	}
	g_stats.drawn += drawn;
	g_stats.changed += changed;
	return changed;
}

/* The frontend told when the canvases are not what it was last told: a new size (retro_duo_set_screens) or a bottom
 * callback set or taken away, between two retro_run calls (the APK's second display coming or going). */
static void screens_check(void) {
	bool bottom = has_bottom();
	if (TOP_W == g_toldTopW && TOP_H == g_toldTopH && bottom == g_toldBottom &&
	    (!bottom || (BOTTOM_W == g_toldBottomW && BOTTOM_H == g_toldBottomH))) {
		return;
	}
	g_toldTopW = TOP_W;
	g_toldTopH = TOP_H;
	g_toldBottom = bottom;
	g_toldBottomW = BOTTOM_W;
	g_toldBottomH = BOTTOM_H;
	frontend_screens(g_toldTopW, g_toldTopH, bottom, g_toldBottomW, g_toldBottomH);
}

RETRO_API void retro_run(void) {
	double runFrom = now_ms();
	g_inputPoll();

	/* 1. The frontend hears of changed screens between frames (EmuThread: frontend.screensChanged). Without a bottom
	 * screen no frontend runs: the game is whole on the top and nothing is cut (spec 6.2, 6.6). */
	screens_check();
	bool bottom = has_bottom();

	/* 2. Between frames: what the frontend's controller settled on, applied: the mirror and the hold, then the split
	 * (TopScreenController.apply). */
	if (bottom) {
		frontend_before_frame();
	}

	/* 3. One mGBA frame into the stage buffer, then the top picture (plain, split, held or widened) and the band. */
	emu_run(read_keys());
	emu_compose();

	/* 4. The frontend reads this frame's memory: what the top should show from the next frame on, steadied over frames
	 * (TopScreenController.step; its keepTop copies the picture just composed). */
	if (bottom) {
		frontend_after_frame();
	}

	unsigned width = emu_video_width();
	unsigned height = emu_video_height();
	/* The widened battle picture is capped to the top canvas's width (spec 6.6): its middle columns are shown. */
	unsigned shown = width < TOP_W ? width : TOP_W;
	const uint32_t* top = emu_picture() + (width - shown) / 2;

#if DUO_OUTPUT == DUO_OUTPUT_STACKED
	/* 5. The bottom canvas, where it lies in the standard frame. */
	paint_bottom();

	/* 6. The top picture centred on the top canvas, above the bottom canvas, in the one frame. */
	if (width != g_stackedW || height != g_stackedH) {
		memset(g_out, 0, (size_t) TOP_H * OUT_W * sizeof(*g_out)); /* a picture of another size: black around it */
		g_stackedW = width;
		g_stackedH = height;
	}
	uint32_t* to = g_out + (size_t) ((TOP_H - height) / 2) * OUT_W + (OUT_W - shown) / 2;
	for (unsigned y = 0; y < height; ++y) {
		memcpy(to, top, (size_t) shown * sizeof(*to));
		top += width;
		to += OUT_W;
	}
	geometry_update(OUT_W, OUT_H);
	g_video(g_out, OUT_W, OUT_H, OUT_W * sizeof(*g_out));
#else
	if (bottom) {
		/* 5. The bottom canvas, painted by the frontend. */
		bool changed = paint_bottom();

		/* 6. The bottom frame, or NULL for the picture the frontend already has, before the top frame: the canvas, or
		 * while a mirrored menu goes out whole, the game's 240x160 frame. A frame of the other size than the last one is
		 * never NULL (changed says so). */
		bool send = changed || !g_bottomSent;
		if (g_frameSent) {
			g_bottomRefresh(send ? g_frameOut : NULL, FRONTEND_FRAME_W, FRONTEND_FRAME_H,
			                FRONTEND_FRAME_W * sizeof(*g_frameOut));
		} else {
			g_bottomRefresh(send ? g_bottom : NULL, BOTTOM_W, BOTTOM_H, BOTTOM_W * sizeof(*g_bottom));
		}
		g_bottomSent = true;
	}
	geometry_update(shown, height);
	g_video(top, shown, height, width * sizeof(*top));
#endif

	size_t pairs = emu_audio(g_audio);
	if (pairs) {
		g_audioBatch(g_audio, pairs);
	}

	double took = now_ms() - runFrom;
	++g_stats.runs;
	g_stats.runMs += took;
	if (took > g_stats.runMsMax) {
		g_stats.runMsMax = took;
	}
}

RETRO_API size_t retro_serialize_size(void) {
	return emu_state_size();
}

RETRO_API bool retro_serialize(void* data, size_t size) {
	return emu_state_save(data, size);
}

RETRO_API bool retro_unserialize(const void* data, size_t size) {
	return emu_state_load(data, size);
}

/* In-game save RAM exposed to the frontend (RETRO_MEMORY_SAVE_RAM); the frontend owns reading and writing .sav/.srm. */
RETRO_API void* retro_get_memory_data(unsigned id) {
	if (id == RETRO_MEMORY_SAVE_RAM) {
		return emu_save_data();
	}
	return NULL;
}

RETRO_API size_t retro_get_memory_size(unsigned id) {
	if (id == RETRO_MEMORY_SAVE_RAM) {
		return emu_save_size();
	}
	return 0;
}

RETRO_API void retro_cheat_reset(void) {
}

RETRO_API void retro_cheat_set(unsigned index, bool enabled, const char* code) {
	(void) index;
	(void) enabled;
	(void) code;
}

RETRO_API unsigned retro_get_region(void) {
	return RETRO_REGION_NTSC;
}

RETRO_API void retro_set_controller_port_device(unsigned port, unsigned device) {
	(void) port;
	(void) device;
}
