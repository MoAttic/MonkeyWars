/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Malformed, truncated and overflowing .pk3 archives in both read modes, and concurrent reads without a mapping. The
 * archives are built in memory and written below the working directory, the reader takes a path. */
#include "assets/pack_pk3.h"

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "motech/status.h"

static int failures;

static void check(int ok, const char *what, int line)
{
    if (ok) return;
    (void)fprintf(stderr, "pk3_bounds:%d: %s\n", line, what);
    failures++;
}
#define CHECK(x) check((x) ? 1 : 0, #x, __LINE__)

enum { ENTRY_MAX = 2, ARCHIVE_MAX = 512 };

typedef struct {
    uint8_t bytes[ARCHIVE_MAX];
    size_t size;
    size_t local[ENTRY_MAX];   /* local header offsets */
    size_t central[ENTRY_MAX]; /* central record offsets */
    size_t end;                /* end of central directory */
} Archive;

static const char k_data[] = "hello";
static const uint32_t k_data_crc = 0x3610A686u;

static void set16(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8u);
}

static void set32(uint8_t *p, uint32_t v)
{
    set16(p, v);
    set16(p + 2, v >> 16u);
}

static void build(Archive *a, const char *const *names, size_t count)
{
    memset(a, 0, sizeof *a);
    size_t at = 0;
    for (size_t i = 0; i < count; ++i) {
        const size_t length = strlen(names[i]);
        uint8_t *h = a->bytes + at;
        a->local[i] = at;
        set32(h, 0x04034b50u);
        set16(h + 26, (uint32_t)length);
        for (size_t c = 0; c < length; ++c) h[30u + c] = (uint8_t)names[i][c];
        for (size_t c = 0; c < 5u; ++c) h[30u + length + c] = (uint8_t)k_data[c];
        at += 30u + length + 5u;
    }
    const size_t directory = at;
    for (size_t i = 0; i < count; ++i) {
        const size_t length = strlen(names[i]);
        uint8_t *h = a->bytes + at;
        a->central[i] = at;
        set32(h, 0x02014b50u);
        set32(h + 16, k_data_crc);
        set32(h + 20, 5);
        set32(h + 24, 5);
        set16(h + 28, (uint32_t)length);
        set32(h + 42, (uint32_t)a->local[i]);
        for (size_t c = 0; c < length; ++c) h[46u + c] = (uint8_t)names[i][c];
        at += 46u + length;
    }
    a->end = at;
    set32(a->bytes + at, 0x06054b50u);
    set16(a->bytes + at + 10, (uint32_t)count);
    set32(a->bytes + at + 12, (uint32_t)(at - directory));
    set32(a->bytes + at + 16, (uint32_t)directory);
    a->size = at + 22u;
}

static void save(const char *path, const uint8_t *bytes, size_t size)
{
    /* A new file: some filesystems flush on close when one is truncated and rewritten. */
    if (remove(path) != 0 && errno != ENOENT) exit(2);
    FILE *f = fopen(path, "wb");
    if (!f || (size && fwrite(bytes, 1, size, f) != size) || fclose(f) != 0) exit(2);
}

/* Whether both read modes open the first size bytes. */
static int opens(const char *path, const Archive *a, size_t size)
{
    save(path, a->bytes, size);
    char error[128];
    Pack_Pk3 *mapped = Pack_Pk3Open(path, error, sizeof error);
    Pack_Pk3 *plain = Pack_Pk3OpenPread(path, error, sizeof error);
    CHECK((mapped == nullptr) == (plain == nullptr));
    const int result = mapped != nullptr;
    Pack_Pk3Close(mapped);
    Pack_Pk3Close(plain);
    return result;
}

typedef struct {
    size_t offset; /* from the central record of the first entry */
    uint32_t value;
    int width; /* 2 or 4 bytes */
} Patch;

