/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The cue and track table read from data/audio/cues.json of the imported pack.
 */
#ifndef S_CUES_H
#define S_CUES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

constexpr size_t S_CUE_PATH = 128;

/**
 * One sound cue or music track row.
 * @invariant id is unique inside its array, path is non empty and gain is finite and not negative.
 */
typedef struct S_Cue {
    uint32_t id;
    char path[S_CUE_PATH];
    float gain;
    bool loop;
} S_Cue;

/**
 * The parsed table. Both arrays are sorted by id.
 */
typedef struct S_CueTable {
    S_Cue *cues;
    size_t cue_count;
    S_Cue *tracks;
    size_t track_count;
} S_CueTable;

/**
 * Parses the text of data/audio/cues.json. Every field is required and every error is fatal to the parse.
 * @param json The document bytes.
 * @param length The byte count.
 * @param out Receives the table, zeroed on failure.
 * @param why Receives the first problem as text, may be null.
 * @param capacity The size of why.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a null argument, MOTECH_ERR_FORMAT for bad JSON, a missing field,
 * a wrong type, a duplicate id or a path that does not fit, or MOTECH_ERR_NOMEM.
 */
int S_CuesParse(const char *json, size_t length, S_CueTable *out, char *why, size_t capacity);

/**
 * Finds a sound cue.
 * @param table The table.
 * @param id The cue id.
 * @return The row, or null when the id is unknown.
 */
const S_Cue *S_CuesCue(const S_CueTable *table, uint32_t id);

/**
 * Finds a music track.
 * @param table The table.
 * @param id The track id.
 * @return The row, or null when the id is unknown.
 */
const S_Cue *S_CuesTrack(const S_CueTable *table, uint32_t id);

/**
 * Releases a table and zeros it.
 * @param table The table, may be null.
 */
void S_CuesFree(S_CueTable *table);

#endif
