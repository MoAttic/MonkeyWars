/* SPDX-License-Identifier: GPL-3.0-or-later */
/* code/assets/pack_loader: good packs decode to the right spans, and corrupt, truncated and impossible input is refused with
 * nothing left allocated (run under ASan and UBSan, where a leak or an overread fails the test). */
#include "../../code/assets/pack_loader.h"
#include "../core/n64c_internal.h"
#include "../core/n64c_memory.h"
#include "../core/n64c_rnc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)

static void put32(uint8_t *p, uint32_t v, NativePackOrder order)
{
    if (order == NATIVE_PACK_BIG_ENDIAN) {
        p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
    } else {
        memcpy(p, &v, 4);
    }
}
static void be16(uint8_t *p, unsigned v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void be32(uint8_t *p, uint32_t v) { put32(p, v, NATIVE_PACK_BIG_ENDIAN); }

/* A pack of count sections of the given sizes; section i is filled with byte i + 1. Returns the malloc'd bytes. */
static uint8_t *make_pack(const uint32_t *sizes, uint32_t count, NativePackOrder order, size_t *total)
{
    size_t at = ((size_t)count + 2) * 4;
    for (uint32_t i = 0; i < count; i++) at += sizes[i];
    uint8_t *pack = calloc(1, at);
    CHECK(pack);
    put32(pack, count, order);
    size_t offset = ((size_t)count + 2) * 4;
    for (uint32_t i = 0; i < count; i++) {
        put32(pack + 4 + i * 4, (uint32_t)offset, order);
        memset(pack + offset, (int)(i + 1), sizes[i]);
        offset += sizes[i];
    }
    put32(pack + 4 + count * 4, (uint32_t)offset, order);
    *total = offset;
    return pack;
}

static void test_directory(void)
{
    const uint32_t sizes[4] = {8, 0, 16, 4};
    for (int o = 0; o < 2; o++) {
        const NativePackOrder order = (NativePackOrder)o;
        size_t total;
        uint8_t *pack = make_pack(sizes, 4, order, &total);
        NativePackDirectory *d = native_pack_directory_decode(pack, total, total, order);
        CHECK(d && d->count == 4 && d->headerSize == 24 && d->total == total && total == 24 + 28);
        NativePackSpan s;
        CHECK(native_pack_directory_section(d, 0, &s) && s.offset == 24 && s.size == 8);
        CHECK(native_pack_directory_section(d, 1, &s) && s.offset == 32 && s.size == 0);
        CHECK(native_pack_directory_section(d, 3, &s) && s.offset == 48 && s.size == 4);
        CHECK(!native_pack_directory_section(d, 4, &s) && !native_pack_directory_section(d, 0xFFFFFFFFu, &s));
        native_pack_directory_free(d);
        /* Only the table is loaded: sections lie ahead in the cartridge up to extent. */
        d = native_pack_directory_decode(pack, 24, total, order);
        CHECK(d && d->total == total);
        native_pack_directory_free(d);
        CHECK(!native_pack_directory_decode(pack, 24, total - 1, order)); /* total past extent */
        CHECK(!native_pack_directory_decode(pack, 20, total, order));     /* table longer than the header bytes */
        CHECK(!native_pack_directory_decode(pack, total, total - 1, order)); /* extent under the header */
        /* Every truncation of the table is refused. */
        for (size_t len = 0; len < 24; len++) CHECK(!native_pack_directory_decode(pack, len, total, order));
        /* Impossible counts. */
        put32(pack, 0xFFFFFFFFu, order);
        CHECK(!native_pack_directory_decode(pack, total, total, order));
        put32(pack, NATIVE_PACK_MAX_SECTIONS + 1, order);
        CHECK(!native_pack_directory_decode(pack, total, total, order));
        put32(pack, 4, order);
        /* An offset inside the table, backwards, and past the extent. */
        put32(pack + 4, 8, order);
        CHECK(!native_pack_directory_decode(pack, total, total, order));
        put32(pack + 4, 24, order);
        put32(pack + 8, 4000, order);
        CHECK(!native_pack_directory_decode(pack, total, total, order));
        put32(pack + 8, 32, order);
        put32(pack + 12, 28, order);
        CHECK(!native_pack_directory_decode(pack, total, total, order));
        put32(pack + 12, 32, order);
        d = native_pack_directory_decode(pack, total, total, order);
        CHECK(d);
        native_pack_directory_free(d);
        CHECK(!native_pack_directory_decode(NULL, 0, 0, order));
        free(pack);
    }
    /* A pack with no sections is a table of two words. */
    uint8_t empty[8] = {0};
    be32(empty + 4, 8);
    NativePackDirectory *d = native_pack_directory_decode(empty, 8, 8, NATIVE_PACK_BIG_ENDIAN);
    CHECK(d && d->count == 0 && d->total == 8);
    native_pack_directory_free(d);
}

/* RNC fixtures: method 1 unpacks to "abcdddd" (a literal run of 4 and a match of 3 at distance 1), method 2 is literals. */
static uint8_t rnc1[64];
static int pos1, slot1, count1;
static void emit(unsigned v, int n)
{
    for (int i = 0; i < n; i++) {
        if (!count1) { slot1 = pos1; pos1 += 2; rnc1[slot1] = rnc1[slot1 + 1] = 0; }
        if ((v >> i) & 1) rnc1[slot1 + count1 / 8] |= (uint8_t)(1u << (count1 % 8));
        count1 = (count1 + 1) % 16;
    }
}
static int stream1(void)
{
    memset(rnc1, 0, sizeof rnc1);
    pos1 = 18; count1 = 0;
    emit(0, 2);
    emit(4, 5); emit(1, 4); emit(0, 4); emit(0, 4); emit(1, 4);
    emit(1, 5); emit(1, 4);
    emit(2, 5); emit(0, 4); emit(1, 4);
    emit(2, 16);
    emit(1, 1); emit(0, 2); memcpy(rnc1 + pos1, "abcd", 4); pos1 += 4;
    emit(0, 1); emit(0, 1);
    emit(0, 1);
    memcpy(rnc1, "RNC\1", 4); be32(rnc1 + 4, 7); be32(rnc1 + 8, (uint32_t)pos1 - 18);
    be16(rnc1 + 12, n64c_rnc_crc16("abcdddd", 7)); be16(rnc1 + 14, n64c_rnc_crc16(rnc1 + 18, (uint32_t)pos1 - 18));
    rnc1[16] = 0; rnc1[17] = 1;
    return pos1;
}
static uint8_t rnc2[512];
static int pos2, slot2, count2;
static void bits2(unsigned v, int n)
{
    for (int i = n - 1; i >= 0; i--) {
        if (!count2) { slot2 = pos2++; rnc2[slot2] = 0; }
        if ((v >> i) & 1) rnc2[slot2] |= (uint8_t)(0x80u >> count2);
        count2 = (count2 + 1) % 8;
    }
}
static int stream2(const uint8_t *bytes, int size)
{
    memset(rnc2, 0, sizeof rnc2);
    pos2 = 18; count2 = 0;
    bits2(0, 2);
    for (int i = 0; i < size; i++) { bits2(0, 1); rnc2[pos2++] = bytes[i]; }
    bits2(15, 4); rnc2[pos2++] = 0; bits2(0, 1);
    memcpy(rnc2, "RNC\2", 4); be32(rnc2 + 4, (uint32_t)size); be32(rnc2 + 8, (uint32_t)pos2 - 18);
    be16(rnc2 + 12, n64c_rnc_crc16(bytes, (uint32_t)size)); be16(rnc2 + 14, n64c_rnc_crc16(rnc2 + 18, (uint32_t)pos2 - 18));
    rnc2[16] = 0; rnc2[17] = 1;
    return pos2;
}

static void test_rnc(void)
{
    NativePackRncInfo info;
    uint8_t text[200];
    for (size_t i = 0; i < sizeof text; i++) text[i] = (uint8_t)(i * 7 + 3);
    const int size1 = stream1(), size2 = stream2(text, sizeof text);
    uint8_t *out = native_pack_rnc_unpack(rnc1, (size_t)size1, &info);
    CHECK(out && info.method == 1 && info.unpackedSize == 7 && memcmp(out, "abcdddd", 7) == 0);
    native_pack_free_bytes(out);
    out = native_pack_rnc_unpack(rnc2, (size_t)size2, &info);
    CHECK(out && info.method == 2 && info.unpackedSize == sizeof text && memcmp(out, text, sizeof text) == 0);
    native_pack_free_bytes(out);
    CHECK(native_pack_rnc_info(rnc2, (size_t)size2, &info) && info.packedSize == (uint32_t)size2 - 18);
    /* Every truncation fails and leaves nothing allocated. */
    for (int len = 0; len < size2; len++) CHECK(!native_pack_rnc_unpack(rnc2, (size_t)len, NULL));
    for (int len = 0; len < size1; len++) CHECK(!native_pack_rnc_unpack(rnc1, (size_t)len, NULL));
    /* A flip of any single bit in the packed bytes either fails or, where the CRC still matches, gives the same bytes. */
    for (int byte = 0; byte < size2; byte++)
        for (int bit = 0; bit < 8; bit++) {
            uint8_t copy[512];
            memcpy(copy, rnc2, (size_t)size2);
            copy[byte] ^= (uint8_t)(1u << bit);
            out = native_pack_rnc_unpack(copy, (size_t)size2, NULL);
            if (out) native_pack_free_bytes(out); /* header bytes the format does not check (leeway, chunk count) */
            if (byte >= 18) CHECK(!out); /* a packed byte change breaks the packed CRC */
        }
    for (int byte = 18; byte < size1; byte++)
        for (int bit = 0; bit < 8; bit++) {
            uint8_t copy[64];
            memcpy(copy, rnc1, (size_t)size1);
            copy[byte] ^= (uint8_t)(1u << bit);
            CHECK(!native_pack_rnc_unpack(copy, (size_t)size1, NULL));
        }
    /* Header lies: sizes, magic, method, and an unpacked size over the limit. */
    uint8_t h[512];
    memcpy(h, rnc2, (size_t)size2);
    be32(h + 4, (uint32_t)sizeof text + 1);
    CHECK(!native_pack_rnc_unpack(h, (size_t)size2, NULL));
    memcpy(h, rnc2, (size_t)size2);
    be32(h + 8, 0x7FFFFFFFu);
    CHECK(!native_pack_rnc_unpack(h, (size_t)size2, NULL));
    be32(h + 8, 0xFFFFFFFFu);
    CHECK(!native_pack_rnc_unpack(h, (size_t)size2, NULL));
    memcpy(h, rnc2, (size_t)size2);
    be32(h + 4, NATIVE_PACK_MAX_UNPACKED + 1);
    CHECK(!native_pack_rnc_info(h, (size_t)size2, &info));
    be32(h + 4, 0xFFFFFFFFu);
    CHECK(!native_pack_rnc_info(h, (size_t)size2, &info));
    memcpy(h, rnc2, (size_t)size2);
    h[3] = 3;
    CHECK(!native_pack_rnc_info(h, (size_t)size2, &info));
    h[3] = 2; h[0] = 'X';
    CHECK(!native_pack_rnc_info(h, (size_t)size2, &info));
    CHECK(!native_pack_rnc_unpack(NULL, 0, NULL));
    /* An unpacked size in the header that the stream cannot fill (a match before any output) is a corrupt stream. */
    memcpy(h, rnc2, (size_t)size2);
    be32(h + 4, (uint32_t)sizeof text + 50);
    CHECK(!native_pack_rnc_unpack(h, (size_t)size2, NULL));
}

static const uint32_t scene_sizes[NATIVE_SCENE_SECTION_COUNT] = {16, 32, 8, 0, 4, 4, 24, 12, 4, 20, 20, 8};

static void test_level(void)
{
    for (int o = 0; o < 2; o++) {
        const NativePackOrder order = (NativePackOrder)o;
        size_t total;
        uint8_t *pack = make_pack(scene_sizes, NATIVE_SCENE_SECTION_COUNT, order, &total);
        NativeLevelAsset *level = native_level_asset_decode(pack, total, order);
        CHECK(level);
        memset(pack, 0xEE, total); /* the asset owns its copy */
        uint32_t size = 0;
        const uint8_t *bytes = native_level_asset_section(level, NATIVE_SCENE_SECTION_COLLISION, &size);
        CHECK(bytes && size == 32 && bytes[0] == 2 && bytes[31] == 2);
        bytes = native_level_asset_section(level, NATIVE_SCENE_SECTION_SKY, &size);
        CHECK(bytes && size == 24 && bytes[0] == 7);
        CHECK(!native_level_asset_section(level, 4, &size));  /* a section the scene does not request */
        CHECK(!native_level_asset_section(level, 99, &size));
        NativeNavGraphAsset *nav = native_nav_graph_decode(level);
        CHECK(nav);
        native_level_asset_release(level); /* the graph still holds one */
        bytes = native_nav_graph_section(nav, NATIVE_SCENE_SECTION_NAV_LINKS, &size);
        CHECK(bytes && size == 20 && bytes[0] == 11);
        CHECK(!native_nav_graph_section(nav, NATIVE_SCENE_SECTION_COLLISION, &size));
        native_nav_graph_release(nav);
        free(pack);
    }
    size_t total;
    /* Too few sections, a table cut short, every truncation, an offset far past the pack. */
    uint8_t *few = make_pack(scene_sizes, NATIVE_SCENE_SECTION_COUNT - 1, NATIVE_PACK_BIG_ENDIAN, &total);
    CHECK(!native_level_asset_decode(few, total, NATIVE_PACK_BIG_ENDIAN));
    free(few);
    uint8_t *pack = make_pack(scene_sizes, NATIVE_SCENE_SECTION_COUNT, NATIVE_PACK_BIG_ENDIAN, &total);
    for (size_t len = 0; len < total; len++) CHECK(!native_level_asset_decode(pack, len, NATIVE_PACK_BIG_ENDIAN));
    be32(pack + 4 + 7 * 4, 0x7FFFFFF0u); /* section 7 starts far past the pack */
    CHECK(!native_level_asset_decode(pack, total, NATIVE_PACK_BIG_ENDIAN));
    free(pack);
    CHECK(!native_level_asset_decode(NULL, 0, NATIVE_PACK_BIG_ENDIAN));
    native_level_asset_release(NULL);
    native_nav_graph_release(NULL);
    CHECK(!native_nav_graph_decode(NULL));
}

/* A model pack: sections 0 and 1 of 8 bytes, section 2 the light volumes {stride, count, ...}. */
static uint8_t *make_model(uint32_t stride, uint32_t volumes, uint32_t volumeBytes, NativePackOrder order, size_t *total)
{
    const uint32_t sizes[3] = {8, 8, volumeBytes};
    uint8_t *pack = make_pack(sizes, 3, order, total);
    /* section 2 starts after the 5 word table and two 8 byte sections */
    if (volumeBytes >= 4) put32(pack + 20 + 16, stride, order);
    if (volumeBytes >= 8) put32(pack + 20 + 20, volumes, order);
    return pack;
}

static void test_model(void)
{
    for (int o = 0; o < 2; o++) {
        const NativePackOrder order = (NativePackOrder)o;
        size_t total;
        uint8_t *pack = make_model(16, 3, 8 + 48, order, &total);
        NativeActorModelAsset *model = native_actor_model_decode(pack, total, order);
        CHECK(model && native_actor_model_volumes(model) == 3);
        uint32_t size;
        CHECK(native_actor_model_section(model, 0, &size) && size == 8);
        CHECK(!native_actor_model_section(model, 3, &size));
        native_actor_model_retain(model);
        native_actor_model_release(model);
        native_actor_model_release(model);
        free(pack);
        pack = make_model(16, 4, 8 + 48, order, &total); /* four volumes of 16 do not fit 56 bytes */
        CHECK(!native_actor_model_decode(pack, total, order));
        free(pack);
        pack = make_model(0xFFFFFFFFu, 0x10000, 8 + 48, order, &total); /* stride times count overflows 32 bits */
        CHECK(!native_actor_model_decode(pack, total, order));
        free(pack);
        pack = make_model(8, 0xFFFFFFFFu, 8 + 48, order, &total);
        CHECK(!native_actor_model_decode(pack, total, order));
        free(pack);
        pack = make_model(0, 2, 8 + 48, order, &total); /* zero stride with records */
        CHECK(!native_actor_model_decode(pack, total, order));
        free(pack);
        pack = make_model(0, 0, 8, order, &total); /* an empty list is fine */
        model = native_actor_model_decode(pack, total, order);
        CHECK(model && native_actor_model_volumes(model) == 0);
        native_actor_model_release(model);
        free(pack);
        pack = make_model(16, 1, 4, order, &total); /* section 2 too small for its own header */
        CHECK(!native_actor_model_decode(pack, total, order));
        for (size_t len = 0; len < total; len++) CHECK(!native_actor_model_decode(pack, len, order));
        free(pack);
    }
    const uint32_t two[2] = {8, 8};
    size_t total;
    uint8_t *pack = make_pack(two, 2, NATIVE_PACK_BIG_ENDIAN, &total);
    CHECK(!native_actor_model_decode(pack, total, NATIVE_PACK_BIG_ENDIAN)); /* fewer than 3 sections */
    free(pack);
    uint8_t *odd = make_model(16, 1, 8 + 16 + 1, NATIVE_PACK_BIG_ENDIAN, &total);
    NativeActorModelAsset *aligned = native_actor_model_decode(odd, total, NATIVE_PACK_BIG_ENDIAN);
    CHECK(aligned != NULL);
    native_actor_model_release(aligned);
    be32(odd + 12, 37); /* section 1 now ends on an odd offset, so section 2 starts unaligned */
    CHECK(!native_actor_model_decode(odd, total, NATIVE_PACK_BIG_ENDIAN));
    free(odd);
}

static void test_cache(void)
{
    /* A synthetic scene past the 8 MiB RDRAM ceiling: 40 level packs of 1 MiB held at once, 40 MiB. */
    enum { PACK = 1 << 20, SCENES = 40 };
    NativePackCache *cache = native_pack_cache_create((size_t)64 << 20);
    CHECK(cache);
    for (uint32_t i = 0; i < SCENES; i++) {
        bool created = false;
        uint8_t *bytes = native_pack_cache_acquire(cache, 0x100000u + i * 0x1000u, PACK, &created);
        CHECK(bytes && created);
        memset(bytes, (int)i, PACK);
    }
    CHECK(native_pack_cache_bytes(cache) == (size_t)SCENES * PACK && native_pack_cache_bytes(cache) > (8u << 20));
    CHECK(native_pack_cache_blobs(cache) == SCENES);
    for (uint32_t i = 0; i < SCENES; i++) {
        bool created = true;
        uint8_t *bytes = native_pack_cache_acquire(cache, 0x100000u + i * 0x1000u, PACK, &created);
        CHECK(bytes && !created && bytes[0] == (uint8_t)i && bytes[PACK - 1] == (uint8_t)i); /* a second reference */
        CHECK(!native_pack_cache_acquire(cache, 0x100000u + i * 0x1000u, PACK - 4, &created)); /* size must match */
    }
    CHECK(!native_pack_cache_acquire(cache, 0x900000u, (size_t)32 << 20, NULL)); /* over the budget */
    CHECK(!native_pack_cache_acquire(cache, 0x900000u, 0, NULL));
    CHECK(native_pack_cache_bytes(cache) == (size_t)SCENES * PACK);
    for (uint32_t i = 0; i < SCENES; i++) CHECK(native_pack_cache_release(cache, 0x100000u + i * 0x1000u));
    CHECK(native_pack_cache_blobs(cache) == SCENES); /* still held once */
    for (uint32_t i = 0; i < SCENES; i += 2) CHECK(native_pack_cache_release(cache, 0x100000u + i * 0x1000u));
    CHECK(native_pack_cache_blobs(cache) == SCENES / 2 && native_pack_cache_bytes(cache) == (size_t)SCENES / 2 * PACK);
    CHECK(!native_pack_cache_release(cache, 0x100000u)); /* already freed */
    CHECK(!native_pack_cache_release(cache, 0xDEADu));
    CHECK(native_pack_cache_acquire(cache, 0x900000u, (size_t)20 << 20, NULL)); /* freed room is reusable */
    native_pack_cache_destroy(cache); /* frees what is still held */
    native_pack_cache_destroy(NULL);
    CHECK(!native_pack_cache_acquire(NULL, 1, 1, NULL));
}

/* The single-entry readers: bounded by the bytes available, allocation free. */
static void test_table_entries(void)
{
    const uint32_t sizes[3] = {8, 4, 12};
    for (int o = 0; o < 2; o++) {
        const NativePackOrder order = (NativePackOrder)o;
        size_t total;
        uint8_t *pack = make_pack(sizes, 3, order, &total);
        uint32_t at;
        NativePackSpan span;
        CHECK(native_pack_table_offset(pack, total, order, 0, &at) && at == 20);
        CHECK(native_pack_table_offset(pack, total, order, 3, &at) && at == total); /* the total after the last */
        CHECK(native_pack_table_span(pack, total, order, 1, &span) && span.offset == 28 && span.size == 4);
        CHECK(native_pack_table_span(pack, total, order, 2, &span) && span.offset == 32 && span.size == 12);
        CHECK(!native_pack_table_span(pack, 16, order, 2, &span)); /* the next word is not readable */
        CHECK(!native_pack_table_span(pack, total, order, -1, &span));
        CHECK(!native_pack_table_span(pack, total, order, INT32_MAX, &span));
        CHECK(!native_pack_table_offset(pack, total, order, 1000000, &at));
        CHECK(!native_pack_table_offset(NULL, total, order, 0, &at));
        put32(pack + 8, 4, order); /* offset 1 now before offset 0 */
        CHECK(!native_pack_table_span(pack, total, order, 0, &span));
        put32(pack + 8, 0xFFFFFFF0u, order); /* an offset past the extent limit */
        CHECK(!native_pack_table_offset(pack, total, order, 1, &at));
        free(pack);
    }
}

#if __SIZEOF_POINTER__ > 4 && !defined(_WIN32)
#include "../../code/debug/native_diag.h"
static int stops;
int native_diag_stop(const char *subject, int can_continue)
{
    CHECK(strncmp(subject, "pack-", 5) == 0 && can_continue);
    stops++;
    return 1;
}
/* A pack in guest RDRAM: in range reads work, a table at the arena's end, outside it or past it stops the boot softly. */
static void test_ram(void)
{
    const char *rom_path = "n64c_pack_loader_test.rom";
    uint8_t rom_image[4096];
    memset(rom_image, 0, sizeof rom_image);
    FILE *rom_file = fopen(rom_path, "wb");
    CHECK(rom_file && fwrite(rom_image, 1, sizeof rom_image, rom_file) == sizeof rom_image && fclose(rom_file) == 0);
    const N64cConfig console = {.rom_path = rom_path};
    n64c_init(&console);
    const N64cMemoryConfig config = {.rdram_bytes = 0x800000u, .rom_bytes = sizeof rom_image, .video_clock_hz = 48681812u};
    CHECK(n64c_memory_open(&config));
    uint8_t *ram = n64c_memory_ram(0, 0x800000u);
    CHECK(ram);
    const uint32_t sizes[3] = {8, 4, 12};
    size_t total;
    uint8_t *pack = make_pack(sizes, 3, NATIVE_PACK_HOST_ORDER, &total);
    memcpy(ram + 0x1000, pack, total);
    NativePackSpan span;
    uint32_t value;
    CHECK(native_pack_ram_span(ram + 0x1000, 1, &span) && span.offset == 28 && span.size == 4);
    CHECK(native_pack_ram_offset(ram + 0x1000, 2, &value) && value == 32);
    CHECK(native_pack_ram_section(ram + 0x1000, 2) == ram + 0x1000 + 32);
    CHECK(native_pack_ram_total(ram + 0x1000, &value) && value == total);
    CHECK(stops == 0);
    /* A table whose entries run off the end of RDRAM. */
    memcpy(ram + 0x800000u - 12, pack, 12);
    CHECK(!native_pack_ram_span(ram + 0x800000u - 12, 1, &span) && span.size == 0 && stops == 1);
    /* A table outside RDRAM, and NULL. */
    CHECK(!native_pack_ram_span(pack, 1, &span) && stops == 2);
    CHECK(!native_pack_ram_offset(NULL, 0, &value) && value == 0 && stops == 3);
    CHECK(!native_pack_ram_section(pack, 0) && stops == 4);
    /* A section offset that leaves RDRAM. */
    memcpy(ram + 0x7FFFF0u, pack, 16);
    uint32_t far = 0x100000u;
    memcpy(ram + 0x7FFFF0u + 8, &far, 4);
    CHECK(!native_pack_ram_section(ram + 0x7FFFF0u, 1) && stops == 5);
    /* An impossible count in the first word. */
    uint32_t count = 0xFFFFFFFFu;
    memcpy(ram + 0x1000, &count, 4);
    CHECK(!native_pack_ram_total(ram + 0x1000, &value) && stops == 6);
    /* A record block {stride, count, records}: read through its bounds, and each bad one is a named stop. */
    const uint32_t rsizes[3] = {56, 8, 12};
    size_t rtotal;
    uint8_t *rpack = make_pack(rsizes, 3, NATIVE_PACK_HOST_ORDER, &rtotal);
    uint8_t *rt = ram + 0x2000;
    memcpy(rt, rpack, rtotal);
    uint32_t stride = 0, n = 0;
    void *records = NULL;
    const uint32_t good[2] = {16, 3};
    memcpy(rt + 20, good, 8);
    CHECK(native_pack_ram_records(rt, 0, &n, &stride, &records) && n == 3 && stride == 16 && records == rt + 28);
    const uint32_t over[2] = {16, 4}; /* 8 + 64 passes the 56 byte section */
    memcpy(rt + 20, over, 8);
    CHECK(!native_pack_ram_records(rt, 0, &n, &stride, &records) && n == 0 && stride == 0 && records == NULL && stops == 7);
    const uint32_t wrap[2] = {0xFFFFFFF0u, 0x10000u}; /* the product does not fit 32 bits */
    memcpy(rt + 20, wrap, 8);
    CHECK(!native_pack_ram_records(rt, 0, &n, &stride, &records) && n == 0 && stops == 8);
    const uint32_t zero[2] = {0, 2}; /* records of no width */
    memcpy(rt + 20, zero, 8);
    CHECK(!native_pack_ram_records(rt, 0, &n, &stride, &records) && stops == 9);
    const uint32_t empty[2] = {0, 0}; /* an empty block is valid */
    memcpy(rt + 20, empty, 8);
    CHECK(native_pack_ram_records(rt, 0, &n, &stride, &records) && n == 0 && stops == 9);
    /* section 1 is 8 bytes of fill, count 0x02020202 */
    CHECK(!native_pack_ram_records(rt, 1, &n, &stride, &records) && n == 0 && stops == 10);
    CHECK(!native_pack_ram_records(rt, 3, &n, &stride, &records) && n == 0 && stops == 11); /* no section 3 */
    CHECK(!native_pack_ram_records(pack, 0, &n, &stride, &records) && n == 0 && stops == 12); /* outside every region */
    CHECK(!native_pack_ram_records(NULL, 0, &n, &stride, &records) && stops == 13);
    free(rpack);
    n64c_memory_close();
    n64c_shutdown();
    remove(rom_path);
    free(pack);
}
#endif

int main(void)
{
    test_table_entries();
#if __SIZEOF_POINTER__ > 4 && !defined(_WIN32)
    test_ram();
#endif
    test_directory();
    test_rnc();
    test_level();
    test_model();
    test_cache();
    puts("pack_loader: ok");
    return 0;
}
