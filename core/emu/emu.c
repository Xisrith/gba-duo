/* The mGBA wrapper. The load order and the settings are the old app's (app/src/main/cpp/core.c): mGBA's own
 * defaults, no BIOS file, no config file. The audio pacing is mGBA's libretro port's. The picture paths of that file
 * (split, mirror, hold) are in picture.c. */
#include "emu.h"

#include "internal.h"

#if DUO_BATTLE_WIDE
#include "battle_top.h"
#include "overworld_top.h"
#endif

#include <mgba/core/blip_buf.h>
#include <mgba/core/config.h>
#include <mgba/core/core.h>
#include <mgba/core/log.h>
#include <mgba/core/serialize.h>
#include <mgba/gba/core.h>
#include <mgba/internal/gba/gba.h>
#include <mgba-util/vfs.h>

#include "gen3_mem.h"

#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* About the last 180 frames (3 seconds) weigh in the running count of samples a frame. */
#define SAMPLES_PER_FRAME_ALPHA (1.0f / 180.0f)

_Static_assert(sizeof(color_t) == sizeof(uint32_t), "mGBA draws 32-bit pixels");

static struct mCore* g_core;
uint32_t g_stage[FRAME_W * FRAME_H];
static float g_samplesPerFrame;

/* The ROM file mapped once more, read-only, for the Gen III frontend (emu_memory): mGBA unmaps its own mapping when a
 * game writes to the cartridge (FireRed's AGBPrint register at boot) and runs from a copy, which would leave the
 * frontend's pointers into the ROM (kept from the load on) pointing at nothing. */
static struct VFile* g_romFile;
static const uint8_t* g_rom;
static size_t g_romSize;

static emu_log_t g_log;
static struct mLogger g_logger;

static void log_mgba(struct mLogger* logger, int category, enum mLogLevel level, const char* format, va_list args) {
	(void) logger;
	if (!g_log) {
		return;
	}
	int to;
	switch (level) {
	case mLOG_FATAL:
	case mLOG_ERROR:
		to = 3;
		break;
	case mLOG_WARN:
		to = 2;
		break;
	default:
		return; /* info, debug, stub and game-error chatter: thousands of lines a second in some games */
	}
	char message[256];
	int at = snprintf(message, sizeof(message), "%s: ", mLogCategoryName(category));
	vsnprintf(message + at, sizeof(message) - (size_t) at, format, args);
	g_log(to, message);
}

void emu_set_log(emu_log_t log) {
	g_log = log;
	g_logger.log = log_mgba;
	mLogSetDefaultLogger(&g_logger);
}

bool emu_load(const char* romPath, const char* savePath) {
	if (g_core) {
		return false;
	}
	struct VFile* rom = VFileOpen(romPath, O_RDONLY);
	if (!rom) {
		return false;
	}
	/* Opened before the ROM is handed over, so a save that cannot be opened stops the load with nothing to undo. */
	struct VFile* save = NULL;
	if (savePath) {
		save = VFileOpen(savePath, O_RDWR | O_CREAT);
		if (!save) {
			rom->close(rom);
			return false;
		}
	}
	struct mCore* core = mCoreFindVF(rom);
	if (!core) {
		rom->close(rom);
		if (save) {
			save->close(save);
		}
		return false;
	}
	mCoreInitConfig(core, NULL);
	core->init(core);
	memset(g_stage, 0, sizeof(g_stage));
	core->setVideoBuffer(core, g_stage, FRAME_W);

	if (!core->loadROM(core, rom)) {
		/* mGBA drops a ROM it could not map without closing it. */
		rom->close(rom);
		if (save) {
			save->close(save);
		}
		mCoreConfigDeinit(&core->config);
		core->deinit(core);
		return false;
	}
	/* The frontend's own read-only view of the ROM (g_rom), as big as the part mGBA maps (at most the 32 MB the bus
	 * reaches). Not touched until the frontend reads it, so it costs no memory before. */
	g_romFile = VFileOpen(romPath, O_RDONLY);
	g_romSize = g_romFile ? (size_t) g_romFile->size(g_romFile) : 0;
	if (g_romSize > SIZE_CART0) {
		g_romSize = SIZE_CART0;
	}
	g_rom = g_romSize ? g_romFile->map(g_romFile, g_romSize, MAP_READ) : NULL;
	if (!g_rom) {
		if (g_romFile) {
			g_romFile->close(g_romFile);
			g_romFile = NULL;
		}
		if (save) {
			save->close(save);
		}
		mCoreConfigDeinit(&core->config);
		core->deinit(core); /* closes the ROM */
		return false;
	}
	if (save) {
		core->loadSave(core, save);
	}
	core->reset(core);

	/* A GBA frame makes a steady number of samples, so emu_audio takes them once a frame. mGBA's own buffer gets
	 * twice a frame's worth, for the frames that make a few more. */
	g_samplesPerFrame = (float) EMU_SAMPLE_RATE * (float) core->frameCycles(core) / (float) core->frequency(core);
	core->setAudioBufferSize(core, (size_t) g_samplesPerFrame * 2);
	blip_set_rates(core->getAudioChannel(core, 0), core->frequency(core), EMU_SAMPLE_RATE);
	blip_set_rates(core->getAudioChannel(core, 1), core->frequency(core), EMU_SAMPLE_RATE);

	g_core = core;
#if DUO_BATTLE_WIDE
	battle_top_attach(core);
	overworld_top_attach(core);
#endif
	picture_reset();
	return true;
}

