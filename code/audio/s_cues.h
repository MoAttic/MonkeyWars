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

/** How a positioned sound fades with distance, the kinds of the cartridge's sound records. */
typedef enum S_CueFalloff : uint8_t {
    S_FALLOFF_STEEP = 0, /* the eighth power of the closeness */
    S_FALLOFF_SQUARE,    /* its square, heard a quarter further */
    S_FALLOFF_PLAIN,     /* the closeness itself, heard half further */
    S_FALLOFF_NONE,      /* the same everywhere */
    S_FALLOFF_SILENT,    /* never heard as a positioned sound */
    S_FALLOFF_COUNT
} S_CueFalloff;

/**
 * One sound cue or music track row.
 * @invariant id is unique inside its array, path is non empty and gain is finite and not negative. loop_start is under
 * loop_end when a cue loops.
 */
typedef struct S_Cue {
    uint32_t id;
    char path[S_CUE_PATH];
    float gain;
    bool loop;
    uint32_t loop_start, loop_end;    /* cues: the frames a loop repeats */
    int32_t cents;                    /* cues: the pitch, 0 the recorded one */
    int32_t swing_base, swing_reach;  /* cues: the cents each start adds at random, see S_EventCents */
    S_CueFalloff falloff;             /* cues */
    uint32_t fade_ms;                 /* tracks: how long the song fades out when another one follows */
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
 * Tells whether the game asks for a sound id that no cartridge has. A match reads the ids 1, 416, 1610 and 1622 from its data
 * and asks for them in combat, the flight of the Cerebral Bore asks for 1840, the options slider and a held weapon ask for
 * 1120, a weapon's charge asks for 1930, and gameplay capture reported 0 and 1032. Particle effects ask for 420, 454, 513,
 * 552, 905, 2524, 2960 and 2995, model animations ask for 810 and 2510 and a weapon's trigger release asks for 2622. The
 * sound bank of every edition holds the same ids and none of these, so the cartridge starts nothing for them. The importer
 * never writes a row for one, and a pack may add one.
 * @param id The cue id.
 * @return True for an id whose missing row is no fault of the pack.
 */
bool S_CuesAbsent(uint32_t id);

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
