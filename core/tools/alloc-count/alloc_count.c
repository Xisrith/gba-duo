/* alloc_count.c: the counters of alloc_count.h (test builds only). Not thread-safe: the core has one thread. */
#include "alloc_count.h"

#undef malloc
#undef calloc
#undef realloc
#undef free

#ifdef _WIN32
#define DUO_COUNT_EXPORT __declspec(dllexport)
#else
#define DUO_COUNT_EXPORT __attribute__((visibility("default")))
#endif

static unsigned long long g_calls;     /* malloc, calloc and realloc calls, and free of a pointer that is not NULL */
static unsigned long long g_allocated; /* bytes asked for by malloc, calloc and realloc */

void* duo_count_malloc(size_t size) {
	++g_calls;
	g_allocated += size;
	return malloc(size);
}

void* duo_count_calloc(size_t count, size_t size) {
	++g_calls;
	g_allocated += (unsigned long long) count * size;
	return calloc(count, size);
}

void* duo_count_realloc(void* pointer, size_t size) {
	++g_calls;
	g_allocated += size;
	return realloc(pointer, size);
}

void duo_count_free(void* pointer) {
	if (pointer) {
		++g_calls;
	}
	free(pointer);
}

/* The counts so far, from the core's load on. */
DUO_COUNT_EXPORT void duo_alloc_counts(unsigned long long* calls, unsigned long long* allocated) {
	*calls = g_calls;
	*allocated = g_allocated;
}
