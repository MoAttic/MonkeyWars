/* SPDX-License-Identifier: GPL-3.0-or-later */
/* code/assets/scene_assets: a cache node's data word holds a handle of a native scene section. Releasing a node releases the
 * binding once, a second release or a stale word releases nothing, a corrupt pack binds nothing and leaks nothing. Run under
 * ASan and UBSan, where a leak or an overread fails the test. */
#include "../../code/assets/asset_handle.h"
#include "../../code/assets/pack_loader.h"
#include "../../code/assets/scene_assets.h"
#include "../core/n64c_memory.h"
#include "../n64c_os.h"
#include "../core/n64c_internal.h"
#include "../core/n64c_pi.h"
#include "../core/n64c_rnc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)

enum { COUNT = 12, HEADER = (COUNT + 2) * 4, SECTION = 64, TOTAL = HEADER + COUNT * SECTION };

static int g_reads;
static int g_fail_reads;

/* The cartridge: byte i of the ROM is (i * 7 + 3) & 0xFF. */
static int reader(void *context, uint32_t address, void *out, uint32_t bytes)
{
    (void)context;
    if (g_fail_reads) return -1;
    g_reads++;
    for (uint32_t i = 0; i < bytes; i++) ((uint8_t *)out)[i] = (uint8_t)((address + i) * 7u + 3u);
    return 0;
}

/* A host-order directory: count, offsets of sections 0..count-1, total. Section i is SECTION bytes at HEADER + i * SECTION. */
static void make_table(uint32_t *table, uint32_t count)
{
    table[0] = count;
    for (uint32_t i = 0; i < count; i++) table[1 + i] = (uint32_t)(count + 2) * 4u + i * SECTION;
    table[1 + count] = (uint32_t)(count + 2) * 4u + count * SECTION;
}

static void test_bind_release_twice_and_stale(void)
{
    uint32_t table[COUNT + 2];
    make_table(table, COUNT);
    g_reads = 0;
    uint32_t size = 0;
    uint32_t word = native_scene_section_bind(0x1000, table, sizeof table, 0, reader, NULL, &size);
    CHECK(word && size == SECTION);
    CHECK(n64c_asset_handle_is_word(word));
    CHECK(g_reads == 1);
    CHECK(native_scene_assets_blobs() == 1);
    const uint8_t *bytes = native_assets_resolve(word);
    CHECK(bytes);
    for (uint32_t i = 0; i < SECTION; i++) CHECK(bytes[i] == (uint8_t)((0x1000u + HEADER + i) * 7u + 3u));
#if __SIZEOF_POINTER__ != 4
    CHECK(guest_pointer(word) == bytes); /* a node's data word resolves through the guest pointer conversion */
#endif
    /* another section of the same pack shares the blob and reads only its own bytes */
    uint32_t other = native_scene_section_bind(0x1000, table, sizeof table, 1, reader, NULL, &size);
    CHECK(other && other != word && g_reads == 2);
    CHECK(native_scene_assets_blobs() == 1);
    /* the same section again reads nothing and is a new handle of the same bytes */
    uint32_t again = native_scene_section_bind(0x1000, table, sizeof table, 0, reader, NULL, &size);
    CHECK(again && again != word && g_reads == 2 && native_assets_resolve(again) == bytes);
    CHECK(native_asset_table_live(n64c_assets_global()) == 3);
    /* the node release entry: first release unbinds, the second and a stale word release nothing */
    CHECK(native_scene_node_release_word(word));
    CHECK(native_asset_table_live(n64c_assets_global()) == 2);
    CHECK(native_assets_resolve(word) == NULL);
    CHECK(native_scene_node_release_word(word)); /* a handle word, already released: still not a heap block */
    CHECK(native_asset_table_live(n64c_assets_global()) == 2);
    CHECK(native_assets_resolve(again) == bytes && native_assets_resolve(other));
    /* a word that is no handle is left to the guest heap */
    CHECK(!native_scene_node_release_word(0));
    CHECK(!native_scene_node_release_word(0x80123450u));
    CHECK(!native_scene_node_release_word(0x00123450u));
    CHECK(native_scene_node_release_word(0xCA00FFFFu)); /* a forged handle: no slot, nothing released */
    CHECK(native_asset_table_live(n64c_assets_global()) == 2);
    CHECK(native_scene_node_release_word(again));
    CHECK(native_scene_node_release_word(other));
    CHECK(native_asset_table_live(n64c_assets_global()) == 0);
    CHECK(native_scene_assets_blobs() == 1); /* the registry still holds the blob for the next request */
    CHECK(native_scene_assets_reset() == 0);
    CHECK(native_scene_assets_blobs() == 0);
}

