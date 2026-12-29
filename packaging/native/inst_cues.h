/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_CUES_H
#define INST_CUES_H
/**
 * @module The audio cue table. data/audio/cues.json is an object with two arrays, "cues" and "tracks". A cue is
 * { "id", "path", "gain", "loop", "loop_start", "loop_end", "cents", "swing_base", "swing_reach", "falloff",
 * "release_us", "priority" } where path names a WAV file of the pack, a track is { "id", "path", "gain", "loop", "fade_ms" } with a MIDI file.
 *
 * The ids are the cartridge's own. A cue id is a sound id of the sound bank, the key the game passes to its sound
 * player. A track id is a song key of the bank's sequence table. The bank is the pack the audio table's fourth word
 * points at: its first section holds the sorted sound keys, the variant weights and one voice group for each key
 * entry, its second section the sorted song keys and the song headers with their sequences. A voice record names a
 * sound of the first instrument of the second bank file of the control container, counted in address order, and that
 * sound names the sample. Where a key has several variants the row names the heaviest one, the first on a tie, and
 * the first voice record of that variant.
 *
 * A voice record holds the sound's number at byte 0, its priority at 4, its falloff kind in the top two bits of the flags
 * at 6, a volume preset at 8 and a pitch preset at 10 (-1 for none), its volume at 15 in steps of an attenuation curve,
 * its pitch in cents at 16 and the base and reach of a random pitch swing at 18 and 20. The gain is the volume the curve
 * gives times the sound's own, squared, as the cartridge's envelope mixer squares it. The loop points are the sample's.
 * The release time is the one of the sound's envelope: the cartridge lets a stopped sound fall to silence over it.
 *
 * A song header holds the song's volume in percent in its first word and the seconds it fades out in the upper half of a
 * float after it. A song repeats when one of its tracks has a loop without end.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "packaging/native/inst.h"
#include "packaging/native/inst_images.h"
#include "packaging/native/inst_media.h"

#define INST_CUES_FILE "data/audio/cues.json"
/* The whole sound bank: every variant of every sound id with each of its voice records, where the cue table keeps the
 * heaviest variant alone, and the bank's preset tables. "head", "record" and the presets are the cartridge's bytes in hex. */
#define INST_CUES_BANK_FILE "data/audio/sound_bank.json"
/* The screens play these cues and this music track: a table without one of them is refused. 3704 3705 3709 3713 and
 * 3715 are the players, match and title screens'. The options screen's cue 1120 is not one of them: no sound bank of
 * the five editions holds a row for it, so the cartridge's own player starts nothing for it. */
#define INST_CUES_REQUIRED_CUES {3704u, 3705u, 3709u, 3713u, 3715u}
#define INST_CUES_REQUIRED_TRACK 52u

/** How a positioned sound fades with distance, the numbers the game's cue table reads. */
enum { INST_FALLOFF_STEEP, INST_FALLOFF_SQUARE, INST_FALLOFF_PLAIN, INST_FALLOFF_NONE, INST_FALLOFF_SILENT };

/** One row of the table. */
typedef struct {
    uint32_t id;
    char path[96];
    float gain;
    bool loop;
    uint32_t loop_start, loop_end;   /**< cues: the frames a loop repeats */
    int32_t cents;                   /**< cues: the pitch */
    int32_t swing_base, swing_reach; /**< cues: the random pitch each start adds */
    int falloff;                     /**< cues: INST_FALLOFF_* */
    uint32_t release_us;             /**< cues: how long a stopped sound falls to silence */
    uint8_t priority;                /**< cues: a higher one is stolen later */
    uint32_t fade_ms;                /**< tracks: how long the song fades out */
    size_t source; /**< the audio slice offset of the sample or song header the row names, 0 for a row added by hand */
} InstCue;

/** A growing list of rows. */
typedef struct {
    InstCue *rows;
    size_t count, capacity;
} InstCueList;

