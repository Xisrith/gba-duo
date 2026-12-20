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

#endif
