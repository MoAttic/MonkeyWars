/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio_release_assets.h"

enum { AUDIO_HEAP_ALIGN = 16 };

void audio_release_heap_init(AudioReleaseHeap *heap, void *buffer, int32_t size)
{
    *heap = (AudioReleaseHeap){0};
    if (!buffer || size <= 0) return;
    const size_t skip = (-(uintptr_t)buffer) & (AUDIO_HEAP_ALIGN - 1);
    if ((size_t)size <= skip) return;
    heap->base = heap->cur = (uint8_t *)buffer + skip;
    heap->len = size - (int32_t)skip;
}

void *audio_release_heap_alloc(AudioReleaseHeap *heap, int32_t count, int32_t size)
{
    if (!heap->base || count <= 0 || size <= 0 || heap->count == INT32_MAX) return NULL;
    const size_t used = (size_t)(heap->cur - heap->base);
    const size_t available = (size_t)heap->len - used;
    if ((size_t)count > available / (size_t)size) return NULL;
    const size_t bytes = (size_t)count * (size_t)size;
    const size_t aligned = (bytes + AUDIO_HEAP_ALIGN - 1) & ~(size_t)(AUDIO_HEAP_ALIGN - 1);
    if (aligned > available) return NULL;
    void *allocation = heap->cur;
    heap->cur += aligned;
    heap->count++;
    return allocation;
}

static uint32_t read_be32(const uint8_t *data)
{
    return (uint32_t)data[0] << 24 | (uint32_t)data[1] << 16 |
           (uint32_t)data[2] << 8 | data[3];
}

bool audio_release_sequence_table_decode(AudioReleaseSequenceTable *table, const uint32_t *words, size_t nwords,
                                         int count)
{
    if (!table) return false;
    table->count = 0;
    if (!words || count < 1 || count > AUDIO_RELEASE_MAX_SEQUENCES || nwords < 2 + 2 * (size_t)count) return false;
    const uint32_t tableBytes = 4 * (2 + 2 * (uint32_t)count);
    AudioReleaseSequenceTable result = {.count = (size_t)count};
    for (size_t i = 0; i < (size_t)count; i++) {
        uint32_t start = words[2 + 2 * i], end = words[3 + 2 * i];
        if (start < tableBytes || end <= start || end - start > AUDIO_RELEASE_MAX_SEQUENCE_BYTES) return false;
        result.span[i] = (AudioReleaseSequenceSpan){start, end};
    }
    *table = result;
    return true;
}

const AudioReleaseSequenceSpan *audio_release_sequence_table_find(const AudioReleaseSequenceTable *table,
                                                                  uint32_t start)
{
    for (size_t i = 0; table && i < table->count; i++)
        if (table->span[i].start == start) return &table->span[i];
    return NULL;
}

bool audio_release_sequence_header(AudioReleaseSequenceHeader *header, const uint8_t *data, size_t size)
{
    enum { HEADER_BYTES = 4 * (AUDIO_RELEASE_TRACKS + 1) };
    if (!header || !data || size < HEADER_BYTES) return false;
    AudioReleaseSequenceHeader result = {.division = read_be32(data + HEADER_BYTES - 4)};
    if (!result.division) return false;
    for (size_t track = 0; track < AUDIO_RELEASE_TRACKS; track++) {
        uint32_t offset = read_be32(data + track * 4);
        if (offset && (offset < HEADER_BYTES || offset >= size)) return false;
        result.offset[track] = offset;
    }
    *header = result;
    return true;
}
