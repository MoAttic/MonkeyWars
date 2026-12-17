/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Objects of the game's audio heap that only the game's records name (slice 2E, native 64 bit without the SDK). The game keeps
 * a heap as the 16 byte record ALHeap and takes objects from it. Blocks that the audio worker or the DMA reads through RDRAM
 * addresses stay bytes of the RDRAM heap. An object that only a record names is instead its own zeroed block on the native
 * heap, bound as an audio handle word (shim/assets/asset_handle.h) that the guest pointer conversion resolves to the block.
 * It is charged to the same record budget as an RDRAM object, so the heap is exactly as bounded as the game made it. Every
 * object is released when its heap is started again or when the audio closes, and a word that outlives it resolves to
 * nothing. */
#ifndef AUDIO_GAME_HEAP_H
#define AUDIO_GAME_HEAP_H
#include <stdint.h>

/* The game's ALHeap record: base and cur are guest addresses of the RDRAM arena (cur - base bytes are taken), len the bytes
 * it may give, count the objects given. */
typedef struct {
    uint32_t base, cur;
    int32_t len, count;
} AudioGameHeap;

enum {
    AUDIO_GAME_HEAP_ALIGN = 16,
    AUDIO_GAME_HEAP_MAX_OBJECTS = 64, /* handle objects per heap */
    AUDIO_GAME_HEAP_MAX_HEAPS = 4,
    AUDIO_GAME_HEAP_SLOTS = 8192 /* the process handle table, opened here when nobody has */
};

/* Takes count objects of size bytes as one native block rounded up to 16 and charges the record: its handle word, or 0 for a
 * record that was not started (no base or no len), a count or size under 1, a record the game overwrote out of range, a
 * request past the bytes left, a heap with all its handle objects given, a fifth heap, or no memory. A failure changes
 * nothing. */
uint32_t audio_game_heap_take(AudioGameHeap *heap, int32_t count, int32_t size);
/* Releases the handle objects of heap (it is being started again). Other heaps and NULL are left alone. */
void audio_game_heap_forget(const AudioGameHeap *heap);
/* Releases the handle objects of every heap. */
void audio_game_heap_close(void);
#endif
