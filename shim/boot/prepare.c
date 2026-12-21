/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Preprocess one original unit. Scan declarations after the compiler has selected active branches. */
#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct Name {
    struct Name *next;
    char text[];
} Name;

typedef struct {
    char *from;
    const char *to;
} Map;

static void fail(const char *message) {
    fprintf(stderr, "decomp-prepare: %s\n", message);
    exit(1);
}

static void *allocate(size_t size) {
    void *p = calloc(1, size);
    if (!p) fail("out of memory");
    return p;
}

static void directory(char *path) {
    for (char *p = path + 1; *p; ++p) {
        if (*p != '/') continue;
        *p = 0;
        if (mkdir(path, 0775) && errno != EEXIST) {
            perror(path);
            exit(1);
        }
        *p = '/';
    }
}

static FILE *create(const char *path) {
    FILE *file = fopen(path, "wb");
    if (!file) {
        perror(path);
        exit(1);
    }
    return file;
}

static void finish(FILE *file) {
    if (ferror(file) || fclose(file)) fail("output write failed");
}

static bool compile(char **cmd) {
    pid_t child = fork();
    if (child < 0) fail("cannot start compiler");
    if (!child) {
        execvp(cmd[0], cmd);
        perror(cmd[0]);
        _exit(127);
    }
    int status;
    if (waitpid(child, &status, 0) != child) fail("compiler wait failed");
    return WIFEXITED(status) && !WEXITSTATUS(status);
}

static void insert(Name **list, const char *name) {
    while (*list && strcmp((*list)->text, name) < 0) list = &(*list)->next;
    if (*list && !strcmp((*list)->text, name)) return;
    Name *item = allocate(sizeof *item + strlen(name) + 1);
    strcpy(item->text, name);
    item->next = *list;
    *list = item;
}

static bool ident(int ch) {
    return isalnum((unsigned char)ch) || ch == '_';
}

static char *skip(char *p) {
    while (isspace((unsigned char)*p)) ++p;
    return p;
}

static bool token(char **cursor, const char *word) {
    char *p = skip(*cursor);
    size_t n = strlen(word);
    if (strncmp(p, word, n) || (ident(*word) && ident(p[n]))) return false;
    *cursor = p + n;
    return true;
}

static void scan(char *text, Name **missing, Name **data) {
    for (char *p = text; *p;) {
        if (*p == '"' || *p == '\'') {
            char quote = *p++;
            while (*p && *p != quote) {
                if (*p == '\\' && p[1]) ++p;
                ++p;
            }
            if (*p) ++p;
            continue;
        }
        if (!ident(*p)) {
            ++p;
            continue;
        }
        char *cursor = p;
        while (ident(*p)) ++p;
        if (!token(&cursor, "extern")) continue;
        bool function = token(&cursor, "void");
        if (!function && !token(&cursor, "char")) continue;
        const char *prefix = function ? "native_missing_marker_" : "native_data_marker_";
        char *name = skip(cursor);
        if (strncmp(name, prefix, strlen(prefix))) continue;
        name += strlen(prefix);
        if (*name != '_' && !isalpha((unsigned char)*name)) continue;
        cursor = name;
        while (ident(*cursor)) ++cursor;
        char *end = cursor;
        if (function && !(token(&cursor, "(") && token(&cursor, "void") && token(&cursor, ")"))) continue;
        if (!token(&cursor, ";")) continue;
        char saved = *end;
        *end = 0;
        insert(function ? missing : data, name);
        *end = saved;
        p = cursor;
    }
}

static void emit_path(FILE *out, const char *path, const Map *maps, size_t count) {
    while (*path) {
        size_t i = 0;
        while (i < count && strncmp(path, maps[i].from, strlen(maps[i].from))) ++i;
        if (i == count) fputc(*path++, out);
        else {
            fputs(maps[i].to, out);
            path += strlen(maps[i].from);
        }
    }
}

static void emit_text(FILE *out, char *text, const Map *maps, size_t count) {
    for (char *p = text; *p;) {
        char *next = strchr(p, '\n');
        if (next) *next = 0;
        if (p[0] == '#' && p[1] == ' ' && isdigit((unsigned char)p[2])) {
            char *start = strchr(p, '"');
            char *end = start ? strchr(start + 1, '"') : NULL;
            if (end) {
                fwrite(p, 1, start + 1 - p, out);
                *end = 0;
                emit_path(out, start + 1, maps, count);
                *end = '"';
                p = end;
            }
        }
        fputs(p, out);
        if (!next) break;
        fputc('\n', out);
        p = next + 1;
    }
}

