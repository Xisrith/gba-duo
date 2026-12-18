#include <jni.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <android/log.h>

#include <mgba/core/config.h>
#include <mgba/core/cheats.h>
#include <mgba/core/core.h>
#include <mgba/core/rewind.h>
#include <mgba/core/blip_buf.h>
#include <mgba/core/serialize.h>
#include <mgba/gba/core.h>
#include <mgba-util/vfs.h>

#include "battle_top.h"
#include "frame.h"
#include "snapshot.h"

#define LOG_TAG "GBADuoCore"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

#define AUDIO_SAMPLE_RATE 32768

struct GbaDuoState {
    struct mCore* core;
    struct mCheatDevice* cheatDevice;
    bool cheatsBlocked;
    color_t* videoBuffer;
    size_t videoBufferBytes;
    unsigned videoWidth;
    unsigned videoHeight;
    void* romBuffer;
    size_t romSize;
    /* Rewind (see setRewind): a state before each frame, kept as diffs on mGBA's own diffing thread. */
    struct mCoreRewindContext rewind;
    bool rewindOn;
    /* Split (GBA only, see setSplit): the picture is the frame's rows [0, splitY); rows [splitY, splitY + splitH) go to
     * g_splitBand for the other screen. 0 = off. */
    unsigned splitY;
    unsigned splitH;
    /* Battle top (GBA only, see setBattleTop): how the next Gen III battle split widens its picture (period 0 = not);
     * battleTop: the split in effect is widened (BATTLE_TOP_W x BATTLE_TOP_H, see battle_top.h). */
    struct BattleTopLook battleLook;
    bool battleTop;
    uint64_t battleTopNanos;  /* time spent widening, for the log */
    unsigned battleTopFrames;
    /* Mirror (GBA only, see setMirror): the whole frame goes to g_splitBand for the other screen, the picture is left as
     * it is. Hold (see holdTop): the picture is left as it is (the band, if split, still goes out). */
    bool mirror;
    bool hold;
    /* keepTop's copy of the picture, put back when a hold starts (a picture from before a fade to black). */
    color_t* topKept;
    unsigned keptWidth;
    unsigned keptHeight;
};

static struct GbaDuoState g_state;

/* While split, mirrored or held, mGBA draws the frame here instead of into the picture (see route_video). */
static color_t g_stage[FRAME_W * FRAME_H];

/* While split: the band cut off the bottom of the frame, FRAME_W wide, opaque. While mirrored: the whole frame. */
static color_t g_splitBand[FRAME_W * FRAME_H];

/** The loaded ROM's bytes (for achievements.c's RetroAchievements hash); NULL when none. */
const void* gbaduo_rom(size_t* size) {
    if (size) {
        *size = g_state.core ? g_state.romSize : 0;
    }
    return g_state.core ? g_state.romBuffer : NULL;
}

/** The loaded core, for achievements.c; NULL when no ROM is loaded. */
struct mCore* gbaduo_active_core(void) {
    return g_state.core;
}

/* mGBA names a GBA game "AGB-BPRE"; the app (library, Gen III detection) uses the bare "BPRE".
 * GB / GBC codes keep their "DMG-" / "CGB-" prefix. */
static void game_code(char out[9]) {
    memset(out, 0, 9);
    if (!g_state.core) return;
    g_state.core->getGameCode(g_state.core, out);
    out[8] = '\0';
    if (memcmp(out, "AGB-", 4) == 0) {
        memmove(out, out + 4, 5);
    }
}

