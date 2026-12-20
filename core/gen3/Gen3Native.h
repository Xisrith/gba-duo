/* Gen3Native.h: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3Native.kt.
 *
 * C: the Kotlin object is the snapshot channel's three calls on app/src/main/cpp/snapshot.c, which copied the game's
 * memory into one of three slots after each frame for the bottom screen's render thread. The core paints the bottom
 * screen on the emulation thread, after the frame and from the game's memory itself (docs/rewrite-spec.md 6.4), so
 * there is no copy and no slot: a snapshot is the running game's struct Gen3Mem, "published" when the frame has run
 * while the channel is on, and "acquired" once. What the Kotlin read from a slot's header (band rows, flags, frame) is
 * in the struct Gen3Mem. romBytes is gen3_rom_bytes (gen3_mem.h). A Kotlin object is one instance: file statics. */
#ifndef GEN3_NATIVE_H
#define GEN3_NATIVE_H

#include "gen3_mem.h"

#include <stdbool.h>

/** Emu thread: copy a snapshot after each frame from now on (or stop). */
void Gen3Native_snapshotEnable(bool on);

/* snapshotBuffer(index): not needed (C: a slot is the struct Gen3Mem itself, which snapshotAcquire gives). */

/** Render thread only: the slot with the newest snapshot, or -1 when none arrived since the last call.
 * C: the memory, or NULL when no frame has run with the channel on since the last call. */
const struct Gen3Mem* Gen3Native_snapshotAcquire(void);

/* C only: snapshot.c's gbaduo_snapshot_publish, which the old app's runFrame called after each frame: while the channel
 * is on, mem (the game's memory after this frame, filled by core/emu) is the newest snapshot. mem stays the caller's
 * while the game is loaded. */
void Gen3Native_snapshotPublish(const struct Gen3Mem* mem);

#endif
