/* Copyright (c) 2013-2015 Jeffrey Pfau
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

/* duoboy's libretro entry points. Started from mGBA 0.10.5's src/platform/libretro/libretro.c, with these changes:
 * no core options (the core never asks the frontend for a variable; every value is fixed in code or by the
 * target's compile definitions), GBA only, XRGB8888 only, the in-game save read and written by the core in the
 * frontend's save directory, and no cheats, rumble, sensors, camera, BIOS file or memory maps.
 *
 * retro_run is the per-frame flow of spec 6.5; its last step, how the two pictures leave the core, is chosen here
 * by the preprocessor (DUO_OUTPUT). */
#include <libretro.h>

#include "duo_target.h"
#include "emu.h"

#if DUO_OUTPUT == DUO_OUTPUT_TWO_FRAME
#include "duo.h"
#endif
#if DUO_SCREENS == DUO_SCREENS_RUNTIME
#include "duo_screens.h"
#endif
#if DUO_TEST_DRIVER
#include "duo_test.h"
#endif

#include <stdio.h>
#include <string.h>

#define SAVE_PATH_MAX 1024

/* ---- the two canvases, in game pixels ---- */

#if DUO_SCREENS == DUO_SCREENS_FIXED
#define TOP_W DUO_TOP_W
#define TOP_H DUO_TOP_H
#define BOTTOM_W DUO_BOTTOM_W
#define BOTTOM_H DUO_BOTTOM_H
#define BOTTOM_MAX_W DUO_BOTTOM_W
#define BOTTOM_MAX_H DUO_BOTTOM_H
#else
/* Until the frontend pushes them (retro_duo_set_screens): a top canvas of the game's frame and no bottom screen. The
 * top canvas's height is not kept: no picture is taller than the game's frame, which every top canvas holds. */
static unsigned g_topW = FRAME_W;
static unsigned g_bottomW;
static unsigned g_bottomH;
#define TOP_W g_topW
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
#endif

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
	(void) top_h;
	g_topW = top_w < FRAME_W ? FRAME_W : top_w;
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
	}
}
#endif

#if DUO_TEST_DRIVER
/* TEST ONLY (tests/duo_test.h): duo-run makes the picture paths' calls through this until the Gen III frontend makes
 * them from inside retro_run. Compiled in by the desktop targets alone. */
