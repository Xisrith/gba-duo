/* duo.h: two-screen extension for libretro. Shared verbatim by the core and the frontend. */
#ifndef DUO_H
#define DUO_H
#include <stddef.h>

/* The second screen's frame. Same pixel format as the standard video callback.
 * data == NULL: the picture has not changed since the last call (skip the work). */
typedef void (*retro_duo_refresh_t)(const void *data, unsigned width, unsigned height, size_t pitch);

/* Exported by a two-screen build of the core. Call once, after retro_init and before
 * retro_load_game. */
void retro_duo_set_bottom_refresh(retro_duo_refresh_t cb);

#endif
