/* duo_screens.h: the one run-time call of a core built with DUO_SCREENS=RUNTIME (the android target). */
#ifndef DUO_SCREENS_H
#define DUO_SCREENS_H

/* The two canvases, in game pixels. Call after retro_init, and again whenever a size changes: a setter, never
 * asked for by the core. bottom_w and bottom_h 0: no bottom screen, the game goes whole on the top. */
void retro_duo_set_screens(unsigned top_w, unsigned top_h, unsigned bottom_w, unsigned bottom_h);

#endif
