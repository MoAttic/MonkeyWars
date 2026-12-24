/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The asset catalog of inst_catalog.h. */
#include "packaging/native/inst_catalog.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TABLE_NAME = 48 };

/** One declared table. */
typedef struct {
    char name[TABLE_NAME];
    size_t count;
} Table;

/** One kept row. */
typedef struct {
    InstCatalogRow row;
    int table;
    char path[INST_CATALOG_PATH];
} Row;

/** One written file. */
typedef struct {
    char path[INST_CATALOG_PATH];
    size_t size;
    uint32_t width, height; /* 0 for a file that is no PNG */
    bool named;             /* a row names it */
} File;

struct InstCatalog {
    char cart[32];
    Table *tables;
    size_t table_count, table_capacity;
    Row *rows;
    size_t row_count, row_capacity;
    File *files;
    size_t file_count, file_capacity;
};

/** A growing text. */
typedef struct {
    char *bytes;
    size_t size, capacity;
} Text;

/**
 * Makes room for one more element of a list.
 * @param list The list.
 * @param count The elements it holds.
 * @param capacity The elements it has room for, updated.
 * @param element The bytes of one element.
 * @return The list, which may have moved, nullptr with errno ENOMEM and the old list kept.
 */
static void *grow(void *list, size_t count, size_t *capacity, size_t element)
{
    if (count < *capacity) return list;
    const size_t wanted = *capacity ? 2 * *capacity : 64;
    void *grown = realloc(list, wanted * element);
    if (grown) *capacity = wanted;
    return grown;
}

/**
 * Fails with one line of text.
 * @param err Receives the text, may be nullptr.
 * @param err_cap Room in err.
 * @param format The text.
 * @return -1, with errno EILSEQ.
 */
[[gnu::format(printf, 3, 4)]] static int defect(char *err, size_t err_cap, const char *format, ...)
{
    if (err && err_cap) {
        va_list args;
        va_start(args, format);
        vsnprintf(err, err_cap, format, args);
        va_end(args);
    }
    errno = EILSEQ;
    return -1;
}

/**
 * Appends formatted text.
 * @param t The text.
 * @param format The text to add, 511 bytes at most.
 * @return 0 on success, -1 with errno ENOMEM or EOVERFLOW.
 */
[[gnu::format(printf, 2, 3)]] static int put(Text *t, const char *format, ...)
{
    char piece[512];
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(piece, sizeof piece, format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= sizeof piece) {
        errno = EOVERFLOW;
        return -1;
    }
    if (t->size + (size_t)n + 1 > t->capacity) {
        const size_t capacity = t->capacity ? 2 * t->capacity : (size_t)1 << 16;
        char *grown = realloc(t->bytes, capacity);
        if (!grown) return -1;
        t->bytes = grown;
        t->capacity = capacity;
    }
    memcpy(t->bytes + t->size, piece, (size_t)n + 1);
    t->size += (size_t)n;
    return 0;
}

/**
 * Tells whether a name is safe in JSON as it stands.
 * @param text The name.
 * @param room The bytes it must fit in with its NUL.
 * @return True for a short run of printable characters with no quote and no backslash.
 */
static bool plain(const char *text, size_t room)
{
    if (!text || !*text || strlen(text) >= room) return false;
    for (const char *c = text; *c; ++c)
        if ((unsigned char)*c < 0x21 || (unsigned char)*c > 0x7e || *c == '"' || *c == '\\') return false;
    return true;
}

InstCatalog *inst_catalog_new(const char *cart)
{
    InstCatalog *c = plain(cart, sizeof c->cart) ? calloc(1, sizeof *c) : nullptr;
    if (c) strcpy(c->cart, cart);
    return c;
}

void inst_catalog_free(InstCatalog *catalog)
{
    if (!catalog) return;
    free(catalog->tables);
    free(catalog->rows);
    free(catalog->files);
    free(catalog);
}

