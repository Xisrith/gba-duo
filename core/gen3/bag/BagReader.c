/* BagReader.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/bag/BagReader.kt (the comments on the types
 * and functions are in BagReader.h). */
#include "bag/BagReader.h"

#include "Snapshot.h"
#include "kotlin.h"

/* ---- BagRow, BagView ---- */

bool BagRow_equals(const struct BagRow* a, const struct BagRow* b) {
	return a->item == b->item && a->quantity == b->quantity;
}

void BagView_init(struct BagView* v, int32_t pocket, int32_t scroll, int32_t cursor, int32_t location, bool female,
                  int32_t registered) {
	v->pocket = pocket;
	v->rowsSize = 0;
	v->scroll = scroll;
	v->cursor = cursor;
	v->location = location;
	v->female = female;
	v->registered = registered;
	v->popup = false;
	v->greyCursor = false;
}

int32_t BagView_total(const struct BagView* v) {
	return v->rowsSize + 1;
}

int32_t BagView_selected(const struct BagView* v) {
	return v->scroll + v->cursor;
}

bool BagView_equals(const struct BagView* a, const struct BagView* b) {
	if (a->pocket != b->pocket || a->rowsSize != b->rowsSize) {
		return false;
	}
	for (int32_t i = 0; i < a->rowsSize; ++i) {
		if (!BagRow_equals(&a->rows[i], &b->rows[i])) {
			return false;
		}
	}
	return a->scroll == b->scroll && a->cursor == b->cursor && a->location == b->location && a->female == b->female &&
	       a->registered == b->registered && a->popup == b->popup && a->greyCursor == b->greyCursor;
}

/* ---- BagReader ---- */

const char* BagReader_Phase_name(enum BagReader_Phase phase) {
	switch (phase) {
	case BagReader_Phase_LIST:
		return "LIST";
	case BagReader_Phase_KEEP:
		return "KEEP";
	case BagReader_Phase_POPUP:
		return "POPUP";
	case BagReader_Phase_OTHER:
		return "OTHER";
	}
	return "?";
}

/* ---- the companion's private constants (here before their use) ---- */

#define TASKS 16
#define TASK_SIZE 0x28
#define MAX_SPRITES 64
#define SPRITE_SIZE 0x44
#define SPRITE_ANIM_NUM 0x2A
#define SPRITE_DATA0 0x2E

/* private class Ram(buffer): little-endian reads of game addresses. C: the snapshot is the struct Gen3Mem
 * (Snapshot_get); b.limit() is the slot's size. */
#define LIMIT Snapshot_BYTES

static int32_t u8(const struct Gen3Mem* b, int64_t a) {
	int32_t it = Snapshot_ramOffset(a);
	return it < 0 ? 0 : Snapshot_get(b, it) & 0xFF;
}

static int32_t u16(const struct Gen3Mem* b, int64_t a) {
	int32_t it = Snapshot_ramOffset(a);
	return it < 0 || it + 1 >= LIMIT ? 0 : (Snapshot_get(b, it) | Snapshot_get(b, it + 1) << 8) & 0xFFFF;
}

/* fun s16(a): unused in the Kotlin; not translated. */

static int64_t u32(const struct Gen3Mem* b, int64_t a) {
	int32_t it = Snapshot_ramOffset(a);
	if (it < 0 || it + 3 >= LIMIT) {
		return 0;
	}
	return (int64_t) ((uint32_t) Snapshot_get(b, it) | (uint32_t) Snapshot_get(b, it + 1) << 8 |
	                  (uint32_t) Snapshot_get(b, it + 2) << 16 | (uint32_t) Snapshot_get(b, it + 3) << 24);
}

void BagReader_init(struct BagReader* r, const struct BagRelease* release, int64_t gMain, int64_t paletteFade) {
	r->release = release;
	r->gMain = gMain;
	r->paletteFade = paletteFade;
	r->emerald = release->kind == BagRelease_Kind_EMERALD;
	if (r->emerald) {
		r->shownLocations[0] = 0;
		r->shownLocations[1] = 1;
	} else {
		r->shownLocations[0] = 0;
		r->shownLocations[1] = 5;
	}
	r->shownLocationsSize = 2;
}

/** The Bag's own task (the one reading the buttons) and its function, or null when there is none.
 * C: false for null, else true and the function in *func (the task's base is not used by a caller). */
static bool bagTask(const struct BagReader* r, const struct Gen3Mem* s, int64_t* func) {
	for (int32_t t = 0; t < TASKS; ++t) {
		int64_t base = r->release->tasks + t * TASK_SIZE;
		if (u8(s, base + 4) == 0) {
			continue;
		}
		int64_t f = u32(s, base);
		if (f == r->release->listTask || f == r->release->switchTask ||
		    kt_contains_i64(r->release->exitTasks, r->release->exitTasksSize, f)) {
			*func = f;
			return true;
		}
	}
	return false;
}

bool BagReader_onBagScreen(const struct BagReader* r, const struct Gen3Mem* snapshot) {
	return u32(snapshot, r->gMain + 4) == r->release->bagRun;
}

