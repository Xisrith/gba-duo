// The GBA frame and the split's limits, shared by core.c's picture paths.
#ifndef GBADUO_FRAME_H
#define GBADUO_FRAME_H

/* The GBA's own frame. */
#define FRAME_W 240
#define FRAME_H 160

/* The smallest split setSplit accepts: the picture keeps at least SPLIT_MIN_Y rows, the band has at least
 * SPLIT_MIN_H. */
#define SPLIT_MIN_Y 64
#define SPLIT_MIN_H 8

#endif