JNIEXPORT jboolean JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_load(JNIEnv* env, jobject thiz, jbyteArray rom, jstring savePath) {
    if (g_state.core) {
        return JNI_FALSE;
    }

    jsize romSize = (*env)->GetArrayLength(env, rom);
    void* romBuffer = malloc((size_t) romSize);
    if (!romBuffer) {
        return JNI_FALSE;
    }
    (*env)->GetByteArrayRegion(env, rom, 0, romSize, (jbyte*) romBuffer);

    // mCoreFindVF picks the GBA or GB core (the GB core also runs GBC) from the ROM itself.
    struct VFile* romFile = VFileFromMemory(romBuffer, (size_t) romSize);
    struct mCore* core = romFile ? mCoreFindVF(romFile) : NULL;
    if (!core) {
        LOGE("not a GBA/GB/GBC ROM");
        if (romFile) {
            romFile->close(romFile);
        }
        free(romBuffer);
        return JNI_FALSE;
    }

    mCoreInitConfig(core, NULL);
    core->init(core);

    // Super Game Boy borders default to on, which would turn SGB-enhanced games' output
    // into 256x224 with a frame around it. Keep every GB/GBC game at its native 160x144.
    // reloadConfigOption touches only this option (a full mCoreLoadConfig would also
    // apply the config's unset volume of 0 and mute the GB core). No-op on GBA.
    mCoreConfigSetIntValue(&core->config, "sgb.borders", 0);
    core->reloadConfigOption(core, "sgb.borders", NULL);

    unsigned videoWidth = 0;
    unsigned videoHeight = 0;
    core->desiredVideoDimensions(core, &videoWidth, &videoHeight);
    /* A GBA game's buffer has room for a widened battle picture; the frame itself stays 240x160 until a split. */
    bool gba = core->platform(core) == mPLATFORM_GBA;
    size_t bufferBytes = (size_t) (gba ? BATTLE_TOP_W : videoWidth) * (gba ? BATTLE_TOP_H : videoHeight) * sizeof(color_t);
    color_t* videoBuffer = calloc(1, bufferBytes);
    color_t* topKept = gba ? calloc(1, bufferBytes) : NULL;
    if (!videoBuffer || (gba && !topKept)) {
        free(videoBuffer);
        free(topKept);
        mCoreConfigDeinit(&core->config);
        core->deinit(core);
        romFile->close(romFile);
        free(romBuffer);
        return JNI_FALSE;
    }
    core->setVideoBuffer(core, videoBuffer, videoWidth);

    if (!core->loadROM(core, romFile)) {
        LOGE("loadROM failed");
        mCoreConfigDeinit(&core->config);
        core->deinit(core); // owns (and closes) romFile once loadROM has seen it
        free(videoBuffer);
        free(topKept);
        free(romBuffer);
        return JNI_FALSE;
    }

    const char* savePathChars = (*env)->GetStringUTFChars(env, savePath, NULL);
    struct VFile* saveFile = VFileOpen(savePathChars, O_RDWR | O_CREAT);
    (*env)->ReleaseStringUTFChars(env, savePath, savePathChars);
    if (saveFile) {
        core->loadSave(core, saveFile);
    }

    core->reset(core);

    blip_set_rates(core->getAudioChannel(core, 0), core->frequency(core), AUDIO_SAMPLE_RATE);
    blip_set_rates(core->getAudioChannel(core, 1), core->frequency(core), AUDIO_SAMPLE_RATE);
    core->setAudioBufferSize(core, 2048);

    g_state.core = core;
    battle_top_attach(core);
    g_state.videoBuffer = videoBuffer;
    g_state.videoBufferBytes = bufferBytes;
    g_state.topKept = topKept;
    g_state.videoWidth = videoWidth;
    g_state.videoHeight = videoHeight;
    g_state.romBuffer = romBuffer;
    g_state.romSize = (size_t) romSize;
    return JNI_TRUE;
}

/* After each emulated frame while split: the top of the frame (in the staging buffer) into the picture, the band into
 * g_splitBand, made opaque. */
static void split_frame(bool top) {
    if (top && g_state.battleTop) {
        struct timespec from, to;
        clock_gettime(CLOCK_MONOTONIC, &from);
        battle_top_compose(&g_state.battleLook, g_stage, FRAME_W, g_state.videoBuffer, 0);
        clock_gettime(CLOCK_MONOTONIC, &to);
        g_state.battleTopNanos += (uint64_t) ((to.tv_sec - from.tv_sec) * 1000000000L + (to.tv_nsec - from.tv_nsec));
        if (++g_state.battleTopFrames == 600) {
            LOGI("battle top: %.1f us a frame", (double) g_state.battleTopNanos / 600.0 / 1000.0);
            g_state.battleTopNanos = 0;
            g_state.battleTopFrames = 0;
        }
    } else if (top) {
        memcpy(g_state.videoBuffer, g_stage, (size_t) FRAME_W * g_state.splitY * sizeof(color_t));
    }
    const uint32_t* from = (const uint32_t*) (g_stage + (size_t) FRAME_W * g_state.splitY);
    uint32_t* to = (uint32_t*) g_splitBand;
    size_t n = (size_t) FRAME_W * g_state.splitH;
    for (size_t i = 0; i < n; i++) to[i] = from[i] | 0xFF000000u;
}

