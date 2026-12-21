/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The game's audio heap objects on native handle words: bounded like the game's own heap, every failure changes nothing, and
 * every object is released exactly once. Run under ASan and UBSan with leak detection. */
#include "../../code/audio/s_game_heap.h"
#include "../../code/assets/asset_handle.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)

static const uint8_t *view(uint32_t word, uint32_t *size)
{
    return native_asset_handle_view(n64c_assets_global(), word, N64C_ASSET_AUDIO, size);
}

static AudioGameHeap started(int32_t bytes)
{
    return (AudioGameHeap){.base = 0x80100000u, .cur = 0x80100000u, .len = bytes};
}

static void test_take_and_bounds(void)
{
    AudioGameHeap heap = started(48);
    uint32_t size = 0;
    uint32_t a = S_GameHeapTake(&heap, 2, 8);
    CHECK(a && n64c_asset_handle_is_word(a) && heap.cur == 0x80100010u && heap.count == 1 && heap.base == 0x80100000u);
    const uint8_t *block = view(a, &size);
    CHECK(block && size == 16);
    for (uint32_t i = 0; i < size; i++) CHECK(block[i] == 0);
    CHECK(native_assets_resolve(a) == block);
    /* a failure changes nothing */
    CHECK(S_GameHeapTake(&heap, 1, 40) == 0 && heap.cur == 0x80100010u && heap.count == 1);
    CHECK(S_GameHeapTake(&heap, 0, 8) == 0 && S_GameHeapTake(&heap, 8, 0) == 0);
    CHECK(S_GameHeapTake(&heap, -1, 8) == 0 && S_GameHeapTake(&heap, 8, -1) == 0);
    CHECK(S_GameHeapTake(&heap, INT32_MAX, INT32_MAX) == 0 && heap.cur == 0x80100010u && heap.count == 1);
    uint32_t b = S_GameHeapTake(&heap, 1, 32);
    CHECK(b && b != a && heap.cur == 0x80100030u && heap.count == 2);
    CHECK(S_GameHeapTake(&heap, 1, 1) == 0 && heap.count == 2);
    CHECK(view(a, NULL) != view(b, NULL));
    /* a scene change keeps the audio objects */
    CHECK(native_asset_table_flush(n64c_assets_global()) == 0);
    CHECK(view(a, NULL) == block && view(b, NULL));
    /* starting the heap again releases what it gave */
    S_GameHeapForget(&heap);
    CHECK(view(a, NULL) == NULL && view(b, NULL) == NULL && native_assets_resolve(a) == NULL);
    CHECK(native_asset_table_live(n64c_assets_global()) == 0);
    S_GameHeapForget(&heap); /* twice is harmless */
    S_GameHeapForget(NULL);
    S_GameHeapClose();
}

static void test_fail_closed(void)
{
    CHECK(S_GameHeapTake(NULL, 1, 8) == 0);
    AudioGameHeap heap = {0};
    CHECK(S_GameHeapTake(&heap, 1, 1) == 0); /* never started */
    heap = started(0);
    CHECK(S_GameHeapTake(&heap, 1, 1) == 0);
    heap = started(-5);
    CHECK(S_GameHeapTake(&heap, 1, 1) == 0);
    heap = started(64);
    heap.cur = heap.base - 1; /* a record the game's code overwrote */
    CHECK(S_GameHeapTake(&heap, 1, 1) == 0);
    heap.cur = heap.base + 65;
    CHECK(S_GameHeapTake(&heap, 1, 1) == 0);
    heap.cur = heap.base;
    heap.count = -1;
    CHECK(S_GameHeapTake(&heap, 1, 1) == 0);
    heap.count = INT32_MAX;
    CHECK(S_GameHeapTake(&heap, 1, 1) == 0);
    heap.count = 0;
    heap.base = 0;
    CHECK(S_GameHeapTake(&heap, 1, 1) == 0);
    heap = started(64);
    CHECK(S_GameHeapTake(&heap, 1, 1) != 0);
    S_GameHeapClose();
    CHECK(native_asset_table_live(n64c_assets_global()) == 0);
}

static void test_limits(void)
{
    AudioGameHeap heap = started(1 << 20);
    uint32_t words[AUDIO_GAME_HEAP_MAX_OBJECTS];
    for (int i = 0; i < AUDIO_GAME_HEAP_MAX_OBJECTS; i++) {
        words[i] = S_GameHeapTake(&heap, 1, 1);
        CHECK(words[i] && view(words[i], NULL));
    }
    CHECK(S_GameHeapTake(&heap, 1, 1) == 0 && heap.count == AUDIO_GAME_HEAP_MAX_OBJECTS);
    /* at most four heaps at a time, and a started one is not counted twice */
    AudioGameHeap others[AUDIO_GAME_HEAP_MAX_HEAPS];
    for (int i = 0; i < AUDIO_GAME_HEAP_MAX_HEAPS; i++) others[i] = started(32);
    for (int i = 0; i < AUDIO_GAME_HEAP_MAX_HEAPS - 1; i++) CHECK(S_GameHeapTake(&others[i], 1, 16) != 0);
    CHECK(S_GameHeapTake(&others[AUDIO_GAME_HEAP_MAX_HEAPS - 1], 1, 16) == 0);
    S_GameHeapForget(&others[0]);
    others[0] = started(32);
    CHECK(S_GameHeapTake(&others[0], 1, 16) != 0);
    S_GameHeapClose();
    for (int i = 0; i < AUDIO_GAME_HEAP_MAX_OBJECTS; i++) CHECK(view(words[i], NULL) == NULL);
    CHECK(native_asset_table_live(n64c_assets_global()) == 0);
}

static void test_table_gone(void)
{
    AudioGameHeap heap = started(64);
    CHECK(S_GameHeapTake(&heap, 1, 8));
    native_assets_close(); /* releases the block */
    S_GameHeapClose(); /* nothing left to release, no crash */
    heap = started(64);
    CHECK(S_GameHeapTake(&heap, 1, 8) != 0); /* opens a table again */
    S_GameHeapClose();
    native_assets_close();
}

int main(void)
{
    CHECK(n64c_assets_open(256));
    test_take_and_bounds();
    test_fail_closed();
    test_limits();
    test_table_gone();
    puts("audio_game_heap: ok");
    return 0;
}
