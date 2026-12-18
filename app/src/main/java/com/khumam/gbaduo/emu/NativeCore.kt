package com.khumam.gbaduo.emu

import java.nio.ByteBuffer

/**
 * Thin JNI wrapper around the native mGBA core (GBA, GB and GBC; the platform is
 * detected from the ROM). One loaded ROM at a time (process-global).
 */
object NativeCore {
    init {
        System.loadLibrary("gbaduo")
    }

    external fun selfTest(): Boolean

    /** Loads [rom] bytes and attaches/creates SRAM at [savePath]. False on failure (bad ROM). */
    external fun load(rom: ByteArray, savePath: String): Boolean

    /** Runs one frame with the given key bitmask (see [GbaKeys]; GB/GBC ignore L and R). */
    external fun runFrame(keys: Int)

    /** On the emulation thread, after loading a ROM and before the first frame. */
    external fun addCheatSet(lines: Array<String>): Boolean

    /** On the emulation thread. Removes active sets and rejects new ones until the core unloads. */
    external fun blockCheats()

    /** Direct RGBA8888 buffer, [videoWidth] x [videoHeight], valid until the next [unload]. */
    external fun videoBuffer(): ByteBuffer?

    /** Video output size of the loaded game: 240x160 for GBA, 160x144 for GB/GBC. 0 if no core loaded. */
    external fun videoWidth(): Int

    /**
     * Split (GBA only), between frames: the picture becomes the frame's rows [0, [y]) and rows [[y], [y] + [h]) go to
     * the snapshot channel each frame. [y] = 0 ends it. Refused while mirrored or held. Returns the picture's height now
     * in effect ([splitOn] tells whether it was refused); call `GameView.setVideoSize` afterwards. A Gen III battle's
     * picture is widened when [setBattleTop] asked for it: 284x160, the scene with its background around it.
     */
    external fun setSplit(y: Int, h: Int): Int

    /** Whether a split is in effect. */
    external fun splitOn(): Boolean

    /**
     * Between frames: how the next split widens a Gen III battle's picture (battle_top.h): the background's stripes
     * repeat every [period] rows, the player's platform is the foe's moved by ([dx], [dy]). [period] 0: not widened.
     * Takes effect when a split starts, and only on a frame with the battle background (mode 0, BG3CNT 0x5A0B).
     */
    external fun setBattleTop(period: Int, dx: Int, dy: Int)

    /**
     * Mirror (GBA only), between frames: while on, the whole frame goes to the snapshot channel (for the other screen)
     * and the picture is not touched, so it stays frozen at its size. The split keeps its state and is refused while it
     * is on.
     */
    external fun setMirror(on: Boolean)

    /** Between frames: hold the picture (not touched; a split band still goes out). Turning it on puts back [keepTop]'s copy. */
    external fun holdTop(on: Boolean)

    /** Between frames, while not held: keep a copy of the picture for [holdTop] (one from before a fade to black). */
    external fun keepTop()
    external fun videoHeight(): Int

    /** Fills [out] (interleaved stereo s16) with as many frames as available; returns frame count. */
    external fun audio(out: ShortArray): Int

    /** Between frames: the rate [audio] delivers samples at (the speaker's rate, nudged by AudioOut's rate control). */
    external fun setAudioRate(rate: Double)

    external fun saveState(path: String): Boolean
    external fun loadState(path: String): Boolean

    /**
     * On the emulation thread, after [load]: keeps the last [frames] states for rewinding ([rewindPush] /
     * [rewindStep]); 0 turns it off and frees the buffer. Any earlier history is dropped.
     */
    external fun setRewind(frames: Int)

    /** Before running a frame: remembers the state it starts from. No-op while rewind is off. */
    external fun rewindPush()

    /**
     * Before running a frame, instead of [rewindPush]: goes back to the state the previous frame started from, so
     * running the frame shows the one before. False when there is no history left (or rewind is off).
     */
    external fun rewindStep(): Boolean
    external fun gameCode(): String
    external fun crc32(): Long

    /** Raw bus reads, any GBA address (including ROM 0x08000000+). 0 if no core loaded. */
    external fun rawRead8(address: Long): Int
    external fun rawRead16(address: Long): Int
    external fun rawRead32(address: Long): Long

    /** Frames run so far on the current core. 0 if no core loaded. */
    external fun frameCounter(): Long

    external fun unload()
}

/** GBA key bitmask values (bit index matches mGBA's GBA_KEY_* enum). */
object GbaKeys {
    const val A = 1 shl 0
    const val B = 1 shl 1
    const val SELECT = 1 shl 2
    const val START = 1 shl 3
    const val RIGHT = 1 shl 4
    const val LEFT = 1 shl 5
    const val UP = 1 shl 6
    const val DOWN = 1 shl 7
    const val R = 1 shl 8
    const val L = 1 shl 9
}
