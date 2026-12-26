/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Exhaustive ROM combination and permutation asset install tests over synthetic cartridges.
 *
 * Verifies every subset combination (all 32 subsets of the 5 editions) and every installation order permutation
 * (all 120) of the language text read through runtime packs held in memory, all three N64 byte-order formats
 * (.z64, .v64, .n64), and that installing one edition over another leaves both packs valid.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_check.h"
#include "motech/fs.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_i18n.h"
#include "packaging/native/inst_pack_layout.h"
#include "qcommon/com_sha256.h"

enum {
    EDITION_COUNT = 5,
    ARCHIVE_OFFSET = 0x200000,
    ARCHIVE_HEADER = 84,
    OVERLAY_ENGLISH = 0x1564e0,
    OVERLAY_ENGLISH_SIZE = 0x2100,
    OVERLAY_SPANISH = 0x16431c,
    OVERLAY_SPANISH_SIZE = 0x24f4,
    OVERLAY_EU_SHIFT = 0xb000
};

/** Synthetic in-memory cartridge image for fast unit permutation tests. */
typedef struct {
    const char *id;
    uint8_t *bytes;
    size_t size;
} SyntheticRom;

/**
 * Writes a 32-bit big-endian unsigned integer into memory.
 * @param at Destination buffer of at least 4 bytes.
 * @param value Value to encode.
 */
static void put_be32(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t)(value >> 24U);
    at[1] = (uint8_t)(value >> 16U);
    at[2] = (uint8_t)(value >> 8U);
    at[3] = (uint8_t)value;
}

/**
 * Writes a null-terminated word-padded string block into a synthetic image.
 * @param bytes Target image buffer.
 * @param limit Image byte length.
 * @param offset Byte offset where the block begins.
 * @param block_size Maximum bytes in the block.
 * @param strings Array of strings to write.
 * @param count Number of strings.
 */
static void put_string_block(uint8_t *bytes, size_t limit, size_t offset, size_t block_size,
                             const char *const *strings, size_t count)
{
    size_t at = 0;
    for (size_t i = 0; i < count; ++i) {
        const size_t len = strlen(strings[i]) + 1;
        Test_Check(at + len <= block_size && offset + at + len <= limit, "overlay block fits");
        memcpy(bytes + offset + at, strings[i], len);
        at = (at + len + 3u) & ~(size_t)3u;
    }
}

/**
 * Builds one synthetic cartridge image carrying menu archive and optional Spanish overlay strings.
 * @param id Edition identifier (us, us-rev1, eu, eu-x, de).
 * @param lang_count Number of archive languages.
 * @param tables Per-language string arrays.
 * @param str_count Number of strings per language table.
 * @param with_spanish True to populate the European Spanish overlay block.
 * @return Owned SyntheticRom buffer freed by caller.
 */
static SyntheticRom build_synthetic_rom(const char *id, size_t lang_count, const char *const *const *tables,
                                        size_t str_count, bool with_spanish)
{
    static const char *const ovl_en[] = {"START GAME", "PRESS START"};
    static const char *const ovl_es[] = {"EMPEZAR JUEGO", "PULSA START"};
    size_t strings_size = 0;
    for (size_t l = 0; l < lang_count; ++l)
        for (size_t i = 0; i < str_count; ++i) strings_size += strlen(tables[l][i]) + 1;
    const size_t size = ARCHIVE_OFFSET + ARCHIVE_HEADER + lang_count * 8 + strings_size;
    uint8_t *bytes = calloc(1, size);
    Test_Check(bytes != nullptr, "synthetic rom allocates");
    bytes[0] = 0x80;
    bytes[1] = 0x37;
    bytes[2] = 0x12;
    bytes[3] = 0x40;
    uint8_t *archive = bytes + ARCHIVE_OFFSET;
    put_be32(archive + 32, ARCHIVE_HEADER);
    put_be32(archive + 36, (uint32_t)(lang_count * 8));
    put_be32(archive + 40, (uint32_t)(ARCHIVE_HEADER + lang_count * 8));
    put_be32(archive + 44, (uint32_t)strings_size);
    size_t at = 0;
    for (size_t l = 0; l < lang_count; ++l) {
        put_be32(archive + ARCHIVE_HEADER + l * 8, (uint32_t)at);
        put_be32(archive + ARCHIVE_HEADER + l * 8 + 4, (uint32_t)str_count);
        for (size_t i = 0; i < str_count; ++i) {
            const size_t len = strlen(tables[l][i]) + 1;
            memcpy(archive + ARCHIVE_HEADER + lang_count * 8 + at, tables[l][i], len);
            at += len;
        }
    }
    if (with_spanish) {
        const size_t shift = !strcmp(id, "eu") ? OVERLAY_EU_SHIFT : 0;
        put_string_block(bytes, size, OVERLAY_ENGLISH + shift, OVERLAY_ENGLISH_SIZE, ovl_en, 2);
        put_string_block(bytes, size, OVERLAY_SPANISH + shift, OVERLAY_SPANISH_SIZE, ovl_es, 2);
    }
    return (SyntheticRom){.id = id, .bytes = bytes, .size = size};
}

