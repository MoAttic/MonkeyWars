/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AUDIO_RELEASE_ASSETS_H
#define AUDIO_RELEASE_ASSETS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t *base;
    uint8_t *cur;
    int32_t len;
    int32_t count;
} AudioReleaseHeap;

void audio_release_heap_init(AudioReleaseHeap *heap, void *buffer, int32_t size);
void *audio_release_heap_alloc(AudioReleaseHeap *heap, int32_t count, int32_t size);

enum { AUDIO_RELEASE_TRACKS = 16 };
typedef struct {
    uint32_t offset[AUDIO_RELEASE_TRACKS];
    uint32_t division;
} AudioReleaseSequenceHeader;

/* Read a compact MIDI header from a bounded, original big-endian sequence. */
bool audio_release_sequence_header(AudioReleaseSequenceHeader *header, const uint8_t *data, size_t size);

/* The sequence table of the song pack: two header words, then one (start, end) byte span of the pack per sequence.
 * Decoded once into a host struct that owns its spans. */
enum { AUDIO_RELEASE_MAX_SEQUENCES = 128, AUDIO_RELEASE_MAX_SEQUENCE_BYTES = 0x01000000 };
typedef struct {
    uint32_t start, end;
} AudioReleaseSequenceSpan;
typedef struct {
    size_t count;
    AudioReleaseSequenceSpan span[AUDIO_RELEASE_MAX_SEQUENCES];
} AudioReleaseSequenceTable;

/* words holds nwords host-order words of the pack. Fails (table left empty) when count is not 1 to
 * AUDIO_RELEASE_MAX_SEQUENCES, the table does not fit in nwords, a span is empty, reversed or over
 * AUDIO_RELEASE_MAX_SEQUENCE_BYTES, or a span starts inside the table itself. */
bool audio_release_sequence_table_decode(AudioReleaseSequenceTable *table, const uint32_t *words, size_t nwords,
                                         int count);
/* The span that starts at byte start of the pack; NULL when none does. */
const AudioReleaseSequenceSpan *audio_release_sequence_table_find(const AudioReleaseSequenceTable *table,
                                                                  uint32_t start);

#endif
