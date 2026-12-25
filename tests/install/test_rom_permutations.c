/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Exhaustive ROM combination and permutation asset install tests.
 *
 * Verifies every subset combination (all 32 subsets of the 5 editions), every installation order permutation
 * (all 120 full permutations of the 5 editions plus all 20 ordered pairs), and all three N64 byte-order formats
 * (.z64, .v64, .n64) in both fast in-memory unit mode and real-ROM installation mode.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "../test_check.h"
#include "assets/pack_pk3.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_i18n.h"

enum {
    SKIPPED = 77,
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

/** Loaded real ROM and its extracted verified pack for real-ROM permutation tests. */
typedef struct {
    const InstDump *dump;
    char rom_path[INST_PATH];
    char pack_dir[INST_PATH];
} RealRomEntry;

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
 * InstI18nRead callback reading from a SyntheticRom in memory.
 * @param context SyntheticRom pointer.
 * @param offset Byte offset to read.
 * @param out Destination buffer.
 * @param size Byte count to read.
 * @return 0 on success, -1 on out-of-range read.
 */
static int read_synthetic_rom(void *context, size_t offset, void *out, size_t size)
{
    const SyntheticRom *rom = context;
    if (offset > rom->size || size > rom->size - offset) return -1;
    memcpy(out, rom->bytes + offset, size);
    return 0;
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
 * Runs fast in-memory combination and permutation tests across all 5 synthetic editions.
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

    /* All 32 subsets (0 = empty, 1..31 = every non-empty combination of the 5 editions). */
    for (unsigned mask = 0; mask < (1U << (unsigned)EDITION_COUNT); ++mask) {
        InstI18nSet *set = inst_i18n_set_new();
        Test_Check(set != nullptr, "i18n set allocates");
        for (size_t i = 0; i < EDITION_COUNT; ++i) {
            if (!(mask & (1u << i))) continue;
            size_t added = 0;
            Test_Check(inst_i18n_extract(set, roms[i].id, read_synthetic_rom, &roms[i], nullptr, nullptr, &added) == 0,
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
            (void)snprintf(dir, sizeof dir, "%s/unit-i18n", work);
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

    /* All 120 full permutations (5! = 120) must produce identical language tables. */
    size_t order[EDITION_COUNT] = {0, 1, 2, 3, 4};
    InstI18nSet *baseline = nullptr;
    size_t perm_count = 0;
    do {
        InstI18nSet *set = inst_i18n_set_new();
        Test_Check(set != nullptr, "perm set allocates");
        for (size_t k = 0; k < EDITION_COUNT; ++k) {
            size_t added = 0;
            Test_Check(inst_i18n_extract(set, roms[order[k]].id, read_synthetic_rom, &roms[order[k]], nullptr, nullptr,
                                         &added) == 0,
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

    for (size_t i = 0; i < EDITION_COUNT; ++i) free(roms[i].bytes);
    puts("rom_permutations_unit: ok (32 subsets, 120 order permutations, 3 byte orders)");
}

/**
 * Verifies one installed user tree passes inst_assets_check and that its pack holds every asset folder and the catalog.
 * @param user User tree directory containing games/.
 * @param expected_dump Expected active dump id after extraction.
 */
static void verify_installed_user_tree(const char *user, const char *expected_dump)
{
    InstAssets assets;
    char err[256] = "";
    Test_Check(inst_assets_check(&assets, &inst_game, user, nullptr) == INST_ASSETS_OK, assets.message);
    Pack_Pk3 *pk3 = nullptr;
    char path[INST_PATH];
    (void)snprintf(path, sizeof path, "%s/%s.pk3", assets.dir, expected_dump);
    pk3 = Pack_Pk3Open(path, err, sizeof err);
    Test_Check(pk3 != nullptr, err);
    static const char *const prefixes[] = {"audio/sfx/", "audio/music/", "textures/ui/", "textures/world/", "textures/sprites/",
                                           "models/", "levels/", "data/world/", "data/text/", "data/ui/pages/"};
    size_t files[sizeof prefixes / sizeof prefixes[0]] = {0};
    for (size_t i = 0; i < Pack_Pk3Count(pk3); ++i)
        for (size_t k = 0; k < sizeof prefixes / sizeof prefixes[0]; ++k)
            files[k] += !strncmp(Pack_Pk3Name(pk3, i), prefixes[k], strlen(prefixes[k]));
    for (size_t k = 0; k < sizeof prefixes / sizeof prefixes[0]; ++k) Test_Check(files[k] > 0, prefixes[k]);
    Test_Check(Pack_Pk3Exists(pk3, "data/audio/cues.json"), "cues.json exists");
    Test_Check(Pack_Pk3Exists(pk3, "textures/world/index.txt"), "world index exists");
    Test_Check(Pack_Pk3Exists(pk3, "data/catalog.json"), "the asset catalog exists");
    Pack_Pk3Close(pk3);
}

/**
 * Runs real-ROM combination, permutation, sequential overwrite, and byte-order install tests.
 * @param rom_dir Directory holding baserom.<id>.z64 files.
 * @param work Writable scratch directory.
 * @return 0 on success, 77 if no ROMs exist in rom_dir.
 */
static int run_real_rom_permutations(const char *rom_dir, const char *work)
{
    RealRomEntry found[EDITION_COUNT];
    size_t count = 0;
    for (size_t i = 0; i < inst_game.dump_count && count < EDITION_COUNT; ++i) {
        const InstDump *dump = &inst_game.dumps[i];
        if (!dump->supported) continue;
        char path[INST_PATH];
        (void)snprintf(path, sizeof path, "%s/baserom.%s.z64", rom_dir, dump->id);
        FILE *f = fopen(path, "rb");
        if (!f) continue;
        (void)fclose(f);
        found[count].dump = dump;
        (void)snprintf(found[count].rom_path, sizeof found[count].rom_path, "%s", path);
        (void)snprintf(found[count].pack_dir, sizeof found[count].pack_dir, "%s/stage-%s", work, dump->id);
        ++count;
    }
    if (count == 0) return SKIPPED;

    /* 0-ROM empty tree must report INST_ASSETS_MISSING cleanly. */
    char empty_user[INST_PATH];
    (void)snprintf(empty_user, sizeof empty_user,"%s/empty-user", work);
    Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, empty_user) == MOTECH_OK, "clean empty user");
    Test_Check(!inst_user_prepare(empty_user), "prepare empty user");
    InstAssets empty_assets;
    Test_Check(inst_assets_check(&empty_assets, &inst_game, empty_user, nullptr) == INST_ASSETS_MISSING,
               "empty user reports missing");

    /* Load every provided ROM once, verify all 3 byte-order formats, and stage its pack once. */
    InstRom loaded[EDITION_COUNT];
    InstPack *packs[EDITION_COUNT];
    for (size_t i = 0; i < count; ++i) {
        Test_Check(inst_rom_load(&loaded[i], &inst_game, found[i].rom_path) == INST_ROM_SUPPORTED, found[i].dump->id);
        check_byte_order_permutations(loaded[i].bytes, 4096);
        Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, found[i].pack_dir) == MOTECH_OK,
                   "clean stage");
        Test_Check(!inst_user_prepare(found[i].pack_dir), "prepare stage");
        char err[512] = "";
        Test_Check(!inst_assets_extract(&inst_game, found[i].pack_dir, &loaded[i], nullptr, err, sizeof err), err);
        verify_installed_user_tree(found[i].pack_dir, found[i].dump->id);
        /* the installed base holds the cartridge image and the Wave 2 media, so the cart's runtime pack is staged from
         * the loaded image and verified by opening it */
        char stage[INST_PATH];
        (void)snprintf(stage, sizeof stage, "%s/ragewars-pack", found[i].pack_dir);
        Test_Check(!mkdir(stage, 0755) && !inst_ragewars_pack_stage(&inst_game, &loaded[i], stage), "stage the runtime pack");
        packs[i] = inst_ragewars_pack_open(&inst_game, stage);
        Test_Check(packs[i] != nullptr, "open staged runtime pack");
    }

    /* Every non-empty subset combination (2^count - 1) of provided real ROMs for i18n composition. */
    for (unsigned mask = 1; mask < (1u << count); ++mask) {
        InstI18nSet *set = inst_i18n_set_new();
        Test_Check(set != nullptr, "subset set allocates");
        for (size_t i = 0; i < count; ++i) {
            if (!(mask & (1u << i))) continue;
            size_t added = 0;
            Test_Check(inst_ragewars_i18n_extract(packs[i], set, nullptr, nullptr, &added) == 0, found[i].dump->id);
        }
        Test_Check(inst_i18n_set_count(set) > 0, "subset yields at least one language");
        inst_i18n_set_free(set);
    }

    /* Every full order permutation (count!) of all provided real ROMs yields identical i18n language tables. */
    size_t order[EDITION_COUNT];
    for (size_t i = 0; i < count; ++i) order[i] = i;
    InstI18nSet *baseline = nullptr;
    size_t perms = 0;
    do {
        InstI18nSet *set = inst_i18n_set_new();
        Test_Check(set != nullptr, "real perm set allocates");
        for (size_t k = 0; k < count; ++k) {
            size_t added = 0;
            Test_Check(inst_ragewars_i18n_extract(packs[order[k]], set, nullptr, nullptr, &added) == 0,
                       found[order[k]].dump->id);
        }
        if (!baseline) {
            baseline = set;
        } else {
            assert_i18n_sets_equal(baseline, set);
            inst_i18n_set_free(set);
        }
        ++perms;
    } while (next_permutation(order, count));
    inst_i18n_set_free(baseline);

    /* Every ordered pair (A -> B for all A != B) sequentially overwrites one user directory cleanly. */
    char pair_user[INST_PATH];
    (void)snprintf(pair_user, sizeof pair_user,"%s/pair-overwrite", work);
    size_t pairs = 0;
    for (size_t a = 0; a < count; ++a) {
        for (size_t b = 0; b < count; ++b) {
            if (a == b) continue;
            char err[512] = "";
            Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, pair_user) == MOTECH_OK, "clean pair");
            Test_Check(!inst_user_prepare(pair_user), "prepare pair");
            Test_Check(!inst_assets_extract(&inst_game, pair_user, &loaded[a], nullptr, err, sizeof err), err);
            verify_installed_user_tree(pair_user, found[a].dump->id);
            Test_Check(!inst_assets_extract(&inst_game, pair_user, &loaded[b], nullptr, err, sizeof err), err);
            verify_installed_user_tree(pair_user, found[b].dump->id);
            ++pairs;
        }
    }

    for (size_t i = 0; i < count; ++i) {
        inst_pack_close(packs[i]);
        inst_rom_free(&loaded[i]);
    }
    printf("rom_permutations_real: ok (%zu roms, %u subsets, %zu full perms, %zu ordered pairs)\n", count,
           (1u << count) - 1u, perms, pairs);
    return 0;
}

/**
 * Test entry point supporting --unit WORK and --real ROM_DIR WORK modes.
 * @param argc Argument count.
 * @param argv Mode flag and path arguments.
 * @return 0 on success, 77 when real mode finds no ROMs.
 */
int main(int argc, char **argv)
{
    if (argc == 3 && !strcmp(argv[1], "--unit")) {
        run_unit_permutations(argv[2]);
        return 0;
    }
    if (argc == 4 && !strcmp(argv[1], "--real")) {
        return run_real_rom_permutations(argv[2], argv[3]);
    }
    Test_Check(false, "usage: test_rom_permutations (--unit WORK | --real ROM_DIR WORK)");
    return 1;
}
