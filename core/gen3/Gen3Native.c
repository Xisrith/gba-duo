/* Gen3Native.c: translated from app/src/main/java/com/khumam/gbaduo/gen3/Gen3Native.kt, with the parts of
 * app/src/main/cpp/snapshot.c it called (the comments are in Gen3Native.h). */
#include "Gen3Native.h"

#include <stddef.h>

/* snapshot.c's g_on, and SNAP_FRESH of g_ready: the reader hasn't taken this one yet. */
static bool g_on;
static const struct Gen3Mem* g_ready;
static bool g_fresh;

void Gen3Native_snapshotEnable(bool on) {
	g_on = on;
}

const struct Gen3Mem* Gen3Native_snapshotAcquire(void) {
	if (!g_fresh) {
		return NULL;
	}
	g_fresh = false;
	return g_ready;
}

void Gen3Native_snapshotPublish(const struct Gen3Mem* mem) {
	if (!g_on) {
		return;
	}
	g_ready = mem;
	g_fresh = true;
}
