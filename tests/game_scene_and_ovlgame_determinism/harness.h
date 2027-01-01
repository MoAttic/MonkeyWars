/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the scenarios share: a digest, poisoned memory, pack building and the sizes and tick rates
 * of a run. */
#ifndef GAME_SCENE_AND_OVLGAME_DETERMINISM_HARNESS_H
#define GAME_SCENE_AND_OVLGAME_DETERMINISM_HARNESS_H
#include <stddef.h>
#include <stdint.h>

/* How many level sizes the scenarios run over. */
enum { LEVEL_SIZES = 4 };

/* The extent of a level in world units, the tick rate of the run, and which of the level sizes this
 * is. */
typedef struct Variant {
    int32_t width;
    int32_t height;
    int32_t hz;
    int32_t size;
} Variant;

/* One fresh run: the byte every block starts with and the digest of what the loaders wrote. */
typedef struct Run {
    uint8_t poison;
    uint64_t digest;
    Variant variant;
} Run;

void Run_Bytes(Run *run, const void *data, size_t size);
void Run_Value(Run *run, int64_t value);
void Run_Float(Run *run, float value);
/* The position of a pointer inside a block, or -1 for null. A pointer outside the block stops the
 * test. */
void Run_Offset(Run *run, const void *pointer, const void *base, size_t size);

/* A block of exactly size bytes, filled with the poison of the run and freed when the run ends. */
void *Run_Alloc(Run *run, size_t size);
void Run_Release(void);

/* A pack table over the given sections: the count, one offset per section, the total size, then the
 * sections at multiples of eight bytes. */
void *Run_Pack(Run *run, int count, const void *const *sections, const size_t *sizes);

/* The request of a loader over a pack that is already resident, as the game hands it over. */
void *Run_Resource(Run *run, void *payload, size_t size);
/* The data block a loader installed in its request. */
void *Run_ResourceData(void *request);

/* A count from 1 to limit that follows the size of the level. */
int Variant_Count(const Variant *variant, int limit);

void Geometry_Scenario(Run *run);
void Actor_Scenario(Run *run);
void Definitions_Scenario(Run *run);
void State_Scenario(Run *run);

#endif