static void test_blob_outlives_registry_until_last_node(void)
{
    uint32_t table[COUNT + 2];
    make_table(table, COUNT);
    uint32_t size;
    uint32_t word = native_scene_section_bind(0x2000, table, sizeof table, 2, reader, NULL, &size);
    CHECK(word);
    /* a reset flushes the handles too, so the old word never resolves again */
    CHECK(native_scene_assets_reset() == 1);
    CHECK(native_assets_resolve(word) == NULL);
    CHECK(native_scene_node_release_word(word));
    /* the registry holds four packs: a fifth drops the oldest while its handle stays valid */
    uint32_t words[5];
    for (uint32_t i = 0; i < 5; i++) {
        words[i] = native_scene_section_bind(0x3000 + i * 0x100, table, sizeof table, 0, reader, NULL, &size);
        CHECK(words[i]);
    }
    CHECK(native_scene_assets_blobs() == 4);
    for (uint32_t i = 0; i < 5; i++) CHECK(native_assets_resolve(words[i]));
    for (uint32_t i = 0; i < 5; i++) CHECK(native_scene_node_release_word(words[i]));
    CHECK(native_scene_assets_reset() == 0);
}

static void test_corrupt_inputs_fail_closed(void)
{
    uint32_t table[COUNT + 2];
    uint32_t size = 77;
    make_table(table, COUNT);
    native_scene_assets_reset();
    /* no reader, a section past the count of the scene sections, a NULL or short table */
    CHECK(native_scene_section_bind(0x4000, table, sizeof table, 0, NULL, NULL, &size) == 0 && size == 0);
    CHECK(native_scene_section_bind(0x4000, table, sizeof table, COUNT, reader, NULL, &size) == 0);
    CHECK(native_scene_section_bind(0x4000, NULL, sizeof table, 0, reader, NULL, &size) == 0);
    CHECK(native_scene_section_bind(0x4000, table, 4, 0, reader, NULL, &size) == 0);
    CHECK(native_scene_section_bind(0x4000, table, sizeof table - 4, 0, reader, NULL, &size) == 0); /* truncated table */
    /* a count below the scene sections and a count that is impossible */
    uint32_t bad[COUNT + 2];
    memcpy(bad, table, sizeof bad);
    bad[0] = COUNT - 1;
    CHECK(native_scene_section_bind(0x4000, bad, sizeof bad, 0, reader, NULL, &size) == 0);
    bad[0] = 0xFFFFFFFFu;
    CHECK(native_scene_section_bind(0x4000, bad, sizeof bad, 0, reader, NULL, &size) == 0);
    /* an offset that runs backwards, one that lies inside the table, a total that is impossible */
    memcpy(bad, table, sizeof bad);
    bad[3] = bad[2] - 4;
    CHECK(native_scene_section_bind(0x4000, bad, sizeof bad, 0, reader, NULL, &size) == 0);
    memcpy(bad, table, sizeof bad);
    bad[1] = 4;
    CHECK(native_scene_section_bind(0x4000, bad, sizeof bad, 0, reader, NULL, &size) == 0);
    memcpy(bad, table, sizeof bad);
    bad[COUNT + 1] = 0xFFFFFFF0u;
    CHECK(native_scene_section_bind(0x4000, bad, sizeof bad, 0, reader, NULL, &size) == 0);
    /* an empty section binds nothing */
    memcpy(bad, table, sizeof bad);
    for (uint32_t i = 5; i <= COUNT; i++) bad[1 + i] = bad[1 + 5];
    bad[COUNT + 1] = bad[1 + 5];
    CHECK(native_scene_section_bind(0x4000, bad, sizeof bad, 5, reader, NULL, &size) == 0);
    /* a failed read binds nothing and holds no blob */
    g_fail_reads = 1;
    CHECK(native_scene_section_bind(0x4000, table, sizeof table, 0, reader, NULL, &size) == 0);
    g_fail_reads = 0;
    CHECK(native_scene_assets_blobs() == 0);
    if (n64c_assets_global()) CHECK(native_asset_table_live(n64c_assets_global()) == 0);
    /* a different directory under a held key is a different pack */
    uint32_t a = native_scene_section_bind(0x5000, table, sizeof table, 0, reader, NULL, &size);
    memcpy(bad, table, sizeof bad);
    for (uint32_t i = 2; i <= COUNT; i++) bad[i] += 8, bad[COUNT + 1] += 0;
    bad[COUNT + 1] = table[COUNT + 1] + 8;
    uint32_t b = native_scene_section_bind(0x5000, bad, sizeof bad, 0, reader, NULL, &size);
    CHECK(a && b && native_assets_resolve(a) != native_assets_resolve(b));
    CHECK(native_scene_node_release_word(a) && native_scene_node_release_word(b));
    native_scene_assets_reset();
}

