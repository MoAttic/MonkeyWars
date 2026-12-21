/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../../code/audio/s_release_assets.h"

#include <stdio.h>

#define CHECK(condition) do { \
    if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; } \
} while (0)

int main(void)
{
    _Alignas(16) uint8_t buffer[64];
    AudioReleaseHeap heap;
    S_ReleaseHeapInit(&heap, buffer + 1, sizeof buffer - 1);
    CHECK(heap.base == buffer + 16 && heap.len == 48);
    CHECK(S_ReleaseHeapAlloc(&heap, 1, 1) == buffer + 16);
    CHECK(S_ReleaseHeapAlloc(&heap, 2, 16) == buffer + 32);
    CHECK(!S_ReleaseHeapAlloc(&heap, 1, 1) && heap.count == 2);
    CHECK(!S_ReleaseHeapAlloc(&heap, INT32_MAX, INT32_MAX));
    S_ReleaseHeapInit(&heap, buffer, 15);
    CHECK(!S_ReleaseHeapAlloc(&heap, 1, 15) && heap.cur == buffer);
    CHECK(!S_ReleaseHeapAlloc(&heap, -1, 2) && heap.count == 0);
    S_ReleaseHeapInit(&heap, buffer + 1, 14);
    CHECK(!S_ReleaseHeapAlloc(&heap, 1, 1));

    uint8_t sequence[80] = {[3] = 68, [7] = 72, [65] = 1, [67] = 0xE0};
    AudioReleaseSequenceHeader header;
    CHECK(S_ReleaseSequenceHeader(&header, sequence, sizeof sequence));
    CHECK(header.offset[0] == 68 && header.offset[1] == 72 && header.offset[2] == 0);
    CHECK(header.division == 0x100E0);
    CHECK(!S_ReleaseSequenceHeader(&header, sequence, 67));
    sequence[7] = 80;
    CHECK(!S_ReleaseSequenceHeader(&header, sequence, sizeof sequence));
    sequence[7] = 67;
    CHECK(!S_ReleaseSequenceHeader(&header, sequence, sizeof sequence));
    sequence[7] = sequence[65] = sequence[67] = 0;
    CHECK(!S_ReleaseSequenceHeader(&header, sequence, sizeof sequence));
    CHECK(header.offset[1] == 72 && header.division == 0x100E0);

    /* the sequence table: two header words, then (start, end) pairs that begin after the table */
    uint32_t words[2 + 2 * 3] = {2, 0, 32, 40, 40, 100, 100, 101};
    AudioReleaseSequenceTable table;
    CHECK(S_ReleaseSequenceTableDecode(&table, words, 8, 3) && table.count == 3);
    CHECK(S_ReleaseSequenceTableFind(&table, 40) == &table.span[1] && table.span[1].end == 100);
    CHECK(!S_ReleaseSequenceTableFind(&table, 41) && !S_ReleaseSequenceTableFind(NULL, 32));
    CHECK(!S_ReleaseSequenceTableDecode(&table, words, 7, 3) && table.count == 0);      /* table cut short */
    CHECK(!S_ReleaseSequenceTableDecode(&table, words, 8, 0));
    CHECK(!S_ReleaseSequenceTableDecode(&table, words, 8, -1));
    CHECK(!S_ReleaseSequenceTableDecode(&table, words, 8, AUDIO_RELEASE_MAX_SEQUENCES + 1));
    CHECK(!S_ReleaseSequenceTableDecode(&table, NULL, 8, 3) && !S_ReleaseSequenceTableDecode(NULL, words, 8, 3));
    words[2] = 28; /* starts inside the table */
    CHECK(!S_ReleaseSequenceTableDecode(&table, words, 8, 3));
    words[2] = 32; words[3] = 32; /* empty */
    CHECK(!S_ReleaseSequenceTableDecode(&table, words, 8, 3));
    words[3] = 31; /* reversed */
    CHECK(!S_ReleaseSequenceTableDecode(&table, words, 8, 3));
    words[3] = 32 + AUDIO_RELEASE_MAX_SEQUENCE_BYTES + 1; /* over the cap */
    CHECK(!S_ReleaseSequenceTableDecode(&table, words, 8, 3));
    return 0;
}
