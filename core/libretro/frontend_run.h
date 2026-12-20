/* frontend_run.h: the seam between retro_run and the Gen III frontend (core/gen3): what the old app's EmuThread did with the
 * frontend and the top screen's controller each loop, and the bottom screen's painter that its BottomSurface ran. It
 * includes no libretro or mGBA header, and core/gen3 includes neither: the frontend reads the game through the struct
 * Gen3Mem core/emu fills, and asks for the split, the mirror and the hold through emu.h. */
#ifndef DUO_FRONTEND_RUN_H
#define DUO_FRONTEND_RUN_H

#include <stdbool.h>
#include <stdint.h>

/* After emu_load, before the first frame (retro_load_game): the game's release from its header (Gen3Game.detect), its
 * frontend (Frontends.forGame) started, with the two canvases in game pixels (bottom: whether there is a bottom
 * screen, then bottomW x bottomH). Everything the frontend will need is allocated here. */
void frontend_load(unsigned topW, unsigned topH, bool bottom, unsigned bottomW, unsigned bottomH);

/* Before emu_unload: the frontend stopped, what it allocated freed. */
void frontend_unload(void);

/* Between two frames, when the canvases are not the ones the frontend was last told (the frontend's sizes changed, its
 * bottom callback came or went): the frontend's screensChanged, and for a bottom screen a new painter for it, as the
 * old app opened a new bottom screen for each change. Without a bottom screen nothing runs from here on (no request is
 * applied, nothing painted) and the game is whole on the top at once: no split, mirror or hold, the controller as
 * new. */
void frontend_screens(unsigned topW, unsigned topH, bool bottom, unsigned bottomW, unsigned bottomH);

/* Before the frame is run, while there is a bottom screen: what the controller settled on, applied to core/emu
 * (TopScreenController.apply). */
void frontend_before_frame(void);

/* After the frame is run and composed, while there is a bottom screen: the game's memory of this frame given to the
 * frontend (the snapshot), and what the top should show from the next frame on stepped into the controller
 * (topScreen.step(frontend.afterFrames())), whose keepTop copies the picture composed this frame. */
void frontend_after_frame(void);

/* After frontend_after_frame, while there is a bottom screen: the painter's frame on canvas (width x height pixels,
 * 0xAARRGGBB, width to a row; the bottom canvas in game pixels). True when it drew (every draw covers the whole
 * canvas); false when it drew nothing (the canvas is as it was) or there is no painter (black). */
bool frontend_paint(uint32_t* canvas, unsigned width, unsigned height);

#endif
