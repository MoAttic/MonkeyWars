/* SPDX-License-Identifier: GPL-3.0-or-later */
/* pack.json: the identity and the file list of one extracted pack, strict JSON with a fixed set of members.
 *   {
 *     "format": <INST_FORMAT>,
 *     "game": "<name>",
 *     "dump": {"id": "<id>", "sha256": "<64 hex>"},
 *     "source_order": "z64" | "v64" | "n64",
 *     "extracted": "<free text>",
 *     "beside": "<pack version>",    optional: the pack holds only what differs from the pack of this version
 *     "files": [{"path": "<relative path>", "size": <bytes>, "sha256": "<64 hex>"}, ...],
 *     "world": {                     optional: the world sprites held as PNG files
 *       "overlay": <cartridge offset>, "pristine": "<64 hex>",
 *       "sprites": [{"index", "start", "size", "id", "tags": "<0 or 1 for each frame>"}, ...],
 *       "merges": [{"into", "from": [...]}, ...], "remaps": [{"texture", "into", "map": [4 numbers]}, ...]
 *     }
 *   }
 * One small reader and writer, no dependency on the game's JSON module. "format" comes first. A document of any other
 * format yields its number alone and nothing else is read. */
#include "packaging/native/inst.h"
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool hex64(const char *s) {
    return strlen(s) == 64 && strspn(s, "0123456789abcdef") == 64;
}

static bool word(const char *s, size_t capacity) {
    size_t n = strlen(s);
    if (!n || n >= capacity)
        return false;
    for (const char *p = s; *p; p++) {
        const bool printable = (unsigned char)*p > 0x20 && (unsigned char)*p < 0x7f;
        if (!printable || *p == '"' || *p == '\\')
            return false;
    }
    return true;
}

/* One part of a path between slashes: not empty, no "." and no "..". */
static bool safe_part(const char *part, size_t length) {
    const bool here = length == 1 && part[0] == '.';
    const bool up = length == 2 && !memcmp(part, "..", 2);
    return length && !here && !up;
}

bool inst_safe_path(const char *path) {
    if (!path || !*path || *path == '/')
        return false;
    if (strchr(path, '\\') || strlen(path) >= 256)
        return false;
    const char *p = path;
    while (*p) {
        const char *end = strchr(p, '/');
        size_t n = end ? (size_t)(end - p) : strlen(p);
        if (!safe_part(p, n))
            return false;
        if (!end)
            break;
        p = end + 1;
        if (!*p)
            return false;
    }
    return true;
}

typedef struct {
    const char *at;
} Cursor;

static void blank(Cursor *c) {
    c->at += strspn(c->at, " \n\r\t");
}

static bool take(Cursor *c, char want) {
    blank(c);
    if (*c->at != want)
        return false;
    c->at++;
    return true;
}

/* A string member into out (capacity bytes with the NUL). Only \" and \\ are escapes, control bytes are refused. */
static bool text(Cursor *c, void *out, size_t capacity) {
    char *to = out;
    if (!take(c, '"'))
        return false;
    size_t n = 0;
    for (; *c->at != '"'; c->at++) {
        unsigned char ch = (unsigned char)*c->at;
        if (ch < 0x20 || ch == 0x7f)
            return false;
        if (ch == '\\') {
            c->at++;
            if (*c->at != '"' && *c->at != '\\')
                return false;
        }
        if (n + 1 >= capacity)
            return false;
        to[n++] = *c->at;
    }
    c->at++;
    to[n] = 0;
    return true;
}

/* A whole number of digits alone, at most 18 of them. */
static bool whole(Cursor *c, uint64_t *out) {
    blank(c);
    size_t n = 0;
    uint64_t value = 0;
    for (; isdigit((unsigned char)c->at[n]); n++)
        value = value * 10 + (uint64_t)(c->at[n] - '0');
    const bool padded = n > 1 && c->at[0] == '0';
    if (!n || n > 18 || padded)
        return false;
    c->at += n;
    *out = value;
    return true;
}

/* The next member's name, true with *more false at the closing brace. A comma separates members. */
static bool member(Cursor *c, char *key, size_t capacity, bool *first, bool *more) {
    blank(c);
    if (*c->at == '}') {
        c->at++;
        *more = false;
        return true;
    }
    if (!*first && !take(c, ','))
        return false;
    *first = false;
    *more = true;
    return text(c, key, capacity) && take(c, ':');
}

