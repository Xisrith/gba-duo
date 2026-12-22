/* The mGBA wrapper: one GBA game loaded, run a frame at a time (emu.c), and what the top screen shows of each frame
 * and what is cut from it for the bottom screen (picture.c). Nothing outside core/emu includes mGBA. */
#ifndef DUO_EMU_H
#define DUO_EMU_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "duo_target.h"
#include "frame.h"

/* The largest picture (emu_picture): the widened battle picture (battle_top.h) when the target has it, else the
 * game's frame. */
#if DUO_BATTLE_WIDE
#define EMU_PICTURE_W 284
#define EMU_PICTURE_H 192
#else
#define EMU_PICTURE_W FRAME_W
#define EMU_PICTURE_H FRAME_H
#endif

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

/* Loads the GBA ROM from romPath (mapped from the file, not copied) when available, or falls back to copying romData
 * (romSize bytes) into an anonymous mapping when no readable path is given. The in-game save lives in an anonymous
 * buffer exposed via emu_save_data() / emu_save_size() (RETRO_MEMORY_SAVE_RAM); the frontend owns save file I/O.
 * False when the ROM cannot be opened or is not a GBA ROM; nothing stays loaded then. */
bool emu_load(const char* romPath, const void* romData, size_t romSize);
void emu_unload(void);
void emu_reset(void);

/* The in-game save RAM buffer (RETRO_MEMORY_SAVE_RAM) and its current size in bytes. Valid from emu_load to
 * emu_unload; NULL / 0 when no game is loaded. */
void* emu_save_data(void);
size_t emu_save_size(void);

/* GBA bus memory descriptors for RETRO_ENVIRONMENT_SET_MEMORY_MAPS. */
#define EMU_MEMORY_MAP_COUNT 11
struct EmuMemoryRegion {
	void* ptr;
	size_t start;
	size_t len;
	size_t select;
	bool readonly;
};
size_t emu_memory_maps(struct EmuMemoryRegion out[EMU_MEMORY_MAP_COUNT]);

/* Runs one frame with these keys held, into the stage buffer (spec 6.5, step 1). The picture and the band are as
 * they were until emu_compose. */
void emu_run(uint16_t keys);

/* Frames a second the game runs at. */
double emu_fps(void);

/* The samples the last frames made, interleaved left and right: writes at most EMU_AUDIO_MAX pairs to out and
 * returns how many. */
size_t emu_audio(int16_t* out);

/* Save states: the whole machine, the in-game save's bytes included (mGBA's own format). Nothing of the picture
 * paths is in a state: a split, a mirror or a hold stays as it is across a load. */
size_t emu_state_size(void);
bool emu_state_save(void* data, size_t size);
/* Restores the machine, with the in-game save as it was in the state. The save file keeps its bytes until the game
 * next saves; it then gets the state's save with that write in it. */
bool emu_state_load(const void* data, size_t size);

/* ---- the picture paths (picture.c): the old app's NativeCore calls of the same names ----
 *
 * "Between frames" below: any time but inside emu_run and emu_compose. The Gen III frontend's TopScreenController
 * makes them from inside retro_run, through NativeTopScreenCore (libretro/frontend_run.c). */

/* After emu_run (spec 6.5, step 4): the frame in the stage buffer into the picture and the band. Split: the frame's
 * rows above the split (or the widened battle picture) into the picture, the band's rows into the band. Mirrored:
 * the whole frame into the band, the picture not touched. Held: the picture not touched (a split's band still goes
 * out). Else the whole frame into the picture. */
void emu_compose(void);

/* The picture, for the top screen: emu_video_width() x emu_video_height() pixels, emu_video_width() to a row,
 * XRGB8888. 240x160: the game's frame. 240 x y: a split's rows above y. 284x160: a split's widened battle picture.
 * The X byte is not for reading: it is what mGBA left there (its marks of the layer a pixel came from), as in the
 * old app. */
const uint32_t* emu_picture(void);
unsigned emu_video_width(void);
unsigned emu_video_height(void);