/* After each emulated frame while mirrored: the whole frame (in the staging buffer) into g_splitBand, opaque. The
 * picture is not touched. */
static void mirror_frame(void) {
    const uint32_t* from = (const uint32_t*) g_stage;
    uint32_t* to = (uint32_t*) g_splitBand;
    size_t n = (size_t) FRAME_W * FRAME_H;
    for (size_t i = 0; i < n; i++) to[i] = from[i] | 0xFF000000u;
}

/* Where mGBA draws: straight into the picture only while nothing else needs the frame first (a split, a mirror or a
 * hold). */
static void route_video(void) {
    bool staged = g_state.splitY > 0 || g_state.mirror || g_state.hold;
    if (staged) {
        g_state.core->setVideoBuffer(g_state.core, g_stage, FRAME_W);
    } else {
        g_state.core->setVideoBuffer(g_state.core, g_state.videoBuffer, g_state.videoWidth);
    }
}

JNIEXPORT void JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_runFrame(JNIEnv* env, jobject thiz, jint keys) {
    if (!g_state.core) {
        return;
    }
    g_state.core->setKeys(g_state.core, (uint32_t) keys);
    g_state.core->runFrame(g_state.core);
    if (g_state.mirror) {
        mirror_frame();
    } else if (g_state.splitY > 0) {
        split_frame(!g_state.hold);
    }
    if (gbaduo_snapshot_on()) {
        uint32_t flags = g_state.hold ? SNAP_FLAG_HOLD : 0;
        if (g_state.mirror) {
            gbaduo_snapshot_publish(g_state.core, (const uint32_t*) g_splitBand, FRAME_H, flags | SNAP_FLAG_MIRROR);
        } else {
            gbaduo_snapshot_publish(g_state.core, g_state.splitY > 0 ? (const uint32_t*) g_splitBand : NULL, g_state.splitH, flags);
        }
    }
}

/* Called on the emulation thread before the first frame. Attach only a complete set, so a
 * rejected line cannot leave half of a multi-line cheat active. */
JNIEXPORT jboolean JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_addCheatSet(JNIEnv* env, jobject thiz, jobjectArray lines) {
    if (!g_state.core || g_state.cheatsBlocked || !lines) return JNI_FALSE;
    jsize count = (*env)->GetArrayLength(env, lines);
    if (count <= 0 || count > 2048) return JNI_FALSE;

    struct mCheatDevice* device = g_state.core->cheatDevice(g_state.core);
    g_state.cheatDevice = device;
    struct mCheatSet* set = device ? device->createSet(device, NULL) : NULL;
    if (!set) return JNI_FALSE;
    for (jsize i = 0; i < count; ++i) {
        jstring line = (*env)->GetObjectArrayElement(env, lines, i);
        const char* text = line ? (*env)->GetStringUTFChars(env, line, NULL) : NULL;
        bool accepted = text && mCheatAddLine(set, text, 0); // detect the format for the loaded platform
        if (text) (*env)->ReleaseStringUTFChars(env, line, text);
        if (line) (*env)->DeleteLocalRef(env, line);
        if (!accepted) {
            mCheatSetDeinit(set);
            return JNI_FALSE;
        }
    }
    mCheatAddSet(device, set);
    return JNI_TRUE;
}

/* On the emulation thread. Keep the lock for this core's lifetime and restore ROM patches
 * before removing the sets. Removing a set also detaches its mGBA breakpoint hook. */