/* One member of an object. A plain one is read into the size bytes at offset of the object's struct. A list has item
 * instead, which reads each of its items with that struct at hand. */
typedef struct {
    const char *name;
    bool (*read)(Cursor *c, void *out, size_t size);
    size_t offset, size;
    bool (*item)(Cursor *c, void *into);
} Field;

#define PLAIN(name, read, type, member) {name, read, offsetof(type, member), sizeof((type *)nullptr)->member, nullptr}
#define NESTED(name, read, type) {name, read, 0, sizeof(type), nullptr}
#define LIST(name, item) {name, nullptr, 0, 0, item}
#define COUNT(fields) (sizeof(fields) / sizeof(fields)[0])

static bool list(Cursor *c, bool (*item)(Cursor *c, void *into), void *into) {
    if (!take(c, '['))
        return false;
    if (take(c, ']'))
        return true;
    while (item(c, into)) {
        if (take(c, ']'))
            return true;
        if (!take(c, ','))
            return false;
    }
    return false;
}

/* The members of an object after its opening brace, each a listed field and there once at most. False for any other
 * member, for a value its reader refuses and when one of the first required fields of the list is not there. */
static bool members(Cursor *c, void *into, const Field *fields, size_t count, size_t required, bool first) {
    char key[16];
    bool more;
    unsigned seen = 0;
    while (member(c, key, sizeof key, &first, &more)) {
        const unsigned needed = (1u << required) - 1u;
        if (!more)
            return (seen & needed) == needed;
        size_t i = 0;
        while (i < count && strcmp(key, fields[i].name) != 0)
            i++;
        if (i == count || (seen >> i & 1u))
            return false;
        seen |= 1u << i;
        const Field *f = &fields[i];
        if (!(f->item ? list(c, f->item, into) : f->read(c, (char *)into + f->offset, f->size)))
            return false;
    }
    return false;
}

/* A whole number of 32 or 64 bits, by the size of its place. */
static bool number(Cursor *c, void *out, size_t size) {
    uint64_t value;
    if (!whole(c, &value))
        return false;
    if (size == sizeof value) {
        memcpy(out, &value, sizeof value);
        return true;
    }
    if (value > 0xffffffffu)
        return false;
    const uint32_t narrow = (uint32_t)value;
    memcpy(out, &narrow, sizeof narrow);
    return true;
}

/* A string of 64 hex digits. */
static bool digest(Cursor *c, void *out, size_t size) {
    char value[65];
    if (!text(c, value, sizeof value) || !hex64(value))
        return false;
    memcpy(out, value, size);
    return true;
}

/* A string that is one word. */
static bool name(Cursor *c, void *out, size_t size) {
    char value[300];
    if (!text(c, value, sizeof value) || !word(value, size))
        return false;
    strcpy(out, value);
    return true;
}

static bool safe_path(Cursor *c, void *out, size_t size) {
    char value[300];
    if (!text(c, value, sizeof value) || !inst_safe_path(value) || strlen(value) >= size)
        return false;
    strcpy(out, value);
    return true;
}

/* The byte order of the ROM file the pack came from. */
static bool order(Cursor *c, void *out, size_t size) {
    char value[8];
    if (!text(c, value, sizeof value))
        return false;
    if (strcmp(value, "z64") != 0 && strcmp(value, "v64") != 0 && strcmp(value, "n64") != 0)
        return false;
    snprintf(out, size, "%s", value);
    return true;
}

/* ---- the world descriptor ---- */

void inst_world_desc_free(InstWorldDesc *world) {
    if (!world)
        return;
    for (size_t i = 0; i < world->sprite_count; i++)
        free(world->sprites[i].tags);
    for (size_t i = 0; i < world->merge_count; i++)
        free(world->merges[i].from);
    free(world->sprites);
    free(world->merges);
    free(world->remaps);
    free(world);
}

void inst_manifest_release(InstManifest *m) {
    inst_world_desc_free(m->world);
    m->world = NULL;
}

