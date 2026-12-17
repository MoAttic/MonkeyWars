/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio_game_heap.h"
#include "assets/asset_handle.h"
#include <stdlib.h>

typedef struct {
    const AudioGameHeap *key;
    uint32_t words[AUDIO_GAME_HEAP_MAX_OBJECTS];
    unsigned count;
} Registered;

static Registered heaps[AUDIO_GAME_HEAP_MAX_HEAPS];

static void release_block(void *owner) { free(owner); }

static Registered *find(const AudioGameHeap *heap)
{
    if (!heap) return NULL;
    for (unsigned i = 0; i < AUDIO_GAME_HEAP_MAX_HEAPS; i++)
        if (heaps[i].key == heap) return &heaps[i];
    return NULL;
}

static void drop(Registered *r)
{
    N64cAssetTable *table = n64c_assets_global();
    for (unsigned i = 0; table && i < r->count; i++) n64c_asset_handle_unbind(table, r->words[i]);
    *r = (Registered){0};
}

void audio_game_heap_forget(const AudioGameHeap *heap)
{
    Registered *r = find(heap);
    if (r) drop(r);
}

uint32_t audio_game_heap_take(AudioGameHeap *heap, int32_t count, int32_t size)
{
    if (!heap || count <= 0 || size <= 0 || heap->len <= 0 || heap->count < 0 || heap->count == INT32_MAX ||
        heap->base == 0 || heap->cur < heap->base || heap->cur - heap->base > (uint32_t)heap->len) return 0;
    const size_t available = (size_t)heap->len - (heap->cur - heap->base);
    if ((size_t)count > available / (size_t)size) return 0;
    const size_t bytes = (size_t)count * (size_t)size;
    const size_t aligned = (bytes + AUDIO_GAME_HEAP_ALIGN - 1) & ~(size_t)(AUDIO_GAME_HEAP_ALIGN - 1);
    if (aligned > available || !n64c_assets_open(AUDIO_GAME_HEAP_SLOTS)) return 0;
    Registered *r = find(heap);
    for (unsigned i = 0; !r && i < AUDIO_GAME_HEAP_MAX_HEAPS; i++)
        if (!heaps[i].key) r = &heaps[i];
    if (!r || r->count == AUDIO_GAME_HEAP_MAX_OBJECTS) return 0;
    uint8_t *block = calloc(1, aligned);
    if (!block) return 0;
    uint32_t word = n64c_asset_handle_bind(n64c_assets_global(), N64C_ASSET_AUDIO, block, release_block, block,
                                           (uint32_t)aligned);
    if (!word) {
        free(block);
        return 0;
    }
    r->key = heap;
    r->words[r->count++] = word;
    heap->cur += (uint32_t)aligned;
    heap->count++;
    return word;
}

void audio_game_heap_close(void)
{
    for (unsigned i = 0; i < AUDIO_GAME_HEAP_MAX_HEAPS; i++)
        if (heaps[i].key) drop(&heaps[i]);
}
