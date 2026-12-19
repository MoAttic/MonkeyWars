/* SPDX-License-Identifier: GPL-3.0-or-later */
/* base/MANIFEST: line-oriented text, one parser, no JSON dependency (DESIGN 3.1).
 *   monkeywars-assets <format>
 *   game <name>
 *   dump <id> <sha256>
 *   source-order <z64|v64|n64>
 *   extracted <free text to the end of the line>
 *   file <relative path> <bytes> <sha256>     (one per product) */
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
        if ((unsigned char)*p <= 0x20 || (unsigned char)*p >= 0x7f)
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

int inst_manifest_parse(const char *text, InstManifest *m) {
    *m = (InstManifest){0};
    if (!text)
        return -1;
    bool first = true, game = false, dump = false;
    const char *line = text;
    while (*line) {
        const char *end = strchr(line, '\n');
        size_t n = end ? (size_t)(end - line) : strlen(line);
        char buf[600];
        if (n >= sizeof buf)
            return -1;
        memcpy(buf, line, n);
        buf[n] = 0;
        if (n && buf[n - 1] == '\r')
            buf[n - 1] = 0;
        line = end ? end + 1 : line + n;
        if (!buf[0])
            continue;
        char key[32] = "", a[300] = "", b[300] = "", c[300] = "", extra[2] = "";
        int fields = sscanf(buf, "%31s %299s %299s %299s %1s", key, a, b, c, extra);
        if (first) {
            if (fields != 2 || strcmp(key, "monkeywars-assets") || !isdigit((unsigned char)a[0]))
                return -1;
            char *tail;
            long format = strtol(a, &tail, 10);
            if (format < 1 || *tail || format > 1000000)
                return -1;
            m->format = (int)format;
            first = false;
            if (format != INST_FORMAT)
                return 0; /* another layout: the caller refuses it, nothing more is read */
            continue;
        }
        if (!strcmp(key, "game") && fields == 2 && !game && word(a, sizeof m->game)) {
            strcpy(m->game, a);
            game = true;
        } else if (!strcmp(key, "dump") && fields == 3 && !dump && word(a, sizeof m->dump) &&
                   hex64(b)) {
            strcpy(m->dump, a);
            strcpy(m->dump_sha256, b);
            dump = true;
        } else if (!strcmp(key, "source-order") && fields == 2 &&
                   (!strcmp(a, "z64") || !strcmp(a, "v64") || !strcmp(a, "n64"))) {
            strcpy(m->source_order, a);
        } else if (!strcmp(key, "extracted")) {
            const char *rest = buf + strlen("extracted");
            while (*rest == ' ')
                rest++;
            size_t n = strlen(rest);
            if (n >= sizeof m->extracted)
                return -1;
            memcpy(m->extracted, rest, n + 1);
        } else if (!strcmp(key, "file") && fields == 4) {
            char *tail;
            unsigned long long size = strtoull(b, &tail, 10);
            if (m->file_count >= INST_MAX_FILES || !inst_safe_path(a) || *tail ||
                !isdigit((unsigned char)b[0]) || !hex64(c))
                return -1;
            for (size_t i = 0; i < m->file_count; i++)
                if (!strcmp(m->files[i].path, a))
                    return -1;
            InstFile *f = &m->files[m->file_count++];
            strcpy(f->path, a);
            f->size = size;
            strcpy(f->sha256, c);
        } else {
            return -1;
        }
    }
    return !first && game && dump ? 0 : -1;
}

size_t inst_manifest_format(const InstManifest *m, char *out, size_t capacity) {
    size_t len = 0;
    int n = snprintf(out, capacity, "monkeywars-assets %d\ngame %s\ndump %s %s\n", m->format,
                     m->game, m->dump, m->dump_sha256);
    if (n < 0 || (size_t)n >= capacity)
        return 0;
    len = (size_t)n;
    if (m->source_order[0]) {
        n = snprintf(out + len, capacity - len, "source-order %s\n", m->source_order);
        if (n < 0 || (size_t)n >= capacity - len)
            return 0;
        len += (size_t)n;
    }
    if (m->extracted[0]) {
        n = snprintf(out + len, capacity - len, "extracted %s\n", m->extracted);
        if (n < 0 || (size_t)n >= capacity - len)
            return 0;
        len += (size_t)n;
    }
    for (size_t i = 0; i < m->file_count; i++) {
        n = snprintf(out + len, capacity - len, "file %s %llu %s\n", m->files[i].path,
                     (unsigned long long)m->files[i].size, m->files[i].sha256);
        if (n < 0 || (size_t)n >= capacity - len)
            return 0;
        len += (size_t)n;
    }
    return len;
}