/* A list of as many whole numbers as fit the place, written [a, b, c]. */
static bool numbers(Cursor *c, void *out, size_t size) {
    uint32_t *values = out;
    if (!take(c, '['))
        return false;
    for (size_t i = 0; i < size / sizeof *values; i++) {
        if (i && !take(c, ','))
            return false;
        if (!number(c, &values[i], sizeof values[i]))
            return false;
    }
    return take(c, ']');
}

/* A string of 0 and 1, one for each frame, into a new text. */
static bool frame_tags(Cursor *c, void *out, size_t size) {
    char tags[4096];
    if (!text(c, tags, sizeof tags) || !tags[0] || tags[strspn(tags, "01")])
        return false;
    char *copy = malloc(strlen(tags) + 1);
    if (!copy)
        return false;
    strcpy(copy, tags);
    memcpy(out, (const void *)&copy, size);
    return true;
}

/* A new zeroed element at the end of a heap array. */
static void *next_item(void **array, size_t *count, size_t size) {
    void *grown = realloc(*array, (*count + 1) * size);
    if (!grown)
        return NULL;
    *array = grown;
    void *item = (char *)grown + *count * size;
    memset(item, 0, size);
    (*count)++;
    return item;
}

static bool sprite_item(Cursor *c, void *into) {
    static const Field fields[] = {
        PLAIN("index", number, InstWorldEntry, index), PLAIN("start", number, InstWorldEntry, start),
        PLAIN("size", number, InstWorldEntry, size),   PLAIN("id", number, InstWorldEntry, id),
        PLAIN("tags", frame_tags, InstWorldEntry, tags),
    };
    InstWorldDesc *w = into;
    InstWorldEntry *e = next_item((void **)&w->sprites, &w->sprite_count, sizeof *w->sprites);
    if (!e || !take(c, '{') || !members(c, e, fields, COUNT(fields), COUNT(fields), true))
        return false;
    return e->size && e->id <= 0xffff;
}

static bool merge_source(Cursor *c, void *into) {
    InstWorldMerge *e = into;
    uint32_t *source = next_item((void **)&e->from, &e->from_count, sizeof *e->from);
    return source && number(c, source, sizeof *source);
}

static bool merge_item(Cursor *c, void *into) {
    static const Field fields[] = {PLAIN("into", number, InstWorldMerge, into), LIST("from", merge_source)};
    InstWorldDesc *w = into;
    InstWorldMerge *e = next_item((void **)&w->merges, &w->merge_count, sizeof *w->merges);
    if (!e || !take(c, '{') || !members(c, e, fields, COUNT(fields), COUNT(fields), true))
        return false;
    return e->from_count;
}

static bool remap_item(Cursor *c, void *into) {
    static const Field fields[] = {PLAIN("texture", number, InstWorldRemap, texture),
                                   PLAIN("into", number, InstWorldRemap, into),
                                   PLAIN("map", numbers, InstWorldRemap, map)};
    InstWorldDesc *w = into;
    InstWorldRemap *e = next_item((void **)&w->remaps, &w->remap_count, sizeof *w->remaps);
    return e && take(c, '{') && members(c, e, fields, COUNT(fields), COUNT(fields), true);
}

/* Entries of one group list ascend by index and by start, so the directory is walked once. */
static bool ascending(const InstWorldEntry *e, size_t count) {
    for (size_t i = 1; i < count; i++)
        if (e[i].index <= e[i - 1].index || e[i].start < (uint64_t)e[i - 1].start + e[i - 1].size)
            return false;
    return true;
}

/* The world descriptor, its lists optional. */
static bool world(Cursor *c, void *out, size_t size) {
    static const Field fields[] = {PLAIN("overlay", number, InstWorldDesc, overlay),
                                   PLAIN("pristine", digest, InstWorldDesc, pristine), LIST("sprites", sprite_item),
                                   LIST("merges", merge_item), LIST("remaps", remap_item)};
    InstWorldDesc *w = calloc(1, sizeof *w);
    if (!w)
        return false;
    memcpy(out, (const void *)&w, size); /* the manifest owns it from here, read or not */
    return take(c, '{') && members(c, w, fields, COUNT(fields), 2, true) && ascending(w->sprites, w->sprite_count);
}

