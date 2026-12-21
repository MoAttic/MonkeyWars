/* SPDX-License-Identifier: GPL-3.0-or-later */
/* code/assets/asset_handle: a handle names one section of a native asset, and a stale, forged, wrong kind or out of range
 * word fails closed. Run under ASan and UBSan, where a leak or an overread fails the test. */
#include "../../code/assets/asset_handle.h"
#include "../core/n64c_memory.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)

static int g_released;
static void *g_last;
static void release_count(void *owner) { g_released++; g_last = owner; }

static void test_bind_view(void)
{
    uint8_t bytes[16] = {0};
    int owner;
    Pack_AssetTable *table = pack_asset_table_create(4);
    CHECK(table);
    uint32_t word = pack_asset_handle_bind(table, PACK_ASSET_LEVEL, &owner, release_count, bytes + 4, 8);
    CHECK(word);
    CHECK(n64c_asset_handle_is_word(word));
    CHECK((word & 0xFF000000u) == 0xCA000000u);
    CHECK((word & 0xFFFFu) >= 1u);
    uint32_t size = 99;
    CHECK(pack_asset_handle_view(table, word, PACK_ASSET_LEVEL, &size) == bytes + 4);
    CHECK(size == 8);
    CHECK(pack_asset_handle_view(table, word, (Pack_AssetKind)0, NULL) == bytes + 4);
    CHECK(pack_asset_handle_owner(table, word) == &owner);
    CHECK(pack_asset_table_live(table) == 1);
    /* a wrong kind fails closed and says size 0 */
    size = 99;
    CHECK(pack_asset_handle_view(table, word, PACK_ASSET_NAV, &size) == NULL);
    CHECK(size == 0);
    g_released = 0;
    pack_asset_table_destroy(table);
    CHECK(g_released == 1 && g_last == &owner);
}

static void test_bounds(void)
{
    uint8_t bytes[8];
    int owner;
    Pack_AssetTable *table = pack_asset_table_create(2);
    uint32_t word = pack_asset_handle_bind(table, PACK_ASSET_ACTOR, &owner, release_count, bytes, 8);
    CHECK(word);
    CHECK(pack_asset_handle_at(table, word, 0, 8) == bytes);
    CHECK(pack_asset_handle_at(table, word, 8, 0) == bytes + 8); /* one past the end, empty */
    CHECK(pack_asset_handle_at(table, word, 4, 4) == bytes + 4);
    CHECK(pack_asset_handle_at(table, word, 4, 5) == NULL);
    CHECK(pack_asset_handle_at(table, word, 9, 0) == NULL);
    CHECK(pack_asset_handle_at(table, word, 0xFFFFFFFFu, 2) == NULL); /* offset + bytes wraps */
    CHECK(pack_asset_handle_at(table, word, 2, 0xFFFFFFFFu) == NULL);
    pack_asset_table_destroy(table);
}

