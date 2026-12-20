/* alloc_count.h: TEST BUILDS ONLY (CMake option DUO_COUNT_ALLOCATIONS, never in a preset). Forced into every source
 * file of the core's own code (core/emu, core/libretro, core/gen3, core/gfx; not engine/mgba) with -include, so that
 * each of their malloc, calloc, realloc and free calls is counted (alloc_count.c). duo-run reads the counts through
 * duo_alloc_counts, which only such a build exports, after retro_load_game and before retro_unload_game: the calls
 * between the two are the core's allocations while the game runs (spec 6.5: there must be none). */
#ifndef DUO_ALLOC_COUNT_H
#define DUO_ALLOC_COUNT_H

#include <stddef.h>
#include <stdlib.h>

void* duo_count_malloc(size_t size);
void* duo_count_calloc(size_t count, size_t size);
void* duo_count_realloc(void* pointer, size_t size);
void duo_count_free(void* pointer);

#define malloc(size) duo_count_malloc(size)
#define calloc(count, size) duo_count_calloc(count, size)
#define realloc(pointer, size) duo_count_realloc(pointer, size)
#define free(pointer) duo_count_free(pointer)

#endif