static void names(FILE *out, Name *list) {
    fputc('[', out);
    for (; list; list = list->next) fprintf(out, "\"%s\"%s", list->text, list->next ? "," : "");
    fputc(']', out);
}

static void generate(char *text, char **paths, Map *maps, size_t count, bool nonmatching) {
    Name *missing = NULL, *data = NULL;
    scan(text, &missing, &data);
    FILE *out = create(paths[2]);
    emit_text(out, text, maps, count);
    finish(out);
    out = create(paths[3]);
    fputs("extern long long n64c_boot_missing(const char *);\n", out);
    for (Name *n = missing; n; n = n->next)
        fprintf(out, "long long %s(void) { return n64c_boot_missing(\"%s\"); }\n", n->text, n->text);
    finish(out);
    out = create(paths[4]);
    fputs("{\"missing\":", out);
    names(out, missing);
    fputs(",\"data\":", out);
    names(out, data);
    fprintf(out, ",\"mode\":\"%s\",\"non_matching_errors\":[],\"source\":\"",
            nonmatching ? "NON_MATCHING" : "matched");
    for (const unsigned char *p = (const unsigned char *)paths[1]; *p; ++p) {
        if (*p < 32) fprintf(out, "\\u%04x", *p);
        else {
            if (*p == '"' || *p == '\\') fputc('\\', out);
            fputc(*p, out);
        }
    }
    fputs("\"}\n", out);
    finish(out);
}

int main(int argc, char **argv) {
    const char *keys[] = {"--compiler", "--source", "--output", "--stubs", "--inventory", "--depfile"};
    char *paths[6] = {0};
    Map *maps = allocate(sizeof *maps * argc);
    char **cmd = allocate(sizeof *cmd * (argc + 16));
    size_t count = 0, n = 1;
    int i = 1;
    for (; i < argc && strcmp(argv[i], "--"); i += 2) {
        if (i + 1 >= argc || !*argv[i + 1]) fail("missing argument");
        char *arg = argv[i + 1];
        if (!strcmp(argv[i], "--map")) {
            size_t len = strlen(arg) + sizeof "-fmacro-prefix-map=";
            cmd[n] = allocate(len);
            snprintf(cmd[n++], len, "-fmacro-prefix-map=%s", arg);
            char *eq = strchr(arg, '=');
            if (!eq || eq == arg) fail("expected --map OLD=NEW");
            *eq = 0;
            maps[count++] = (Map){arg, eq + 1};
        } else {
            int j = 0;
            while (j < 6 && strcmp(argv[i], keys[j])) ++j;
            if (j == 6 || paths[j]) fail("unexpected argument");
            paths[j] = arg;
        }
    }
    for (int j = 0; j < 6; ++j) if (!paths[j]) fail(keys[j]);
    cmd[0] = paths[0];
    bool nonmatching = false;
    for (++i; i < argc; ++i) {
        if (!strcmp(argv[i], "-DNON_MATCHING")) nonmatching = true;
        cmd[n++] = argv[i];
    }
    directory(paths[2]);
    cmd[n++] = "-x";
    cmd[n++] = "c";
    cmd[n++] = "-MD";
    cmd[n++] = "-MF";
    cmd[n++] = paths[5];
    cmd[n++] = "-MT";
    cmd[n++] = paths[2];
    cmd[n++] = paths[1];
    cmd[n] = "-fsyntax-only";
    if (nonmatching && !compile(cmd)) {
        char *base = strrchr(paths[1], '/');
        fprintf(stderr, "decomp-prepare: unit %s (%s): NON_MATCHING compile failed\n",
                base ? base + 1 : paths[1], paths[1]);
        return 1;
    }
    size_t len = strlen(paths[2]) + sizeof ".tmp";
    char *temporary = allocate(len);
    snprintf(temporary, len, "%s.tmp", paths[2]);
    cmd[n++] = "-E";
    cmd[n++] = "-o";
    cmd[n] = temporary;
    if (!compile(cmd)) {
        remove(temporary);
        fail("preprocessing failed");
    }
    FILE *in = fopen(temporary, "rb");
    if (!in || fseek(in, 0, SEEK_END)) fail("cannot read compiler output");
    long size = ftell(in);
    if (size < 0) fail("cannot measure compiler output");
    rewind(in);
    char *text = allocate((size_t)size + 1);
    if (fread(text, 1, (size_t)size, in) != (size_t)size) fail("short compiler output");
    fclose(in);
    remove(temporary);
    generate(text, paths, maps, count, nonmatching);
    return 0;
}