static void test_stale_and_forged(void)
{
    uint8_t bytes[8];
    int owner;
    Pack_AssetTable *table = pack_asset_table_create(2);
    uint32_t word = pack_asset_handle_bind(table, PACK_ASSET_NAV, &owner, release_count, bytes, 8);
    g_released = 0;
    CHECK(pack_asset_handle_unbind(table, word));
    CHECK(g_released == 1);
    CHECK(pack_asset_table_live(table) == 0);
    /* the released word never resolves again, and a second unbind releases nothing */
    CHECK(pack_asset_handle_view(table, word, (Pack_AssetKind)0, NULL) == NULL);
    CHECK(pack_asset_handle_at(table, word, 0, 1) == NULL);
    CHECK(pack_asset_handle_owner(table, word) == NULL);
    CHECK(!pack_asset_handle_unbind(table, word));
    CHECK(g_released == 1);
    /* the same slot rebound gets a new generation, so the old word stays dead */
    uint32_t again = pack_asset_handle_bind(table, PACK_ASSET_NAV, &owner, release_count, bytes, 8);
    uint32_t again2 = pack_asset_handle_bind(table, PACK_ASSET_NAV, &owner, release_count, bytes, 8);
    CHECK(again && again2 && again != again2);
    CHECK(pack_asset_handle_unbind(table, again));
    CHECK(pack_asset_handle_unbind(table, again2));
    uint32_t third = pack_asset_handle_bind(table, PACK_ASSET_NAV, &owner, release_count, bytes, 8);
    uint32_t fourth = pack_asset_handle_bind(table, PACK_ASSET_NAV, &owner, release_count, bytes, 8);
    CHECK(third != again && fourth != again2 && third != word && fourth != word);
    CHECK(pack_asset_handle_view(table, again, (Pack_AssetKind)0, NULL) == NULL);
    CHECK(pack_asset_handle_view(table, again2, (Pack_AssetKind)0, NULL) == NULL);
    CHECK(pack_asset_handle_view(table, third, (Pack_AssetKind)0, NULL) == bytes);
    /* forged words: wrong tag, null, slot 0, slot past the table, generation 0 */
    CHECK(!n64c_asset_handle_is_word(0));
    CHECK(!n64c_asset_handle_is_word(0x80000000u));
    CHECK(!n64c_asset_handle_is_word(0xCE000001u)); /* a pin word */
    CHECK(!n64c_asset_handle_is_word(0xCB000001u)); /* a callback token */
    CHECK(pack_asset_handle_view(table, 0, (Pack_AssetKind)0, NULL) == NULL);
    CHECK(pack_asset_handle_view(table, 0x80000100u, (Pack_AssetKind)0, NULL) == NULL);
    CHECK(pack_asset_handle_view(table, 0xCE000001u, (Pack_AssetKind)0, NULL) == NULL);
    CHECK(pack_asset_handle_view(table, 0xCA010000u, (Pack_AssetKind)0, NULL) == NULL); /* slot 0 */
    CHECK(pack_asset_handle_view(table, 0xCA010003u, (Pack_AssetKind)0, NULL) == NULL); /* slot 3 of 2 */
    CHECK(pack_asset_handle_view(table, 0xCA00FFFFu, (Pack_AssetKind)0, NULL) == NULL);
    CHECK(pack_asset_handle_view(table, (third & 0xFF00FFFFu), (Pack_AssetKind)0, NULL) == NULL); /* generation 0 */
    CHECK(!pack_asset_handle_unbind(table, 0xCA010003u));
    CHECK(!pack_asset_handle_unbind(NULL, third));
    pack_asset_table_destroy(table);
}

static void test_full_and_bad_input(void)
{
    uint8_t bytes[4];
    int owner;
    CHECK(pack_asset_table_create(0) == NULL);
    CHECK(pack_asset_table_create(PACK_ASSET_HANDLE_MAX_SLOTS + 1u) == NULL);
    Pack_AssetTable *table = pack_asset_table_create(2);
    g_released = 0;
    CHECK(pack_asset_handle_bind(NULL, PACK_ASSET_LEVEL, &owner, release_count, bytes, 4) == 0);
    CHECK(pack_asset_handle_bind(table, PACK_ASSET_LEVEL, &owner, NULL, bytes, 4) == 0);
    CHECK(pack_asset_handle_bind(table, PACK_ASSET_LEVEL, &owner, release_count, NULL, 4) == 0);
    CHECK(pack_asset_handle_bind(table, PACK_ASSET_LEVEL, &owner, release_count, bytes, 0) == 0);
    CHECK(pack_asset_handle_bind(table, (Pack_AssetKind)0, &owner, release_count, bytes, 4) == 0);
    CHECK(pack_asset_handle_bind(table, (Pack_AssetKind)9, &owner, release_count, bytes, 4) == 0);
    CHECK(g_released == 0); /* a refused bind never releases: the caller keeps its reference */
    uint32_t a = pack_asset_handle_bind(table, PACK_ASSET_LEVEL, &owner, release_count, bytes, 4);
    uint32_t b = pack_asset_handle_bind(table, PACK_ASSET_LEVEL, &owner, release_count, bytes, 4);
    CHECK(a && b && a != b);
    CHECK(pack_asset_handle_bind(table, PACK_ASSET_LEVEL, &owner, release_count, bytes, 4) == 0); /* full */
    CHECK(g_released == 0);
    CHECK(pack_asset_handle_unbind(table, a));
    CHECK(pack_asset_handle_bind(table, PACK_ASSET_LEVEL, &owner, release_count, bytes, 4) != 0); /* room again */
    pack_asset_table_destroy(table);
    CHECK(g_released == 3);
    pack_asset_table_destroy(NULL);
    CHECK(pack_asset_table_flush(NULL) == 0);
    CHECK(pack_asset_table_live(NULL) == 0);
}

