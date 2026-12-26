/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The STORE .pk3 reader, mapped and unmapped: lookup and reads, a level loaded out of an archive,
 * each refused field, every truncation and byte corruption, and every failed allocation, with no
 * block or descriptor left behind. */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../test_text.h"
#include "assets/pack_level.h"
#include "assets/pack_pk3.h"
#include "fixtures.h"
#include "support.h"

typedef Pack_Pk3 *(*OpenFn)(const char *, char *, size_t);
static const OpenFn OPENERS[] = {Pack_Pk3Open, Pack_Pk3OpenPread};

static char path[] = "amlp_pk3_XXXXXX";

static int open_descriptors(void) {
    DIR *dir = opendir("/proc/self/fd");
    int count = 0;
    if (!dir)
        return -1;
    while (readdir(dir))
        count++;
    closedir(dir);
    return count;
}

/* Child names joined by commas. */
static int join(void *user, const char *name) {
    char *out = user;
    const size_t used = strlen(out);
    Test_Text(out + used, 256u - used, "%s,", name);
    return 0;
}

static int stop(void *user, const char *name) {
    (void)name;
    ++*(int *)user;
    return 7;
}

static void test_level_from_archive(void) {
    static const char json[] =
        "{\"id\":1,\"geometry\":\"levels/0001/level.glb\",\"sections\":[\"cols\",\"empty\"]}";
    uint8_t glb[FX_GLB_CAP], zip[FX_ZIP_CAP];
    const size_t glb_size = Fx_Model(glb);
    const FxEntry entries[] = {{"levels/0001/level.json", json, sizeof json - 1u},
                               {"models/0001.glb", glb, glb_size},
                               {"levels/0001/level.glb", glb, glb_size},
                               {"levels/0001/empty.bin", "", 0},
                               {"levels/0001/cols.bin", "cols", 4}};
    Fx_WriteFile(path, zip, Fx_Zip(zip, entries, 5));
    for (size_t o = 0; o < 2; ++o) {
        const long before = Heap_Live();
        const int descriptors = open_descriptors();
        char error[128] = "";
        Pack_Pk3 *pk3 = OPENERS[o](path, error, sizeof error);
        CHECK(pk3 && Pack_Pk3Count(pk3) == 5 && Pack_Pk3IsMapped(pk3) == (o == 0));
        CHECK(strcmp(Pack_Pk3Name(pk3, 0), "levels/0001/cols.bin") == 0);
        CHECK(strcmp(Pack_Pk3Name(pk3, 4), "models/0001.glb") == 0 && !Pack_Pk3Name(pk3, 5));
        CHECK(Pack_Pk3Exists(pk3, "levels/0001/empty.bin") &&
              !Pack_Pk3Exists(pk3, "levels/0001/nav.bin"));
        CHECK(!Pack_Pk3Exists(pk3, "") && !Pack_Pk3Exists(pk3, nullptr) &&
              !Pack_Pk3Exists(pk3, "levels"));
        CHECK(Pack_Pk3HasDir(pk3, "") && Pack_Pk3HasDir(pk3, "levels/0001") &&
              !Pack_Pk3HasDir(pk3, "level"));
        CHECK(!Pack_Pk3HasDir(pk3, "models/0001.glb"));
        CHECK(Pack_Pk3Verify(pk3, error, sizeof error) == MOTECH_OK);
        char names[256] = "";
        CHECK(Pack_Pk3ListDir(pk3, "", join, names) == MOTECH_OK &&
              strcmp(names, "levels,models,") == 0);
        names[0] = '\0';
        CHECK(Pack_Pk3ListDir(pk3, "levels/0001", join, names) == MOTECH_OK);
        CHECK(strcmp(names, "cols.bin,empty.bin,level.glb,level.json,") == 0);
        int calls = 0;
        CHECK(Pack_Pk3ListDir(pk3, "levels/0001", stop, &calls) == 7 && calls == 1);

        void *data = nullptr;
        size_t size = 0;
        CHECK(Pack_Pk3Read(pk3, "levels/0001/cols.bin", 4, &data, &size) == MOTECH_OK && size == 4);
        CHECK(data && memcmp(data, "cols", 5) == 0);
        free(data);
        CHECK(Pack_Pk3Read(pk3, "levels/0001/cols.bin", 3, &data, &size) == MOTECH_ERR_FORMAT &&
              !data && !size);
        CHECK(Pack_Pk3Read(pk3, "levels/0001/nav.bin", 4, &data, &size) == MOTECH_ERR_NOT_FOUND &&
              !data);
        CHECK(Pack_Pk3Read(pk3, nullptr, 4, &data, &size) == MOTECH_ERR_INVALID);

        MemVfs vfs = {MEM_VFS_MAGIC, nullptr, 0, pk3};
        for (int cycle = 0; cycle < 20; ++cycle) {
            Pack_Level level;
            CHECK(Pack_LevelOpen(Mem_Handle(&vfs), 1, &level) == MOTECH_OK &&
                  level.section_count == 2);
            CHECK(Pack_LevelGeometry(&level) != nullptr);
            Pack_LevelClose(&level);
        }
        Pack_Pk3Close(pk3);
        CHECK(Heap_Live() == before && open_descriptors() == descriptors);
    }
}