void emu_unload(void) {
	if (!g_core) {
		return;
	}
#if DUO_BATTLE_WIDE
	overworld_top_detach();
	battle_top_detach();
#endif
	mCoreConfigDeinit(&g_core->config);
	g_core->deinit(g_core); /* closes the ROM and the save */
	g_core = NULL;
	g_romFile->unmap(g_romFile, (void*) g_rom, g_romSize);
	g_romFile->close(g_romFile);
	g_romFile = NULL;
	g_rom = NULL;
	g_romSize = 0;
	picture_reset();
}

void emu_memory(struct Gen3Mem* mem) {
	struct GBA* gba = g_core->board;
	mem->iwram = (const uint8_t*) gba->memory.iwram;
	mem->ewram = (const uint8_t*) gba->memory.wram;
	mem->vram = (const uint8_t*) gba->video.vram;
	mem->palette = (const uint8_t*) gba->video.palette;
	mem->oam = (const uint8_t*) gba->video.oam.raw;
	mem->rom = g_rom;
	mem->romSize = g_romSize;
	const uint32_t* band;
	unsigned rows;
	picture_band(&band, &rows, &mem->flags);
	mem->band = (const uint8_t*) band;
	mem->bandRows = rows;
	mem->frame = (uint64_t) g_core->frameCounter(g_core);
}

void emu_reset(void) {
	g_core->reset(g_core);
}

void emu_run(uint16_t keys) {
	g_core->setKeys(g_core, keys);
	g_core->runFrame(g_core);
}

double emu_fps(void) {
	return (double) g_core->frequency(g_core) / (double) g_core->frameCycles(g_core);
}

size_t emu_audio(int16_t* out) {
	blip_t* left = g_core->getAudioChannel(g_core, 0);
	blip_t* right = g_core->getAudioChannel(g_core, 1);
	int available = blip_samples_avail(left);
	if (available <= 0) {
		return 0;
	}
	/* Not a true average: a leaky sum, which needs no window of past frames. */
	g_samplesPerFrame = SAMPLES_PER_FRAME_ALPHA * (float) available + (1.0f - SAMPLES_PER_FRAME_ALPHA) * g_samplesPerFrame;
	int take = (int) g_samplesPerFrame;
	if (take > EMU_AUDIO_MAX) {
		take = EMU_AUDIO_MAX;
	}
	int produced = blip_read_samples(left, out, take, true);
	blip_read_samples(right, out + 1, take, true);
	return produced > 0 ? (size_t) produced : 0;
}

/* mGBA writes a state through a file; this one lives in memory. */
static struct VFile* state_to_memory(void) {
	struct VFile* vf = VFileMemChunk(NULL, 0);
	if (vf && !mCoreSaveStateNamed(g_core, vf, SAVESTATE_SAVEDATA | SAVESTATE_RTC)) {
		vf->close(vf);
		vf = NULL;
	}
	return vf;
}

size_t emu_state_size(void) {
	struct VFile* vf = state_to_memory();
	if (!vf) {
		return 0;
	}
	size_t size = (size_t) vf->size(vf);
	vf->close(vf);
	return size;
}

bool emu_state_save(void* data, size_t size) {
	struct VFile* vf = state_to_memory();
	if (!vf) {
		return false;
	}
	size_t stateSize = (size_t) vf->size(vf);
	bool fits = size >= stateSize;
	if (fits) {
		vf->seek(vf, 0, SEEK_SET);
		vf->read(vf, data, stateSize);
	}
	vf->close(vf);
	return fits;
}

bool emu_state_load(const void* data, size_t size) {
	struct VFile* vf = VFileFromConstMemory(data, size);
	if (!vf) {
		return false;
	}
	/* Without SAVESTATE_SAVEDATA the state's copy of the in-game save takes the file's place in memory only: the
	 * game sees the save as it was in the state, and the file gets those bytes when the game next saves. */
	bool ok = mCoreLoadStateNamed(g_core, vf, SAVESTATE_RTC);
	vf->close(vf);
#if DUO_BATTLE_WIDE
	if (ok) {
		battle_top_restart(); /* maybe another battle, on another terrain */
	}
#endif
	return ok;
}
