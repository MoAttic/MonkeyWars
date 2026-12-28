/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The asset catalog of inst_catalog.h. */
#include "packaging/native/inst_catalog.h"

#include "packaging/native/inst_json_text.h"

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
 * Fails for a bad argument.
 * @return -1, with errno EINVAL.
 */
static int invalid(void)
{
    errno = EINVAL;
    return -1;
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
    for (const char *c = text; *c; ++c) {
        const bool printable = (unsigned char)*c >= 0x21 && (unsigned char)*c <= 0x7e;
        if (!printable || *c == '"' || *c == '\\') return false;
    }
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
    if (!catalog || !plain(name, TABLE_NAME) || !strcmp(name, INST_CATALOG_INSTALLER)) return invalid();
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

/**
 * Tells whether a row fits its table.
 * @param catalog The catalog.
 * @param table The table's number.
 * @param row The row.
 * @return True for a declared table that has the entry, with few enough parts and plain names.
 */
static bool row_fits(const InstCatalog *catalog, int table, const InstCatalogRow *row)
{
    if (table < 0 || (size_t)table >= catalog->table_count) return false;
    if (row->index >= catalog->tables[table].count || row->part_count > INST_CATALOG_PARTS) return false;
    return plain(row->kind, TABLE_NAME) && plain(row->path, INST_CATALOG_PATH);
}

int inst_catalog_add(InstCatalog *catalog, int table, const InstCatalogRow *row)
{
    if (!catalog || !row || !row_fits(catalog, table, row)) return invalid();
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
    const bool missing = size && !bytes;
    if (!catalog || !plain(path, INST_CATALOG_PATH) || missing) return invalid();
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
 * Releases the marks of the entries.
 * @param c The catalog.
 * @param seen The marks, may be nullptr.
 */
static void seen_free(const InstCatalog *c, bool **seen)
{
    for (size_t t = 0; seen && t < c->table_count; ++t) free(seen[t]);
    free(seen);
}

/**
 * Makes one clear mark for each entry of each table.
 * @param c The catalog.
 * @return The marks by table and entry, nullptr with errno ENOMEM.
 */
static bool **seen_new(const InstCatalog *c)
{
    bool **seen = calloc(c->table_count + 1, sizeof *seen);
    for (size_t t = 0; seen && t < c->table_count; ++t) {
        seen[t] = calloc(c->tables[t].count + 1, sizeof **seen);
        if (!seen[t]) {
            seen_free(c, seen);
            return nullptr;
        }
    }
    return seen;
}

/**
 * Checks one row against its file and gives a picture with no size of its own the size of the file.
 * @param c The catalog, its files in order of path.
 * @param r The row.
 * @param err Receives the defect.
 * @param err_cap Room in err.
 * @return 0 on success, -1 with errno EILSEQ.
 */
static int check_row(InstCatalog *c, Row *r, char *err, size_t err_cap)
{
    const char *table = c->tables[r->table].name;
    File *f = bsearch(r->path, c->files, c->file_count, sizeof *c->files, find_path);
    if (!f) return defect(err, err_cap, "%s entry %zu names %s, which was not written", table, r->row.index, r->path);
    const bool same = r->row.width == f->width && r->row.height == f->height;
    if (r->row.width && !r->row.within && !same)
        return defect(err, err_cap, "%s entry %zu is %u by %u and %s is %u by %u", table, r->row.index, r->row.width,
                      r->row.height, r->path, f->width, f->height);
    if (!r->row.width && !r->row.within) {
        r->row.width = f->width;
        r->row.height = f->height;
    }
    f->named = true;
    return 0;
}

/**
 * Checks every row and marks the entry it stands for.
 * @param c The catalog, its files in order of path.
 * @param seen The marks.
 * @param err Receives the first defect.
 * @param err_cap Room in err.
 * @return 0 on success, -1 with errno EILSEQ.
 */
static int check_rows(InstCatalog *c, bool **seen, char *err, size_t err_cap)
{
    for (size_t i = 0; i < c->row_count; ++i) {
        Row *r = &c->rows[i];
        if (check_row(c, r, err, err_cap)) return -1;
        seen[r->table][r->row.index] = true;
    }
    return 0;
}

/**
 * Checks that every entry was marked.
 * @param c The catalog.
 * @param seen The marks.
 * @param err Receives the first defect.
 * @param err_cap Room in err.
 * @return 0 on success, -1 with errno EILSEQ.
 */
static int check_seen(const InstCatalog *c, bool **seen, char *err, size_t err_cap)
{
    for (size_t t = 0; t < c->table_count; ++t)
        for (size_t i = 0; i < c->tables[t].count; ++i)
            if (!seen[t][i])
                return defect(err, err_cap, "%s entry %zu of %zu was not extracted", c->tables[t].name, i, c->tables[t].count);
    return 0;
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
    bool **seen = seen_new(c);
    if (!seen) return -1;
    const int bad = check_rows(c, seen, err, err_cap) || check_seen(c, seen, err, err_cap);
    seen_free(c, seen);
    return bad ? -1 : 0;
}

/**
 * Appends the picture size and the path that end a row.
 * @param t The text.
 * @param width The width, 0 for no picture.
 * @param height The height.
 * @param path The pack path.
 * @return 0 on success, -1 with errno set.
 */
static int put_tail(InstJsonText *t, uint32_t width, uint32_t height, const char *path)
{
    if (width && inst_json_put(t, ",\"width\":%u,\"height\":%u", width, height)) return -1;
    return inst_json_put(t, ",\"path\":\"%s\"}", path);
}

/**
 * Appends the head of the document and the tables, the installer's own table last.
 * @param t The text.
 * @param c The checked catalog.
 * @return 0 on success, -1 with errno set.
 */
static int put_tables(InstJsonText *t, const InstCatalog *c)
{
    size_t unnamed = 0;
    for (size_t i = 0; i < c->file_count; ++i) unnamed += !c->files[i].named;
    if (inst_json_put(t, "{\"version\":%d,\"cart\":\"%s\",\"tables\":[\n", INST_CATALOG_VERSION, c->cart)) return -1;
    for (size_t i = 0; i < c->table_count; ++i)
        if (inst_json_put(t, "{\"name\":\"%s\",\"count\":%zu},\n", c->tables[i].name, c->tables[i].count)) return -1;
    return inst_json_put(t, "{\"name\":\"" INST_CATALOG_INSTALLER "\",\"count\":%zu}],\"assets\":[", unnamed);
}

/**
 * Appends one row of a cartridge table.
 * @param t The text.
 * @param c The checked catalog.
 * @param i The row.
 * @return 0 on success, -1 with errno set.
 */
static int put_row(InstJsonText *t, const InstCatalog *c, size_t i)
{
    const Row *r = &c->rows[i];
    if (inst_json_put(t, "%s\n{\"table\":\"%s\",\"index\":%zu", i ? "," : "", c->tables[r->table].name, r->row.index)) return -1;
    for (unsigned p = 0; p < r->row.part_count; ++p)
        if (inst_json_put(t, "%s%u", p ? "," : ",\"part\":[", r->row.part[p])) return -1;
    if (inst_json_put(t, "%s,\"kind\":\"%s\",\"rom\":%zu,\"size\":%zu", r->row.part_count ? "]" : "", r->row.kind, r->row.rom,
                      r->row.size))
        return -1;
    return put_tail(t, r->row.width, r->row.height, r->path);
}

/**
 * Appends one row for each file that no cartridge entry names.
 * @param t The text.
 * @param c The checked catalog.
 * @return 0 on success, -1 with errno set.
 */
static int put_unnamed(InstJsonText *t, const InstCatalog *c)
{
    size_t n = 0;
    for (size_t i = 0; i < c->file_count; ++i) {
        const File *f = &c->files[i];
        if (f->named) continue;
        if (inst_json_put(t, ",\n{\"table\":\"" INST_CATALOG_INSTALLER "\",\"index\":%zu,\"kind\":\"file\",\"size\":%zu", n++,
                          f->size) ||
            put_tail(t, f->width, f->height, f->path))
            return -1;
    }
    return 0;
}

/**
 * Appends the whole document.
 * @param t The text.
 * @param c The checked catalog.
 * @return 0 on success, -1 with errno set.
 */
static int put_document(InstJsonText *t, const InstCatalog *c)
{
    if (put_tables(t, c)) return -1;
    for (size_t i = 0; i < c->row_count; ++i)
        if (put_row(t, c, i)) return -1;
    if (put_unnamed(t, c)) return -1;
    return inst_json_put(t, "]}\n");
}

int inst_catalog_finish(InstCatalog *catalog, char **json, size_t *size, char *err, size_t err_cap)
{
    if (!catalog || !json || !size) return invalid();
    if (!catalog->row_count || !catalog->file_count) return invalid();
    qsort(catalog->files, catalog->file_count, sizeof *catalog->files, by_path);
    if (check(catalog, err, err_cap)) return -1;
    InstJsonText t = {0};
    if (put_document(&t, catalog)) {
        free(t.bytes);
        return -1;
    }
    *json = t.bytes;
    *size = t.size;
    return 0;
}