/* Opens the file both ways. Whatever opens is read and verified through. Returns how many openers
 * took it. */
static int exercise(void) {
    int opened = 0;
    for (size_t o = 0; o < 2; ++o) {
        const long before = Heap_Live();
        char error[128] = "";
        Pack_Pk3 *pk3 = OPENERS[o](path, error, sizeof error);
        if (!pk3)
            CHECK(error[0] != '\0');
        if (pk3) {
            opened++;
            for (size_t i = 0; i < Pack_Pk3Count(pk3); ++i) {
                void *data = nullptr;
                size_t size = 0;
                const int status =
                    Pack_Pk3Read(pk3, Pack_Pk3Name(pk3, i), FX_ZIP_CAP, &data, &size);
                CHECK(status == MOTECH_OK || status == MOTECH_ERR_FORMAT);
                free(data);
            }
            const int status = Pack_Pk3Verify(pk3, error, sizeof error);
            CHECK(status == MOTECH_OK || status == MOTECH_ERR_FORMAT);
            char names[256] = "";
            CHECK(Pack_Pk3ListDir(pk3, "d", join, names) == MOTECH_OK);
            Pack_Pk3Close(pk3);
        }
        CHECK(Heap_Live() == before);
    }
    CHECK(opened != 1); /* mapped and unmapped agree on what is an archive */
    return opened;
}

static size_t small_zip(uint8_t zip[static FX_ZIP_CAP]) {
    static const FxEntry entries[] = {{"d/aa.bin", "hello", 5}, {"d/bb.bin", "", 0}};
    return Fx_Zip(zip, entries, 2);
}

typedef struct {
    size_t offset; /* into the first central directory record */
    uint32_t value;
    unsigned bytes;
} Field;