/**
 * Verifies .z64, .v64, and .n64 byte-order variants normalize to identical big-endian bytes.
 * @param canonical Big-endian .z64 reference bytes.
 * @param size Byte length (multiple of 4).
 */
static void check_byte_order_permutations(const uint8_t *canonical, size_t size)
{
    Test_Check(size >= 64 && (size & 3u) == 0, "rom size aligns to 4 bytes");
    uint8_t *buf = malloc(size);
    Test_Check(buf != nullptr, "byte order scratch allocates");

    memcpy(buf, canonical, size);
    InstOrder order = INST_ORDER_N64;
    Test_Check(inst_normalise(buf, size, &order) == 0 && order == INST_ORDER_Z64, "z64 normalises");
    Test_Check(memcmp(buf, canonical, size) == 0, "z64 matches canonical");

    for (size_t i = 0; i < size; i += 2) {
        buf[i] = canonical[i + 1];
        buf[i + 1] = canonical[i];
    }
    Test_Check(inst_normalise(buf, size, &order) == 0 && order == INST_ORDER_V64, "v64 normalises");
    Test_Check(memcmp(buf, canonical, size) == 0, "v64 matches canonical");

    for (size_t i = 0; i < size; i += 4) {
        buf[i] = canonical[i + 3];
        buf[i + 1] = canonical[i + 2];
        buf[i + 2] = canonical[i + 1];
        buf[i + 3] = canonical[i];
    }
    Test_Check(inst_normalise(buf, size, &order) == 0 && order == INST_ORDER_N64, "n64 normalises");
    Test_Check(memcmp(buf, canonical, size) == 0, "n64 matches canonical");

    free(buf);
}

/**
 * Generates the next lexicographical permutation of indices[0..n-1].
 * @param indices Array of n indices to permute in place.
 * @param n Length of indices.
 * @return True if a next permutation exists, false when wrapped.
 */
static bool next_permutation(size_t *indices, size_t n)
{
    if (n < 2) return false;
    size_t i = n - 2;
    while (indices[i] >= indices[i + 1]) {
        if (i == 0) return false;
        --i;
    }
    size_t j = n - 1;
    while (indices[j] <= indices[i]) --j;
    const size_t tmp = indices[i];
    indices[i] = indices[j];
    indices[j] = tmp;
    for (size_t l = i + 1, r = n - 1; l < r; ++l, --r) {
        const size_t t = indices[l];
        indices[l] = indices[r];
        indices[r] = t;
    }
    return true;
}

/**
 * Asserts two InstI18nSet instances hold identical language codes and entry counts.
 * @param expected Reference set.
 * @param actual Set produced by another install permutation.
 */
static void assert_i18n_sets_equal(const InstI18nSet *expected, const InstI18nSet *actual)
{
    const size_t count = inst_i18n_set_count(expected);
    Test_Check(inst_i18n_set_count(actual) == count, "language count matches across permutations");
    for (size_t i = 0; i < count; ++i) {
        const char *code = inst_i18n_set_code(expected, i);
        Test_Check(code != nullptr, "code non-null");
        Test_Check(inst_i18n_set_size(actual, code) == inst_i18n_set_size(expected, code),
                   "string count per language matches across permutations");
    }
}

/**
 * Wraps a synthetic cartridge as a runtime pack whose one member is the image itself.
 * @param rom The cartridge, which outlives the pack.
 * @param dump The dump the pack states.
 * @return Owned pack, released with free.
 */
static InstPack *memory_pack(const SyntheticRom *rom, const InstDump *dump)
{
    InstPack *pack = calloc(1, sizeof *pack);
    Test_Check(pack != nullptr, "memory pack allocates");
    pack->members[0] = (InstPackMember){.offset = 0, .size = rom->size, .data = rom->bytes};
    pack->count = pack->file_count = 1;
    pack->dump = dump;
    return pack;
}

