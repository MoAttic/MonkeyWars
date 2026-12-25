/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Shared pieces of the audio determinism suite: checks, PCM digests, poisoned runs,
 * synthetic sounds, a music bank and a standard MIDI file writer.
 */
#ifndef AUDIO_DET_H
#define AUDIO_DET_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "audio/s_midi.h"
#include "audio/s_mixer.h"

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            (void)fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);         \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

constexpr uint64_t DET_SEED = 0xcbf29ce484222325u;
constexpr uint32_t DET_RATE = 22050;

/** One run of a scenario: builds everything it needs, returns the digest of what it heard and frees
 * everything. */
typedef uint64_t (*DetScenario)(const void *arg);

/** Folds bytes into a 64 bit FNV-1a digest. */
void det_digest(uint64_t *hash, const void *data, size_t size);

/** Runs a scenario over memory filled with 0xA5 and again over 0x5A, checks both heard the same and
 * returns it. */
uint64_t det_poisoned(DetScenario scenario, const void *arg);

/** Pulls frames from the mixer in blocks of at most block frames, folds them into hash and returns
 * the peak. */
int det_render(S_Mixer *mixer, uint64_t *hash, size_t frames, size_t block);

/** Folds pulled stereo frames into hash and returns their peak. */
int det_fold(uint64_t *hash, const int16_t *out, size_t frames);

/** Fills a buffer about to be pulled into with the poison of the run. */
void det_dirty(int16_t *out, size_t frames);

/** Writes a mono 16 bit WAV file of 44 + 2 * count bytes and returns its size. */
size_t det_wav(uint8_t *out, const int16_t *samples, size_t count, uint32_t rate);

constexpr size_t DET_BANK_FRAMES = 1024;
constexpr size_t DET_BANK_BYTES = 16 + 3 * 48;

/** Writes the bank file of det_bank, whose samples are numbered 0 to 2. */
void det_bank_file(uint8_t file[DET_BANK_BYTES]);

/** Writes one sample of the bank. */
void det_bank_wave(int16_t samples[DET_BANK_FRAMES], uint32_t id);

/** A sound of its own for every seed, made with integers only. */
typedef struct DetSound {
    MoTechPcm pcm;
    int16_t samples[2048];
} DetSound;

/** Fills a sound: a sawtooth with noise over it, mono or stereo. */
void det_sound(DetSound *sound, uint32_t seed, uint32_t channels, uint32_t rate);

/** A MoTechCvar holding one value. */
MoTechCvar det_cvar(float value);

/** The music bank: programs 0 and 1 loop forever, program 1 decays, and a percussion set plays one
 * shots. */
S_MidiBank *det_bank(void);

/** A format 1 file under construction. */
typedef struct DetSmf {
    uint8_t data[4096];
    size_t size;
    size_t track_start;
    uint32_t tick;
} DetSmf;

/** Starts a file of the given track count at 96 ticks per quarter note. */
void det_smf_begin(DetSmf *smf, uint16_t tracks);
/** Opens the next track. */
void det_smf_track(DetSmf *smf);
/** Writes a channel message at a tick not before the last one. */
void det_smf_message(DetSmf *smf, uint32_t tick, uint8_t status, uint8_t a, uint8_t b);
/** Writes a note on and its note off. */
void det_smf_note(DetSmf *smf, uint32_t tick, uint8_t channel, uint8_t key, uint8_t velocity,
                  uint32_t length);
/** Writes a tempo in microseconds per quarter note. */
void det_smf_tempo(DetSmf *smf, uint32_t tick, uint32_t microseconds);
/** Writes the importer's loop mark back to a tick; 0 repeats is a loop without end. */
void det_smf_loop(DetSmf *smf, uint32_t tick, uint32_t target, uint8_t repeats);
/** Ends the open track. */
void det_smf_end(DetSmf *smf, uint32_t tick);
/** Parses the file and binds the bank. */
S_MidiSong *det_smf_song(const DetSmf *smf, const S_MidiBank *bank);

int det_test_mixer(void);
int det_test_midi(void);
int det_test_reverb(void);
int det_test_events(void);
int det_test_matrix(uint32_t rate);

#endif
