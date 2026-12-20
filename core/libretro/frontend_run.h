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

/* What frontend_paint drew. */
enum frontend_painted {
	FRONTEND_PAINTED_NOTHING, /* nothing (what was drawn last stays), or there is no painter (black) */
	FRONTEND_PAINTED_CANVAS,  /* the canvas, whole */
	FRONTEND_PAINTED_FRAME,   /* the frame: a mirrored full-screen menu, the game's whole frame for the frontend to scale */
};

/* The size of frontend_paint's frame: the game's. */
#define FRONTEND_FRAME_W 240
#define FRONTEND_FRAME_H 160

/* After frontend_after_frame, while there is a bottom screen: the painter's frame on canvas (width x height pixels,
 * 0xAARRGGBB, width to a row; the bottom canvas in game pixels; every draw covers it whole), or, given frame (room for
 * FRONTEND_FRAME_W x FRONTEND_FRAME_H pixels) and a mirrored menu shown, the game's frame into frame instead (the
 * decision on mirrored menus: the frontend scales it to fit, as the old app did). frame NULL: a mirrored menu is drawn
 * on the canvas too, centred at one canvas pixel a game pixel (cut to the canvas when it is smaller). */
enum frontend_painted frontend_paint(uint32_t* canvas, unsigned width, unsigned height, uint32_t* frame);

#endif