JNIEXPORT void JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_blockCheats(JNIEnv* env, jobject thiz) {
    if (!g_state.core || g_state.cheatsBlocked) return;
    g_state.cheatsBlocked = true;
    struct mCheatDevice* device = g_state.cheatDevice;
    if (!device) return;
    while (mCheatSetsSize(&device->cheats)) {
        struct mCheatSet* set = *mCheatSetsGetPointer(&device->cheats, 0);
        set->enabled = false;
        mCheatRefresh(device, set);
        mCheatRemoveSet(device, set);
        mCheatSetDeinit(set);
    }
}

JNIEXPORT jobject JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_videoBuffer(JNIEnv* env, jobject thiz) {
    if (!g_state.videoBuffer) {
        return NULL;
    }
    return (*env)->NewDirectByteBuffer(env, g_state.videoBuffer, (jlong) g_state.videoBufferBytes);
}

/* Between frames: split the picture (GBA only, and only while it is the game's own 240x160): the game's screen gets the
 * frame's rows [0, y), the band [y, y + h) goes to the snapshot for the other screen. y = 0 ends the split. Returns the
 * picture's height now in effect (read the width with videoWidth). */
JNIEXPORT jint JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_setSplit(JNIEnv* env, jobject thiz, jint y, jint h) {
    if (!g_state.core || g_state.core->platform(g_state.core) != mPLATFORM_GBA) {
        return (jint) g_state.videoHeight;
    }
    bool want = y >= SPLIT_MIN_Y && h >= SPLIT_MIN_H && y + h <= FRAME_H;
    if (g_state.mirror || g_state.hold) {
        return (jint) g_state.videoHeight; /* the picture keeps its size while held (the app asks again after) */
    }
    if (want) {
        if (g_state.splitY == 0) {
            /* A battle's scene widened with its background, if asked for and the frame is a Gen III battle's. */
            g_state.battleTop = g_state.battleLook.period > 0 && y == BATTLE_TOP_SCENE_H && battle_top_ready();
            if (g_state.battleTop) battle_top_restart();
        }
        g_state.splitY = (unsigned) y;
        g_state.splitH = (unsigned) h;
        g_state.videoWidth = g_state.battleTop ? BATTLE_TOP_W : FRAME_W;
        g_state.videoHeight = g_state.battleTop ? BATTLE_TOP_H : (unsigned) y;
        route_video();
    } else if (g_state.splitY > 0) {
        g_state.splitY = 0;
        g_state.splitH = 0;
        g_state.battleTop = false;
        g_state.videoWidth = FRAME_W;
        g_state.videoHeight = FRAME_H;
        route_video();
        /* The last frame, whole, so the picture is right until the next one is drawn. */
        memcpy(g_state.videoBuffer, g_stage, sizeof(g_stage));
    }
    return (jint) g_state.videoHeight;
}

/* Between frames: how the next split widens a Gen III battle's picture (see battle_top.h): the stripes' [period] and
 * the player's platform's offset ([dx], [dy]); period 0 = not widened. Takes effect when a split starts. */
JNIEXPORT void JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_setBattleTop(JNIEnv* env, jobject thiz, jint period, jint dx, jint dy) {
    g_state.battleLook.period = period > 0 ? period : 0;
    g_state.battleLook.dx = dx;
    g_state.battleLook.dy = dy;
}

/* Whether a split is in effect (setSplit's answer is the picture's height, which a refused split can share). */
JNIEXPORT jboolean JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_splitOn(JNIEnv* env, jobject thiz) {
    return g_state.splitY > 0 ? JNI_TRUE : JNI_FALSE;
}

/* Between frames: mirror on or off (GBA only). While on, the whole frame goes to the snapshot (flagged
 * SNAP_FLAG_MIRROR) for the other screen, and the picture is not touched: it stays as it was, at its size. */
JNIEXPORT void JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_setMirror(JNIEnv* env, jobject thiz, jboolean on) {
    if (!g_state.core || g_state.core->platform(g_state.core) != mPLATFORM_GBA) return;
    g_state.mirror = on == JNI_TRUE;
    route_video();
}

/* Between frames: hold the picture (GBA only): while on it is not touched (a split band still goes out). Turning it on
 * puts back keepTop's copy when it has the picture's size. */
