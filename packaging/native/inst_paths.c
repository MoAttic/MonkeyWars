/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The user tree (DESIGN 2): --user-dir, else the folder Shimmy's install mode resolves (inst_shimmy_user_dir). */
#define _XOPEN_SOURCE 700
#include "packaging/native/inst.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static bool is_sep(char c) {
    return c == '/' || c == '\\';
}

static void trim_trailing_seps(char *out) {
    size_t w = strlen(out);
    while (w > 1 && is_sep(out[w - 1])) {
        if (w == 3 && out[1] == ':')
            break; /* preserve Windows drive root C:\ or C:/ */
        w--;
    }
    out[w] = '\0';
}

/* Writes a, or a and b with one separator between them. Returns what snprintf does. */
static int join_dir(char *out, size_t capacity, const char *a, const char *b) {
    if (!b)
        return snprintf(out, capacity, "%s", a);
    size_t alen = strlen(a);
    while (alen > 1 && is_sep(a[alen - 1])) {
        if (alen == 3 && a[1] == ':')
            break;
        alen--;
    }
    const bool has_sep = alen > 0 && is_sep(a[alen - 1]);
    return has_sep ? snprintf(out, capacity, "%.*s%s", (int)alen, a, b)
                   : snprintf(out, capacity, "%.*s/%s", (int)alen, a, b);
}

static int copy_dir(char *out, size_t capacity, const char *a, const char *b) {
    const int n = join_dir(out, capacity, a, b);
    if (n < 0 || (size_t)n >= capacity)
        return -1;
    /* one form for every caller: no trailing separator, no doubled one */
    size_t len = (size_t)n, w = 0;
    for (size_t r = 0; r < len; r++) {
        if (out[r] == '/' && w && out[w - 1] == '/')
            continue;
        if (out[r] == '\\' && w > 1 && out[w - 1] == '\\')
            continue; /* keep leading UNC \\ prefix */
        out[w++] = out[r];
    }
    out[w] = '\0';
    trim_trailing_seps(out);
    return 0;
}

int inst_user_dir(char *out, size_t capacity, const char *option, const char *resolved) {
    if (option && *option) {
        if (copy_dir(out, capacity, option, NULL))
            return -1;
        /* Rescue shortcuts whose trailing backslash escaped the closing quote under Win32. */
        size_t w = strlen(out);
        if (w > 1 && out[0] != '"' && out[w - 1] == '"') {
            while (w > 0 && out[w - 1] == '"')
                out[--w] = '\0';
            trim_trailing_seps(out);
            if (!out[0])
                return -1;
        }
        return 0;
    }
    if (resolved && *resolved)
        return copy_dir(out, capacity, resolved, NULL);
    return -1;
}

static int make_dirs(const char *path) {
    char buf[INST_PATH];
    if (!*path) {
        errno = ENOENT; /* the walk below starts at the second byte */
        return -1;
    }
    if (copy_dir(buf, sizeof buf, path, NULL)) {
        errno = ENAMETOOLONG;
        return -1;
    }
    for (char *p = buf + 1;; p++) {
        if (*p == '/' || *p == '\\' || !*p) {
            if (p == buf + 2 && buf[1] == ':') {
                if (!*p)
                    break;
                continue;
            }
            char saved = *p;
            *p = 0;
            if (mkdir(buf, 0755) && errno != EEXIST)
                return -1;
            *p = saved;
            if (!saved)
                break;
        }
    }
    struct stat st;
    if (stat(buf, &st) || !S_ISDIR(st.st_mode)) {
        errno = ENOTDIR;
        return -1;
    }
    return 0;
}

/* The wizard creates only the asset root beside the executable. */
int inst_program_base(char *out, size_t capacity, const char *program, bool prepare) {
    if (!program || !*program || copy_dir(out, capacity, program, "base")) {
        errno = ENAMETOOLONG;
        return -1;
    }
    return prepare ? make_dirs(out) : 0;
}

int inst_user_prepare(const char *user) {
    static const char *const children[] = {
        "roms", "games", "overrides", "mods", "packs", "downloads", "config", "saves", "cache", "logs", "crashes",
    };
    if (make_dirs(user))
        return -1;
    for (size_t i = 0; i < sizeof children / sizeof children[0]; i++) {
        char path[INST_PATH];
        if (copy_dir(path, sizeof path, user, children[i]) || make_dirs(path))
            return -1;
    }
    return 0;
}

int inst_user_prepare_game(const char *user, const char *game_id) {
    if (inst_user_prepare(user))
        return -1;
    if (!game_id || !*game_id)
        return 0;
    static const char *const scoped[] = {"games", "overrides", "saves"};
    for (size_t i = 0; i < sizeof scoped / sizeof scoped[0]; i++) {
        char parent[INST_PATH], path[INST_PATH];
        if (copy_dir(parent, sizeof parent, user, scoped[i]) ||
            copy_dir(path, sizeof path, parent, game_id) || make_dirs(path))
            return -1;
    }
    return 0;
}

void inst_log_rotate(const char *logs, const char *name, int count) {
    char from[INST_PATH], to[INST_PATH];
    for (int i = count; i >= 1; i--) {
        int a = i == 1 ? snprintf(from, sizeof from, "%s/%s.log", logs, name)
                       : snprintf(from, sizeof from, "%s/%s.%d.log", logs, name, i - 1);
        int b = snprintf(to, sizeof to, "%s/%s.%d.log", logs, name, i);
        const bool from_cut = a < 0 || (size_t)a >= sizeof from;
        const bool to_cut = b < 0 || (size_t)b >= sizeof to;
        if (from_cut || to_cut)
            return;
        if (rename(from, to)) /* the oldest is replaced, a missing one is skipped */
            continue;
    }
}
