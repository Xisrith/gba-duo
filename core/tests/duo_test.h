/* duo_test.h: TEST ONLY. Not part of the frontend contract (that is include/duo.h and include/duo_screens.h).
 *
 * The entry through which duo-run makes the picture paths' calls (emu/emu.h: split, battle top, mirror, hold, keep)
 * by hand, for the tests of milestone 1: nothing inside the core asks for a split until the Gen III frontend exists
 * (milestones 2 and 3). It is compiled into a core only when its target sets DUO_TEST_DRIVER 1 (the two desktop
 * targets; never android). Once the frontend drives the split from inside retro_run, this entry goes away or stays
 * for tests alone. No frontend may call it. */
#ifndef DUO_TEST_H
#define DUO_TEST_H

enum duo_test_op {
	DUO_TEST_SET_SPLIT,      /* a: y, b: h (y 0 ends the split); returns the picture's height */
	DUO_TEST_SET_BATTLE_TOP, /* a: period, b: dx, c: dy */
	DUO_TEST_SET_MIRROR,     /* a: 0 off, else on */
	DUO_TEST_HOLD_TOP,       /* a: 0 off, else on */
	DUO_TEST_KEEP_TOP,
	DUO_TEST_SPLIT_ON,       /* returns 1 while a split is in effect, else 0 */
	DUO_TEST_VIDEO_WIDTH,    /* returns the picture's width */
	DUO_TEST_VIDEO_HEIGHT,   /* returns the picture's height */
};

/* Between two retro_run calls of a loaded game ("between frames", as the old app's emulation thread made the same
 * calls): makes the call op names. Returns what the call gives back, 0 when it gives nothing, -1 for an op it does
 * not know. */
int retro_duo_test(unsigned op, int a, int b, int c);

#endif
