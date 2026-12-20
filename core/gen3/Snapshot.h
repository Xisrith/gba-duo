/* Snapshot.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/Snapshot.kt.
 *
 * Step B has only what Gen3Battle's RAM reader needs: the layout up to the band and ramOffset, and Snapshot_get, the
 * C's ByteBuffer.get on a slot. The rest of the object (OFF_FRAME, OFF_BAND_ROWS, OFF_FLAGS, FLAG_MIRROR, FLAG_HOLD,
 * BAND_WIDTH, BAND_MAX_ROWS, VRAM_SIZE, PALETTE_SIZE, OAM_SIZE, OFF_VRAM, OFF_PALETTE, OFF_OAM, BYTES) comes with the
 * step that needs it, in its order. */
#ifndef GEN3_SNAPSHOT_H
#define GEN3_SNAPSHOT_H

#include "gen3_mem.h"

#include <stdint.h>

/** The snapshot slot layout written by snapshot.c (keep in step with snapshot.h). */

#define Snapshot_IWRAM_SIZE 0x8000
#define Snapshot_EWRAM_SIZE 0x40000

#define Snapshot_OFF_IWRAM 16
#define Snapshot_OFF_EWRAM (Snapshot_OFF_IWRAM + Snapshot_IWRAM_SIZE)
#define Snapshot_OFF_BAND (Snapshot_OFF_EWRAM + Snapshot_EWRAM_SIZE)

/** The slot offset of a game RAM address (IWRAM 0x03000000.., EWRAM 0x02000000..), or -1 outside both. */
int32_t Snapshot_ramOffset(int64_t address);

/* C: there is no slot here, only the parts a struct Gen3Mem points at (the slot laid out as above in the tests, the
 * running game's memory in the core). The byte at slot offset `offset` of mem, as the Kotlin's ByteBuffer.get(offset)
 * on the slot: IWRAM, EWRAM, then the band (GEN3_BAND_MAX_ROWS rows of room), so a u16 or u32 read that starts in
 * the last bytes of IWRAM goes on into EWRAM, and one at the end of EWRAM into the band, as on the slot. 0 for an
 * offset outside those (a read from ramOffset never starts there). */
int32_t Snapshot_get(const struct Gen3Mem* mem, int32_t offset);

#endif
