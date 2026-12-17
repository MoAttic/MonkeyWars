/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "COMMON/SLOTRECATCV1.H"
#include "FRONTEND/ARCHIVEDATA.H"
#include "assets/asset_handle.h"
#include "mixer/audio_game_heap.h"
#undef NDEBUG
#include <assert.h>
#include <string.h>

/* Stubs of the archive reader the menu loader links against. */
t_resource g_frontendResourceState;
s16 g_frontendResourceTextureCount = 8;
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_frontendResourceScreenFlags;
#else
static u16 flags_storage[2];
u16 *g_frontendResourceScreenFlags = flags_storage;
#endif
void *Node_GetScreenData(s32 index) { (void)index; return 0; }
void Node_AcquireArchiveEntry(s32 index) { (void)index; }

void rw_audio_heap_init(ALHeap *, void *, int);
void *rw_audio_heap_alloc(const char *, int, ALHeap *, int, int);
unsigned rw_audio_heap_handle(const char *, int, ALHeap *, int, int);

void test_game_guest_records(unsigned char *ram) {
    ALHeap heap;
    /* The widget pages are built from the native descriptors (shim/tests/test_ui_archive.c covers the build, the
     * link checks and the type 8 references). The audio heap records stay here. */
    rw_audio_heap_init(&heap, ram + 1, 47);
    assert(heap.base == n64c_guest_word(ram + 16) && heap.len == 32);
    assert(rw_audio_heap_alloc(0, 0, &heap, 2, 8) == ram + 16);
    assert(rw_audio_heap_alloc(0, 0, &heap, 1, 17) == 0 && heap.count == 1);
    assert(rw_audio_heap_alloc(0, 0, &heap, 1, 16) == ram + 32);
    heap.cur += 16;
    assert(rw_audio_heap_alloc(0, 0, &heap, 1, 1) == 0 && heap.count == 2);
    rw_audio_heap_init(&heap, &heap, sizeof(heap));
    assert(!heap.base && !heap.count);

    /* an object that only a record names is a native block named by a handle word, charged to the same budget */
    assert(n64c_assets_open(64));
    rw_audio_heap_init(&heap, ram + 1, 79);
    assert(heap.len == 64);
    u32 first = rw_audio_heap_handle(0, 0, &heap, 1, 24);
    assert(first && n64c_asset_handle_is_word(first) && n64c_guest_pointer(first) && heap.cur == heap.base + 32 && heap.count == 1);
    assert(rw_audio_heap_alloc(0, 0, &heap, 1, 16) == ram + 48 && heap.count == 2); /* RDRAM objects follow it */
    assert(rw_audio_heap_handle(0, 0, &heap, 1, 32) == 0 && heap.count == 2);
    rw_audio_heap_init(&heap, ram + 1, 47); /* started again: the object is released, its word is stale */
    assert(!n64c_guest_pointer(first));
    audio_game_heap_close();
    n64c_assets_close();
}