RETRO_API int retro_duo_test(unsigned op, int a, int b, int c) {
	switch (op) {
	case DUO_TEST_SET_SPLIT:
		return (int) emu_set_split(a, b);
	case DUO_TEST_SET_BATTLE_TOP:
		emu_set_battle_top(a, b, c);
		return 0;
	case DUO_TEST_SET_MIRROR:
		emu_set_mirror(a != 0);
		return 0;
	case DUO_TEST_HOLD_TOP:
		emu_hold_top(a != 0);
		return 0;
	case DUO_TEST_KEEP_TOP:
		emu_keep_top();
		return 0;
	case DUO_TEST_SPLIT_ON:
		return emu_split_on();
	case DUO_TEST_VIDEO_WIDTH:
		return (int) emu_video_width();
	case DUO_TEST_VIDEO_HEIGHT:
		return (int) emu_video_height();
	default:
		return -1;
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
	/* The core maps the ROM from its file, so the frontend holds no copy of it. */
	info->need_fullpath = true;
	info->block_extract = false;
}

RETRO_API void retro_get_system_av_info(struct retro_system_av_info* info) {
#if DUO_OUTPUT == DUO_OUTPUT_STACKED
	info->geometry.base_width = OUT_W;
	info->geometry.base_height = OUT_H;
	info->geometry.max_width = OUT_W;
	info->geometry.max_height = OUT_H;
	info->geometry.aspect_ratio = (float) OUT_W / (float) OUT_H;
#else
	/* The top picture changes size from frame to frame with no SET_GEOMETRY (duo.h's rule 2), up to the widest the
	 * target makes: a RUNTIME target's top canvas can grow after this call, so it counts as wide enough for any. */
	info->geometry.base_width = FRAME_W;
	info->geometry.base_height = FRAME_H;
#if DUO_SCREENS == DUO_SCREENS_FIXED
	info->geometry.max_width = EMU_PICTURE_W < TOP_W ? EMU_PICTURE_W : TOP_W;
#else
	info->geometry.max_width = EMU_PICTURE_W;
#endif
	info->geometry.max_height = EMU_PICTURE_H;
	info->geometry.aspect_ratio = (float) FRAME_W / (float) FRAME_H;
#endif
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

/* "<save directory>/<the ROM's file name without its extension>.sav" into out; false when it does not fit. */
static bool save_path(const char* directory, const char* romPath, char out[SAVE_PATH_MAX]) {
	const char* name = romPath;
	for (const char* at = romPath; *at; ++at) {
		if (*at == '/' || *at == '\\') {
			name = at + 1;
		}
	}
	const char* dot = strrchr(name, '.');
	int nameLength = dot ? (int) (dot - name) : (int) strlen(name);
	int length = snprintf(out, SAVE_PATH_MAX, "%s/%.*s.sav", directory, nameLength, name);
	return length > 0 && length < SAVE_PATH_MAX;
}

RETRO_API bool retro_load_game(const struct retro_game_info* game) {
	if (!game || !game->path) {
		return false;
	}
	enum retro_pixel_format format = RETRO_PIXEL_FORMAT_XRGB8888;
	if (!g_environment(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &format)) {
		log_emu(RETRO_LOG_ERROR, "the frontend does not take XRGB8888");
		return false;
	}

	char savePath[SAVE_PATH_MAX];
	const char* saveDirectory = NULL;
	bool saved = g_environment(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY, &saveDirectory) && saveDirectory && *saveDirectory;
	if (!saved) {
		log_emu(RETRO_LOG_WARN, "the frontend gives no save directory: the in-game save will not be kept");
	} else if (!save_path(saveDirectory, game->path, savePath)) {
		log_emu(RETRO_LOG_ERROR, "the save path is too long");
		return false;
	}
	if (!emu_load(game->path, saved ? savePath : NULL)) {
		log_emu(RETRO_LOG_ERROR, "cannot open the ROM or its save, or it is not a GBA ROM");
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
#else
	memset(g_bottom, 0, (size_t) BOTTOM_W * BOTTOM_H * sizeof(*g_bottom));
	g_bottomSent = false;
#endif
	return true;
}

RETRO_API bool retro_load_game_special(unsigned type, const struct retro_game_info* info, size_t count) {
	(void) type;
	(void) info;
	(void) count;
	return false;
}

RETRO_API void retro_unload_game(void) {
	emu_unload();
}

RETRO_API void retro_reset(void) {
	emu_reset();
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

/* Whether there is a bottom screen to cut the frame to: a canvas, and a way for its picture to leave the core. */
static bool has_bottom(void) {
#if DUO_OUTPUT == DUO_OUTPUT_STACKED
	return true;
#else
	return g_bottomRefresh && BOTTOM_W && BOTTOM_H;
#endif
}

/* PLACEHOLDER for milestone 1: the Gen III frontend's painters (milestone 3) take this one function's place.
 *
 * Paints the bottom canvas and returns whether any of its pixels changed. Until the real painters exist it shows
 * what core/emu cut for the bottom screen, unscaled and centred, the rest black: while split the band, while mirrored
 * the whole frame, else nothing. A canvas smaller than the band shows the band's middle. */
static bool paint_bottom(void) {
	unsigned rows;
	const uint32_t* band = emu_band(&rows);
	int x0 = ((int) BOTTOM_W - FRAME_W) / 2; /* where the band's first column and row fall on the canvas */
	int y0 = ((int) BOTTOM_H - (int) rows) / 2;
	int left = x0 < 0 ? 0 : x0; /* the canvas's columns [left, right) show the band */
	int right = x0 + FRAME_W < (int) BOTTOM_W ? x0 + FRAME_W : (int) BOTTOM_W;
	size_t rowBytes = (size_t) BOTTOM_W * sizeof(uint32_t);
	bool changed = false;
	uint32_t row[BOTTOM_MAX_W];
	for (unsigned y = 0; y < BOTTOM_H; ++y) {
		int from = (int) y - y0;
		memset(row, 0, rowBytes);
		if (band && from >= 0 && from < (int) rows) {
			memcpy(row + left, band + from * FRAME_W + (left - x0), (size_t) (right - left) * sizeof(uint32_t));
		}
		uint32_t* to = BOTTOM_PIXELS + (size_t) y * BOTTOM_STRIDE;
		if (memcmp(to, row, rowBytes) != 0) {
			memcpy(to, row, rowBytes);
			changed = true;
		}
	}
	return changed;
}

RETRO_API void retro_run(void) {
	g_inputPoll();

	/* 1. One mGBA frame into the stage buffer. */
	emu_run(read_keys());

	/* 2 and 3. The Gen III frontend reads the game's memory and asks core/emu for a split, a mirror or a hold
	 * (emu.h), steadied over frames. It does not exist before milestones 2 and 3: until then only the test entry
	 * above makes those calls, between two retro_run calls. */
	if (!has_bottom()) {
		/* Without a bottom screen the game is whole on the top and nothing is cut (spec 6.6), whatever was asked
		 * for. The hold and the mirror first: a split does not end under them. */
		emu_hold_top(false);
		emu_set_mirror(false);
		emu_set_split(0, 0);
	}

	/* 4. The top picture (plain, split, held or widened) and the band. */
	emu_compose();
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
	g_video(g_out, OUT_W, OUT_H, OUT_W * sizeof(*g_out));
#else
	if (has_bottom()) {
		/* 5. The bottom canvas. */
		bool changed = paint_bottom();

		/* 6. The bottom frame, or NULL for the picture the frontend already has, before the top frame. */
		g_bottomRefresh(changed || !g_bottomSent ? g_bottom : NULL, BOTTOM_W, BOTTOM_H, BOTTOM_W * sizeof(*g_bottom));
		g_bottomSent = true;
	}
	g_video(top, shown, height, width * sizeof(*top));
#endif

	size_t pairs = emu_audio(g_audio);
	if (pairs) {
		g_audioBatch(g_audio, pairs);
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

/* The core keeps the in-game save itself (retro_load_game), so there is no save memory for the frontend to write
 * a second copy from. */
RETRO_API void* retro_get_memory_data(unsigned id) {
	(void) id;
	return NULL;
}

RETRO_API size_t retro_get_memory_size(unsigned id) {
	(void) id;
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
