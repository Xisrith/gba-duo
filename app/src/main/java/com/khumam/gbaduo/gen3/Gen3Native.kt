package com.khumam.gbaduo.gen3

import java.nio.ByteBuffer

/** The snapshot channel (snapshot.c): the game's work RAM, copied after each frame, for the bottom screen's renderer. */
object Gen3Native {
    init {
        System.loadLibrary("gbaduo")
    }

    /** Emu thread: copy a snapshot after each frame from now on (or stop). */
    @JvmStatic external fun snapshotEnable(on: Boolean)

    /** Slot [index] (0..2): 16-byte header (u64 frame), IWRAM 32 KB, EWRAM 256 KB. Valid for the app's lifetime. */
    @JvmStatic external fun snapshotBuffer(index: Int): ByteBuffer?

    /** Render thread only: the slot with the newest snapshot, or -1 when none arrived since the last call. */
    @JvmStatic external fun snapshotAcquire(): Int

    /** [length] bytes of the loaded ROM from bus [address]; null out of range. For loading the frontend's art. */
    @JvmStatic external fun romBytes(address: Long, length: Int): ByteArray?
}
