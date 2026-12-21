/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Standard MIDI file parser and the integer synth that sequences a song into the mixer.
 */
#ifndef S_MIDI_H
#define S_MIDI_H

#include <stddef.h>
#include <stdint.h>

#include "motech/status.h"

constexpr size_t S_MIDI_VOICES = 16;

/**
 * A parsed song.
 * @behavior Holds every channel event of every track merged into one list ordered by tick.
 * @invariant The song is immutable after parsing, so a player may read it from another thread.
 */
typedef struct S_MidiSong S_MidiSong;

/**
 * The sequencer and synth state of one playing song.
 * @behavior Walks a song and renders its notes into an integer accumulator.
 * @invariant All mixing is integer math, so the same song yields the same bytes everywhere.
 */
typedef struct S_MidiPlayer S_MidiPlayer;

/**
 * Parses a standard MIDI file of format 0 or 1 with a ticks per quarter note division.
 * @param data The file bytes.
 * @param size The byte count.
 * @param out Receives the song.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for null input, MOTECH_ERR_FORMAT for any malformed or unsupported file
 * or MOTECH_ERR_NOMEM. No read goes past size.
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
 * @return The number of merged events.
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
 * @param loop True to restart at the end.
 * @return MOTECH_OK or MOTECH_ERR_INVALID.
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
 * Renders frames into a stereo accumulator and advances the song.
 * @param player The player.
 * @param acc Interleaved stereo int32 frames, the music is added to what is there.
 * @param frames The frame count.
 * @param gain_q12 Gain in Q12, 4096 is unity.
 */
void S_MidiRender(S_MidiPlayer *player, int32_t *acc, size_t frames, int32_t gain_q12);

#endif