/* A cartridge image for the navigation test: the pack sits at address 0 (key 0). */
static uint8_t g_rom[2048];

static int rom_reader(void *context, uint32_t address, void *out, uint32_t bytes)
{
    (void)context;
    if ((uint64_t)address + bytes > sizeof g_rom) return -1;
    memcpy(out, g_rom + address, bytes);
    return 0;
}

static void be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static void be16(uint8_t *p, unsigned v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }

/* An RNC method 2 stream of size literal bytes into out; returns its length. */
static int literal_stream(uint8_t *out, const uint8_t *bytes, int size)
{
    int pos = 18, slot = 0, count = 0;
    memset(out, 0, 18);
#define BITS(v, n) do { for (int b = (n) - 1; b >= 0; b--) { if (!count) { slot = pos++; out[slot] = 0; } \
                        if (((v) >> b) & 1) { out[slot] |= (uint8_t)(0x80u >> count); } \
                        count = (count + 1) % 8; } } while (0)
    BITS(0u, 2);
    for (int i = 0; i < size; i++) { BITS(0u, 1); out[pos++] = bytes[i]; }
    BITS(15u, 4); out[pos++] = 0; BITS(0u, 1);
#undef BITS
    memcpy(out, "RNC\2", 4); be32(out + 4, (uint32_t)size); be32(out + 8, (uint32_t)pos - 18);
    be16(out + 12, n64c_rnc_crc16(bytes, (uint32_t)size)); be16(out + 14, n64c_rnc_crc16(out + 18, (uint32_t)pos - 18));
    out[16] = 0; out[17] = 1;
    return pos;
}

/* The header words as the PI layer leaves them for a registered stream (host order). */
static void host_order_header(uint8_t *stream)
{
    for (int word = 0; word < 16; word += 4)
        for (int i = 0; i < 2; i++) { uint8_t t = stream[word + i]; stream[word + i] = stream[word + 3 - i]; stream[word + 3 - i] = t; }
}

/* The stream is a registered RNC range of the cartridge, as a blob fact makes it (stored big-endian in the ROM image): the
 * game's unpack of it traces back to that range and finds its layout. */
static const char *stream_rom_path = "n64c_scene_stream_test.rom";
static void name_stream(uint32_t rom, const uint8_t *stored, int len)
{
    uint8_t image[2048];
    memset(image, 0x5A, sizeof image);
    memcpy(image + rom, stored, (size_t)len);
    FILE *file = fopen(stream_rom_path, "wb");
    CHECK(file && fwrite(image, 1, sizeof image, file) == sizeof image && fclose(file) == 0);
    CHECK(n64c_pi_open(stream_rom_path));
    CHECK(n64c_pi_register_packed(rom, rom + (uint32_t)len, N64C_RES_RAW, NULL) == 0);
}
static void unname_stream(void)
{
    n64c_pi_close();
    CHECK(remove(stream_rom_path) == 0);
}

/* Navigation sections: plain bytes are copied and an RNC stream is unpacked, into a copy private to each handle, which the game
 * may write to. A stream that does not unpack binds nothing and leaks nothing. */
