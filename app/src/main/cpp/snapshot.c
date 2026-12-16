// The Gen III frontend's snapshot channel: after each emulated frame the emu thread copies what the bottom screen
// draws from into one of three buffers; the bottom screen's render thread takes the newest one when it draws.
// Lock-free triple buffering: the emu thread never waits for the renderer and the renderer never waits for the emu
// thread, it just sees the newest complete frame (or nothing new).
//
// A buffer (offsets in snapshot.h): header (u64 frame, u32 band rows, u32 flags), IWRAM (0x03000000..), EWRAM (0x02000000..),
// the split band's pixels (240 px wide, RGBA, `band rows` rows; the game's own picture of its text box and menus),
// VRAM, palette RAM, OAM: the game's tiles, palettes and sprites, for drawing its art.

#include <jni.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <mgba/core/core.h>
#include <mgba/internal/gba/gba.h>

#include "snapshot.h"

#define SNAP_FRESH 4 /* in g_ready: the reader hasn't taken this one yet */

static uint8_t g_slots[3][SNAP_BYTES] __attribute__((aligned(16)));
static atomic_int g_ready = 0; /* the slot with the newest snapshot, | SNAP_FRESH while untaken */
static int g_write = 1;        /* emu thread's slot */
static int g_read = 2;         /* render thread's slot */
static atomic_bool g_on = false;

bool gbaduo_snapshot_on(void) {
    return atomic_load_explicit(&g_on, memory_order_relaxed);
}

void gbaduo_snapshot_publish(struct mCore* core, const uint32_t* band, unsigned bandRows, uint32_t flags) {
    if (!core || core->platform(core) != mPLATFORM_GBA) return;
    struct GBA* gba = core->board;
    uint8_t* slot = g_slots[g_write];
    uint64_t frame = (uint64_t) core->frameCounter(core);
    uint32_t rows = band ? bandRows : 0;
    if (rows > SNAP_BAND_MAX_ROWS) rows = SNAP_BAND_MAX_ROWS;
    memcpy(slot + SNAP_OFF_FRAME, &frame, sizeof(frame));
    memcpy(slot + SNAP_OFF_BAND_ROWS, &rows, sizeof(rows));
    memcpy(slot + SNAP_OFF_FLAGS, &flags, sizeof(flags));
    memcpy(slot + SNAP_OFF_IWRAM, gba->memory.iwram, SNAP_IWRAM_SIZE);
    memcpy(slot + SNAP_OFF_EWRAM, gba->memory.wram, SNAP_EWRAM_SIZE);
    if (rows) memcpy(slot + SNAP_OFF_BAND, band, (size_t) SNAP_BAND_WIDTH * rows * 4);
    memcpy(slot + SNAP_OFF_VRAM, gba->video.vram, SNAP_VRAM_SIZE);
    memcpy(slot + SNAP_OFF_PALETTE, gba->video.palette, SNAP_PALETTE_SIZE);
    memcpy(slot + SNAP_OFF_OAM, gba->video.oam.raw, SNAP_OAM_SIZE);
    int previous = atomic_exchange_explicit(&g_ready, g_write | SNAP_FRESH, memory_order_acq_rel);
    g_write = previous & 3;
}

JNIEXPORT void JNICALL
Java_com_khumam_gbaduo_gen3_Gen3Native_snapshotEnable(JNIEnv* env, jclass clazz, jboolean on) {
    atomic_store(&g_on, on == JNI_TRUE);
}

/* Slot [index] (0..2) as a direct buffer; valid for the app's lifetime. */
JNIEXPORT jobject JNICALL
Java_com_khumam_gbaduo_gen3_Gen3Native_snapshotBuffer(JNIEnv* env, jclass clazz, jint index) {
    if (index < 0 || index > 2) return NULL;
    return (*env)->NewDirectByteBuffer(env, g_slots[index], (jlong) SNAP_BYTES);
}

const void* gbaduo_rom(size_t* size); /* core.c */

/* [length] bytes of the loaded ROM from bus [address] (0x08000000..), for loading the frontend's art once at game start;
 * null when out of range or no ROM. */
JNIEXPORT jbyteArray JNICALL
Java_com_khumam_gbaduo_gen3_Gen3Native_romBytes(JNIEnv* env, jclass clazz, jlong address, jint length) {
    size_t size = 0;
    const uint8_t* rom = gbaduo_rom(&size);
    if (!rom || length < 0 || address < 0x08000000LL) return NULL;
    uint64_t offset = (uint64_t) (address - 0x08000000LL);
    if (offset + (uint64_t) length > size) return NULL;
    jbyteArray out = (*env)->NewByteArray(env, length);
    if (out) (*env)->SetByteArrayRegion(env, out, 0, length, (const jbyte*) (rom + offset));
    return out;
}

/* Render thread: the slot now holding the newest snapshot, or -1 when nothing new arrived since the last call. The
 * slot stays the reader's (the emu thread won't touch it) until the next call that returns a slot. */
JNIEXPORT jint JNICALL
Java_com_khumam_gbaduo_gen3_Gen3Native_snapshotAcquire(JNIEnv* env, jclass clazz) {
    if (!(atomic_load_explicit(&g_ready, memory_order_acquire) & SNAP_FRESH)) return -1;
    int previous = atomic_exchange_explicit(&g_ready, g_read, memory_order_acq_rel);
    g_read = previous & 3;
    return g_read;
}
