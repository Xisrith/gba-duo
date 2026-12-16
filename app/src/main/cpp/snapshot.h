// The Gen III frontend's snapshot channel (snapshot.c). The layout is mirrored in gen3/Snapshot.kt.

#ifndef GBADUO_SNAPSHOT_H
#define GBADUO_SNAPSHOT_H

#include <stdbool.h>
#include <stdint.h>

struct mCore;

#define SNAP_IWRAM_SIZE 0x8000u
#define SNAP_EWRAM_SIZE 0x40000u
#define SNAP_BAND_WIDTH 240u
#define SNAP_BAND_MAX_ROWS 160u
#define SNAP_VRAM_SIZE 0x18000u
#define SNAP_PALETTE_SIZE 0x400u
#define SNAP_OAM_SIZE 0x400u

#define SNAP_OFF_FRAME 0u       /* u64 */
#define SNAP_OFF_BAND_ROWS 8u   /* u32 */
#define SNAP_OFF_FLAGS 12u      /* u32, SNAP_FLAG_* */
#define SNAP_OFF_IWRAM 16u
#define SNAP_OFF_EWRAM (SNAP_OFF_IWRAM + SNAP_IWRAM_SIZE)
#define SNAP_OFF_BAND (SNAP_OFF_EWRAM + SNAP_EWRAM_SIZE)
#define SNAP_OFF_VRAM (SNAP_OFF_BAND + SNAP_BAND_WIDTH * SNAP_BAND_MAX_ROWS * 4u)
#define SNAP_OFF_PALETTE (SNAP_OFF_VRAM + SNAP_VRAM_SIZE)
#define SNAP_OFF_OAM (SNAP_OFF_PALETTE + SNAP_PALETTE_SIZE)
#define SNAP_BYTES (SNAP_OFF_OAM + SNAP_OAM_SIZE)

/* In the flags: the band is the whole frame (160 rows), a full-screen menu mirrored to the bottom screen. */
#define SNAP_FLAG_MIRROR 1u
/* In the flags: the top screen holds its picture (a menu is opening or closing): the bottom keeps what it shows. */
#define SNAP_FLAG_HOLD 2u

/** Whether the bottom screen's renderer wants a snapshot of each frame. */
bool gbaduo_snapshot_on(void);

/**
 * Emu thread, after each emulated frame: copies the game's RAM, video memory and the split band ([band], [bandRows]
 * rows of 240 RGBA pixels; NULL when not split) and [flags] (SNAP_FLAG_*) into the next free snapshot slot.
 */
void gbaduo_snapshot_publish(struct mCore* core, const uint32_t* band, unsigned bandRows, uint32_t flags);

#endif
