/* Copyright (c) 2013-2015 Jeffrey Pfau
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

/* duoboy's libretro entry points. Started from mGBA 0.10.5's src/platform/libretro/libretro.c, with these changes:
 * no core options (the core never asks the frontend for a variable; every value is fixed in code or by the
 * target's compile definitions), GBA only, XRGB8888 only, the in-game save read and written by the core in the
 * frontend's save directory, and no cheats, rumble, sensors, camera, BIOS file or memory maps. */
#include <libretro.h>

#include "duo_target.h"
#include "emu.h"

#if DUO_OUTPUT == DUO_OUTPUT_TWO_FRAME
#include "duo.h"
#endif
#if DUO_SCREENS == DUO_SCREENS_RUNTIME
#include "duo_screens.h"
#endif

#include <stdio.h>
#include <string.h>

#define SAVE_PATH_MAX 1024

/* The standard frame. STACKED: the top canvas above the bottom canvas, each centred in the wider of the two.
 * TWO_FRAME: the top picture alone, which the frontend centres on its top canvas. */
#if DUO_OUTPUT == DUO_OUTPUT_STACKED
#define OUT_W (DUO_TOP_W > DUO_BOTTOM_W ? DUO_TOP_W : DUO_BOTTOM_W)
#define OUT_H (DUO_TOP_H + DUO_BOTTOM_H)
#define GAME_X ((OUT_W - EMU_FRAME_W) / 2)
#define GAME_Y ((DUO_TOP_H - EMU_FRAME_H) / 2)
#else
#define OUT_W EMU_FRAME_W
#define OUT_H EMU_FRAME_H
#define GAME_X 0
#define GAME_Y 0
#endif

static retro_environment_t g_environment;
static retro_video_refresh_t g_video;
static retro_audio_sample_batch_t g_audioBatch;
static retro_input_poll_t g_inputPoll;
static retro_input_state_t g_input;
static retro_log_printf_t g_log;

static bool g_bitmasks;
static uint32_t g_out[OUT_W * OUT_H]; /* XRGB8888; what the game does not cover stays black */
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
/* Milestone 0 keeps the callback and never calls it: there is no bottom picture yet. */
static retro_duo_refresh_t g_bottomRefresh;

RETRO_API void retro_duo_set_bottom_refresh(retro_duo_refresh_t cb) {
	g_bottomRefresh = cb;
}
#endif

#if DUO_SCREENS == DUO_SCREENS_RUNTIME
/* Milestone 0 keeps the sizes and does nothing with them: the top picture is the game's frame, whole. */
static unsigned g_screens[4];

RETRO_API void retro_duo_set_screens(unsigned top_w, unsigned top_h, unsigned bottom_w, unsigned bottom_h) {
	g_screens[0] = top_w;
	g_screens[1] = top_h;
	g_screens[2] = bottom_w;
	g_screens[3] = bottom_h;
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
	info->geometry.base_width = OUT_W;
	info->geometry.base_height = OUT_H;
	info->geometry.max_width = OUT_W;
	info->geometry.max_height = OUT_H;
	info->geometry.aspect_ratio = (float) OUT_W / (float) OUT_H;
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

	memset(g_out, 0, sizeof(g_out));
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

/* The game's frame into the standard frame, from mGBA's 0x00BBGGRR to XRGB8888. */
static void compose_top(void) {
	const uint32_t* from = emu_frame();
	uint32_t* to = g_out + GAME_Y * OUT_W + GAME_X;
	for (unsigned y = 0; y < EMU_FRAME_H; ++y) {
		for (unsigned x = 0; x < EMU_FRAME_W; ++x) {
			uint32_t pixel = from[x];
			to[x] = (pixel & 0x0000FF00) | ((pixel & 0x000000FF) << 16) | ((pixel & 0x00FF0000) >> 16);
		}
		from += EMU_FRAME_W;
		to += OUT_W;
	}
}

RETRO_API void retro_run(void) {
	g_inputPoll();
	emu_run(read_keys());
	compose_top();
	g_video(g_out, OUT_W, OUT_H, OUT_W * sizeof(*g_out));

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