static bool file_item(Cursor *c, void *into) {
    static const Field fields[] = {PLAIN("path", safe_path, InstFile, path), PLAIN("size", number, InstFile, size),
                                   PLAIN("sha256", digest, InstFile, sha256)};
    InstManifest *m = into;
    if (m->file_count >= INST_MAX_FILES)
        return false;
    InstFile *file = &m->files[m->file_count];
    if (!take(c, '{') || !members(c, file, fields, COUNT(fields), COUNT(fields), true))
        return false;
    for (size_t i = 0; i < m->file_count; i++)
        if (!strcmp(m->files[i].path, file->path))
            return false;
    m->file_count++;
    return true;
}

/* The identity of the ROM, an object whose members the manifest holds itself. */
static bool dump(Cursor *c, void *out, size_t size) {
    static const Field fields[] = {PLAIN("id", name, InstManifest, dump), PLAIN("sha256", digest, InstManifest, dump_sha256)};
    return size == sizeof(InstManifest) && take(c, '{') && members(c, out, fields, COUNT(fields), COUNT(fields), true);
}

/* The format number, which comes first. */
static bool format(Cursor *c, InstManifest *m) {
    char key[16];
    bool first = true, more;
    uint64_t value;
    if (!member(c, key, sizeof key, &first, &more) || !more)
        return false;
    if (strcmp(key, "format") != 0 || !whole(c, &value))
        return false;
    if (!value || value > 1000000)
        return false;
    m->format = (int)value;
    return true;
}

static int parse_body(const char *json, InstManifest *m) {
    static const Field fields[] = {PLAIN("game", name, InstManifest, game),
                                   NESTED("dump", dump, InstManifest),
                                   PLAIN("source_order", order, InstManifest, source_order),
                                   PLAIN("extracted", text, InstManifest, extracted),
                                   PLAIN("beside", name, InstManifest, beside),
                                   LIST("files", file_item),
                                   PLAIN("world", world, InstManifest, world)};
    if (!json)
        return -1;
    Cursor cursor = {json}, *c = &cursor;
    if (!take(c, '{') || !format(c, m))
        return -1;
    if (m->format != INST_FORMAT)
        return 0; /* another layout: the caller refuses it, nothing more is read */
    if (!members(c, m, fields, COUNT(fields), 2, false))
        return -1;
    blank(c);
    return *c->at ? -1 : 0;
}

int inst_manifest_parse(const char *json, InstManifest *m) {
    *m = (InstManifest){0};
    int rc = parse_body(json, m);
    if (rc)
        inst_manifest_release(m);
    return rc;
}

/* Where the text goes: a buffer of fixed capacity, or one that grows. The text is always closed with a NUL. A write that
 * would not leave room for it fails, and so does every write after it. */
typedef struct {
    char *buf;
    size_t len, capacity;
    bool grow, failed;
} Sink;

/* Moves the text to a buffer that has room for need more bytes. */
static bool enlarge(Sink *k, size_t need) {
    size_t capacity = k->capacity ? k->capacity : 4096;
    while (k->len + need >= capacity)
        capacity *= 2;
    char *grown = realloc(k->buf, capacity);
    if (!grown)
        return false;
    k->buf = grown;
    k->capacity = capacity;
    return true;
}

/* Appends literal text. */
static void put(Sink *k, const char *s) {
    size_t n = strlen(s);
    if (k->failed)
        return;
    if (k->len + n >= k->capacity)
        k->failed = !k->grow || !enlarge(k, n);
    if (k->failed)
        return;
    memcpy(k->buf + k->len, s, n + 1);
    k->len += n;
}

/* Appends a string member, its value with its escapes. */
static void put_string(Sink *k, const char *lead, const char *value) {
    put(k, lead);
    put(k, "\"");
    for (const char *s = value; *s; s++) {
        const char escaped[] = {'\\', *s, 0};
        put(k, *s == '"' || *s == '\\' ? escaped : escaped + 1);
    }
    put(k, "\"");
}

/* Appends a number member. */
static void put_number(Sink *k, const char *lead, unsigned long long value) {
    char digits[32];
    snprintf(digits, sizeof digits, "%llu", value);
    put(k, lead);
    put(k, digits);
}