/**
 * Installs two editions into one user folder, in both orders, and requires both packs to stay valid.
 * @param work Writable scratch directory.
 */
static void check_overwrite(const char *work)
{
    enum { IMAGE = 4096 };
    static uint8_t images[2][IMAGE];
    static char hashes[2][65];
    InstDump dumps[2];
    InstRom roms[2];
    for (size_t i = 0; i < 2; ++i) {
        memset(images[i], (int)i + 1, IMAGE);
        Com_SHA256(images[i], IMAGE, hashes[i]);
        dumps[i] = (InstDump){.id = i ? "synth-b" : "synth-a", .label = "synthetic", .cart = "NRWE",
                              .sha256 = hashes[i], .size = IMAGE, .supported = true};
        roms[i] = (InstRom){.kind = INST_ROM_SUPPORTED, .dump = &dumps[i], .bytes = images[i], .size = IMAGE};
        snprintf(roms[i].sha256, sizeof roms[i].sha256, "%s", hashes[i]);
    }
    const InstGame game = {.game = "monkeywars", .game_id = "ragewars", .title = "Synthetic Game",
                           .product = "MonkeyWars", .version = "monkeywars 0.0.0 test", .dumps = dumps,
                           .dump_count = 2};
    for (size_t first = 0; first < 2; ++first) {
        char user[INST_PATH], err[512] = "";
        snprintf(user, sizeof user, "%s/overwrite-%zu", work, first);
        Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, user) == MOTECH_OK, "clean pair");
        for (size_t step = 0; step < 2; ++step) {
            const size_t edition = step ? 1 - first : first;
            Test_Check(!inst_assets_extract(&game, user, &roms[edition], nullptr, err, sizeof err), err);
        }
        InstAssets assets;
        Test_Check(inst_assets_check(&assets, &game, user, nullptr) == INST_ASSETS_OK, assets.message);
        for (size_t i = 0; i < 2; ++i) {
            char path[INST_PATH];
            snprintf(path, sizeof path, "%s/games/ragewars/%s.pk3", user, dumps[i].id);
            const InstDump *found = nullptr;
            Test_Check(inst_assets_verify_pk3(&game, path, &found, err, sizeof err) == INST_ASSETS_OK &&
                           found == &dumps[i],
                       "both installed packs stay valid");
        }
    }
}

static void check_subsets(InstPack *const packs[EDITION_COUNT], const char *work);
static void check_order_permutations(InstPack *const packs[EDITION_COUNT]);

/**
 * Builds the synthetic editions and runs the combination and permutation checks over them.
 * @param work Writable scratch directory for i18n write/reload checks.
 */
static void run_unit_permutations(const char *work)
{
    static const char *const en_tbl[] = {"PLAY", "OPTIONS", "QUIT"};
    static const char *const fr_tbl[] = {"JOUER", "OPTIONS", "QUITTER"};
    static const char *const it_tbl[] = {"GIOCA", "OPZIONI", "ESCI"};
    static const char *const de_tbl[] = {"SPIELEN", "OPTIONEN", "BEENDEN"};
    const char *const *us_tables[] = {en_tbl};
    const char *const *eu_x_tables[] = {en_tbl, fr_tbl, it_tbl};
    const char *const *de_tables[] = {de_tbl};

    SyntheticRom roms[EDITION_COUNT] = {
        build_synthetic_rom("us", 1, us_tables, 3, false),
        build_synthetic_rom("us-rev1", 1, us_tables, 3, false),
        build_synthetic_rom("eu", 1, us_tables, 3, true),
        build_synthetic_rom("eu-x", 3, eu_x_tables, 3, true),
        build_synthetic_rom("de", 1, de_tables, 3, false),
    };

    for (size_t i = 0; i < EDITION_COUNT; ++i) check_byte_order_permutations(roms[i].bytes, 256);

    InstDump dumps[EDITION_COUNT];
    InstPack *packs[EDITION_COUNT];
    for (size_t i = 0; i < EDITION_COUNT; ++i) {
        dumps[i] = (InstDump){.id = roms[i].id};
        packs[i] = memory_pack(&roms[i], &dumps[i]);
    }

    check_subsets(packs, work);
    check_order_permutations(packs);

    for (size_t i = 0; i < EDITION_COUNT; ++i) {
        free(packs[i]);
        free(roms[i].bytes);
    }
}

