/* SPDX-License-Identifier: GPL-3.0-or-later */
/* pack.json: the identity and the file list of one extracted pack, strict JSON with a fixed set of members.
 *   {
 *     "format": <INST_FORMAT>,
 *     "game": "<name>",
 *     "dump": {"id": "<id>", "sha256": "<64 hex>"},
 *     "source_order": "z64" | "v64" | "n64",
 *     "extracted": "<free text>",
 *     "files": [{"path": "<relative path>", "size": <bytes>, "sha256": "<64 hex>"}, ...],
 *     "world": {                     optional: the world textures and sprites held as PNG files
 *       "overlay": <cartridge offset>, "pristine": "<64 hex>",
 *       "textures": [{"index", "start", "size", "info": [8 bytes], "frames", "palettes"}, ...],
 *       "sprites": [{"index", "start", "size", "id", "tags": "<0 or 1 for each frame>"}, ...],
 *       "merges": [{"into", "from": [...]}, ...], "remaps": [{"texture", "into", "map": [4 numbers]}, ...]
 *     }
 *   }
 * One small reader and writer, no dependency on the game's JSON module. "format" comes first. A document of any other
 * format yields its number alone and nothing else is read. */
#include "packaging/native/inst.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool hex64(const char *s) {
    if (strlen(s) != 64)
        return false;
    for (const char *p = s; *p; p++)
        if (!isdigit((unsigned char)*p) && !(*p >= 'a' && *p <= 'f'))
            return false;
    return true;
}

static bool word(const char *s, size_t capacity) {
    size_t n = strlen(s);
    if (!n || n >= capacity)
        return false;
    for (const char *p = s; *p; p++)
        if ((unsigned char)*p <= 0x20 || (unsigned char)*p >= 0x7f || *p == '"' || *p == '\\')
            return false;
    return true;
}

bool inst_safe_path(const char *path) {
    if (!path || !*path || *path == '/' || strchr(path, '\\') || strlen(path) >= 256)
        return false;
    const char *p = path;
    while (*p) {
        const char *end = strchr(p, '/');
        size_t n = end ? (size_t)(end - p) : strlen(p);
        if (!n || (n == 1 && p[0] == '.') || (n == 2 && p[0] == '.' && p[1] == '.'))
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
    while (*c->at == ' ' || *c->at == '\n' || *c->at == '\r' || *c->at == '\t')
        c->at++;
}

static bool take(Cursor *c, char want) {
    blank(c);
    if (*c->at != want)
        return false;
    c->at++;
    return true;
}

/* A string member into out (capacity bytes with the NUL). Only \" and \\ are escapes, control bytes are refused. */
static bool text(Cursor *c, char *out, size_t capacity) {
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
        out[n++] = *c->at;
    }
    c->at++;
    out[n] = 0;
    return true;
}

