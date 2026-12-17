/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio_release_assets.h"
#include "audio_game_heap.h"
#include "release_audio_runtime.h"
#include "COMMON/ALAUXBUS_S.H"
#if __SIZEOF_POINTER__ > 4
#include "PORT/GUEST_ADDRESS.H"
#include <stdlib.h>
#endif

extern uint8_t g_runtimeHeapStart[], g_runtimeHeap[];
extern uint8_t g_resourceCacheWorker[], g_cartridgeReadWorker[];
extern int32_t Defs_GetMemorySize(void);
extern void XPlus_FillMemory(void *, int32_t, int32_t);
extern void Heap_InitializeArena(void *, void *, int32_t);
extern void Cache_StartResourceLoadWorker(void *, int32_t);
extern void Cartridge_StartReadWorker(void *, int32_t);
extern void Vhandler_InitializePagerEuroExtended(int32_t, int32_t);
extern void Cache_InitializeResourceCache(int32_t, int32_t);

void rw_audio_init_game_heap(void)
{
    uint32_t ram_bytes = Defs_GetMemorySize();
#if __SIZEOF_POINTER__ > 4
    /* The link binds these four symbols to the cartridge's KSEG0 addresses. */
    uintptr_t start = (uintptr_t)g_runtimeHeapStart;
    uint64_t end = UINT64_C(0x80000000) + ram_bytes;
    if (start < UINT32_C(0x80000000) || start >= end || end > UINT32_MAX ||
        end - start > INT32_MAX || (uintptr_t)g_runtimeHeap > UINT32_MAX ||
        (uintptr_t)g_resourceCacheWorker > UINT32_MAX || (uintptr_t)g_cartridgeReadWorker > UINT32_MAX)
        abort();
    int32_t bytes = (int32_t)(end - start);
    void *buffer = n64c_guest_to_host((uint32_t)start, bytes);
    void *heap = n64c_guest_to_host((uint32_t)(uintptr_t)g_runtimeHeap, 1);
    void *cache = n64c_guest_to_host((uint32_t)(uintptr_t)g_resourceCacheWorker, 1);
    void *cart = n64c_guest_to_host((uint32_t)(uintptr_t)g_cartridgeReadWorker, 1);
    if (!buffer || !heap || !cache || !cart) abort();
    XPlus_FillMemory(buffer, 0, bytes);
    Heap_InitializeArena(heap, buffer, bytes);
    Cache_StartResourceLoadWorker(cache, 3);
    Cartridge_StartReadWorker(cart, 4);
#else
    uintptr_t end = 0x80000000u | ram_bytes;
    int32_t bytes = end - (uintptr_t)g_runtimeHeapStart;
    XPlus_FillMemory(g_runtimeHeapStart, 0, bytes);
    Heap_InitializeArena(g_runtimeHeap, g_runtimeHeapStart, bytes);
    Cache_StartResourceLoadWorker(g_resourceCacheWorker, 3);
    Cartridge_StartReadWorker(g_cartridgeReadWorker, 4);
#endif
    Vhandler_InitializePagerEuroExtended(0, 0);
    Cache_InitializeResourceCache(0, 5);
}

_Static_assert(sizeof(ALHeap) == 16, "game heap size");
_Static_assert(offsetof(ALHeap, cur) == 4, "game heap cur offset");
_Static_assert(offsetof(ALHeap, len) == 8, "game heap len offset");
_Static_assert(offsetof(ALHeap, count) == 12, "game heap count offset");
#if __SIZEOF_POINTER__ > 4
_Static_assert(sizeof(ALHeap) == sizeof(AudioGameHeap), "game heap record size");
_Static_assert(offsetof(ALHeap, base) == offsetof(AudioGameHeap, base), "game heap record base");
_Static_assert(offsetof(ALHeap, cur) == offsetof(AudioGameHeap, cur), "game heap record cur");
_Static_assert(offsetof(ALHeap, len) == offsetof(AudioGameHeap, len), "game heap record len");
_Static_assert(offsetof(ALHeap, count) == offsetof(AudioGameHeap, count), "game heap record count");
/* Blocks the audio worker and the DMA read through RDRAM addresses stay bytes of the RDRAM heap. Objects that only the game's
 * records name (the sequence player) are native blocks named by handle words, taken from the same budget (audio_game_heap.h). */
void rw_audio_heap_init(ALHeap *heap, void *buffer, int32_t bytes)
{
    AudioReleaseHeap native;
    u32 address;
    audio_game_heap_forget((AudioGameHeap *)heap);
    *heap = (ALHeap){0};
    if (bytes <= 0 || !n64c_host_to_guest(buffer, bytes, &address)) return;
    audio_release_heap_init(&native, buffer, bytes);
    if (native.base && n64c_host_to_guest(native.base, native.len, &address)) {
        heap->base = heap->cur = address;
        heap->len = native.len;
    }
}

void *rw_audio_heap_alloc(const char *file, int line, ALHeap *heap, int32_t count, int32_t size)
{
    (void)file;
    (void)line;
    if (heap->len <= 0 || heap->count < 0 || heap->cur < heap->base ||
        heap->cur - heap->base > (u32)heap->len) return NULL;
    uint8_t *base = n64c_guest_to_host(heap->base, heap->len);
    if (!base) return NULL;
    AudioReleaseHeap native = {base, base + (heap->cur - heap->base), heap->len, heap->count};
    void *allocation = audio_release_heap_alloc(&native, count, size);
    if (allocation) {
        heap->cur = heap->base + (u32)(native.cur - base);
        heap->count = native.count;
    }
    return allocation;
}

uint32_t rw_audio_heap_handle(const char *file, int line, ALHeap *heap, int32_t count, int32_t size)
{
    (void)file;
    (void)line;
    return audio_game_heap_take((AudioGameHeap *)heap, count, size);
}
#else
_Static_assert(sizeof(AudioReleaseHeap) == sizeof(ALHeap), "native heap ABI");
void rw_audio_heap_init(AudioReleaseHeap *heap, void *buffer, int32_t bytes)
{
    audio_release_heap_init(heap, buffer, bytes);
}

void *rw_audio_heap_alloc(int file, int line, AudioReleaseHeap *heap, int32_t count, int32_t size)
{
    (void)file;
    (void)line;
    return audio_release_heap_alloc(heap, count, size);
}
#endif

typedef struct Node {
    GUEST_PTR_FIELD(struct Node *) next;
    GUEST_PTR_FIELD(struct Node *) prev;
} Node;
_Static_assert(sizeof(Node) == 8, "game link size");
_Static_assert(offsetof(Node, prev) == 4, "game link ABI");

void rw_audio_link(Node *node, Node *previous)
{
    Node *next = GUEST_GET(previous->next, Node *);
    GUEST_SET(node->next, next);
    GUEST_SET(node->prev, previous);
    if (next) GUEST_SET(next->prev, node);
    GUEST_SET(previous->next, node);
}

void rw_audio_unlink(Node *node)
{
    Node *before = GUEST_GET(node->prev, Node *);
    Node *after = GUEST_GET(node->next, Node *);
    if (before) GUEST_SET(before->next, after);
    if (after) GUEST_SET(after->prev, before);
}

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_audioHeap;
#else
extern ALHeap *g_audioHeap;
#endif

void rw_audio_start_worker(ALSynConfig *config, int priority, void *timing)
{
    (void)timing;
    config->outputRate = 22050;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_audioHeap, GUEST_GET(config->heap, ALHeap *));
#else
    g_audioHeap = config->heap;
#endif
    release_audio_start_worker(config->maxPVoices, config->fxType, GUEST_GET(config->params, const int32_t *), priority);
}