/**
 * Every subset of the editions yields exactly the languages its members carry.
 * @param packs One pack for each edition.
 * @param work Writable scratch directory for the write and reload check.
 */
static void check_subsets(InstPack *const packs[EDITION_COUNT], const char *work)
{
    /* All 32 subsets (0 = empty, 1..31 = every non-empty combination of the 5 editions). */
    for (unsigned mask = 0; mask < (1U << (unsigned)EDITION_COUNT); ++mask) {
        InstI18nSet *set = inst_i18n_set_new();
        Test_Check(set != nullptr, "i18n set allocates");
        for (size_t i = 0; i < EDITION_COUNT; ++i) {
            if (!(mask & (1u << i))) continue;
            size_t added = 0;
            Test_Check(inst_ragewars_i18n_extract(packs[i], set, nullptr, nullptr, &added) == 0,
                       "synthetic extract succeeds");
        }
        const bool has_en = (mask & ((1U << 0U) | (1U << 1U) | (1U << 2U) | (1U << 3U))) != 0;
        const bool has_eu = (mask & ((1U << 2U) | (1U << 3U))) != 0;
        const bool has_eux = (mask & (1U << 3U)) != 0;
        const bool has_de = (mask & (1U << 4U)) != 0;
        Test_Check((inst_i18n_set_size(set, "en") > 0) == has_en, "subset en presence matches");
        Test_Check((inst_i18n_set_size(set, "es") > 0) == has_eu, "subset es presence matches");
        Test_Check((inst_i18n_set_size(set, "fr") > 0) == has_eux, "subset fr presence matches");
        Test_Check((inst_i18n_set_size(set, "it") > 0) == has_eux, "subset it presence matches");
        Test_Check((inst_i18n_set_size(set, "de") > 0) == has_de, "subset de presence matches");
        if (mask == (1U << (unsigned)EDITION_COUNT) - 1U) {
            char dir[INST_PATH];
            snprintf(dir, sizeof dir, "%s/unit-i18n", work);
            Test_Check(motech_fs_mkdirs(motech_fs_host(), work) == MOTECH_OK, "create unit work dir");
            Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, dir) == MOTECH_OK, "clean unit i18n");
            Test_Check(inst_i18n_set_write(set, dir) == 0, "write combined 5-edition i18n");
            InstI18nSet *reloaded = inst_i18n_set_new();
            size_t skipped = 0;
            Test_Check(inst_i18n_set_load(reloaded, dir, false, &skipped) == 0 && skipped == 0, "reload i18n");
            assert_i18n_sets_equal(set, reloaded);
            inst_i18n_set_free(reloaded);
        }
        inst_i18n_set_free(set);
    }
}

/**
 * Every installation order of the editions yields the same language tables.
 * @param packs One pack for each edition.
 */
static void check_order_permutations(InstPack *const packs[EDITION_COUNT])
{
    /* All 120 full permutations (5! = 120) must produce identical language tables. */
    size_t order[EDITION_COUNT] = {0, 1, 2, 3, 4};
    InstI18nSet *baseline = nullptr;
    size_t perm_count = 0;
    do {
        InstI18nSet *set = inst_i18n_set_new();
        Test_Check(set != nullptr, "perm set allocates");
        for (size_t k = 0; k < EDITION_COUNT; ++k) {
            size_t added = 0;
            Test_Check(inst_ragewars_i18n_extract(packs[order[k]], set, nullptr, nullptr, &added) == 0,
                       "perm extract succeeds");
        }
        if (!baseline) {
            baseline = set;
        } else {
            assert_i18n_sets_equal(baseline, set);
            inst_i18n_set_free(set);
        }
        ++perm_count;
    } while (next_permutation(order, EDITION_COUNT));
    Test_Check(perm_count == 120, "all 120 permutations checked");
    inst_i18n_set_free(baseline);
}

/**
 * Test entry point.
 * @param argc Argument count.
 * @param argv Program name and the scratch directory.
 * @return 0 on success.
 */
int main(int argc, char **argv)
{
    Test_Check(argc == 2, "usage: test_rom_permutations WORK");
    run_unit_permutations(argv[1]);
    check_overwrite(argv[1]);
    puts("rom_permutations_unit: ok (32 subsets, 120 order permutations, 3 byte orders, overwrite both ways)");
    return 0;
}
