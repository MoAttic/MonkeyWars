/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Shared helpers: a private work folder, small files and synthetic cartridges. No ROM bytes
 * anywhere. */
#ifndef PACKAGING_EDGES_SUPPORT_H
#define PACKAGING_EDGES_SUPPORT_H

#include "packaging/native/inst.h"
#include "packaging/native/inst_sha1.h"
#include "qcommon/com_sha256.h"

#include <dirent.h>
#include <ftw.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHECK(condition) check_that((condition), #condition, __FILE__, __LINE__)

static inline void check_that(bool held, const char *condition, const char *file, int line) {
    if (held)
        return;
    (void)fprintf(stderr, "FAIL: %s:%d: %s\n", file, line, condition);
    exit(EXIT_FAILURE);
}

enum { ROM_BYTES = 4096 };

static char work[1024];

enum { PATH_SLOTS = 128 };

/* A formatted path in one of a ring of buffers, valid for the next PATH_SLOTS - 1 calls. */
__attribute__((format(printf, 1, 2))) static inline char *path_of(const char *format, ...) {
    static char ring[PATH_SLOTS][INST_PATH];
    static unsigned slot;
    char *out = ring[slot++ % PATH_SLOTS];
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(out, INST_PATH, format, args);
    va_end(args);
    CHECK(n >= 0 && n < INST_PATH);
    return out;
}

/* "/xxx...x" of length bytes, one component far past any file system's limit. */
static inline const char *long_path(size_t length) {
    static char buf[2 * INST_PATH];
    CHECK(length < sizeof buf);
    memset(buf, 'x', length);
    buf[0] = '/';
    buf[length] = '\0';
    return buf;
}

static inline void work_open(int argc, char **argv, const char *name) {
    CHECK(argc == 2);
    CHECK(snprintf(work, sizeof work, "%s/%s.XXXXXX", argv[1], name) < (int)sizeof work);
    CHECK(mkdtemp(work) != NULL);
}

static inline int unlock_entry(const char *path, const struct stat *st, int flag, struct FTW *ftw) {
    (void)ftw;
    if (flag == FTW_D || flag == FTW_DNR)
        (void)chmod(path, (mode_t)((unsigned)st->st_mode | (unsigned)S_IRWXU));
    return 0;
}

static inline int remove_work_entry(const char *path, const struct stat *st, int flag,
                                    struct FTW *ftw) {
    (void)st, (void)flag, (void)ftw;
    return remove(path);
}

static inline void tree_remove(const char *path) {
    (void)nftw(path, unlock_entry, 16, FTW_PHYS);
    (void)nftw(path, remove_work_entry, 16, FTW_DEPTH | FTW_PHYS);
}

static inline void work_close(void) {
    tree_remove(work);
    CHECK(access(work, F_OK) != 0);
}

static inline const char *folder(const char *path) {
    CHECK(mkdir(path, 0755) == 0);
    return path;
}

static inline void spill(const char *path, const void *bytes, size_t size) {
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    CHECK(fwrite(bytes, 1, size, f) == size);
    CHECK(fclose(f) == 0);
}

static inline void spill_text(const char *path, const char *text) {
    spill(path, text, strlen(text));
}

/* Whether the file holds exactly these bytes. */
static inline bool holds(const char *path, const void *bytes, size_t size) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    uint8_t *got = malloc(size + 1);
    CHECK(got != NULL);
    const bool same = fread(got, 1, size + 1, f) == size && memcmp(got, bytes, size) == 0;
    free(got);
    CHECK(fclose(f) == 0);
    return same;
}

static inline bool exists(const char *path) {
    struct stat st;
    return lstat(path, &st) == 0;
}

/* Entries of a folder, without "." and "..". */
static inline size_t entries(const char *path) {
    DIR *dir = opendir(path);
    CHECK(dir != NULL);
    size_t count = 0;
    for (const struct dirent *e; (e = readdir(dir)) != NULL;)
        if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0)
            count++;
    CHECK(closedir(dir) == 0);
    return count;
}

/* A made up big endian cartridge: the byte order mark, a title, the cartridge id and a seeded
 * pattern. */
static inline void rom_fill(uint8_t *rom, size_t size, const char *cart, unsigned seed) {
    static const uint8_t magic[4] = {0x80, 0x37, 0x12, 0x40};
    CHECK(size >= 0x40);
    for (size_t i = 0; i < size; ++i)
        rom[i] = (uint8_t)(i * 7u + seed);
    memcpy(rom, magic, sizeof magic);
    static const char title[20] = {'S', 'Y', 'N', 'T', 'H', 'E', 'T', 'I', 'C', ' ',
                                   'F', 'I', 'X', 'T', 'U', 'R', 'E', ' ', ' ', ' '};
    memcpy(rom + 0x20, title, sizeof title);
    for (size_t i = 0; i < 4; ++i)
        rom[0x3B + i] = (uint8_t)cart[i];
    rom[0x3F] = 1;
}

typedef struct {
    char sha1[41];
    char sha256[65];
} RomHashes;

/* The dump row of a synthetic cartridge. hashes must outlive the row. */
static inline InstDump rom_dump(const char *id, const uint8_t *rom, size_t size, bool supported,
                                RomHashes *hashes) {
    inst_sha1(rom, size, hashes->sha1);
    Com_SHA256(rom, size, hashes->sha256);
    return (InstDump){.id = id,
                      .label = id,
                      .cart = "NRWE",
                      .revision = 1,
                      .sha256 = hashes->sha256,
                      .sha1 = hashes->sha1,
                      .size = (uint32_t)size,
                      .supported = supported};
}

/* The v64 form of a z64 image: every pair of bytes swapped. */
static inline void rom_to_v64(uint8_t *out, const uint8_t *in, size_t size) {
    for (size_t i = 0; i + 1 < size; i += 2) {
        out[i] = in[i + 1];
        out[i + 1] = in[i];
    }
}

#endif
