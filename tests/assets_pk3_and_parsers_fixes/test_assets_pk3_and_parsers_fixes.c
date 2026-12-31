/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Pack_Pk3ListDir names every child once, in both read modes. The archives hold empty entries and
 * are written below the working directory, the reader takes a path. */
#include "assets/pack_pk3.h"
#include "qcommon/com_format.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "motech/status.h"

static int failures;

static void check(int ok, const char *what, int line) {
    if (ok)
        return;
    (void)fprintf(stderr, "assets_pk3_and_parsers_fixes:%d: %s\n", line, what);
    failures++;
}
#define CHECK(x) check((x) ? 1 : 0, #x, __LINE__)
#define COUNT(a) (sizeof(a) / sizeof *(a))

enum { NAME_BYTES = 32, LISTED_MAX = 6144, MANY = 2000 };

static const size_t many_names = (size_t)MANY * 3u;

static void put16(uint8_t *p, size_t v) {
    p[0] = (uint8_t)(v & 0xffu);
    p[1] = (uint8_t)((v >> 8u) & 0xffu);
}

static void put32(uint8_t *p, size_t v) {
    put16(p, v & 0xffffu);
    put16(p + 2, (v >> 16u) & 0xffffu);
}

/* Writes an archive of empty stored entries, one for each name. */
static void write_archive(const char *path, const char *const *names, size_t count) {
    size_t total = 22u;
    for (size_t i = 0; i < count; ++i)
        total += 30u + 46u + 2u * strlen(names[i]);
    uint8_t *bytes = calloc(total, 1u);
    size_t *local = calloc(count, sizeof *local);
    if (!bytes || !local)
        exit(2);
    size_t at = 0;
    for (size_t i = 0; i < count; ++i) {
        const size_t length = strlen(names[i]);
        local[i] = at;
        put32(bytes + at, 0x04034b50u);
        put16(bytes + at + 26, length);
        memcpy(bytes + at + 30, names[i], length);
        at += 30u + length;
    }
    const size_t directory = at;
    for (size_t i = 0; i < count; ++i) {
        const size_t length = strlen(names[i]);
        put32(bytes + at, 0x02014b50u);
        put16(bytes + at + 28, length);
        put32(bytes + at + 42, local[i]);
        memcpy(bytes + at + 46, names[i], length);
        at += 46u + length;
    }
    put32(bytes + at, 0x06054b50u);
    put16(bytes + at + 10, count);
    put32(bytes + at + 12, at - directory);
    put32(bytes + at + 16, directory);
    FILE *file = fopen(path, "wb");
    if (!file || fwrite(bytes, 1, total, file) != total || fclose(file) != 0)
        exit(2);
    free(local);
    free(bytes);
}

typedef struct {
    char names[LISTED_MAX][NAME_BYTES];
    size_t count;
    size_t stop_after; /* 0 takes every name */
} Listed;

static int collect(void *user, const char *name) {
    Listed *listed = (Listed *)user;
    if (listed->count >= LISTED_MAX)
        return 1;
    Com_Text(listed->names[listed->count++], NAME_BYTES, "%s", name);
    return listed->stop_after && listed->count >= listed->stop_after ? 7 : 0;
}

static Listed listed;

static void expect_list(const Pack_Pk3 *pk3, const char *dir, const char *const *want, size_t count,
                        int line) {
    listed.count = 0;
    listed.stop_after = 0;
    check(Pack_Pk3ListDir(pk3, dir, collect, &listed) == MOTECH_OK, "listing succeeds", line);
    int same = listed.count == count;
    for (size_t i = 0; same && i < count; ++i)
        same = strcmp(listed.names[i], want[i]) == 0;
    if (same)
        return;
    (void)fprintf(stderr, "listing of \"%s\":", dir);
    for (size_t i = 0; i < listed.count && i < 16u; ++i)
        (void)fprintf(stderr, " %s", listed.names[i]);
    (void)fprintf(stderr, " (%zu names)\n", listed.count);
    check(0, "each child once, in order", line);
}
#define EXPECT_LIST(pk3, dir, want) expect_list((pk3), (dir), (want), COUNT(want), __LINE__)

