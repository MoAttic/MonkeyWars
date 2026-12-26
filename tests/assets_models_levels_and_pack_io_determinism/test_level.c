/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The level reader: section lookup, refusals of level.json and its files, failed allocations,
 * repeated open and close, and the limits the real mounted VFS puts under it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "assets/pack_level.h"
#include "fixtures.h"
#include "support.h"
#include "../test_text.h"

#define GOOD_JSON                                                                                  \
    "{\"id\":1,\"geometry\":\"levels/0001/level.glb\",\"sections\":[\"cols\",\"empty\",\"nav\"]}"

static const uint8_t COLS[] = {1, 2, 3, 4, 5};
static const uint8_t NAV[] = {9, 8, 7};

/* Whether the last open reached its failed allocation, and the digest of what it read. */
static bool injected;
static uint64_t opened;

static uint64_t level_digest(const Pack_Level *level) {
    uint64_t hash = Fx_ModelDigest(DIGEST_SEED, &level->geometry);
    for (size_t i = 0; i < level->section_count; ++i) {
        hash = Digest_Bytes(hash, level->sections[i].name, strlen(level->sections[i].name) + 1u);
        hash = Digest_Bytes(hash, level->sections[i].bytes, level->sections[i].size);
    }
    return hash;
}

/* Opens level 1 from level.json text beside the good files. A refusal leaves the level empty, and
 * no open keeps a block after the close. */
static int open_json(const void *json, size_t json_size, size_t fail_at) {
    static uint8_t glb[FX_GLB_CAP];
    const size_t glb_size = Fx_Model(glb);
    const MemFile files[] = {{"levels/0001/level.json", json, json_size},
                             {"levels/0001/level.glb", glb, glb_size},
                             {"levels/0001/cols.bin", COLS, sizeof COLS},
                             {"levels/0001/empty.bin", "", 0},
                             {"levels/0001/nav.bin", NAV, sizeof NAV}};
    MemVfs vfs = {MEM_VFS_MAGIC, files, sizeof files / sizeof *files, nullptr};
    const long before = Heap_Live();
    Pack_Level level;
    memset(&level, 0x5A, sizeof level);
    Heap_FailAt(fail_at);
    const int status = Pack_LevelOpen(Mem_Handle(&vfs), 1, &level);
    injected = Heap_Failed();
    Heap_FailAt(0);
    opened = level_digest(&level);
    if (status != MOTECH_OK) {
        CHECK(level.id == 0 && !level.sections && !level.section_count && !level.geometry.vertices);
        CHECK(!Pack_LevelGeometry(&level));
    }
    Pack_LevelClose(&level);
    CHECK(Heap_Live() == before);
    return status;
}

static int open_text(const char *json) {
    return open_json(json, strlen(json), 0);
}

static void check_section(const Pack_Level *level, const char *name, const void *want,
                          size_t want_size) {
    const uint8_t *bytes = nullptr;
    size_t size = SIZE_MAX;
    CHECK(Pack_LevelSection(level, name, &bytes, &size) == MOTECH_OK);
    CHECK(size == want_size && bytes != nullptr);
    if (size == want_size && bytes && want_size)
        CHECK(memcmp(bytes, want, want_size) == 0);
}

static void test_lookup_and_cycles(void) {
    uint8_t glb[FX_GLB_CAP];
    const size_t glb_size = Fx_Model(glb);
    static const char bare[] = "{\"id\":2,\"sections\":[]}";
    const MemFile files[] = {{"levels/0001/level.json", GOOD_JSON, strlen(GOOD_JSON)},
                             {"levels/0001/level.glb", glb, glb_size},
                             {"levels/0001/cols.bin", COLS, sizeof COLS},
                             {"levels/0001/empty.bin", "", 0},
                             {"levels/0001/nav.bin", NAV, sizeof NAV},
                             {"levels/0002/level.json", bare, sizeof bare - 1u}};
    MemVfs vfs = {MEM_VFS_MAGIC, files, sizeof files / sizeof *files, nullptr};
    const long before = Heap_Live();
    for (int cycle = 0; cycle < 100; ++cycle) {
        Pack_Level level;
        CHECK(Pack_LevelOpen(Mem_Handle(&vfs), 1, &level) == MOTECH_OK);
        CHECK(level.id == 1 && level.section_count == 3);
        CHECK(Pack_LevelGeometry(&level) && Pack_LevelGeometry(&level)->part_count == 3);
        check_section(&level, "nav", NAV, sizeof NAV);
        check_section(&level, "cols", COLS, sizeof COLS);
        check_section(&level, "empty", "", 0);
        const uint8_t *bytes = nullptr;
        size_t size = 0;
        CHECK(Pack_LevelSection(&level, "col", &bytes, &size) == MOTECH_ERR_NOT_FOUND);
        CHECK(Pack_LevelSection(&level, "", &bytes, &size) == MOTECH_ERR_NOT_FOUND);
        CHECK(Pack_LevelSection(&level, "level", &bytes, &size) == MOTECH_ERR_NOT_FOUND);
        CHECK(Pack_LevelSection(&level, nullptr, &bytes, &size) == MOTECH_ERR_INVALID);
        CHECK(Pack_LevelSection(&level, "nav", nullptr, &size) == MOTECH_ERR_INVALID);
        CHECK(Pack_LevelSection(&level, "nav", &bytes, nullptr) == MOTECH_ERR_INVALID);
        Pack_LevelClose(&level);
        Pack_LevelClose(&level);
        CHECK(Pack_LevelSection(&level, "nav", &bytes, &size) == MOTECH_ERR_NOT_FOUND);
    }
    Pack_Level level;
    CHECK(Pack_LevelOpen(Mem_Handle(&vfs), 2, &level) == MOTECH_OK);
    CHECK(level.section_count == 0 && !level.sections && !Pack_LevelGeometry(&level));
    Pack_LevelClose(&level);
    CHECK(Pack_LevelOpen(Mem_Handle(&vfs), 3, &level) == MOTECH_ERR_NOT_FOUND);
    CHECK(Pack_LevelOpen(nullptr, 1, &level) == MOTECH_ERR_INVALID);
    CHECK(Pack_LevelOpen(Mem_Handle(&vfs), 1, nullptr) == MOTECH_ERR_INVALID);
    CHECK(!Pack_LevelGeometry(nullptr));
    Pack_LevelClose(nullptr);
    CHECK(Heap_Live() == before);
}