/* After emu_compose: the game's memory as the Gen III frontend reads it (gen3_mem.h), into mem: IWRAM, EWRAM, VRAM,
 * palette RAM and OAM where mGBA keeps them (live: they change as the next frame runs), the ROM (a read-only mapping
 * of the ROM file of its own, which stays where it is from emu_load to emu_unload: mGBA moves its own copy of the ROM
 * when a game writes to the cartridge, FireRed's AGBPrint at boot), the band with its rows (while split the rows cut
 * off the bottom of the frame, while mirrored the whole frame, in mGBA's order and opaque, as the old app's snapshot
 * held it; else NULL and 0), the snapshot's flags (1 mirrored, 2 held) and mGBA's frame counter. */
struct Gen3Mem;
void emu_memory(struct Gen3Mem* mem);

/* Between frames: split the picture: the top screen gets the frame's rows [0, y), the band [y, y + h) goes to the
 * bottom screen. y = 0 ends the split. Refused while mirrored or held, and when y is under SPLIT_MIN_Y, h under
 * SPLIT_MIN_H or the band reaches past the frame. Returns the picture's height now in effect (emu_split_on tells
 * whether it was refused). A Gen III battle's picture is widened when emu_set_battle_top asked for it: 284x160, the
 * scene with its background around it. */
unsigned emu_set_split(int y, int h);

/* Whether a split is in effect (emu_set_split's answer is the picture's height, which a refused split can share). */
bool emu_split_on(void);

/* Between frames: target height for extended top pictures (160 on 16:9, 180 on 4:3, 192 on 256x192).
 * Clamped to [FRAME_H, EMU_PICTURE_H]. Does nothing in a target built with DUO_BATTLE_WIDE 0. */
void emu_set_top_height(unsigned height);

/* Between frames: how the next split widens a Gen III battle's picture (battle_top.h): the background's stripes
 * repeat every period rows, the player's platform is the foe's moved by (dx, dy). period 0: not widened. Takes
 * effect when a split starts, and only on a frame with the battle background (mode 0, BG3CNT 0x5A0B). Does nothing
 * in a target built with DUO_BATTLE_WIDE 0. */
void emu_set_battle_top(int period, int dx, int dy);

/* How a Gen III release lays out its overworld in RAM, for widening the overworld top screen to 284x160
 * (overworld_top.h). Passed to emu_set_overworld_top (NULL disables). */
struct EmuOverworldTop {
	uint32_t gMain;
	uint32_t inBattleOffset;
	uint32_t overworldCb2;
	uint32_t backupMapLayout;
	uint32_t mapHeader;
	/** gSaveBlock1Ptr (FR / LG / Emerald); 0 where SaveBlock1 sits at the fixed address [saveBlock1] (R / S). */
	uint32_t saveBlock1Ptr;
	uint32_t saveBlock1;
	uint32_t objectEvents;
	uint32_t sprites;
	/** gSpriteCoordOffset's x and y (s16): one struct in FR / LG / Emerald, two variables in R / S. */
	uint32_t spriteCoordOffsetX;
	uint32_t spriteCoordOffsetY;
	uint16_t primaryMetatiles;
	bool isFrlg;
	uint32_t helpActive;
};

/* Between frames: enable or disable Gen III overworld top-screen widening (284x160). NULL disables. Does nothing
 * in a target built with DUO_BATTLE_WIDE 0. */
void emu_set_overworld_top(const struct EmuOverworldTop* config);

/* Between frames: widen a Gen III title screen or Main Menu to 284x160 (battle_top.h's TitleTopMode; 0 = off).
 * Takes effect immediately when not split, mirrored or held. Does nothing in a target built with DUO_BATTLE_WIDE 0. */
void emu_set_title_top(int mode);

/* Between frames: mirror on or off. While on, the whole frame goes to the band (for the bottom screen) and the
 * picture is not touched, so it stays frozen at its size. The split keeps its state and is refused while it is on. */
void emu_set_mirror(bool on);

/* Between frames: hold the picture: while on it is not touched (a split's band still goes out). Turning it on puts
 * back emu_keep_top's copy when it has the picture's size. */
void emu_hold_top(bool on);

/* Between frames, while not held or mirrored: keep a copy of the picture as it is now for emu_hold_top (one from
 * before a fade to black). */
void emu_keep_top(void);

/* Between frames, while not held or mirrored: record the current battle top picture into the idle loop ring buffer
 * while active (settled BattleMode_ACTION), for playback in a loop during emu_hold_top; reset once inactive. */
void emu_record_top(bool active);

#endif
