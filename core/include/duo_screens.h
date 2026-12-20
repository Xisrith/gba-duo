/* duo_screens.h: the one run-time call of a core built with DUO_SCREENS=RUNTIME (the android target). */
#ifndef DUO_SCREENS_H
#define DUO_SCREENS_H

/* The two canvases, in game pixels. Call after retro_init, and again whenever a size changes, between two retro_run
 * calls: a setter, never asked for by the core. Until the first call there is no bottom screen.
 *
 * Top: the standard video frame is never wider than top_w (the widened battle picture shows its middle top_w
 * columns) and never taller than the game's 160 rows; the frontend centres it. A top canvas under 240x160 is taken
 * as 240x160.
 *
 * Bottom: every frame of retro_duo_set_bottom_refresh's callback is exactly bottom_w x bottom_h, and the first one
 * after a change of size is never NULL. bottom_w or bottom_h 0: no bottom screen; the game goes whole on the top,
 * nothing is cut from it and the callback is not called. The same holds while no callback is set. A bottom canvas
 * over 512x384 is taken as 512x384. */
void retro_duo_set_screens(unsigned top_w, unsigned top_h, unsigned bottom_w, unsigned bottom_h);

#endif