static void test_navigation_sections(void)
{
    uint8_t plain[16], literal[12], stream[128];
    for (int i = 0; i < 16; i++) plain[i] = (uint8_t)(i + 1);
    for (int i = 0; i < 12; i++) literal[i] = (uint8_t)(0xA0 + i);
    const int streamLen = literal_stream(stream, literal, 12);
    uint32_t sizes[COUNT] = {8, 8, 8, 8, 8, 8, 8, 8, 8, 16, (uint32_t)streamLen, 24};
    uint32_t table[COUNT + 2];
    table[0] = COUNT;
    uint32_t at = (COUNT + 2) * 4;
    for (uint32_t i = 0; i < COUNT; i++) { table[1 + i] = at; at += sizes[i]; }
    table[1 + COUNT] = at;
    name_stream(table[1 + 10], stream, streamLen);
    host_order_header(stream);
    memset(g_rom, 0x5A, sizeof g_rom);
    memcpy(g_rom, table, sizeof table);
    memcpy(g_rom + table[1 + 9], plain, 16);
    memcpy(g_rom + table[1 + 10], stream, (size_t)streamLen);
    memcpy(g_rom + table[1 + 11], "\2CNR", 4); /* host order header */
    memset(g_rom + table[1 + 11] + 4, 0xFF, 20); /* sizes far past the section */
    native_scene_assets_reset();
    uint32_t size = 0;
    uint32_t points = native_scene_section_bind(0, table, sizeof table, 9, rom_reader, NULL, &size);
    CHECK(points && size == 16);
    uint8_t *bytes = (uint8_t *)native_assets_resolve(points);
    CHECK(bytes && memcmp(bytes, plain, 16) == 0);
    bytes[0] = 0xEE; /* the game clears flags in a node's own copy: a second node of the same level starts clean */
    uint32_t again = native_scene_section_bind(0, table, sizeof table, 9, rom_reader, NULL, &size);
    const uint8_t *other = native_assets_resolve(again);
    CHECK(again && other != bytes && other[0] == 1 && memcmp(other + 1, plain + 1, 15) == 0);
    uint32_t links = native_scene_section_bind(0, table, sizeof table, 10, rom_reader, NULL, &size);
    CHECK(links && size == 12 && memcmp(native_assets_resolve(links), literal, 12) == 0);
    CHECK(native_asset_handle_at(n64c_assets_global(), links, 12, 0) && !native_asset_handle_at(n64c_assets_global(), links, 8, 8));
    const uint32_t live = native_asset_table_live(n64c_assets_global());
    CHECK(native_scene_section_bind(0, table, sizeof table, 11, rom_reader, NULL, &size) == 0 && size == 0);
    CHECK(native_asset_table_live(n64c_assets_global()) == live);
    CHECK(native_scene_node_release_word(points) && native_scene_node_release_word(again) && native_scene_node_release_word(links));
    CHECK(native_asset_table_live(n64c_assets_global()) == 0);
    CHECK(native_scene_assets_reset() == 0 && native_scene_assets_blobs() == 0);
    unname_stream();
}

/* Nav sections as the PI layer leaves them in the game: an RNC stream whose first 16 header bytes are host-order words and
 * whose packed bytes are as stored. The unpacked bytes and their first records must be what the stream holds. */
static void test_host_order_stream(void)
{
    uint8_t literal[24], stream[160];
    for (int i = 0; i < 24; i++) literal[i] = (uint8_t)(0x30 + i);
    const int len = literal_stream(stream, literal, 24);
    uint32_t sizes[COUNT] = {8, 8, 8, 8, 8, 8, 8, 8, 8, (uint32_t)len, 8, 8};
    uint32_t table[COUNT + 2];
    table[0] = COUNT;
    uint32_t at = (COUNT + 2) * 4;
    for (uint32_t i = 0; i < COUNT; i++) { table[1 + i] = at; at += sizes[i]; }
    table[1 + COUNT] = at;
    name_stream(table[1 + 9], stream, len);
    host_order_header(stream); /* the PI layer's host order header words */
    memset(g_rom, 0x5A, sizeof g_rom);
    memcpy(g_rom, table, sizeof table);
    memcpy(g_rom + table[1 + 9], stream, (size_t)len);
    native_scene_assets_reset();
    uint32_t size = 0;
    uint32_t points = native_scene_section_bind(0, table, sizeof table, 9, rom_reader, NULL, &size);
    CHECK(points && size == 24);
    const uint8_t *out = native_assets_resolve(points);
    CHECK(out && memcmp(out, literal, 24) == 0);
    CHECK(native_scene_node_release_word(points));
    native_scene_assets_reset();
    unname_stream();
}

/* A host-order stream no registered range names has no unpacked layout: unpacking it is a stop, not a quiet copy. */
static void test_unnamed_stream_stops(void)
{
    uint8_t literal[12], stream[128];
    for (int i = 0; i < 12; i++) literal[i] = (uint8_t)(0xB0 + i);
    const int len = literal_stream(stream, literal, 12);
    host_order_header(stream);
    uint32_t sizes[COUNT] = {8, 8, 8, 8, 8, 8, 8, 8, 8, (uint32_t)len, 8, 8};
    uint32_t table[COUNT + 2];
    table[0] = COUNT;
    uint32_t at = (COUNT + 2) * 4;
    for (uint32_t i = 0; i < COUNT; i++) { table[1 + i] = at; at += sizes[i]; }
    table[1 + COUNT] = at;
    memset(g_rom, 0x5A, sizeof g_rom);
    memcpy(g_rom, table, sizeof table);
    memcpy(g_rom + table[1 + 9], stream, (size_t)len);
    native_scene_assets_reset();
    pid_t pid = fork();
    CHECK(pid >= 0);
    if (!pid) {
        uint32_t size = 0;
        FILE *quiet = freopen("/dev/null", "w", stderr);
        (void)quiet;
        native_scene_section_bind(0, table, sizeof table, 9, rom_reader, NULL, &size);
        _Exit(0);
    }
    int status;
    CHECK(waitpid(pid, &status, 0) == pid);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 78);
    native_scene_assets_reset();
}

