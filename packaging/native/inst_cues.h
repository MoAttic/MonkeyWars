/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_CUES_H
#define INST_CUES_H
/**
 * @module The audio cue table. data/audio/cues.json is an object with two arrays, "cues" and "tracks". A cue is
 * { "id", "path", "gain", "loop" } where path names a WAV file of the pack, a track the same with a MIDI file. The
 * cue id is the number of the sample in cartridge order and the track id the number of the song.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "packaging/native/inst_images.h"

#define INST_CUES_FILE "data/audio/cues.json"
/* The screens play these cues and this music track: a table without one of them is refused. Cue 1120 is the options
 * screen's, 3704 3705 3709 3713 and 3715 the players, match and title screens'. */
#define INST_CUES_REQUIRED_CUES {1120u, 3704u, 3705u, 3709u, 3713u, 3715u}
#define INST_CUES_REQUIRED_TRACK 52u

/** One row of the table. */
typedef struct {
    uint32_t id;
    char path[96];
    float gain;
    bool loop;
} InstCue;

/** A growing list of rows. */
typedef struct {
    InstCue *rows;
    size_t count, capacity;
} InstCueList;

/**
 * Adds a row.
 *
 * @param list The list.
 * @param id The id.
 * @param path The pack relative file, at most 95 bytes, no quote, backslash or control character.
 * @param gain The gain, finite and not negative.
 * @param loop Whether the sound loops.
 * @return 0 on success, -1 with errno EINVAL or ENOMEM.
 */
int inst_cue_add(InstCueList *list, uint32_t id, const char *path, float gain, bool loop);

/**
 * Releases a list.
 *
 * @param list The list, may be empty.
 */
void inst_cue_free(InstCueList *list);

/**
 * Builds the JSON text of the table.
 *
 * @param cues The sound effect rows.
 * @param tracks The music rows.
 * @param out Receives a malloc'd NUL terminated text, freed by the caller.
 * @param size Receives its length without the NUL.
 * @return 0 on success, -1 with errno EINVAL for a table with no cue or no track and ENOMEM when memory is gone.
 */
int inst_cues_build(const InstCueList *cues, const InstCueList *tracks, char **out, size_t *size);

/**
 * Writes data/audio/cues.json below the staging folder.
 *
 * @param stage The staging folder.
 * @param cues The sound effect rows.
 * @param tracks The music rows.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
int inst_cues_write(const char *stage, const InstCueList *cues, const InstCueList *tracks, InstWriteFile write);
#endif
