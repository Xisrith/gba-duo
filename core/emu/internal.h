/* What the files of core/emu share with each other and with nothing else. */
#ifndef DUO_EMU_INTERNAL_H
#define DUO_EMU_INTERNAL_H

#include <stdint.h>

#include "frame.h"

/* mGBA draws every frame here (spec 6.5, step 1): FRAME_W x FRAME_H pixels, FRAME_W to a row, in mGBA's order
 * (0x00BBGGRR). In the old app it drew here only while split, mirrored or held, and else straight into the picture. */
extern uint32_t g_stage[FRAME_W * FRAME_H];

/* A game was loaded or unloaded: no split, no battle top, no mirror, no hold, nothing kept; the picture is the game's
 * frame's size, black. */
void picture_reset(void);

/* Drops any recorded battle idle loop frames (e.g. on reset or state load). */
void picture_reset_loop(void);

/* After emu_compose: the band the frontend reads (mGBA's order, opaque; NULL when nothing is cut), its rows, and the
 * snapshot flags of gen3_mem.h (1 mirrored, 2 held). */
void picture_band(const uint32_t** band, unsigned* rows, uint32_t* flags);

#endif
