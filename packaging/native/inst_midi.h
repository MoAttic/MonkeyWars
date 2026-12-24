/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_MIDI_H
#define INST_MIDI_H
/* A compact song sequence as an editable standard MIDI file (format 1, one track for each
 * compact track), and the song's header words as a small JSON file.
 *
 * The compact sequence is a 68 byte header of sixteen big endian track offsets and the division,
 * then the tracks: delta times, channel events (a note on carries its length), tempo, end of track,
 * track ids and loops, with runs of earlier bytes copied by 0xfe markers. The MIDI file holds the
 * notes as note on and note off pairs. The ids and loops ride in sequencer specific meta events
 * that begin with the bytes MWSQ, and so does the compact slot of each track. The original sequence
 * rides in one more such event. Read back with the file unchanged it gives the original bytes.
 * Edited, or saved by an editor that drops the event, the file is encoded again without copy
 * markers and must fit the room the cartridge's tables give the sequence. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { INST_SONG_HEADER_BYTES = 8 };

/**
 * Writes the MIDI file of a compact sequence.
 *
 * @param seq The sequence, header and tracks.
 * @param size Its length.
 * @param keep Whether the original sequence rides in the file so that an unchanged file reads back
 * exactly.
 * @param out Receives the file, a malloc'd buffer the caller frees.
 * @param out_size Receives its length.
 * @return 0 on success, -1 for a sequence that is not sound or has an event the file cannot hold.
 */
int inst_midi_write(const uint8_t *seq, size_t size, bool keep, uint8_t **out, size_t *out_size);

/**
 * Reads a MIDI file back to a compact sequence of a given room.
 *
 * @param mid The file.
 * @param size Its length.
 * @param room The sequence's length, which the cartridge's tables fix.
 * @param seq Receives room bytes, the sequence followed by zeros.
 * @return 0 on success, -1 for a file that is not a MIDI file, has more than sixteen tracks, loops
 * to an event that is not there or encodes to more than room bytes.
 */
int inst_midi_read(const uint8_t *mid, size_t size, size_t room, uint8_t *seq);

/**
 * Tells whether a compact sequence plays without end.
 *
 * @param seq The sequence, header and tracks.
 * @param size Its length.
 * @return 1 when a track has a loop without end, 0 when the song ends by itself, -1 for a sequence that is not sound.
 */
int inst_midi_loops(const uint8_t *seq, size_t size);

/**
 * Writes the JSON of a song's eight header bytes: the volume word in percent, the fade time as the upper halfword of a
 * float of seconds, and the last halfword.
 *
 * @param header The big endian header.
 * @param out Receives the text, a malloc'd buffer the caller frees.
 * @param out_size Receives its length.
 * @return 0 on success, -1 when out of memory.
 */
int inst_song_json_write(const uint8_t header[INST_SONG_HEADER_BYTES], char **out,
                         size_t *out_size);

/**
 * Reads the header bytes back from the JSON.
 *
 * @param text The file.
 * @param size Its length.
 * @param header Receives the eight big endian bytes.
 * @return 0 on success, -1 when a field is missing or does not fit.
 */
int inst_song_json_read(const char *text, size_t size, uint8_t header[INST_SONG_HEADER_BYTES]);
#endif
