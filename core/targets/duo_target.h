/* The target's compile definitions (spec 6.2), checked. A target is a file in this folder (<name>.cmake); CMake turns
 * what it sets into the definitions below. Nothing here can change at run time. */
#ifndef DUO_TARGET_H
#define DUO_TARGET_H

/* DUO_OUTPUT: how the bottom picture leaves the core. */
#define DUO_OUTPUT_TWO_FRAME 1 /* through retro_duo_set_bottom_refresh's callback (include/duo.h) */
#define DUO_OUTPUT_STACKED 2   /* under the top picture, in the one standard frame */

/* DUO_SCREENS: where the two canvases' sizes come from. */
#define DUO_SCREENS_FIXED 1   /* DUO_TOP_W, DUO_TOP_H, DUO_BOTTOM_W, DUO_BOTTOM_H, in game pixels */
#define DUO_SCREENS_RUNTIME 2 /* the frontend's retro_duo_set_screens (include/duo_screens.h) */

#if !defined(DUO_OUTPUT) || (DUO_OUTPUT != DUO_OUTPUT_TWO_FRAME && DUO_OUTPUT != DUO_OUTPUT_STACKED)
#error "DUO_OUTPUT must be TWO_FRAME or STACKED"
#endif

#if !defined(DUO_SCREENS) || (DUO_SCREENS != DUO_SCREENS_FIXED && DUO_SCREENS != DUO_SCREENS_RUNTIME)
#error "DUO_SCREENS must be FIXED or RUNTIME"
#endif

#if !defined(DUO_BATTLE_WIDE) || (DUO_BATTLE_WIDE != 0 && DUO_BATTLE_WIDE != 1)
#error "DUO_BATTLE_WIDE must be 0 or 1"
#endif

#if DUO_SCREENS == DUO_SCREENS_FIXED
#if !defined(DUO_TOP_W) || !defined(DUO_TOP_H) || !defined(DUO_BOTTOM_W) || !defined(DUO_BOTTOM_H)
#error "a FIXED target sets DUO_TOP_W, DUO_TOP_H, DUO_BOTTOM_W and DUO_BOTTOM_H"
#endif
#if DUO_TOP_W < 240 || DUO_TOP_H < 160
#error "the top canvas must hold the game's 240x160 frame"
#endif
#elif DUO_OUTPUT == DUO_OUTPUT_STACKED
#error "a STACKED frame has one size: it needs FIXED screens"
#endif

#endif