/* A whole number of digits alone, at most 18 of them. */
static bool whole(Cursor *c, uint64_t *out) {
    blank(c);
    size_t n = 0;
    uint64_t value = 0;
    for (; isdigit((unsigned char)c->at[n]); n++)
        value = value * 10 + (uint64_t)(c->at[n] - '0');
    if (!n || n > 18 || (n > 1 && c->at[0] == '0'))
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

static bool file_entry(Cursor *c, InstFile *file) {
    if (!take(c, '{'))
        return false;
    bool first = true, more, path = false, size = false, digest = false;
    char key[16], value[300];
    for (;;) {
        if (!member(c, key, sizeof key, &first, &more))
            return false;
        if (!more)
            break;
        if (!strcmp(key, "path") && !path && text(c, value, sizeof value) && inst_safe_path(value)) {
            strcpy(file->path, value);
            path = true;
        } else if (!strcmp(key, "size") && !size) {
            uint64_t bytes;
            if (!whole(c, &bytes))
                return false;
            file->size = bytes;
            size = true;
        } else if (!strcmp(key, "sha256") && !digest && text(c, value, sizeof value) && hex64(value)) {
            strcpy(file->sha256, value);
            digest = true;
        } else {
            return false;
        }
    }
    return path && size && digest;
}

static bool dump_entry(Cursor *c, InstManifest *m) {
    if (!take(c, '{'))
        return false;
    bool first = true, more, id = false, digest = false;
    char key[16], value[300];
    for (;;) {
        if (!member(c, key, sizeof key, &first, &more))
            return false;
        if (!more)
            break;
        if (!strcmp(key, "id") && !id && text(c, value, sizeof value) && word(value, sizeof m->dump)) {
            strcpy(m->dump, value);
            id = true;
        } else if (!strcmp(key, "sha256") && !digest && text(c, value, sizeof value) && hex64(value)) {
            strcpy(m->dump_sha256, value);
            digest = true;
        } else {
            return false;
        }
    }
    return id && digest;
}

/* ---- the world descriptor ---- */

void inst_world_desc_free(InstWorldDesc *world) {
    if (!world)
        return;
    for (size_t i = 0; i < world->texture_count; i++)
        free(world->textures[i].tags);
    for (size_t i = 0; i < world->sprite_count; i++)
        free(world->sprites[i].tags);
    for (size_t i = 0; i < world->merge_count; i++)
        free(world->merges[i].from);
    free(world->textures);
    free(world->sprites);
    free(world->merges);
    free(world->remaps);
    free(world);
}

void inst_manifest_release(InstManifest *m) {
    inst_world_desc_free(m->world);
    m->world = NULL;
}

/* A whole number that fits 32 bits. */
static bool whole32(Cursor *c, uint32_t *out) {
    uint64_t value;
    if (!whole(c, &value) || value > 0xffffffffu)
        return false;
    *out = (uint32_t)value;
    return true;
}

/* A list of count whole numbers, written [a, b, c]. */
static bool numbers(Cursor *c, uint32_t *out, size_t count) {
    if (!take(c, '['))
        return false;
    for (size_t i = 0; i < count; i++)
        if ((i && !take(c, ',')) || !whole32(c, &out[i]))
            return false;
    return take(c, ']');
}

/* A list of whole numbers of any length into a new array. */
static bool number_list(Cursor *c, uint32_t **out, size_t *count) {
    if (!take(c, '['))
        return false;
    blank(c);
    size_t capacity = 0;
    if (*c->at == ']') {
        c->at++;
        return true;
    }
    for (;;) {
        if (*count == capacity) {
            capacity = capacity ? 2 * capacity : 8;
            uint32_t *grown = realloc(*out, capacity * sizeof **out);
            if (!grown)
                return false;
            *out = grown;
        }
        if (!whole32(c, &(*out)[*count]))
            return false;
        (*count)++;
        if (take(c, ']'))
            return true;
        if (!take(c, ','))
            return false;
    }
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

static bool texture_entry(Cursor *c, InstWorldEntry *e) {
    if (!take(c, '{'))
        return false;
    bool first = true, more, index = false, start = false, size = false, info = false, frames = false, palettes = false;
    char key[16];
    for (;;) {
        if (!member(c, key, sizeof key, &first, &more))
            return false;
        if (!more)
            break;
        if (!strcmp(key, "index") && !index && whole32(c, &e->index))
            index = true;
        else if (!strcmp(key, "start") && !start && whole32(c, &e->start))
            start = true;
        else if (!strcmp(key, "size") && !size && whole32(c, &e->size))
            size = true;
        else if (!strcmp(key, "info") && !info) {
            uint32_t bytes[8];
            if (!numbers(c, bytes, 8))
                return false;
            for (size_t i = 0; i < 8; i++) {
                if (bytes[i] > 255)
                    return false;
                e->info[i] = (uint8_t)bytes[i];
            }
            info = true;
        } else if (!strcmp(key, "frames") && !frames && whole32(c, &e->frames))
            frames = true;
        else if (!strcmp(key, "palettes") && !palettes && whole32(c, &e->palettes))
            palettes = true;
        else
            return false;
    }
    return index && start && size && info && frames && palettes && e->size && e->frames;
}

static bool sprite_entry(Cursor *c, InstWorldEntry *e) {
    if (!take(c, '{'))
        return false;
    bool first = true, more, index = false, start = false, size = false, id = false, tags = false;
    char key[16];
    for (;;) {
        if (!member(c, key, sizeof key, &first, &more))
            return false;
        if (!more)
            break;
        if (!strcmp(key, "index") && !index && whole32(c, &e->index))
            index = true;
        else if (!strcmp(key, "start") && !start && whole32(c, &e->start))
            start = true;
        else if (!strcmp(key, "size") && !size && whole32(c, &e->size))
            size = true;
        else if (!strcmp(key, "id") && !id && whole32(c, &e->id) && e->id <= 0xffff)
            id = true;
        else if (!strcmp(key, "tags") && !tags) {
            char text_buffer[4096];
            if (!text(c, text_buffer, sizeof text_buffer) || !text_buffer[0])
                return false;
            for (const char *p = text_buffer; *p; p++)
                if (*p != '0' && *p != '1')
                    return false;
            e->tags = malloc(strlen(text_buffer) + 1);
            if (!e->tags)
                return false;
            strcpy(e->tags, text_buffer);
            tags = true;
        } else
            return false;
    }
    return index && start && size && id && tags && e->size;
}

static bool merge_entry(Cursor *c, InstWorldMerge *e) {
    if (!take(c, '{'))
        return false;
    bool first = true, more, into = false, from = false;
    char key[16];
    for (;;) {
        if (!member(c, key, sizeof key, &first, &more))
            return false;
        if (!more)
            break;
        if (!strcmp(key, "into") && !into && whole32(c, &e->into))
            into = true;
        else if (!strcmp(key, "from") && !from && number_list(c, &e->from, &e->from_count))
            from = true;
        else
            return false;
    }
    return into && from && e->from_count;
}

static bool remap_entry(Cursor *c, InstWorldRemap *e) {
    if (!take(c, '{'))
        return false;
    bool first = true, more, texture = false, into = false, map = false;
    char key[16];
    for (;;) {
        if (!member(c, key, sizeof key, &first, &more))
            return false;
        if (!more)
            break;
        if (!strcmp(key, "texture") && !texture && whole32(c, &e->texture))
            texture = true;
        else if (!strcmp(key, "into") && !into && whole32(c, &e->into))
            into = true;
        else if (!strcmp(key, "map") && !map && numbers(c, e->map, 4))
            map = true;
        else
            return false;
    }
    return texture && into && map;
}

/* A list of objects into a heap array of items of size bytes, each read by entry. */
static bool object_list(Cursor *c, void **array, size_t *count, size_t size, bool (*entry)(Cursor *, void *)) {
    if (!take(c, '['))
        return false;
    blank(c);
    if (*c->at == ']') {
        c->at++;
        return true;
    }
    for (;;) {
        void *item = next_item(array, count, size);
        if (!item || !entry(c, item))
            return false;
        if (take(c, ']'))
            return true;
        if (!take(c, ','))
            return false;
    }
}

static bool texture_item(Cursor *c, void *e) { return texture_entry(c, e); }
static bool sprite_item(Cursor *c, void *e) { return sprite_entry(c, e); }
static bool merge_item(Cursor *c, void *e) { return merge_entry(c, e); }
static bool remap_item(Cursor *c, void *e) { return remap_entry(c, e); }

/* Entries of one group list ascend by index and by start, so the directory is walked once. */
static bool ascending(const InstWorldEntry *e, size_t count) {
    for (size_t i = 1; i < count; i++)
        if (e[i].index <= e[i - 1].index || e[i].start < e[i - 1].start + e[i - 1].size)
            return false;
    return true;
}

static bool world_entry(Cursor *c, InstManifest *m) {
    if (!take(c, '{'))
        return false;
    InstWorldDesc *w = calloc(1, sizeof *w);
    if (!w)
        return false;
    m->world = w;
    bool first = true, more, overlay = false, pristine = false, textures = false, sprites = false, merges = false,
         remaps = false;
    char key[16], value[300];
    for (;;) {
        if (!member(c, key, sizeof key, &first, &more))
            return false;
        if (!more)
            break;
        if (!strcmp(key, "overlay") && !overlay && whole32(c, &w->overlay))
            overlay = true;
        else if (!strcmp(key, "pristine") && !pristine && text(c, value, sizeof value) && hex64(value)) {
            strcpy(w->pristine, value);
            pristine = true;
        } else if (!strcmp(key, "textures") && !textures &&
                   object_list(c, (void **)&w->textures, &w->texture_count, sizeof *w->textures, texture_item))
            textures = true;
        else if (!strcmp(key, "sprites") && !sprites &&
                 object_list(c, (void **)&w->sprites, &w->sprite_count, sizeof *w->sprites, sprite_item))
            sprites = true;
        else if (!strcmp(key, "merges") && !merges &&
                 object_list(c, (void **)&w->merges, &w->merge_count, sizeof *w->merges, merge_item))
            merges = true;
        else if (!strcmp(key, "remaps") && !remaps &&
                 object_list(c, (void **)&w->remaps, &w->remap_count, sizeof *w->remaps, remap_item))
            remaps = true;
        else
            return false;
    }
    return overlay && pristine && ascending(w->textures, w->texture_count) && ascending(w->sprites, w->sprite_count);
}

static bool file_list(Cursor *c, InstManifest *m) {
    if (!take(c, '['))
        return false;
    blank(c);
    if (*c->at == ']') {
        c->at++;
        return true;
    }
    for (;;) {
        if (m->file_count >= INST_MAX_FILES)
            return false;
        InstFile *file = &m->files[m->file_count];
        if (!file_entry(c, file))
            return false;
        for (size_t i = 0; i < m->file_count; i++)
            if (!strcmp(m->files[i].path, file->path))
                return false;
        m->file_count++;
        if (take(c, ']'))
            return true;
        if (!take(c, ','))
            return false;
    }
}

static int parse_body(const char *json, InstManifest *m) {
    if (!json)
        return -1;
    Cursor cursor = {json}, *c = &cursor;
    if (!take(c, '{'))
        return -1;
    bool first = true, more, game = false, dump = false, order = false, extracted = false, files = false, world = false;
    char key[16], value[300];
    for (bool header = true;; header = false) {
        if (!member(c, key, sizeof key, &first, &more))
            return -1;
        if (!more)
            break;
        if (header) {
            uint64_t number;
            if (strcmp(key, "format") || !whole(c, &number) || !number || number > 1000000)
                return -1;
            m->format = (int)number;
            if (m->format != INST_FORMAT)
                return 0; /* another layout: the caller refuses it, nothing more is read */
        } else if (!strcmp(key, "game") && !game && text(c, value, sizeof value) && word(value, sizeof m->game)) {
            strcpy(m->game, value);
            game = true;
        } else if (!strcmp(key, "dump") && !dump && dump_entry(c, m)) {
            dump = true;
        } else if (!strcmp(key, "source_order") && !order && text(c, value, sizeof value) &&
                   (!strcmp(value, "z64") || !strcmp(value, "v64") || !strcmp(value, "n64"))) {
            strcpy(m->source_order, value);
            order = true;
        } else if (!strcmp(key, "extracted") && !extracted && text(c, m->extracted, sizeof m->extracted)) {
            extracted = true;
        } else if (!strcmp(key, "files") && !files && file_list(c, m)) {
            files = true;
        } else if (!strcmp(key, "world") && !world && !m->world && world_entry(c, m)) {
            world = true;
        } else {
            return -1;
        }
    }
    blank(c);
    return !*c->at && m->format == INST_FORMAT && game && dump ? 0 : -1;
}

int inst_manifest_parse(const char *json, InstManifest *m) {
    *m = (InstManifest){0};
    int rc = parse_body(json, m);
    if (rc)
        inst_manifest_release(m);
    return rc;
}

/* Where the text goes: a buffer of fixed capacity, or one that grows. The text is always closed with a NUL, and a
 * write that would not leave room for it fails. */
typedef struct {
    char *buf;
    size_t len, capacity;
    bool grow;
} Sink;

static bool room(Sink *k, size_t need) {
    if (k->len + need < k->capacity)
        return true;
    if (!k->grow)
        return false;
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

/* Appends one string member's text with its escapes. */
static bool put_text(Sink *k, const char *s) {
    for (; *s; s++) {
        size_t need = *s == '"' || *s == '\\' ? 2 : 1;
        if (!room(k, need))
            return false;
        if (need == 2)
            k->buf[k->len++] = '\\';
        k->buf[k->len++] = *s;
    }
    k->buf[k->len] = 0;
    return true;
}

/* Appends literal text. */
static bool put(Sink *k, const char *s) {
    size_t n = strlen(s);
    if (!room(k, n))
        return false;
    memcpy(k->buf + k->len, s, n + 1);
    k->len += n;
    return true;
}

/* Appends a quoted string member. */
static bool put_string(Sink *k, const char *s) {
    return put(k, "\"") && put_text(k, s) && put(k, "\"");
}

static bool put_number(Sink *k, unsigned long long value) {
    char number[32];
    snprintf(number, sizeof number, "%llu", value);
    return put(k, number);
}

/* A list of numbers, [a, b, c]. */
static bool put_numbers(Sink *k, const uint32_t *values, size_t count) {
    if (!put(k, "["))
        return false;
    for (size_t i = 0; i < count; i++)
        if ((i && !put(k, ", ")) || !put_number(k, values[i]))
            return false;
    return put(k, "]");
}

static bool put_entry_head(Sink *k, size_t i, const InstWorldEntry *e) {
    return put(k, i ? ",\n    {\"index\": " : "\n    {\"index\": ") && put_number(k, e->index) &&
           put(k, ", \"start\": ") && put_number(k, e->start) && put(k, ", \"size\": ") && put_number(k, e->size);
}

static bool put_world(Sink *k, const InstWorldDesc *w) {
    if (!put(k, ",\n  \"world\": {\n  \"overlay\": ") || !put_number(k, w->overlay) || !put(k, ",\n  \"pristine\": ") ||
        !put_string(k, w->pristine))
        return false;
    if (w->texture_count) {
        if (!put(k, ",\n  \"textures\": ["))
            return false;
        for (size_t i = 0; i < w->texture_count; i++) {
            const InstWorldEntry *e = &w->textures[i];
            uint32_t info[8];
            for (size_t b = 0; b < 8; b++)
                info[b] = e->info[b];
            if (!put_entry_head(k, i, e) || !put(k, ", \"info\": ") || !put_numbers(k, info, 8) ||
                !put(k, ", \"frames\": ") || !put_number(k, e->frames) || !put(k, ", \"palettes\": ") ||
                !put_number(k, e->palettes) || !put(k, "}"))
                return false;
        }
        if (!put(k, "\n  ]"))
            return false;
    }
    if (w->sprite_count) {
        if (!put(k, ",\n  \"sprites\": ["))
            return false;
        for (size_t i = 0; i < w->sprite_count; i++) {
            const InstWorldEntry *e = &w->sprites[i];
            if (!put_entry_head(k, i, e) || !put(k, ", \"id\": ") || !put_number(k, e->id) || !put(k, ", \"tags\": ") ||
                !put_string(k, e->tags) || !put(k, "}"))
                return false;
        }
        if (!put(k, "\n  ]"))
            return false;
    }
    if (w->merge_count) {
        if (!put(k, ",\n  \"merges\": ["))
            return false;
        for (size_t i = 0; i < w->merge_count; i++) {
            const InstWorldMerge *e = &w->merges[i];
            if (!put(k, i ? ",\n    {\"into\": " : "\n    {\"into\": ") || !put_number(k, e->into) ||
                !put(k, ", \"from\": ") || !put_numbers(k, e->from, e->from_count) || !put(k, "}"))
                return false;
        }
        if (!put(k, "\n  ]"))
            return false;
    }
    if (w->remap_count) {
        if (!put(k, ",\n  \"remaps\": ["))
            return false;
        for (size_t i = 0; i < w->remap_count; i++) {
            const InstWorldRemap *e = &w->remaps[i];
            if (!put(k, i ? ",\n    {\"texture\": " : "\n    {\"texture\": ") || !put_number(k, e->texture) ||
                !put(k, ", \"into\": ") || !put_number(k, e->into) || !put(k, ", \"map\": ") ||
                !put_numbers(k, e->map, 4) || !put(k, "}"))
                return false;
        }
        if (!put(k, "\n  ]"))
            return false;
    }
    return put(k, "\n  }");
}

static bool format_into(const InstManifest *m, Sink *k) {
    if (!put(k, "{\n  \"format\": ") || !put_number(k, (unsigned)m->format) || !put(k, ",\n  \"game\": ") ||
        !put_string(k, m->game) || !put(k, ",\n  \"dump\": {\"id\": ") || !put_string(k, m->dump) ||
        !put(k, ", \"sha256\": ") || !put_string(k, m->dump_sha256) || !put(k, "}"))
        return false;
    if (m->source_order[0] && (!put(k, ",\n  \"source_order\": ") || !put_string(k, m->source_order)))
        return false;
    if (m->extracted[0] && (!put(k, ",\n  \"extracted\": ") || !put_string(k, m->extracted)))
        return false;
    if (!put(k, ",\n  \"files\": ["))
        return false;
    for (size_t i = 0; i < m->file_count; i++) {
        if (!put(k, i ? ",\n    {\"path\": " : "\n    {\"path\": ") || !put_string(k, m->files[i].path) ||
            !put(k, ", \"size\": ") || !put_number(k, m->files[i].size) || !put(k, ", \"sha256\": ") ||
            !put_string(k, m->files[i].sha256) || !put(k, "}"))
            return false;
    }
    if (!put(k, m->file_count ? "\n  ]" : "]"))
        return false;
    if (m->world && !put_world(k, m->world))
        return false;
    return put(k, "\n}\n");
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
