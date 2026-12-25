/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Standard MIDI file parser, the cartridge instrument bank and the sampler that sequences a song into the mixer.
 */
#ifndef S_MIDI_H
#define S_MIDI_H

#include <stddef.h>
#include <stdint.h>

#include "motech/status.h"

constexpr size_t S_MIDI_VOICES = 64;

/**
 * A parsed song.
 * @behavior Holds the events of each track in file order, every note with its length. The loop marks the importer writes
 * send their own track back to an earlier event, so tracks of different lengths each repeat on their own.
 * @invariant The song is immutable after parsing, so a player may read it from another thread.
 */
typedef struct S_MidiSong S_MidiSong;

/**
 * The sequencer and synth state of one playing song.
 * @behavior Walks the tracks of a song and renders its notes. Volume, expression, pan, effect send, pitch bend and
 * pressure act on a note as the cartridge's sequence player applies them, and the product of its volumes is squared.
 */
typedef struct S_MidiPlayer S_MidiPlayer;

/**
 * The instrument bank of the cartridge's music: every instrument's sounds with their key and velocity maps, root keys,
 * envelopes and loop points, and the decoded samples they play.
 * @behavior Selects the sound a note plays and holds the PCM it reads.
 * @invariant The bank is immutable after loading, so a player may read it from the audio thread.
 */
typedef struct S_MidiBank S_MidiBank;

/**
 * Loads the decoded PCM of one sample of the bank.
 * @param user The caller's context.
 * @param sample_id The sample the bank file names.
 * @param pcm Receives a malloc'd mono 16 bit buffer, which the bank takes and frees.
 * @param frames Receives the sample count.
 * @param rate Receives the rate the sample plays at for its root key: the cartridge synth's output rate, which the
 * importer writes in each sample's WAV header.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
typedef int (*S_MidiSampleLoader)(void *user, uint32_t sample_id, int16_t **pcm, size_t *frames, uint32_t *rate);

/**
 * Decodes a mono 16 bit PCM WAV file.
 * @param wav The file bytes. Chunks after the data chunk are ignored.
 * @param size The byte count.
 * @param pcm Receives a malloc'd buffer the caller frees.
 * @param frames Receives the sample count.
 * @param rate Receives the sample rate of the fmt chunk.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for null input, MOTECH_ERR_FORMAT for any other file or a rate outside 4000 to
 * 96000 Hz, or MOTECH_ERR_NOMEM.
 */
[[nodiscard]] int S_MidiWavDecode(const void *wav, size_t size, int16_t **pcm, size_t *frames, uint32_t *rate);

/**
 * Computes how fast a voice reads its sample: the sample's rate over the output rate, shifted by a pitch in cents. The
 * cartridge's sequence player pitches a voice by its cents ratio alone, at the synth's output rate, and never reads the
 * bank's own sampleRate field.
 * @param sample_rate The rate the sample plays at for its root key, 4000 to 96000.
 * @param output_rate The output rate, 8000 to 192000.
 * @param cents The note distance from the root key in cents plus the detune.
 * @return The step in 32.32 fixed point samples per output frame.
 */
[[nodiscard]] uint64_t S_MidiPitchStep(uint32_t sample_rate, uint32_t output_rate, int32_t cents);

/**
 * Loads the music bank from its pack file and the samples it names.
 * @param def The bank file bytes (data/music/bank.bin).
 * @param size The byte count.
 * @param load Reads each sample.
 * @param user The context passed to load.
 * @param out Receives the bank.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_FORMAT for a malformed bank file or a loop outside its sample, the
 * status of a failed sample load or MOTECH_ERR_NOMEM. Nothing is left half loaded.
 */
[[nodiscard]] int S_MidiBankLoad(const void *def, size_t size, S_MidiSampleLoader load, void *user, S_MidiBank **out);

/**
 * Frees a bank. No song may still use it.
 * @param bank The bank, may be null.
 */
void S_MidiBankFree(S_MidiBank *bank);

/**
 * Binds the instruments a song plays. A song cannot start without one.
 * @param song The song.
 * @param bank The bank, borrowed until the song is freed.
 */
void S_MidiSongSetBank(S_MidiSong *song, const S_MidiBank *bank);

/**
 * Tells whether a song has an instrument bank.
 * @param song The song.
 * @return True when the song can start.
 */
bool S_MidiSongHasBank(const S_MidiSong *song);

/**
 * Parses a standard MIDI file of format 0 or 1 with a ticks per quarter note division.
 * @param data The file bytes.
 * @param size The byte count.
 * @param out Receives the song.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for null input, MOTECH_ERR_FORMAT for any malformed or unsupported file,
 * a tempo under one microsecond a tick included, or MOTECH_ERR_NOMEM. No read goes past size.
 */
[[nodiscard]] int S_MidiParse(const void *data, size_t size, S_MidiSong **out);

/**
 * Frees a song.
 * @param song The song, may be null. No player may still use it.
 */
void S_MidiFree(S_MidiSong *song);

/**
 * Counts the events of a song.
 * @param song The song.
 * @return The number of events of every track, a note and its end counted once.
 */
size_t S_MidiEventCount(const S_MidiSong *song);

/**
 * Gives the length of a song.
 * @param song The song.
 * @return The length in ticks, end of track marks included.
 */
uint32_t S_MidiLengthTicks(const S_MidiSong *song);

/**
 * Creates a player.
 * @param sample_rate The output rate in Hz, 8000 to 192000.
 * @return The player, or null on a bad rate or no memory.
 */
[[nodiscard]] S_MidiPlayer *S_MidiPlayerCreate(uint32_t sample_rate);

/**
 * Destroys a player. The song it plays stays with its owner.
 * @param player The player, may be null.
 */
void S_MidiPlayerDestroy(S_MidiPlayer *player);

/**
 * Starts a song from its first tick and releases every sounding note.
 * @param player The player.
 * @param song The song, borrowed until it is replaced, stopped or the player is destroyed.
 * @param loop True to restart once every track has ended. A track with a loop without end never does.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, or MOTECH_ERR_CONTRACT when the song has no bank.
 */
int S_MidiPlayerStart(S_MidiPlayer *player, const S_MidiSong *song, bool loop);

/**
 * Stops the song and silences every note at once.
 * @param player The player.
 */
void S_MidiPlayerStop(S_MidiPlayer *player);

/**
 * Tells whether a song still plays.
 * @param player The player.
 * @return True while a song runs or a note still sounds.
 */
bool S_MidiPlayerActive(const S_MidiPlayer *player);

/**
 * Renders frames into the direct mix and the effect send and advances the song.
 * @param player The player.
 * @param mix Interleaved stereo frames in 16 bit units, the music is added to what is there.
 * @param send One effect send sample a frame, the music's share is added to what is there.
 * @param frames The frame count.
 * @param gain Linear gain, 1 is unity. A gain that is not finite renders nothing and leaves the song where it is.
 */
void S_MidiRender(S_MidiPlayer *player, float *mix, float *send, size_t frames, float gain);

#endif