static void test_refusals(const char *path)
{
    static const char *const good[] = {"a/b.txt"};
    Archive a;
    build(&a, good, 1);
    CHECK(opens(path, &a, a.size));
    for (size_t n = 0; n < a.size; ++n) CHECK(!opens(path, &a, n));

    static const Patch patches[] = {
        {8, 1, 2},                    /* encrypted */
        {10, 8, 2},                   /* deflated */
        {24, 6, 4},                   /* sizes disagree */
        {28, 0xFFFF, 2},              /* name past the directory */
        {30, 0xFFFF, 2},              /* extra field past the directory */
        {42, 0xFFFFFFFFu, 4},         /* local header past the file */
    };
    for (size_t i = 0; i < sizeof patches / sizeof *patches; ++i) {
        build(&a, good, 1);
        uint8_t *p = a.bytes + a.central[0] + patches[i].offset;
        if (patches[i].width == 2) set16(p, patches[i].value);
        else set32(p, patches[i].value);
        CHECK(!opens(path, &a, a.size));
    }
    build(&a, good, 1);
    set32(a.bytes + a.central[0] + 20, UINT32_MAX);
    set32(a.bytes + a.central[0] + 24, UINT32_MAX);
    CHECK(!opens(path, &a, a.size));
    build(&a, good, 1);
    set16(a.bytes + a.end + 10, 1000); /* more entries than the directory can hold */
    CHECK(!opens(path, &a, a.size));
    build(&a, good, 1);
    set32(a.bytes + a.end + 16, 0x7FFFFFFFu);
    CHECK(!opens(path, &a, a.size));

    static const char *const names[] = {"/a", "a//b", "./a", "a/.", "../a", "a/..", "a\\b"};
    for (size_t i = 0; i < sizeof names / sizeof *names; ++i) {
        build(&a, &names[i], 1);
        CHECK(!opens(path, &a, a.size));
    }
    static const char *const dotted[] = {".a/..b"};
    build(&a, dotted, 1);
    CHECK(opens(path, &a, a.size));
    static const char *const twice[] = {"a", "a"};
    build(&a, twice, 2);
    CHECK(!opens(path, &a, a.size));
}

static void test_damaged_entry(const char *path)
{
    static const char *const good[] = {"a"};
    Archive a;
    build(&a, good, 1);
    set32(a.bytes + a.central[0] + 16, k_data_crc + 1u);
    save(path, a.bytes, a.size);
    char error[128];
    Pack_Pk3 *pk3 = Pack_Pk3OpenPread(path, error, sizeof error);
    CHECK(pk3 && Pack_Pk3Verify(pk3, error, sizeof error) == MOTECH_ERR_FORMAT);
    CHECK(strcmp(error, "checksum mismatch: a") == 0);
    Pack_Pk3Close(pk3);

    build(&a, good, 1);
    set16(a.bytes + a.local[0] + 28, 0xFFFF); /* the data would start past the file */
    save(path, a.bytes, a.size);
    pk3 = Pack_Pk3Open(path, error, sizeof error);
    void *data = nullptr;
    size_t size = 0;
    CHECK(pk3 && Pack_Pk3Read(pk3, "a", SIZE_MAX, &data, &size) == MOTECH_ERR_FORMAT && data == nullptr);
    Pack_Pk3Close(pk3);
}

typedef struct {
    const Pack_Pk3 *pk3;
    const char *name;
    int bad;
} Reader;

static void *read_many(void *user)
{
    Reader *r = user;
    for (int i = 0; i < 50; ++i) {
        void *data = nullptr;
        size_t size = 0;
        if (Pack_Pk3Read(r->pk3, r->name, 64, &data, &size) != MOTECH_OK || size != 5u || memcmp(data, k_data, 5) != 0)
            r->bad++;
        free(data);
    }
    return nullptr;
}

static void test_concurrent_reads(const char *path)
{
    static const char *const two[] = {"b", "a"};
    Archive a;
    build(&a, two, 2);
    save(path, a.bytes, a.size);
    char error[128];
    Pack_Pk3 *pk3 = Pack_Pk3OpenPread(path, error, sizeof error);
    CHECK(pk3 && !Pack_Pk3IsMapped(pk3) && strcmp(Pack_Pk3Name(pk3, 0), "a") == 0);
    if (!pk3) return;
    CHECK(Pack_Pk3Verify(pk3, error, sizeof error) == MOTECH_OK);
    Reader readers[2] = {{pk3, "a", 0}, {pk3, "b", 0}};
    pthread_t threads[2];
    for (size_t i = 0; i < 2u; ++i) CHECK(pthread_create(&threads[i], nullptr, read_many, &readers[i]) == 0);
    for (size_t i = 0; i < 2u; ++i) CHECK(pthread_join(threads[i], nullptr) == 0);
    CHECK(readers[0].bad == 0 && readers[1].bad == 0);
    Pack_Pk3Close(pk3);
}

int main(void)
{
    char path[] = "pk3_bounds_XXXXXX";
    const int fd = mkstemp(path);
    if (fd < 0) return 2;
    (void)close(fd);
    test_refusals(path);
    test_damaged_entry(path);
    test_concurrent_reads(path);
    CHECK(remove(path) == 0);
    return failures ? 1 : 0;
}
