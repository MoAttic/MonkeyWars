/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The VFS: the search path over the base pack, mod directories and zip packs, name rules, the inflate path on a
 * larger entry, damaged packs, and Com_FS* on top of it. Fixture: make_fixtures.c. */
#define _XOPEN_SOURCE 700
#include "../test_check.h"
#include "qcommon/com_public.h"
#include "sys/sys_public.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void Sys_Log(const char *message) {
    (void)message;
}
void *Sys_LoadFile(const char *path, size_t maximum, size_t *size) {
    *size = 0;
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    char *bytes = malloc(maximum + 1);
    size_t got = bytes ? fread(bytes, 1, maximum, f) : 0;
    fclose(f);
    if (bytes)
        bytes[got] = 0;
    *size = got;
    return bytes;
}
bool Sys_ReadFile(const char *path, void *buffer, size_t capacity, size_t *size) {
    *size = 0;
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    *size = fread(buffer, 1, capacity, f);
    fclose(f);
    return true;
}

static char user[4096];

/* the text of a name through the search path, or NULL */
static char *text(const Com_FsSearch *s, const char *name) {
    size_t size;
    return Com_FsReadAll(s, name, 1u << 20, &size);
}

static bool is(const Com_FsSearch *s, const char *name, const char *expect) {
    char *got = text(s, name);
    bool same = got && !strcmp(got, expect);
    if (!same)
        fprintf(stderr, "%s: got '%s', want '%s'\n", name, got ? got : "(null)", expect);
    free(got);
    return same;
}

static void names(void) {
    Test_Check(Com_FsValidName("a/b.txt") && Com_FsValidName("a.b") && Com_FsValidName("..a"), "plain names");
    const char *bad[] = {"", "/a", "../a", "a/../b", "./a", "a//b", "a/", "C:a", "a\\b", NULL};
    for (size_t i = 0; bad[i]; i++)
        Test_Check(!Com_FsValidName(bad[i]), "bad name refused");
    Test_Check(!Com_FsValidName(NULL), "null name refused");
    Test_Check(Com_FsValidGame("m1") && Com_FsValidGame("my-mod_2.x"), "mod names");
    const char *worse[] = {"", ".hidden", "..", "a/b", "a b", "base", "../m1", NULL};
    for (size_t i = 0; worse[i]; i++)
        Test_Check(!Com_FsValidGame(worse[i]), "bad mod name refused");
    Test_Check(!Com_FsValidGame(NULL), "null mod refused");
}

static void vanilla(void) {
    Com_FsSearch s;
    Test_Check(Com_FsSearchInit(&s, user, "") && s.count == 1, "fs_game empty mounts the base pack only");
    Test_Check(is(&s, "common.txt", "base") && is(&s, "sub/deep.txt", "base-deep") && is(&s, "rom.z64", "BASEROM"),
               "base reads");
    Test_Check(!text(&s, "loose-only.txt") && !text(&s, "../evil.txt") && !text(&s, "nothing"), "nothing leaks in");
    char path[4096];
    Test_Check(Com_FsResolve(&s, "rom.z64", path, sizeof path) && strstr(path, "base/rom.z64"), "cart resolves to base");
    Com_FsSearchFree(&s);
    /* a mod that does not exist, or a name that is not allowed, is vanilla too */
    const char *same[] = {"nomod", "../m1", "base", ".m1", "m1/", NULL};
    for (size_t i = 0; same[i]; i++) {
        Test_Check(Com_FsSearchInit(&s, user, same[i]) && s.count == 1 && is(&s, "common.txt", "base"), "vanilla");
        Com_FsSearchFree(&s);
    }
    Test_Check(!Com_FsSearchInit(&s, "/no/such/user/tree", "") && s.count == 0, "no base pack, no search path");
}

static void layering(void) {
    Com_FsSearch s;
    Test_Check(Com_FsSearchInit(&s, user, "m1"), "m1");
    /* directory, then the pack that sorts last, then the other packs (30-junk.pk3 does not open), then base */
    Test_Check(s.count == 4 && !s.mounts[0].zip && s.mounts[1].zip && s.mounts[2].zip && !s.mounts[3].zip &&
                   strstr(s.mounts[1].path, "20-b.zip") && strstr(s.mounts[2].path, "10-a.pk3"),
               "mount order");
    Test_Check(is(&s, "common.txt", "loose"), "loose file beats packs and base");
    Test_Check(is(&s, "pack10.txt", "p20") && is(&s, "only20.txt", "only20"), "later pack wins");
    Test_Check(is(&s, "sub/deep.txt", "pk10-deep"), "pack beats base");
    Test_Check(is(&s, "only-base.txt", "base-only") && is(&s, "loose-only.txt", "loose-only"), "fall through");
    Test_Check(!text(&s, "../evil.txt") && !text(&s, "dir") && !text(&s, "notes/x"), "escapes and directories");
    char path[4096];
    Test_Check(Com_FsResolve(&s, "common.txt", path, sizeof path) && strstr(path, "mods/m1/common.txt"),
               "loose file has a path");
    Test_Check(!Com_FsResolve(&s, "pack10.txt", path, sizeof path) && Com_FsLocate(&s, "pack10.txt") == 1,
               "a file in a pack has none");
    Test_Check(Com_FsResolve(&s, "only-base.txt", path, sizeof path) && strstr(path, "base/only-base.txt"),
               "base file path");
    Test_Check(!Com_FsResolve(&s, "pack10.txt", path, 8), "small buffer refused");
    /* the larger deflated entry survives a round trip */
    size_t size;
    char *big = Com_FsReadAll(&s, "big.txt", 1u << 20, &size), line[32];
    Test_Check(big != NULL, "big entry");
    size_t at = 0;
    for (int i = 0; i < 20000; i++) {
        int n = snprintf(line, sizeof line, "line %d\n", i);
        Test_Check(at + (size_t)n <= size && !memcmp(big + at, line, (size_t)n), "big entry content");
        at += (size_t)n;
    }
    Test_Check(at == size, "big entry size");
    free(big);
    Test_Check(!Com_FsReadAll(&s, "big.txt", 1000, &size) && size == 0, "maximum is enforced");
    Com_FsSearchFree(&s);
}

