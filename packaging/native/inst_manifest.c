/* SPDX-License-Identifier: GPL-3.0-or-later */
/* pack.json: the identity and the file list of one extracted pack, strict JSON with a fixed set of members.
 *   {
 *     "format": <INST_FORMAT>,
 *     "game": "<name>",
 *     "dump": {"id": "<id>", "sha256": "<64 hex>"},
 *     "source_order": "z64" | "v64" | "n64",
 *     "extracted": "<free text>",
 *     "files": [{"path": "<relative path>", "size": <bytes>, "sha256": "<64 hex>"}, ...]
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

int inst_manifest_parse(const char *json, InstManifest *m) {
    *m = (InstManifest){0};
    if (!json)
        return -1;
    Cursor cursor = {json}, *c = &cursor;
    if (!take(c, '{'))
        return -1;
    bool first = true, more, game = false, dump = false, order = false, extracted = false, files = false;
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
        } else {
            return -1;
        }
    }
    blank(c);
    return !*c->at && m->format == INST_FORMAT && game && dump ? 0 : -1;
}

/* Appends one string member's text with its escapes. */
static bool put_text(char *out, size_t capacity, size_t *len, const char *s) {
    for (; *s; s++) {
        size_t need = *s == '"' || *s == '\\' ? 2 : 1;
        if (*len + need >= capacity)
            return false;
        if (need == 2)
            out[(*len)++] = '\\';
        out[(*len)++] = *s;
    }
    return true;
}

/* Appends literal text. */
static bool put(char *out, size_t capacity, size_t *len, const char *s) {
    size_t n = strlen(s);
    if (*len + n >= capacity)
        return false;
    memcpy(out + *len, s, n + 1);
    *len += n;
    return true;
}

/* Appends a quoted string member. */
static bool put_string(char *out, size_t capacity, size_t *len, const char *s) {
    return put(out, capacity, len, "\"") && put_text(out, capacity, len, s) && put(out, capacity, len, "\"");
}

size_t inst_manifest_format(const InstManifest *m, char *out, size_t capacity) {
    size_t len = 0;
    char number[32];
    if (!capacity)
        return 0;
    out[0] = 0;
    snprintf(number, sizeof number, "%d", m->format);
    if (!put(out, capacity, &len, "{\n  \"format\": ") || !put(out, capacity, &len, number) ||
        !put(out, capacity, &len, ",\n  \"game\": ") || !put_string(out, capacity, &len, m->game) ||
        !put(out, capacity, &len, ",\n  \"dump\": {\"id\": ") || !put_string(out, capacity, &len, m->dump) ||
        !put(out, capacity, &len, ", \"sha256\": ") || !put_string(out, capacity, &len, m->dump_sha256) ||
        !put(out, capacity, &len, "}"))
        return 0;
    if (m->source_order[0] &&
        (!put(out, capacity, &len, ",\n  \"source_order\": ") || !put_string(out, capacity, &len, m->source_order)))
        return 0;
    if (m->extracted[0] &&
        (!put(out, capacity, &len, ",\n  \"extracted\": ") || !put_string(out, capacity, &len, m->extracted)))
        return 0;
    if (!put(out, capacity, &len, ",\n  \"files\": ["))
        return 0;
    for (size_t i = 0; i < m->file_count; i++) {
        snprintf(number, sizeof number, "%llu", (unsigned long long)m->files[i].size);
        if (!put(out, capacity, &len, i ? ",\n    {\"path\": " : "\n    {\"path\": ") ||
            !put_string(out, capacity, &len, m->files[i].path) || !put(out, capacity, &len, ", \"size\": ") ||
            !put(out, capacity, &len, number) || !put(out, capacity, &len, ", \"sha256\": ") ||
            !put_string(out, capacity, &len, m->files[i].sha256) || !put(out, capacity, &len, "}"))
            return 0;
    }
    return put(out, capacity, &len, m->file_count ? "\n  ]\n}\n" : "]\n}\n") ? len : 0;
}