int inst_catalog_table(InstCatalog *catalog, const char *name, size_t count)
{
    if (!catalog || !plain(name, TABLE_NAME) || !strcmp(name, INST_CATALOG_INSTALLER)) {
        errno = EINVAL;
        return -1;
    }
    for (size_t i = 0; i < catalog->table_count; ++i)
        if (!strcmp(catalog->tables[i].name, name)) {
            errno = EEXIST;
            return -1;
        }
    Table *tables = grow(catalog->tables, catalog->table_count, &catalog->table_capacity, sizeof *tables);
    if (!tables) return -1;
    catalog->tables = tables;
    Table *t = &tables[catalog->table_count];
    strcpy(t->name, name);
    t->count = count;
    return (int)catalog->table_count++;
}

int inst_catalog_add(InstCatalog *catalog, int table, const InstCatalogRow *row)
{
    if (!catalog || !row || table < 0 || (size_t)table >= catalog->table_count ||
        row->index >= catalog->tables[table].count || row->part_count > INST_CATALOG_PARTS || !plain(row->kind, TABLE_NAME) ||
        !plain(row->path, INST_CATALOG_PATH)) {
        errno = EINVAL;
        return -1;
    }
    Row *rows = grow(catalog->rows, catalog->row_count, &catalog->row_capacity, sizeof *rows);
    if (!rows) return -1;
    catalog->rows = rows;
    Row *r = &rows[catalog->row_count++];
    r->row = *row;
    r->row.path = nullptr;
    r->table = table;
    strcpy(r->path, row->path);
    return 0;
}

