/* The Gen III Pokémon overworld on the top screen, widened to 284x160 (+22px left and +22px right of the 240x160 GBA
 * frame) read-only from gBackupMapLayout, gMapHeader's primary/secondary tilesets, live VRAM tiles, live palette RAM,
 * per-scanline PPU registers (DISPCNT, BG*CNT/HOFS/VOFS, WIN*, BLD*), and active gObjectEvents / gSprites in the side
 * margins. Display only: game memory is never written. */
#ifndef DUO_OVERWORLD_TOP_H
#define DUO_OVERWORLD_TOP_H

#include <stdbool.h>
#include <stdint.h>

#include <mgba/core/interface.h>

#include "emu.h"

struct mCore;

#define OVERWORLD_TOP_W 284
#define OVERWORLD_TOP_H 192
#define OVERWORLD_TOP_LEFT 22

/* Starts following [core]'s scanlines (a GBA core; others are ignored) to capture per-line PPU registers. */
void overworld_top_attach(struct mCore* core);
void overworld_top_detach(void);

/* Sets the Gen III release's overworld RAM layout, or NULL to disable overworld widening. */
void overworld_top_set_config(const struct EmuOverworldTop* config);

/* Clears temporal origin and double-buffered sprite history (on reset or state load). */
void overworld_top_restart(void);

/* Whether the last frame is a Gen III overworld frame ready to be widened to 284x160. */
bool overworld_top_ready(void);

/* Composes the extended 284 x outH (outH in 160..OVERWORLD_TOP_H) overworld picture into [out] (in mGBA's pixel order,
 * 0x00BBGGRR): [frame] (240x160, [stride] pixels a row) sits centred horizontally and vertically, with left/right and
 * top/bottom margins rendered from the map layout, tilesets, live VRAM/palettes, and off-screen NPC sprites. */
void overworld_top_compose(const color_t* frame, unsigned stride, color_t* out, unsigned outH);

#endif