typedef Pack_Pk3 *(*Opener)(const char *path, char *error, size_t error_cap);

static Pack_Pk3 *open_archive(Opener opener, const char *const *names, size_t count) {
    static const char path[] = "assets_pk3_and_parsers_fixes.pk3";
    write_archive(path, names, count);
    char error[128] = "";
    Pack_Pk3 *pk3 = opener(path, error, sizeof error);
    (void)unlink(path);
    if (!pk3) {
        (void)fprintf(stderr, "open failed: %s\n", error);
        exit(2);
    }
    return pk3;
}

/* '-' sorts before '/', so the file a, then a-b, then the directory a come out of the sorted index
 * in that order. */
static void test_file_and_directory_share_a_name(Opener opener) {
    static const char *const names[] = {"a", "a-b", "a/x"};
    static const char *const want[] = {"a", "a-b"};
    Pack_Pk3 *pk3 = open_archive(opener, names, COUNT(names));
    EXPECT_LIST(pk3, "", want);
    Pack_Pk3Close(pk3);
}

static void test_nested_with_many_siblings_between(Opener opener) {
    static const char *const names[] = {"d/a/y", "d/a.c", "d/a",   "d/a!", "d/a-b/z",
                                        "d/a-b", "d/a x", "d/a/x", "d/a0", "d/b/1",
                                        "d/b/2", "d/c",   "e"};
    static const char *const want[] = {"a", "a x", "a!", "a-b", "a.c", "a0", "b", "c"};
    static const char *const root[] = {"d", "e"};
    static const char *const inside[] = {"x", "y"};
    Pack_Pk3 *pk3 = open_archive(opener, names, COUNT(names));
    EXPECT_LIST(pk3, "d", want);
    EXPECT_LIST(pk3, "", root);
    EXPECT_LIST(pk3, "d/a", inside);
    listed.count = 0;
    listed.stop_after = 2;
    CHECK(Pack_Pk3ListDir(pk3, "d", collect, &listed) == 7);
    CHECK(listed.count == 2u);
    Pack_Pk3Close(pk3);
}

/* Every third name is a file, a hyphenated sibling and a directory of the file's name. */
static void test_many_shared_names(Opener opener) {
    static char text[MANY * 3][NAME_BYTES];
    static const char *names[MANY * 3];
    for (size_t i = 0; i < MANY; ++i) {
        Com_Text(text[i * 3], NAME_BYTES, "k%04zu", i);
        Com_Text(text[i * 3 + 1], NAME_BYTES, "k%04zu-x", i);
        Com_Text(text[i * 3 + 2], NAME_BYTES, "k%04zu/f", i);
    }
    for (size_t i = 0; i < many_names; ++i)
        names[i] = text[i];
    Pack_Pk3 *pk3 = open_archive(opener, names, COUNT(names));
    listed.count = 0;
    listed.stop_after = 0;
    CHECK(Pack_Pk3ListDir(pk3, "", collect, &listed) == MOTECH_OK);
    CHECK(listed.count == (size_t)MANY * 2u);
    for (size_t i = 1; i < listed.count; ++i) {
        if (strcmp(listed.names[i - 1], listed.names[i]) >= 0) {
            CHECK(!"names ascend without repeats");
            break;
        }
    }
    Pack_Pk3Close(pk3);
}

int main(void) {
    const Opener openers[] = {Pack_Pk3Open, Pack_Pk3OpenPread};
    for (size_t i = 0; i < COUNT(openers); ++i) {
        test_file_and_directory_share_a_name(openers[i]);
        test_nested_with_many_siblings_between(openers[i]);
        test_many_shared_names(openers[i]);
    }
    if (failures)
        (void)fprintf(stderr, "%d check(s) failed\n", failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