int64_t BagReader_fade(const struct BagReader* r, const struct Gen3Mem* snapshot) {
	return r->paletteFade == 0 ? 0 : u32(snapshot, r->paletteFade + 4);
}

enum BagReader_Phase BagReader_phase(const struct BagReader* r, const struct Gen3Mem* snapshot) {
	const struct Gen3Mem* s = snapshot;
	if (u32(s, r->gMain + 4) != r->release->bagRun) {
		return BagReader_Phase_OTHER;
	}
	if (!kt_contains_i32(r->shownLocations, r->shownLocationsSize, u8(s, r->release->state + 4))) {
		return BagReader_Phase_OTHER;
	}
	int64_t func = 0;
	if (!bagTask(r, s, &func)) {
		return BagReader_Phase_POPUP;
	}
	return kt_contains_i64(r->release->exitTasks, r->release->exitTasksSize, func) ? BagReader_Phase_KEEP
	                                                                              : BagReader_Phase_LIST;
}

static int32_t switchTarget(const struct BagReader* r, const struct Gen3Mem* s);

bool BagReader_view(const struct BagReader* r, const struct Gen3Mem* snapshot, struct BagView* out) {
	const struct Gen3Mem* s = snapshot;
	const struct BagRelease* release = r->release;
	if (u32(s, r->gMain + 4) != release->bagRun) {
		return false;
	}
	int32_t location = u8(s, release->state + 4);
	if (!kt_contains_i32(r->shownLocations, r->shownLocationsSize, location)) {
		return false;
	}
	int64_t func = 0; /* bagTask(s)?.second ?: 0L */
	if (!bagTask(r, s, &func)) {
		func = 0;
	}
	if (kt_contains_i64(release->exitTasks, release->exitTasksSize, func)) {
		return false;
	}
	int32_t pockets = release->pocketCount;
	int32_t now = r->emerald ? u8(s, release->state + 5) : u16(s, release->state + 6);
	if (!(now >= 0 && now < pockets)) {
		return false;
	}
	// A pocket switch is drawn as done at once: the pocket it goes to (FR / LG stop at the ends, Emerald wraps).
	// A pocket switch is drawn as done at once: the pocket it goes to, as the bag sprite already shows it. (Not the
	// game's pocket index plus the switch's direction: the game moves its index half way through the switch while
	// the switch task still runs, which would show the pocket after the one it goes to for a few frames.)
	int32_t pocket = now;
	if (func == release->switchTask) {
		int32_t target = switchTarget(r, s);
		pocket = target >= 0 && target < pockets ? target : now;
	}
	int64_t cursorAt = release->state + 8;
	int64_t scrollAt = release->state + (r->emerald ? 0x12 : 0xE);
	int64_t saveBlock2 = u32(s, release->saveBlock2Ptr);
	int32_t key = (int32_t) (u32(s, saveBlock2 + release->keyOffset) & 0xFFFF);
	int64_t slots = u32(s, release->pockets + pocket * 8);
	int32_t capacity = u8(s, release->pockets + pocket * 8 + 4);
	out->rowsSize = 0; /* val rows = ArrayList<BagRow>(): capacity is a u8, BagView_MAX_ROWS of room */
	for (int32_t i = 0; i < capacity; ++i) {
		int32_t item = u16(s, slots + i * 4);
		if (item == 0) {
			break;
		}
		out->rows[out->rowsSize++] = (struct BagRow) { item, u16(s, slots + i * 4 + 2) ^ key };
	}
	int32_t total = out->rowsSize + 1;
	int32_t most = r->emerald ? BagReader_EMERALD_SHOWN : BagReader_FRLG_SHOWN;
	int32_t shown = total < most ? total : most;
	int32_t scroll = kt_coerce_in(u16(s, scrollAt + pocket * 2), 0, total - shown);
	int32_t cursor = kt_coerce_in(u16(s, cursorAt + pocket * 2), 0, shown - 1);
	out->pocket = pocket;
	out->scroll = scroll;
	out->cursor = cursor;
	out->location = location;
	out->female = u8(s, saveBlock2 + 8) != 0;
	out->registered = u16(s, u32(s, release->saveBlock1Ptr) + release->registeredOffset);
	out->popup = func == 0;
	out->greyCursor = false;
	return true;
}

/** The pocket a switch under way goes to, from the bag sprite (see [BagRelease.sprites]); -1 if unknown. */
static int32_t switchTarget(const struct BagReader* r, const struct Gen3Mem* s) {
	const struct BagRelease* release = r->release;
	int32_t id = r->emerald ? u8(s, u32(s, release->bagMenuPtr) + 0x804) : u8(s, release->bagSpriteId);
	if (id >= MAX_SPRITES) {
		return -1;
	}
	int64_t sprite = release->sprites + id * SPRITE_SIZE;
	return r->emerald ? u16(s, sprite + SPRITE_DATA0) - 1 : u8(s, sprite + SPRITE_ANIM_NUM);
}
