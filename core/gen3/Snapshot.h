/* Snapshot.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/Snapshot.kt.
 *
 * Step B put here what Gen3Battle's RAM reader needs (the layout up to the band, ramOffset) and Snapshot_get, the
 * C's ByteBuffer.get on a slot; step C (the popups: GameWindows reads VRAM, the palettes and OAM from the slot) the
 * rest of the object, in its order. */
#ifndef GEN3_SNAPSHOT_H
#define GEN3_SNAPSHOT_H

#include "gen3_mem.h"

#include <stdint.h>

/** The snapshot slot layout written by snapshot.c (keep in step with snapshot.h). */

#define Snapshot_OFF_FRAME 0
#define Snapshot_OFF_BAND_ROWS 8
#define Snapshot_OFF_FLAGS 12

/** In the flags: the band is the whole frame (160 rows), a full-screen menu mirrored to the bottom screen. */
#define Snapshot_FLAG_MIRROR 1

/** In the flags: the top screen holds its picture (a menu opening or closing): the bottom keeps what it shows. */
#define Snapshot_FLAG_HOLD 2

#define Snapshot_IWRAM_SIZE 0x8000
#define Snapshot_EWRAM_SIZE 0x40000
#define Snapshot_BAND_WIDTH 240
#define Snapshot_BAND_MAX_ROWS 160
#define Snapshot_VRAM_SIZE 0x18000
#define Snapshot_PALETTE_SIZE 0x400
#define Snapshot_OAM_SIZE 0x400

#define Snapshot_OFF_IWRAM 16
#define Snapshot_OFF_EWRAM (Snapshot_OFF_IWRAM + Snapshot_IWRAM_SIZE)
#define Snapshot_OFF_BAND (Snapshot_OFF_EWRAM + Snapshot_EWRAM_SIZE)
#define Snapshot_OFF_VRAM (Snapshot_OFF_BAND + Snapshot_BAND_WIDTH * Snapshot_BAND_MAX_ROWS * 4)
#define Snapshot_OFF_PALETTE (Snapshot_OFF_VRAM + Snapshot_VRAM_SIZE)
#define Snapshot_OFF_OAM (Snapshot_OFF_PALETTE + Snapshot_PALETTE_SIZE)
#define Snapshot_BYTES (Snapshot_OFF_OAM + Snapshot_OAM_SIZE)

/** The slot offset of a game RAM address (IWRAM 0x03000000.., EWRAM 0x02000000..), or -1 outside both. */
int32_t Snapshot_ramOffset(int64_t address);

/* C: there is no slot here, only the parts a struct Gen3Mem points at (the slot laid out as above in the tests, the
 * running game's memory in the core). The byte at slot offset `offset` of mem, as the Kotlin's ByteBuffer.get(offset)
 * on the slot (0..255): IWRAM, EWRAM, the band (GEN3_BAND_MAX_ROWS rows of room), VRAM, the palettes and OAM, so a
 * u16 or u32 read that starts in the last bytes of IWRAM goes on into EWRAM, and one at the end of EWRAM into the
 * band, as on the slot. 0 for the header (OFF_FRAME .. OFF_FLAGS: no reader takes it from here; mem has its values)
 * and for an offset outside the slot. */
int32_t Snapshot_get(const struct Gen3Mem* mem, int32_t offset);

#endif