static void test_generation_wrap_and_flush(void)
{
    uint8_t bytes[4];
    int owner;
    Pack_AssetTable *table = pack_asset_table_create(1);
    uint32_t first = pack_asset_handle_bind(table, PACK_ASSET_LEVEL, &owner, release_count, bytes, 4);
    CHECK(first);
    CHECK(pack_asset_handle_unbind(table, first));
    /* walk the one slot's generation round: no word is ever generation 0, and the previous word never matches */
    uint32_t previous = first;
    for (int i = 0; i < 600; i++) {
        uint32_t word = pack_asset_handle_bind(table, PACK_ASSET_LEVEL, &owner, release_count, bytes, 4);
        CHECK(word);
        CHECK(((word >> 16) & 0xFFu) != 0);
        CHECK(word != previous);
        CHECK(pack_asset_handle_view(table, previous, (Pack_AssetKind)0, NULL) == NULL);
        CHECK(pack_asset_handle_view(table, word, (Pack_AssetKind)0, NULL) == bytes);
        CHECK(pack_asset_handle_unbind(table, word));
        previous = word;
    }
    /* flush releases every live binding once and kills every word */
    uint32_t live = pack_asset_handle_bind(table, PACK_ASSET_LEVEL, &owner, release_count, bytes, 4);
    g_released = 0;
    CHECK(pack_asset_table_flush(table) == 1);
    CHECK(g_released == 1);
    CHECK(pack_asset_handle_view(table, live, (Pack_AssetKind)0, NULL) == NULL);
    CHECK(pack_asset_table_flush(table) == 0);
    CHECK(pack_asset_table_live(table) == 0);
    pack_asset_table_destroy(table);
}

/* An audio object outlives a scene change: flush leaves it, unbind and destroy release it once. */
static void test_audio_kind(void)
{
    uint8_t bytes[8];
    int scene, music;
    Pack_AssetTable *table = pack_asset_table_create(4);
    CHECK(table);
    g_released = 0;
    uint32_t level = pack_asset_handle_bind(table, PACK_ASSET_LEVEL, &scene, release_count, bytes, 4);
    uint32_t audio = pack_asset_handle_bind(table, PACK_ASSET_AUDIO, &music, release_count, bytes + 4, 4);
    CHECK(level && audio && level != audio);
    CHECK(pack_asset_handle_view(table, audio, PACK_ASSET_AUDIO, NULL) == bytes + 4);
    CHECK(pack_asset_handle_view(table, audio, PACK_ASSET_LEVEL, NULL) == NULL);
    CHECK(pack_asset_table_flush(table) == 1 && g_released == 1 && g_last == &scene);
    CHECK(pack_asset_handle_view(table, level, (Pack_AssetKind)0, NULL) == NULL);
    CHECK(pack_asset_handle_view(table, audio, PACK_ASSET_AUDIO, NULL) == bytes + 4);
    CHECK(pack_asset_table_live(table) == 1);
    CHECK(pack_asset_handle_unbind(table, audio) && g_released == 2 && g_last == &music);
    CHECK(!pack_asset_handle_unbind(table, audio) && g_released == 2);
    audio = pack_asset_handle_bind(table, PACK_ASSET_AUDIO, &music, release_count, bytes + 4, 4);
    CHECK(audio);
    pack_asset_table_destroy(table); /* a table that goes away releases its audio objects too */
    CHECK(g_released == 3);
}

static void test_global(void)
{
    uint8_t bytes[4];
    int owner;
    CHECK(pack_assets_global() == NULL);
    CHECK(native_assets_resolve(0xCA010001u) == NULL);
    CHECK(pack_assets_open(8));
    CHECK(pack_assets_open(8)); /* repeat is safe */
    CHECK(pack_assets_global() != NULL);
    g_released = 0;
    uint32_t word = pack_asset_handle_bind(pack_assets_global(), PACK_ASSET_ACTOR, &owner, release_count, bytes, 4);
    CHECK(word);
    CHECK(native_assets_resolve(word) == bytes);
    CHECK(native_assets_resolve(0x80001000u) == NULL);
#if __SIZEOF_POINTER__ != 4
    /* the guest pointer conversion resolves a live handle word and refuses a stale one, with no RDRAM open */
    CHECK(guest_pointer(word) == bytes);
    CHECK(pack_asset_handle_unbind(pack_assets_global(), word));
    CHECK(guest_pointer(word) == NULL);
    word = pack_asset_handle_bind(pack_assets_global(), PACK_ASSET_ACTOR, &owner, release_count, bytes, 4);
    CHECK(word);
    g_released = 0;
#endif
    pack_assets_close();
    CHECK(g_released == 1);
    CHECK(native_assets_resolve(word) == NULL);
    pack_assets_close(); /* repeat is safe */
}

int main(void)
{
    test_bind_view();
    test_bounds();
    test_stale_and_forged();
    test_full_and_bad_input();
    test_generation_wrap_and_flush();
    test_audio_kind();
    test_global();
    puts("asset_handle: ok");
    return 0;
}