static void test_refused_fields(void) {
    static const Field fields[] = {
        {0, 0, 4},            /* no record signature */
        {8, 1, 2},            /* encrypted */
        {10, 8, 2},           /* deflated */
        {20, 4, 4},           /* sizes that differ */
        {28, 0, 2},           /* no name */
        {28, 0xFFFF, 2},      /* a name past the directory */
        {30, 0xFFFF, 2},      /* extra bytes past the directory */
        {42, 0xFFFFFFFFu, 4}, /* a local header past the file */
    };
    uint8_t zip[FX_ZIP_CAP];
    for (size_t i = 0; i < sizeof fields / sizeof *fields; ++i) {
        const size_t size = small_zip(zip);
        uint8_t *at = zip + Fx_ZipDirectory(zip, size) + fields[i].offset;
        for (unsigned b = 0; b < fields[i].bytes; ++b)
            at[b] = (uint8_t)(fields[i].value >> (8u * b));
        Fx_WriteFile(path, zip, size);
        CHECK(exercise() == 0);
    }
    static const char *const names[] = {"/a", "a//b", "..", "../a", "a/../b", "./a", "a/.", "a\\b"};
    for (size_t i = 0; i < sizeof names / sizeof *names; ++i) {
        const FxEntry entry = {names[i], "x", 1};
        Fx_WriteFile(path, zip, Fx_Zip(zip, &entry, 1));
        CHECK(exercise() == 0);
    }
    const FxEntry twice[] = {{"a", "1", 1}, {"a", "2", 1}};
    Fx_WriteFile(path, zip, Fx_Zip(zip, twice, 2));
    CHECK(exercise() == 0);

    /* End record: entry count and directory place that say zip64 or point outside the file. */
    static const Field ends[] = {{10, 0xFFFF, 2},      {10, 3, 2},       {12, 0xFFFFFFFFu, 4},
                                 {16, 0xFFFFFFFFu, 4}, {12, 0x10000, 4}, {16, 0x10000, 4}};
    for (size_t i = 0; i < sizeof ends / sizeof *ends; ++i) {
        const size_t size = small_zip(zip);
        uint8_t *at = zip + size - 22u + ends[i].offset;
        for (unsigned b = 0; b < ends[i].bytes; ++b)
            at[b] = (uint8_t)(ends[i].value >> (8u * b));
        Fx_WriteFile(path, zip, size);
        CHECK(exercise() == 0);
    }

    /* Damaged content opens, and Verify names it. */
    const size_t size = small_zip(zip);
    zip[30 + 8] ^= 1u;
    Fx_WriteFile(path, zip, size);
    for (size_t o = 0; o < 2; ++o) {
        char error[128] = "";
        Pack_Pk3 *pk3 = OPENERS[o](path, error, sizeof error);
        CHECK(pk3 && Pack_Pk3Verify(pk3, error, sizeof error) == MOTECH_ERR_FORMAT);
        CHECK(strstr(error, "d/aa.bin") != nullptr);
        Pack_Pk3Close(pk3);
    }
    char error[128] = "";
    CHECK(!Pack_Pk3Open("amlp_no_such_file", error, sizeof error) && error[0]);
    CHECK(!Pack_Pk3Open("", nullptr, 0) && !Pack_Pk3Open(nullptr, nullptr, 0) &&
          !Pack_Pk3Open(".", nullptr, 0));
    CHECK(Pack_Pk3Verify(nullptr, error, sizeof error) == MOTECH_ERR_INVALID);
    CHECK(Pack_Pk3Count(nullptr) == 0 && !Pack_Pk3IsMapped(nullptr) &&
          !Pack_Pk3HasDir(nullptr, ""));
    Pack_Pk3Close(nullptr);
}

static void test_corruption(void) {
    uint8_t zip[FX_ZIP_CAP];
    const size_t size = small_zip(zip);
    const int descriptors = open_descriptors();
    Fx_WriteFile(path, zip, size);
    CHECK(exercise() == 2);
    for (size_t n = 0; n < size; ++n) {
        Fx_WriteFile(path, zip, n);
        CHECK(exercise() == 0);
    }
    for (size_t i = 0; i < size; ++i) {
        zip[i] ^= 0xFFu;
        Fx_WriteFile(path, zip, size);
        (void)exercise();
        zip[i] ^= 0xFFu;
    }
    CHECK(open_descriptors() == descriptors);
}

static void test_allocation_failures(void) {
    uint8_t zip[FX_ZIP_CAP];
    Fx_WriteFile(path, zip, small_zip(zip));
    for (size_t o = 0; o < 2; ++o) {
        const long before = Heap_Live();
        const int descriptors = open_descriptors();
        size_t nth = 1;
        for (; nth < 64; ++nth) {
            char error[128] = "";
            Heap_FailAt(nth);
            Pack_Pk3 *pk3 = OPENERS[o](path, error, sizeof error);
            const bool refused = Heap_Failed();
            Heap_FailAt(0);
            CHECK(refused ? !pk3 && error[0] : pk3 != nullptr);
            Pack_Pk3Close(pk3);
            CHECK(Heap_Live() == before);
            if (!refused)
                break;
        }
        CHECK(nth > 5 && nth < 64 && open_descriptors() == descriptors);
    }
}

int main(void) {
    const int fd = mkstemp(path);
    if (fd < 0 || close(fd) != 0)
        return EXIT_FAILURE;
    test_level_from_archive();
    test_refused_fields();
    test_corruption();
    test_allocation_failures();
    CHECK(unlink(path) == 0);
    return Check_Result();
}
