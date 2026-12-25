// SPDX-License-Identifier: GPL-3.0-or-later
/* Work folder, file and hand built zip helpers shared by the tests of this folder. */
#ifndef PACKAGING_EDGES_FIXTURES_H
#define PACKAGING_EDGES_FIXTURES_H

#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "packaging/native/inst_zip.h"
#include "test_check.h"

#define CHECK(x) Test_Check((x), #x)

enum { FIXTURE_PATH = 1024, ZIP_CAPACITY = 16384, ZIP_MEMBERS = 8 };

static inline void put_be16(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 8u);
    p[1] = (uint8_t)v;
}

static inline void put_be32(uint8_t *p, uint32_t v) {
    put_be16(p, v >> 16u);
    put_be16(p + 2, v);
}

static inline void put_le16(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8u);
}

static inline void put_le32(uint8_t *p, uint32_t v) {
    put_le16(p, v);
    put_le16(p + 2, v >> 16u);
}

[[maybe_unused]] static void join_path(char out[FIXTURE_PATH], const char *a, const char *b) {
    const int n = snprintf(out, FIXTURE_PATH, "%s/%s", a, b);
    CHECK(n > 0 && n < FIXTURE_PATH);
}

/* Removes a tree this test made. A link is removed, never followed. */
[[maybe_unused]] static void remove_work(const char *path) {
    struct stat st;
    if (lstat(path, &st))
        return;
    if (S_ISDIR(st.st_mode)) {
        DIR *dir = opendir(path);
        if (!dir)
            abort();
        for (const struct dirent *e; (e = readdir(dir)) != nullptr;) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
                continue;
            char child[FIXTURE_PATH];
            join_path(child, path, e->d_name);
            remove_work(child);
        }
        closedir(dir);
    }
    CHECK(remove(path) == 0);
}

[[maybe_unused]] static void write_file(const char *path, const void *data, size_t size) {
    FILE *f = fopen(path, "wb");
    CHECK(f != nullptr);
    CHECK(!size || fwrite(data, 1, size, f) == size);
    CHECK(fclose(f) == 0);
}

[[maybe_unused]] static bool exists(const char *path) {
    return access(path, F_OK) == 0;
}

/* One member of a hand built zip. The writer of the product refuses hostile names, so the tests
 * build their own. */
typedef struct {
    const char *name;
    const void *data;
    uint32_t size;
    uint16_t method, flags;
} ZipMember;

typedef struct {
    uint8_t bytes[ZIP_CAPACITY];
    size_t size;
    size_t central; /* offset of the first central directory record */
    size_t end;     /* offset of the end of central directory record */
} Zip;

[[maybe_unused]] static void zip_make(Zip *z, const ZipMember *members, size_t count) {
    uint32_t offsets[ZIP_MEMBERS] = {0};
    CHECK(count <= ZIP_MEMBERS);
    memset(z, 0, sizeof *z);
    size_t at = 0;
    for (size_t i = 0; i < count; ++i) {
        const ZipMember *m = &members[i];
        const size_t name = strlen(m->name);
        CHECK(at + 30 + name + m->size < ZIP_CAPACITY);
        offsets[i] = (uint32_t)at;
        uint8_t *h = z->bytes + at;
        put_le32(h, 0x04034b50u);
        put_le16(h + 6, m->flags);
        put_le16(h + 8, m->method);
        put_le32(h + 14, inst_zip_crc32(m->data, m->size));
        put_le32(h + 18, m->size);
        put_le32(h + 22, m->size);
        put_le16(h + 26, (uint32_t)name);
        memcpy(h + 30, m->name, name);
        if (m->size)
            memcpy(h + 30 + name, m->data, m->size);
        at += 30 + name + m->size;
    }
    z->central = at;
    for (size_t i = 0; i < count; ++i) {
        const ZipMember *m = &members[i];
        const size_t name = strlen(m->name);
        CHECK(at + 46 + name + 22 < ZIP_CAPACITY);
        uint8_t *c = z->bytes + at;
        put_le32(c, 0x02014b50u);
        put_le16(c + 8, m->flags);
        put_le16(c + 10, m->method);
        put_le32(c + 16, inst_zip_crc32(m->data, m->size));
        put_le32(c + 20, m->size);
        put_le32(c + 24, m->size);
        put_le16(c + 28, (uint32_t)name);
        put_le32(c + 42, offsets[i]);
        memcpy(c + 46, m->name, name);
        at += 46 + name;
    }
    z->end = at;
    uint8_t *e = z->bytes + at;
    put_le32(e, 0x06054b50u);
    put_le16(e + 8, (uint32_t)count);
    put_le16(e + 10, (uint32_t)count);
    put_le32(e + 12, (uint32_t)(at - z->central));
    put_le32(e + 16, (uint32_t)z->central);
    z->size = at + 22;
}

#endif