static void test_refusals(void) {
    static const char *const bad[] = {
        "",
        "[]",
        "null",
        "{}",
        "{\"sections\":[]}",
        "{\"id\":1}",
        "{\"id\":2,\"sections\":[]}",
        "{\"id\":-1,\"sections\":[]}",
        "{\"id\":1.0,\"sections\":[]}",
        "{\"id\":\"1\",\"sections\":[]}",
        "{\"id\":4294967297,\"sections\":[]}",
        "{\"id\":18446744073709551617,\"sections\":[]}",
        "{\"id\":1,\"sections\":{}}",
        "{\"id\":1,\"sections\":\"cols\"}",
        "{\"id\":1,\"sections\":[7]}",
        "{\"id\":1,\"sections\":[\"\"]}",
        "{\"id\":1,\"sections\":[\"cols\",\"cols\"]}",
        "{\"id\":1,\"sections\":[\"../cols\"]}",
        "{\"id\":1,\"sections\":[\"a/b\"]}",
        "{\"id\":1,\"sections\":[\"cols.bin\"]}",
        "{\"id\":1,\"sections\":[\"COLS\"]}",
        "{\"id\":1,\"geometry\":null,\"sections\":[]}",
        "{\"id\":1,\"geometry\":7,\"sections\":[]}",
        "{\"id\":1,\"geometry\":\"levels/0002/level.glb\",\"sections\":[]}",
        "{\"id\":1,\"geometry\":\"level.glb\",\"sections\":[]}",
        "{\"id\":1,\"sections\":[]} x",
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        const int status = open_text(bad[i]);
        if (status != MOTECH_ERR_FORMAT)
            (void)fprintf(stderr, "level.json %zu: status %d\n", i, status);
        CHECK(status == MOTECH_ERR_FORMAT);
    }
    CHECK(open_text(GOOD_JSON) == MOTECH_OK);
    for (size_t n = 0; n < strlen(GOOD_JSON); ++n)
        CHECK(open_json(GOOD_JSON, n, 0) == MOTECH_ERR_FORMAT);

    /* A named file that is not there, after geometry and a section were already read. */
    CHECK(
        open_text(
            "{\"id\":1,\"geometry\":\"levels/0001/level.glb\",\"sections\":[\"cols\",\"gone\"]}") ==
        MOTECH_ERR_NOT_FOUND);

    /* A section name of 63 bytes is looked up, 64 is a valid pack name that the level has no room
     * for, 65 is no name. */
    char json[160];
    static const int lengths[] = {63, 64, 65};
    static const int statuses[] = {MOTECH_ERR_NOT_FOUND, MOTECH_ERR_INVALID, MOTECH_ERR_FORMAT};
    for (size_t i = 0; i < 3; ++i) {
        Test_Text(json, sizeof json, "{\"id\":1,\"sections\":[\"cols\",\"%0*d\"]}", lengths[i],
                       0);
        CHECK(open_text(json) == statuses[i]);
    }

    /* level.json of exactly the JSON limit opens, one byte more is refused. */
    enum { LIMIT = 1024 * 1024 };
    char *big = malloc(LIMIT + 1);
    CHECK(big != nullptr);
    if (!big)
        return;
    memset(big, ' ', LIMIT + 1);
    for (size_t i = 0; i < sizeof GOOD_JSON - 1u; ++i)
        big[i] = GOOD_JSON[i];
    CHECK(open_json(big, LIMIT, 0) == MOTECH_OK);
    CHECK(open_json(big, LIMIT + 1, 0) == MOTECH_ERR_FORMAT);
    free(big);
}