static void cartridge(void) {
    Com_FsSearch s;
    char path[4096];
    Test_Check(Com_FsSearchInit(&s, user, "m2") && Com_FsResolve(&s, COM_FS_CART, path, sizeof path) &&
                   strstr(path, "mods/m2/rom.z64"),
               "a mod directory can replace the cartridge image");
    Com_FsSearchFree(&s);
    Test_Check(Com_FsSearchInit(&s, user, "m3") && !Com_FsResolve(&s, COM_FS_CART, path, sizeof path) &&
                   is(&s, COM_FS_CART, "PACKROM"),
               "a cartridge image inside a pack is read, not mapped");
    Com_FsSearchFree(&s);
}

static void damaged(void) {
    Com_FsSearch s;
    Test_Check(Com_FsSearchInit(&s, user, "m4") && s.count == 3, "m4 mounts");
    size_t size;
    Test_Check(Com_FsLocate(&s, "x.txt") == 1 && !Com_FsReadAll(&s, "x.txt", 100, &size), "CRC mismatch refused");
    Com_FsSearchFree(&s);
    char junk[8192], error[200] = "";
    snprintf(junk, sizeof junk, "%s/mods/m1/30-junk.pk3", user);
    Test_Check(!Com_ZipOpen(junk, error, sizeof error) && *error, "junk is not a zip");
    Test_Check(!Com_ZipOpen("/no/such/file.zip", error, sizeof error), "missing file");
    uint8_t out[8];
    static const uint8_t invalid[] = {0xff, 0xff}, stored[] = {0x01, 0x03, 0x00, 0xfc, 0xff, 'a', 'b', 'c'};
    Test_Check(!Com_Inflate(invalid, sizeof invalid, out, sizeof out), "invalid block type");
    Test_Check(Com_Inflate(stored, sizeof stored, out, 3) && !memcmp(out, "abc", 3), "stored block");
    Test_Check(!Com_Inflate(stored, sizeof stored, out, 4), "short output");
    Test_Check(!Com_Inflate(stored, sizeof stored - 1, out, 3), "truncated input");
}

static void filesystem(void) {
    Com_Filesystem fs;
    char buffer[64], path[4096];
    size_t size = 0;
    Test_Check(Com_FSStart(&fs, user, "m1"), "Com_FSStart");
    Test_Check(Com_FSPath(&fs, "common.txt", path, sizeof path) && strstr(path, "user/base/common.txt"),
               "Com_FSPath names the base directory");
    Test_Check(Com_FSRead(&fs, "common.txt", buffer, sizeof buffer, &size) && size == 5 && !memcmp(buffer, "loose", 5),
               "Com_FSRead takes the loose file");
    Test_Check(Com_FSRead(&fs, "pack10.txt", buffer, sizeof buffer, &size) && size == 3 && !memcmp(buffer, "p20", 3),
               "Com_FSRead takes a pack entry");
    char *base = Com_FSLoad(&fs, "only-base.txt", 100, &size);
    Test_Check(base && size == 9 && !memcmp(base, "base-only", 9), "Com_FSLoad falls through to the base");
    free(base);
    char *packed = Com_FSLoad(&fs, "only20.txt", 100, &size);
    Test_Check(packed && size == 6 && !memcmp(packed, "only20", 6), "Com_FSLoad from a pack");
    free(packed);
    Test_Check(!Com_FSLoad(&fs, "../evil.txt", 100, &size) && !Com_FSLoad(&fs, "missing.txt", 100, &size),
               "invalid and missing names");
    Com_FSShutdown(&fs);
    Test_Check(!Com_FSStart(&fs, "/no/such/user/tree", ""), "no base pack");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "usage: test_vfs FIXTURE_DIR");
    snprintf(user, sizeof user, "%s/user", argv[1]);
    names();
    vanilla();
    layering();
    cartridge();
    damaged();
    filesystem();
    puts("vfs: ok");
    return 0;
}