JNIEXPORT void JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_holdTop(JNIEnv* env, jobject thiz, jboolean on) {
    if (!g_state.core || g_state.core->platform(g_state.core) != mPLATFORM_GBA) return;
    bool want = on == JNI_TRUE;
    if (want && !g_state.hold && g_state.keptWidth == g_state.videoWidth && g_state.keptHeight == g_state.videoHeight) {
        memcpy(g_state.videoBuffer, g_state.topKept, (size_t) g_state.keptWidth * g_state.keptHeight * sizeof(color_t));
    }
    g_state.hold = want;
    route_video();
}

/* Between frames, while not held: copy the picture as it is now, for holdTop to put back. */
JNIEXPORT void JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_keepTop(JNIEnv* env, jobject thiz) {
    if (!g_state.topKept || g_state.hold || g_state.mirror) return;
    memcpy(g_state.topKept, g_state.videoBuffer, (size_t) g_state.videoWidth * g_state.videoHeight * sizeof(color_t));
    g_state.keptWidth = g_state.videoWidth;
    g_state.keptHeight = g_state.videoHeight;
}

JNIEXPORT jint JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_videoWidth(JNIEnv* env, jobject thiz) {
    return (jint) g_state.videoWidth;
}

JNIEXPORT jint JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_videoHeight(JNIEnv* env, jobject thiz) {
    return (jint) g_state.videoHeight;
}

/* Between frames: the rate the core's audio comes out at, in samples a second. AudioOut sets the speaker's own rate
 * once, then nudges it by a fraction of a percent every frame to keep its buffer at a steady fill (the speaker's clock
 * and the frame pacing never agree exactly), so the sound neither falls behind the picture nor runs dry. */
JNIEXPORT void JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_setAudioRate(JNIEnv* env, jobject thiz, jdouble rate) {
    if (!g_state.core || rate < 8000.0 || rate > 192000.0) {
        return;
    }
    double clock = (double) g_state.core->frequency(g_state.core);
    blip_set_rates(g_state.core->getAudioChannel(g_state.core, 0), clock, rate);
    blip_set_rates(g_state.core->getAudioChannel(g_state.core, 1), clock, rate);
}

/* One frame's samples, interleaved; read on the emu thread only (no allocation per frame). */
#define AUDIO_MAX_FRAMES 4096
static short g_audioScratch[AUDIO_MAX_FRAMES * 2];

JNIEXPORT jint JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_audio(JNIEnv* env, jobject thiz, jshortArray out) {
    if (!g_state.core) {
        return 0;
    }
    jsize capacity = (*env)->GetArrayLength(env, out);
    int maxFrames = capacity / 2;
    if (maxFrames > AUDIO_MAX_FRAMES) {
        maxFrames = AUDIO_MAX_FRAMES;
    }

    blip_t* left = g_state.core->getAudioChannel(g_state.core, 0);
    blip_t* right = g_state.core->getAudioChannel(g_state.core, 1);
    int available = blip_samples_avail(left);
    if (available > maxFrames) {
        available = maxFrames;
    }
    if (available <= 0) {
        return 0;
    }

    blip_read_samples(left, g_audioScratch, available, 1);
    blip_read_samples(right, g_audioScratch + 1, available, 1);

    (*env)->SetShortArrayRegion(env, out, 0, available * 2, g_audioScratch);
    return available;
}