/* A stream whose header the PI layer left big-endian was never named by a blob fact: serving its packed bytes as a plain
 * section is a stop, not a quiet copy. */
static void test_unfacted_stream_stops(void)
{
    uint8_t literal[12], stream[128];
    for (int i = 0; i < 12; i++) literal[i] = (uint8_t)(0xA0 + i);
    const int len = literal_stream(stream, literal, 12); /* big-endian header, as stored in the ROM */
    uint32_t sizes[COUNT] = {8, 8, 8, 8, 8, 8, 8, 8, 8, (uint32_t)len, 8, 8};
    uint32_t table[COUNT + 2];
    table[0] = COUNT;
    uint32_t at = (COUNT + 2) * 4;
    for (uint32_t i = 0; i < COUNT; i++) { table[1 + i] = at; at += sizes[i]; }
    table[1 + COUNT] = at;
    memset(g_rom, 0x5A, sizeof g_rom);
    memcpy(g_rom, table, sizeof table);
    memcpy(g_rom + table[1 + 9], stream, (size_t)len);
    native_scene_assets_reset();
    pid_t pid = fork();
    CHECK(pid >= 0);
    if (!pid) {
        uint32_t size = 0;
        FILE *quiet = freopen("/dev/null", "w", stderr);
        (void)quiet;
        native_scene_section_bind(0, table, sizeof table, 9, rom_reader, NULL, &size);
        _Exit(0);
    }
    int status;
    CHECK(waitpid(pid, &status, 0) == pid);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 78);
    native_scene_assets_reset();
}

/* A named stream whose header gives an unpacked size other than its blob fact's is a stop before anything is allocated,
 * however large the size: the fact, not a fixed cap, bounds the decode. */
static void test_unpacked_size_off_the_fact_stops(void)
{
    uint8_t literal[24], stream[160];
    for (int i = 0; i < 24; i++) literal[i] = (uint8_t)(0x40 + i);
    const int len = literal_stream(stream, literal, 24);
    uint32_t sizes[COUNT] = {8, 8, 8, 8, 8, 8, 8, 8, 8, (uint32_t)len, 8, 8};
    uint32_t table[COUNT + 2];
    table[0] = COUNT;
    uint32_t at = (COUNT + 2) * 4;
    for (uint32_t i = 0; i < COUNT; i++) { table[1 + i] = at; at += sizes[i]; }
    table[1 + COUNT] = at;
    name_stream(table[1 + 9], stream, len); /* the fact: 24 unpacked bytes */
    host_order_header(stream);
    const uint32_t sizes_off[2] = {25u, (64u << 20) + 1u};
    for (int k = 0; k < 2; k++) {
        memcpy(stream + 4, &sizes_off[k], 4); /* the host order unpacked size word */
        memset(g_rom, 0x5A, sizeof g_rom);
        memcpy(g_rom, table, sizeof table);
        memcpy(g_rom + table[1 + 9], stream, (size_t)len);
        native_scene_assets_reset();
        pid_t pid = fork();
        CHECK(pid >= 0);
        if (!pid) {
            uint32_t size = 0;
            FILE *quiet = freopen("/dev/null", "w", stderr);
            (void)quiet;
            native_scene_section_bind(0, table, sizeof table, 9, rom_reader, NULL, &size);
            _Exit(0);
        }
        int status;
        CHECK(waitpid(pid, &status, 0) == pid);
        CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 78);
    }
    native_scene_assets_reset();
    unname_stream();
}

int main(void)
{
    test_navigation_sections();
    test_unpacked_size_off_the_fact_stops();
    test_unfacted_stream_stops();
    test_host_order_stream();
    test_unnamed_stream_stops();
    test_bind_release_twice_and_stale();
    test_blob_outlives_registry_until_last_node();
    test_corrupt_inputs_fail_closed();
    native_assets_close();
    puts("scene_assets: ok");
    return 0;
}
