/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A scene runs real game units over records filled with a poison byte and folds what the units
 * wrote into a digest. */
#ifndef DETERMINISM_H
#define DETERMINISM_H
#include "test_check.h"

#include <stdint.h>
#include <string.h>

/** The inputs of one fresh run. */
typedef struct {
    uint8_t poison; /**< byte every record holds before the scene sets the fields production sets */
    int hz;         /**< frames a second */
    int variant;    /**< which of two input sets */
} Run;

/** Time units the game counts in a second. */
#define UNITS_PER_SECOND 15.0f

/** Folds bytes into the digest (FNV-1a). */
void digest_bytes(uint64_t *hash, const void *bytes, size_t size);

#define DIGEST(hash, value) digest_bytes((hash), &(value), sizeof(value))

static inline void digest_int(uint64_t *hash, int64_t value) {
    DIGEST(hash, value);
}

static inline void digest_float(uint64_t *hash, float value) {
    DIGEST(hash, value);
}

uint64_t scene_camera(Run run);
uint64_t scene_cinema(Run run);
uint64_t scene_messages(Run run);
uint64_t scene_effects(Run run);
uint64_t scene_particles(Run run);

/** Puts every shared game record back to the poison byte and every shared scalar to its test value.
 */
void stubs_reset(uint8_t poison);

/** The digest the recording draw and sound seams fold into; null between runs. */
extern uint64_t *g_seamDigest;
extern int g_seamCalls;

/** A pack table: GetPackSection hands out its items. The count stands first, as the clip list reads
 * it. */
typedef struct {
    int32_t count;
    void *item[8];
} PackTable;

#endif