JNIEXPORT jboolean JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_saveState(JNIEnv* env, jobject thiz, jstring path) {
    if (!g_state.core) {
        return JNI_FALSE;
    }
    const char* pathChars = (*env)->GetStringUTFChars(env, path, NULL);
    // mCoreSaveStateNamed mmaps the file PROT_WRITE|MAP_SHARED, which requires
    // the fd to be opened O_RDWR (O_WRONLY is not sufficient for mmap writes).
    struct VFile* vf = VFileOpen(pathChars, O_RDWR | O_CREAT | O_TRUNC);
    (*env)->ReleaseStringUTFChars(env, path, pathChars);
    if (!vf) {
        return JNI_FALSE;
    }
    bool ok = mCoreSaveStateNamed(g_state.core, vf, SAVESTATE_SAVEDATA | SAVESTATE_RTC);
    vf->close(vf);
    return ok ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_loadState(JNIEnv* env, jobject thiz, jstring path) {
    if (!g_state.core) {
        return JNI_FALSE;
    }
    const char* pathChars = (*env)->GetStringUTFChars(env, path, NULL);
    struct VFile* vf = VFileOpen(pathChars, O_RDONLY);
    (*env)->ReleaseStringUTFChars(env, path, pathChars);
    if (!vf) {
        return JNI_FALSE;
    }
    bool ok = mCoreLoadStateNamed(g_state.core, vf, SAVESTATE_SAVEDATA | SAVESTATE_RTC);
    vf->close(vf);
    if (ok) battle_top_restart(); /* maybe another battle, on another terrain */
    return ok ? JNI_TRUE : JNI_FALSE;
}

/* ---- rewind ------------------------------------------------------------------- */

JNIEXPORT void JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_setRewind(JNIEnv* env, jobject thiz, jint frames) {
    if (!g_state.core) {
        return;
    }
    if (g_state.rewindOn) {
        mCoreRewindContextDeinit(&g_state.rewind);
        g_state.rewindOn = false;
    }
    if (frames > 0) {
        memset(&g_state.rewind, 0, sizeof(g_state.rewind));
        mCoreRewindContextInit(&g_state.rewind, (size_t) frames, true);
        g_state.rewindOn = true;
    }
}

JNIEXPORT void JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_rewindPush(JNIEnv* env, jobject thiz) {
    if (g_state.core && g_state.rewindOn) {
        mCoreRewindAppend(&g_state.rewind, g_state.core);
    }
}

JNIEXPORT jboolean JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_rewindStep(JNIEnv* env, jobject thiz) {
    if (!g_state.core || !g_state.rewindOn) {
        return JNI_FALSE;
    }
    return mCoreRewindRestore(&g_state.rewind, g_state.core) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jstring JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_gameCode(JNIEnv* env, jobject thiz) {
    if (!g_state.core) {
        return (*env)->NewStringUTF(env, "");
    }
    char code[9];
    game_code(code);
    return (*env)->NewStringUTF(env, code);
}

JNIEXPORT jlong JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_crc32(JNIEnv* env, jobject thiz) {
    if (!g_state.core) {
        return 0;
    }
    uint32_t crc = 0;
    g_state.core->checksum(g_state.core, &crc, mCHECKSUM_CRC32);
    return (jlong) crc;
}

JNIEXPORT jint JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_rawRead8(JNIEnv* env, jobject thiz, jlong address) {
    if (!g_state.core) {
        return 0;
    }
    return (jint) g_state.core->rawRead8(g_state.core, (uint32_t) address, -1);
}

JNIEXPORT jint JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_rawRead16(JNIEnv* env, jobject thiz, jlong address) {
    if (!g_state.core) {
        return 0;
    }
    return (jint) g_state.core->rawRead16(g_state.core, (uint32_t) address, -1);
}

JNIEXPORT jlong JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_rawRead32(JNIEnv* env, jobject thiz, jlong address) {
    if (!g_state.core) {
        return 0;
    }
    return (jlong) (uint32_t) g_state.core->rawRead32(g_state.core, (uint32_t) address, -1);
}

JNIEXPORT jlong JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_frameCounter(JNIEnv* env, jobject thiz) {
    if (!g_state.core) {
        return 0;
    }
    return (jlong) g_state.core->frameCounter(g_state.core);
}

JNIEXPORT void JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_unload(JNIEnv* env, jobject thiz) {
    if (!g_state.core) {
        return;
    }
    battle_top_detach();
    if (g_state.rewindOn) {
        mCoreRewindContextDeinit(&g_state.rewind);
    }
    mCoreConfigDeinit(&g_state.core->config);
    g_state.core->deinit(g_state.core);
    free(g_state.videoBuffer);
    free(g_state.topKept);
    free(g_state.romBuffer);
    memset(&g_state, 0, sizeof(g_state));
}

JNIEXPORT jboolean JNICALL
Java_com_khumam_gbaduo_emu_NativeCore_selfTest(JNIEnv* env, jobject thiz) {
    struct mCore* core = mCoreCreate(mPLATFORM_GBA);
    if (!core) {
        return JNI_FALSE;
    }
    core->deinit(core);
    return JNI_TRUE;
}