int inst_catalog_file(InstCatalog *catalog, const char *path, const uint8_t *bytes, size_t size)
{
    static const uint8_t magic[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    if (!catalog || !plain(path, INST_CATALOG_PATH) || (size && !bytes)) {
        errno = EINVAL;
        return -1;
    }
    File *files = grow(catalog->files, catalog->file_count, &catalog->file_capacity, sizeof *files);
    if (!files) return -1;
    catalog->files = files;
    File *f = &files[catalog->file_count++];
    *f = (File){.size = size};
    strcpy(f->path, path);
    if (size >= 24 && !memcmp(bytes, magic, sizeof magic)) {
        f->width = (uint32_t)bytes[16] << 24 | (uint32_t)bytes[17] << 16 | (uint32_t)bytes[18] << 8 | bytes[19];
        f->height = (uint32_t)bytes[20] << 24 | (uint32_t)bytes[21] << 16 | (uint32_t)bytes[22] << 8 | bytes[23];
    }
    return 0;
}

/**
 * Orders files by path.
 * @param a The first file.
 * @param b The second file.
 * @return Below 0, 0 or above 0.
 */
static int by_path(const void *a, const void *b)
{
    return strcmp(((const File *)a)->path, ((const File *)b)->path);
}

/**
 * Orders a path against a file.
 * @param key The path.
 * @param file The file.
 * @return Below 0, 0 or above 0.
 */
static int find_path(const void *key, const void *file)
{
    return strcmp(key, ((const File *)file)->path);
}

/**
 * Checks that every entry has a row and every row its file, and gives each picture the size of its file.
 * @param c The catalog, its files in order of path.
 * @param err Receives the first defect.
 * @param err_cap Room in err.
 * @return 0 on success, -1 with errno set.
 */
static int check(InstCatalog *c, char *err, size_t err_cap)
{
    for (size_t i = 1; i < c->file_count; ++i)
        if (!strcmp(c->files[i - 1].path, c->files[i].path))
            return defect(err, err_cap, "%s was written twice", c->files[i].path);
    bool **seen = calloc(c->table_count + 1, sizeof *seen);
    int result = seen ? 0 : -1;
    for (size_t t = 0; !result && t < c->table_count; ++t) {
        seen[t] = calloc(c->tables[t].count + 1, sizeof **seen);
        if (!seen[t]) result = -1;
    }
    for (size_t i = 0; !result && i < c->row_count; ++i) {
        Row *r = &c->rows[i];
        const char *table = c->tables[r->table].name;
        File *f = bsearch(r->path, c->files, c->file_count, sizeof *c->files, find_path);
        if (!f) {
            result = defect(err, err_cap, "%s entry %zu names %s, which was not written", table, r->row.index, r->path);
            break;
        }
        if (r->row.width && !r->row.within && (r->row.width != f->width || r->row.height != f->height)) {
            result = defect(err, err_cap, "%s entry %zu is %u by %u and %s is %u by %u", table, r->row.index, r->row.width,
                            r->row.height, r->path, f->width, f->height);
            break;
        }
        if (!r->row.width && !r->row.within) {
            r->row.width = f->width;
            r->row.height = f->height;
        }
        f->named = true;
        seen[r->table][r->row.index] = true;
    }
    for (size_t t = 0; !result && t < c->table_count; ++t)
        for (size_t i = 0; !result && i < c->tables[t].count; ++i)
            if (!seen[t][i])
                result = defect(err, err_cap, "%s entry %zu of %zu was not extracted", c->tables[t].name, i, c->tables[t].count);
    for (size_t t = 0; seen && t < c->table_count; ++t) free(seen[t]);
    free(seen);
    return result;
}

/**
 * Appends the picture size and the path that end a row.
 * @param t The text.
 * @param width The width, 0 for no picture.
 * @param height The height.
 * @param path The pack path.
 * @return 0 on success, -1 with errno set.
 */
static int put_tail(Text *t, uint32_t width, uint32_t height, const char *path)
{
    if (width && put(t, ",\"width\":%u,\"height\":%u", width, height)) return -1;
    return put(t, ",\"path\":\"%s\"}", path);
}

int inst_catalog_finish(InstCatalog *catalog, char **json, size_t *size, char *err, size_t err_cap)
{
    if (!catalog || !json || !size || !catalog->row_count || !catalog->file_count) {
        errno = EINVAL;
        return -1;
    }
    qsort(catalog->files, catalog->file_count, sizeof *catalog->files, by_path);
    if (check(catalog, err, err_cap)) return -1;
    size_t unnamed = 0;
    for (size_t i = 0; i < catalog->file_count; ++i) unnamed += !catalog->files[i].named;
    Text t = {0};
    if (put(&t, "{\"version\":%d,\"cart\":\"%s\",\"tables\":[\n", INST_CATALOG_VERSION, catalog->cart)) goto fail;
    for (size_t i = 0; i < catalog->table_count; ++i)
        if (put(&t, "{\"name\":\"%s\",\"count\":%zu},\n", catalog->tables[i].name, catalog->tables[i].count)) goto fail;
    if (put(&t, "{\"name\":\"" INST_CATALOG_INSTALLER "\",\"count\":%zu}],\"assets\":[", unnamed)) goto fail;
    for (size_t i = 0; i < catalog->row_count; ++i) {
        const Row *r = &catalog->rows[i];
        if (put(&t, "%s\n{\"table\":\"%s\",\"index\":%zu", i ? "," : "", catalog->tables[r->table].name, r->row.index)) goto fail;
        for (unsigned p = 0; p < r->row.part_count; ++p)
            if (put(&t, "%s%u", p ? "," : ",\"part\":[", r->row.part[p])) goto fail;
        if (put(&t, "%s,\"kind\":\"%s\",\"rom\":%zu,\"size\":%zu", r->row.part_count ? "]" : "", r->row.kind, r->row.rom,
                r->row.size) ||
            put_tail(&t, r->row.width, r->row.height, r->path))
            goto fail;
    }
    for (size_t i = 0, n = 0; i < catalog->file_count; ++i) {
        const File *f = &catalog->files[i];
        if (f->named) continue;
        if (put(&t, ",\n{\"table\":\"" INST_CATALOG_INSTALLER "\",\"index\":%zu,\"kind\":\"file\",\"size\":%zu", n++, f->size) ||
            put_tail(&t, f->width, f->height, f->path))
            goto fail;
    }
    if (put(&t, "]}\n")) goto fail;
    *json = t.bytes;
    *size = t.size;
    return 0;
fail:
    free(t.bytes);
    return -1;
}
