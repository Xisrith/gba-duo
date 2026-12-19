/* The mGBA wrapper: one GBA game loaded, run a frame at a time. Nothing outside core/emu includes mGBA. */
#ifndef DUO_EMU_H
#define DUO_EMU_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The game's frame, in game pixels. */
#define EMU_FRAME_W 240
#define EMU_FRAME_H 160

/* Samples a second of emu_audio. */
#define EMU_SAMPLE_RATE 32768
/* The most sample pairs one emu_audio call gives (a frame makes about 549). */
#define EMU_AUDIO_MAX 2048

/* Key bits of emu_run, in the GBA's own order. */
enum {
	EMU_KEY_A = 1 << 0,
	EMU_KEY_B = 1 << 1,
	EMU_KEY_SELECT = 1 << 2,
	EMU_KEY_START = 1 << 3,
	EMU_KEY_RIGHT = 1 << 4,
	EMU_KEY_LEFT = 1 << 5,
	EMU_KEY_UP = 1 << 6,
	EMU_KEY_DOWN = 1 << 7,
	EMU_KEY_R = 1 << 8,
	EMU_KEY_L = 1 << 9,
};

/* Where mGBA's warnings (level 2) and errors (level 3) go; its info and debug chatter is dropped. NULL: nowhere. */
typedef void (*emu_log_t)(int level, const char* message);
void emu_set_log(emu_log_t log);

/* Loads the GBA ROM at romPath (mapped from the file, not copied) and the in-game save at savePath (created when
 * missing; mGBA writes it back as the game saves). savePath NULL: the save lives in memory only and is lost.
 * False when either cannot be opened or the file is not a GBA ROM; nothing stays loaded then. */
bool emu_load(const char* romPath, const char* savePath);
void emu_unload(void);
void emu_reset(void);

/* Runs one frame with these keys held. The frame is then at emu_frame(). */
void emu_run(uint16_t keys);

/* The last frame: EMU_FRAME_W x EMU_FRAME_H pixels, EMU_FRAME_W to a row, in mGBA's order (0x00BBGGRR). */
const uint32_t* emu_frame(void);

/* Frames a second the game runs at. */
double emu_fps(void);

/* The samples the last frames made, interleaved left and right: writes at most EMU_AUDIO_MAX pairs to out and
 * returns how many. */
size_t emu_audio(int16_t* out);

/* Save states: the whole machine, the in-game save's bytes included (mGBA's own format). */
size_t emu_state_size(void);
bool emu_state_save(void* data, size_t size);
/* Restores the machine, with the in-game save as it was in the state. The save file keeps its bytes until the game
 * next saves; it then gets the state's save with that write in it. */
bool emu_state_load(const void* data, size_t size);

#endif
