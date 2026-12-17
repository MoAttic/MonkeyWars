/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../mixer/audio_release_assets.h"

#include <stdio.h>

#define CHECK(condition) do { \
    if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; } \
} while (0)

int main(void)
{
    _Alignas(16) uint8_t buffer[64];
    AudioReleaseHeap heap;
    audio_release_heap_init(&heap, buffer + 1, sizeof buffer - 1);
    CHECK(heap.base == buffer + 16 && heap.len == 48);
    CHECK(audio_release_heap_alloc(&heap, 1, 1) == buffer + 16);
    CHECK(audio_release_heap_alloc(&heap, 2, 16) == buffer + 32);
    CHECK(!audio_release_heap_alloc(&heap, 1, 1) && heap.count == 2);
    CHECK(!audio_release_heap_alloc(&heap, INT32_MAX, INT32_MAX));
    audio_release_heap_init(&heap, buffer, 15);
    CHECK(!audio_release_heap_alloc(&heap, 1, 15) && heap.cur == buffer);
    CHECK(!audio_release_heap_alloc(&heap, -1, 2) && heap.count == 0);
    audio_release_heap_init(&heap, buffer + 1, 14);
    CHECK(!audio_release_heap_alloc(&heap, 1, 1));

    uint8_t sequence[80] = {[3] = 68, [7] = 72, [65] = 1, [67] = 0xE0};
    AudioReleaseSequenceHeader header;
    CHECK(audio_release_sequence_header(&header, sequence, sizeof sequence));
    CHECK(header.offset[0] == 68 && header.offset[1] == 72 && header.offset[2] == 0);
    CHECK(header.division == 0x100E0);
    CHECK(!audio_release_sequence_header(&header, sequence, 67));
    sequence[7] = 80;
    CHECK(!audio_release_sequence_header(&header, sequence, sizeof sequence));
    sequence[7] = 67;
    CHECK(!audio_release_sequence_header(&header, sequence, sizeof sequence));
    sequence[7] = sequence[65] = sequence[67] = 0;
    CHECK(!audio_release_sequence_header(&header, sequence, sizeof sequence));
    CHECK(header.offset[1] == 72 && header.division == 0x100E0);

    /* the sequence table: two header words, then (start, end) pairs that begin after the table */
    uint32_t words[2 + 2 * 3] = {2, 0, 32, 40, 40, 100, 100, 101};
    AudioReleaseSequenceTable table;
    CHECK(audio_release_sequence_table_decode(&table, words, 8, 3) && table.count == 3);
    CHECK(audio_release_sequence_table_find(&table, 40) == &table.span[1] && table.span[1].end == 100);
    CHECK(!audio_release_sequence_table_find(&table, 41) && !audio_release_sequence_table_find(NULL, 32));
    CHECK(!audio_release_sequence_table_decode(&table, words, 7, 3) && table.count == 0);      /* table cut short */
    CHECK(!audio_release_sequence_table_decode(&table, words, 8, 0));
    CHECK(!audio_release_sequence_table_decode(&table, words, 8, -1));
    CHECK(!audio_release_sequence_table_decode(&table, words, 8, AUDIO_RELEASE_MAX_SEQUENCES + 1));
    CHECK(!audio_release_sequence_table_decode(&table, NULL, 8, 3) && !audio_release_sequence_table_decode(NULL, words, 8, 3));
    words[2] = 28; /* starts inside the table */
    CHECK(!audio_release_sequence_table_decode(&table, words, 8, 3));
    words[2] = 32; words[3] = 32; /* empty */
    CHECK(!audio_release_sequence_table_decode(&table, words, 8, 3));
    words[3] = 31; /* reversed */
    CHECK(!audio_release_sequence_table_decode(&table, words, 8, 3));
    words[3] = 32 + AUDIO_RELEASE_MAX_SEQUENCE_BYTES + 1; /* over the cap */
    CHECK(!audio_release_sequence_table_decode(&table, words, 8, 3));
    return 0;
}