/* Appends a member that is a list of numbers, [a, b, c]. */
static void put_numbers(Sink *k, const char *lead, const uint32_t *values, size_t count) {
    put(k, lead);
    put(k, "[");
    for (size_t i = 0; i < count; i++)
        put_number(k, i ? ", " : "", values[i]);
    put(k, "]");
}

/* Starts the next object of a list on a line of its own. */
static void put_item(Sink *k, size_t i) {
    put(k, i ? ",\n    {" : "\n    {");
}

static void put_sprites(Sink *k, const InstWorldDesc *w) {
    if (!w->sprite_count)
        return;
    put(k, ",\n  \"sprites\": [");
    for (size_t i = 0; i < w->sprite_count; i++) {
        const InstWorldEntry *e = &w->sprites[i];
        put_item(k, i);
        put_number(k, "\"index\": ", e->index);
        put_number(k, ", \"start\": ", e->start);
        put_number(k, ", \"size\": ", e->size);
        put_number(k, ", \"id\": ", e->id);
        put_string(k, ", \"tags\": ", e->tags);
        put(k, "}");
    }
    put(k, "\n  ]");
}

static void put_merges(Sink *k, const InstWorldDesc *w) {
    if (!w->merge_count)
        return;
    put(k, ",\n  \"merges\": [");
    for (size_t i = 0; i < w->merge_count; i++) {
        put_item(k, i);
        put_number(k, "\"into\": ", w->merges[i].into);
        put_numbers(k, ", \"from\": ", w->merges[i].from, w->merges[i].from_count);
        put(k, "}");
    }
    put(k, "\n  ]");
}

static void put_remaps(Sink *k, const InstWorldDesc *w) {
    if (!w->remap_count)
        return;
    put(k, ",\n  \"remaps\": [");
    for (size_t i = 0; i < w->remap_count; i++) {
        put_item(k, i);
        put_number(k, "\"texture\": ", w->remaps[i].texture);
        put_number(k, ", \"into\": ", w->remaps[i].into);
        put_numbers(k, ", \"map\": ", w->remaps[i].map, 4);
        put(k, "}");
    }
    put(k, "\n  ]");
}

static void put_world(Sink *k, const InstWorldDesc *w) {
    put_number(k, ",\n  \"world\": {\n  \"overlay\": ", w->overlay);
    put_string(k, ",\n  \"pristine\": ", w->pristine);
    put_sprites(k, w);
    put_merges(k, w);
    put_remaps(k, w);
    put(k, "\n  }");
}

static void put_files(Sink *k, const InstManifest *m) {
    put(k, ",\n  \"files\": [");
    for (size_t i = 0; i < m->file_count; i++) {
        put_item(k, i);
        put_string(k, "\"path\": ", m->files[i].path);
        put_number(k, ", \"size\": ", m->files[i].size);
        put_string(k, ", \"sha256\": ", m->files[i].sha256);
        put(k, "}");
    }
    put(k, m->file_count ? "\n  ]" : "]");
}

static bool format_into(const InstManifest *m, Sink *k) {
    put_number(k, "{\n  \"format\": ", (unsigned)m->format);
    put_string(k, ",\n  \"game\": ", m->game);
    put_string(k, ",\n  \"dump\": {\"id\": ", m->dump);
    put_string(k, ", \"sha256\": ", m->dump_sha256);
    put(k, "}");
    if (m->source_order[0])
        put_string(k, ",\n  \"source_order\": ", m->source_order);
    if (m->extracted[0])
        put_string(k, ",\n  \"extracted\": ", m->extracted);
    if (m->beside[0])
        put_string(k, ",\n  \"beside\": ", m->beside);
    put_files(k, m);
    if (m->world)
        put_world(k, m->world);
    put(k, "\n}\n");
    return !k->failed;
}

size_t inst_manifest_format(const InstManifest *m, char *out, size_t capacity) {
    if (!capacity)
        return 0;
    out[0] = 0;
    Sink sink = {.buf = out, .capacity = capacity};
    return format_into(m, &sink) ? sink.len : 0;
}

char *inst_manifest_text(const InstManifest *m, size_t *length) {
    Sink sink = {.grow = true};
    if (!format_into(m, &sink)) {
        free(sink.buf);
        return NULL;
    }
    *length = sink.len;
    return sink.buf;
}