static void test_allocation_failures(void) {
    CHECK(open_text(GOOD_JSON) == MOTECH_OK);
    const uint64_t whole = opened;
    size_t nth = 1, out_of_memory = 0;
    for (; nth < 4096; ++nth) {
        const int status = open_json(GOOD_JSON, strlen(GOOD_JSON), nth);
        if (!injected)
            break;
        CHECK(status == MOTECH_OK || status == MOTECH_ERR_NOMEM || status == MOTECH_ERR_FORMAT);
        if (status == MOTECH_OK)
            CHECK(opened == whole);
        if (status == MOTECH_ERR_NOMEM)
            out_of_memory++;
    }
    CHECK(nth > 30 && nth < 4096 && out_of_memory > 10);
}

/* The same reader over the mounted VFS: a mod overrides a section, the VFS refuses an oversized one
 * and a link. */
static void test_mounted(void) {
    char root[] = "amlp_level_XXXXXX";
    CHECK(mkdtemp(root) != nullptr);
    if (chdir(root) != 0)
        exit(2);
    static const char *const dirs[] = {"base",   "base/levels",   "base/levels/0001",  "mods",
                                       "mods/m", "mods/m/levels", "mods/m/levels/0001"};
    for (size_t i = 0; i < sizeof dirs / sizeof *dirs; ++i)
        CHECK(mkdir(dirs[i], 0700) == 0);
    uint8_t glb[FX_GLB_CAP];
    Fx_WriteFile("base/levels/0001/level.glb", glb, Fx_Model(glb));
    Fx_WriteFile("base/levels/0001/level.json", GOOD_JSON, strlen(GOOD_JSON));
    Fx_WriteFile("base/levels/0001/cols.bin", COLS, sizeof COLS);
    Fx_WriteFile("base/levels/0001/empty.bin", "", 0);
    Fx_WriteFile("base/levels/0001/nav.bin", NAV, sizeof NAV);
    Fx_WriteFile("mods/m/levels/0001/nav.bin", COLS, 2);

    MoTechVfs *vfs = motech_vfs_create();
    const char *mods[] = {"m"};
    CHECK(vfs && motech_vfs_mount(vfs, ".", mods, 1) == MOTECH_OK);
    const long before = Heap_Live();
    Pack_Level level;
    for (int cycle = 0; cycle < 10; ++cycle) {
        CHECK(Pack_LevelOpen(vfs, 1, &level) == MOTECH_OK);
        check_section(&level, "nav", COLS, 2);
        check_section(&level, "empty", "", 0);
        Pack_LevelClose(&level);
    }

    const off_t over = (off_t)motech_pack_max_bytes(MOTECH_ASSET_BINARY) + 1;
    CHECK(truncate("mods/m/levels/0001/nav.bin", over) == 0);
    CHECK(Pack_LevelOpen(vfs, 1, &level) == MOTECH_ERR_FORMAT && !level.sections);
    CHECK(unlink("mods/m/levels/0001/nav.bin") == 0);
    CHECK(unlink("base/levels/0001/nav.bin") == 0);
    CHECK(Pack_LevelOpen(vfs, 1, &level) == MOTECH_ERR_NOT_FOUND && !level.sections);
    CHECK(symlink("cols.bin", "base/levels/0001/nav.bin") == 0);
    CHECK(Pack_LevelOpen(vfs, 1, &level) != MOTECH_OK && !level.sections);
    Fx_WriteFile("mods/m/levels/0001/level.glb", "glTF", 4);
    CHECK(Pack_LevelOpen(vfs, 1, &level) == MOTECH_ERR_FORMAT && !level.sections);
    CHECK(Heap_Live() == before);
    motech_vfs_destroy(vfs);

    static const char *const files[] = {
        "base/levels/0001/level.glb", "base/levels/0001/level.json",
        "base/levels/0001/cols.bin",  "base/levels/0001/empty.bin",
        "base/levels/0001/nav.bin",   "mods/m/levels/0001/level.glb"};
    for (size_t i = 0; i < sizeof files / sizeof *files; ++i)
        CHECK(unlink(files[i]) == 0);
    for (size_t i = sizeof dirs / sizeof *dirs; i-- > 0;)
        CHECK(rmdir(dirs[i]) == 0);
    CHECK(chdir("..") == 0);
    CHECK(rmdir(root) == 0);
}

int main(void) {
    test_lookup_and_cycles();
    Stderr_Mute(true);
    test_refusals();
    test_allocation_failures();
    Stderr_Mute(false);
    test_mounted();
    return Check_Result();
}