/**
 * Adds a row. Its loop points, pitch, falloff and fade time are 0 until the caller sets them on the new last row.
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
 * Reads the sound description of one voice record into a row.
 *
 * @param record The record, at least INST_VOICE_RECORD_BYTES bytes.
 * @param volume_presets The volume presets, 12 bytes each, volume_count of them.
 * @param volume_count How many.
 * @param pitch_presets The pitch presets, 12 bytes each, pitch_count of them.
 * @param pitch_count How many.
 * @param sound_volume The volume of the sound the record names, 0 to 127.
 * @param cue Receives the gain, pitch, swing, falloff and priority.
 * @return 0 on success, -1 with errno EILSEQ for a preset that is not there or a volume off the curve.
 */
int inst_cue_voice(const uint8_t *record, const uint8_t *volume_presets, uint32_t volume_count,
                   const uint8_t *pitch_presets, uint32_t pitch_count, unsigned sound_volume, InstCue *cue);

/** The bytes of a voice record the importer reads. */
enum { INST_VOICE_RECORD_BYTES = 22, INST_VOICE_PRESET_BYTES = 12 };

/**
 * Reads the volume and the fade time of a song header into a row.
 *
 * @param header The song header, INST_SONG_HEADER_BYTES bytes.
 * @param track Receives the gain and the fade time.
 * @return 0 on success, -1 with errno EILSEQ for a volume over 100 percent or a fade that is not a time.
 */
int inst_cue_song(const uint8_t *header, InstCue *track);

/**
 * Writes the pack path of the WAV file of one sample, named by the sample's place in the audio slice.
 *
 * @param out Receives the path.
 * @param size The capacity of out.
 * @param start The offset of the sample's frames in the audio slice.
 * @return 0 on success, -1 with errno EOVERFLOW when the path does not fit.
 */
int inst_cues_sample_path(char *out, size_t size, size_t start);

/**
 * Writes the pack path of the MIDI file of one song, named by the song's key.
 *
 * @param out Receives the path.
 * @param size The capacity of out.
 * @param id The song key.
 * @return 0 on success, -1 with errno EOVERFLOW when the path does not fit.
 */
int inst_cues_track_path(char *out, size_t size, uint32_t id);

/**
 * Writes the pack path of the header words JSON of one song, named by the song's key.
 *
 * @param out Receives the path.
 * @param size The capacity of out.
 * @param id The song key.
 * @return 0 on success, -1 with errno EOVERFLOW when the path does not fit.
 */
int inst_cues_track_meta_path(char *out, size_t size, uint32_t id);

/**
 * Reads the sound bank of the audio slice and fills both lists with one row for each sound id and each song key.
 *
 * @param slice The audio slice.
 * @param audio The slice's bytes, slice->size of them.
 * @param payloads The payloads of the slice from inst_payloads.
 * @param count How many payloads.
 * @param cues Receives one row for each sound id, must be empty.
 * @param tracks Receives one row for each song key, must be empty.
 * @return 0 on success, -1 with errno EINVAL for a bad argument, EILSEQ for a bank that does not read or names a
 * sample or song that has no file in the payload list, and ENOMEM.
 */
int inst_cues_decode(const InstPackSlice *slice, const uint8_t *audio, const InstPayload *payloads, size_t count,
                     InstCueList *cues, InstCueList *tracks);

/**
 * Builds the JSON text of the whole sound bank, the content of INST_CUES_BANK_FILE.
 *
 * @param slice The audio slice.
 * @param audio The slice's bytes, slice->size of them.
 * @param payloads The payloads of the slice from inst_payloads.
 * @param count How many payloads.
 * @param out Receives a malloc'd NUL terminated text, freed by the caller.
 * @param size Receives its length without the NUL.
 * @return 0 on success, -1 with errno EINVAL, EILSEQ for a bank that does not read whole and ENOMEM.
 */
int inst_cues_bank_build(const InstPackSlice *slice, const uint8_t *audio, const InstPayload *payloads, size_t count,
                         char **out, size_t *size);

/**
 * Builds the JSON text of the table.
 *
 * @param cues The sound effect rows.
 * @param tracks The music rows.
 * @param out Receives a malloc'd NUL terminated text, freed by the caller.
 * @param size Receives its length without the NUL.
 * @return 0 on success, -1 with errno EINVAL for a table with no cue or no track, EILSEQ for a table without a
 * required id and ENOMEM when memory is gone.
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
