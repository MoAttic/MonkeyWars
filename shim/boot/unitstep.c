// SPDX-License-Identifier: GPL-3.0-or-later
#define _GNU_SOURCE
#include "../../code/qcommon/com_sha256.h"
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct {
    char **v;
    size_t n, cap;
} Words;
typedef struct {
    char *base, *root, *compiler, *cache, *dep, *target;
    Words maps, outs, drops;
    char **steps;
} Unit;

static void fatal(const char *what) {
    perror(what);
    exit(1);
}
static void add(Words *w, const char *s) {
    if (w->n + 1 >= w->cap) {
        w->cap = w->cap ? 2 * w->cap : 16;
        w->v = reallocarray(w->v, w->cap, sizeof(char *));
        if (!w->v)
            fatal("words");
    }
    if (!(w->v[w->n++] = strdup(s)))
        fatal("strdup");
    w->v[w->n] = NULL;
}
static void clear(Words *w) {
    for (size_t i = 0; i < w->n; i++)
        free(w->v[i]);
    free(w->v);
    *w = (Words){0};
}
static bool ends(const char *s, const char *suffix) {
    size_t a = strlen(s), b = strlen(suffix);
    return a >= b && !strcmp(s + a - b, suffix);
}
static bool parents(const char *path) {
    char *dir = strdup(path);
    bool ok = true;
    for (char *p = dir + 1; *p; p++)
        if (*p == '/') {
            *p = 0;
            if (mkdir(dir, 0777) && errno != EEXIST)
                ok = false;
            *p = '/';
        }
    free(dir);
    return ok;
}
static bool write_file(const char *path, const void *data, size_t size) {
    if (!parents(path))
        return false;
    FILE *f = fopen(path, "wb");
    if (!f)
        return false;
    bool ok = fwrite(data, 1, size, f) == size;
    return fclose(f) == 0 && ok;
}
static char *read_file(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    struct stat st;
    char *buf = NULL;
    if (!fstat(fileno(f), &st) && S_ISREG(st.st_mode)) {
        *size = st.st_size;
        buf = malloc(*size + 1);
        if (buf && fread(buf, 1, *size, f) == *size)
            buf[*size] = 0;
        else {
            free(buf);
            buf = NULL;
        }
    }
    fclose(f);
    return buf;
}

// Share compiler and header hashes across the group, including aliases of the same file.
typedef struct Memo {
    struct Memo *next;
    struct stat st;
    char hash[65];
} Memo;
static Memo *memo[1024];
static const char *digest(const char *path) {
    struct stat st;
    if (stat(path, &st))
        return NULL;
    Memo **slot = &memo[st.st_ino % 1024];
    for (Memo *m = *slot; m; m = m->next) {
        struct stat *prev = &m->st;
        if (prev->st_dev == st.st_dev && prev->st_ino == st.st_ino && prev->st_size == st.st_size &&
            prev->st_ctim.tv_sec == st.st_ctim.tv_sec &&
            prev->st_ctim.tv_nsec == st.st_ctim.tv_nsec)
            return m->hash;
    }
    size_t n;
    char *data = read_file(path, &n);
    if (!data)
        return NULL;
    Memo *m = calloc(1, sizeof(*m));
    if (!m)
        fatal("digest");
    m->next = *slot;
    *slot = m;
    m->st = st;
    Com_SHA256(data, n, m->hash);
    free(data);
    return m->hash;
}

static char *replace(char *word, const char *from, const char *to) {
    char *result = NULL, *match;
    size_t len;
    FILE *stream = open_memstream(&result, &len);
    if (!stream)
        fatal("map");
    char *pos = word;
    while ((match = strstr(pos, from))) {
        fwrite(pos, 1, match - pos, stream);
        fputs(to, stream);
        pos = match + strlen(from);
    }
    fputs(pos, stream);
    if (fclose(stream))
        fatal("map");
    free(word);
    return result;
}
static char *normalized(Unit *u, const char *word, bool key) {
    char *s = strdup(word);
    if (key && u->root)
        s = replace(s, u->root, "@B");
    for (size_t i = 0; i < u->maps.n; i += 2)
        s = replace(s, u->maps.v[i], u->maps.v[i + 1]);
    return s;
}
static char *local_path(Unit *u, const char *path) {
    for (size_t i = 0; i < u->maps.n; i += 2) {
        size_t n = strlen(u->maps.v[i + 1]);
        if (!strncmp(path, u->maps.v[i + 1], n) && (!path[n] || path[n] == '/')) {
            char *out;
            if (asprintf(&out, "%s%s", u->maps.v[i], path + n) < 0)
                fatal("path");
            return out;
        }
    }
    return strdup(path);
}
static char *manifest(Unit *u) {
    if (!u->cache || !u->outs.n || !u->dep)
        return NULL;
    char *buf = NULL, *path = NULL, hash[65];
    size_t size;
    FILE *f = open_memstream(&buf, &size);
    if (!f)
        fatal("key");
    bool valid = true;
    if (u->compiler) {
        char *tool = realpath(u->compiler, NULL);
        const char *id = tool ? digest(tool) : NULL;
        if (!id)
            valid = false;
        else
            fprintf(f, "%s%c%s%c", tool, 0, id, 0);
        free(tool);
    }
    fprintf(f, "%zu%c", u->outs.n, 0);
    for (size_t i = 0; i < u->outs.n; i++) {
        char *word = normalized(u, u->outs.v[i], true);
        fprintf(f, "%s%c", word, 0);
        free(word);
    }
    for (char **p = u->steps; *p; p++) {
        char *word = normalized(u, *p, true);
        fprintf(f, "%s%c", word, 0);
        free(word);
        if (ends(*p, ".sh") || ends(*p, "/prepare") ||
            ((p == u->steps || !strcmp(p[-1], "---")) && strchr(*p, '/'))) {
            const char *id = digest(*p);
            if (!id)
                valid = false;
            else
                fprintf(f, "%s%c", id, 0);
        }
    }
    if (fclose(f))
        fatal("key");
    if (valid) {
        Com_SHA256(buf, size, hash);
        if (asprintf(&path, "%s/native/%.2s/%s.unit", u->cache, hash, hash) < 0)
            fatal("cache");
    }
    free(buf);
    return path;
}
static bool depfile(const char *path, const char *target, Words *deps) {
    FILE *f = fopen(path, "w");
    if (!f)
        return false;
    fprintf(f, "%s:", target);
    for (size_t i = 0; i < deps->n; i++)
        fprintf(f, " %s", deps->v[i]);
    fputc('\n', f);
    bool ok = !ferror(f);
    return !fclose(f) && ok;
}
static bool collect(Unit *u, Words *deps) {
    if (!u->dep)
        return true;
    size_t size;
    char *text = read_file(u->dep, &size);
    if (!text)
        return errno == ENOENT;
    char *p = strchr(text, ':');
    if (!p) {
        free(text);
        return false;
    }
    for (char *s = p; (s = strstr(s, "\\\n")); s += 2)
        *s = ' ';
    for (char *s = strtok(p + 1, " \t\r\n"); s; s = strtok(NULL, " \t\r\n"))
        add(deps, s);
    free(text);
    return !u->target || depfile(u->dep, u->target, deps);
}

// Bound cache space. Sample by key so concurrent groups rarely walk the same directory.
typedef struct {
    char *path;
    time_t time;
    off_t size;
} Entry;
static int oldest(const void *a, const void *b) {
    const Entry *x = a, *y = b;
    return (x->time > y->time) - (x->time < y->time);
}
static void trim(const char *cache) {
    const off_t limit = 2LL << 30;
    glob_t paths = {0};
    char *pattern;
    if (asprintf(&pattern, "%s/native/*/*.unit", cache) < 0)
        return;
    glob(pattern, GLOB_NOSORT, NULL, &paths);
    free(pattern);
    Entry *list = calloc(paths.gl_pathc, sizeof(*list));
    if (list) {
        size_t count = 0;
        off_t total = 0;
        for (size_t i = 0; i < paths.gl_pathc; i++) {
            struct stat st;
            if (!stat(paths.gl_pathv[i], &st)) {
                list[count++] = (Entry){paths.gl_pathv[i], st.st_mtime, st.st_size};
                total += st.st_size;
            }
        }
        if (total > limit) {
            qsort(list, count, sizeof(*list), oldest);
            for (size_t i = 0; i < count && total > limit * 4 / 5; i++)
                if (!unlink(list[i].path))
                    total -= list[i].size;
        }
        free(list);
    }
    globfree(&paths);
}

// Local binary cache. Dependency names and hashes are followed by length-prefixed outputs.
// A missing optional output has length UINT64_MAX. Verify the entire record before restoring.
static void store(Unit *u, const char *path, Words *deps) {
    if (!path || !deps->n)
        return;
    char *buf = NULL;
    size_t size;
    FILE *out = open_memstream(&buf, &size);
    if (!out)
        return;
    bool ok = true;
    for (size_t i = 0; i < deps->n; i++) {
        const char *id = digest(deps->v[i]);
        if (!id) {
            ok = false;
            break;
        }
        char *name = normalized(u, deps->v[i], false);
        fprintf(out, "%s%c%s%c", name, 0, id, 0);
        free(name);
    }
    fputc(0, out);
    for (size_t i = 0; ok && i < u->outs.n; i++) {
        char *name = u->outs.v[i];
        size_t n;
        char *data = read_file(name, &n);
        if ((!data && errno != ENOENT) || (data && (ends(name, ".failed") || ends(name, ".err"))))
            ok = false;
        uint64_t length = data ? n : UINT64_MAX;
        fwrite(&length, sizeof(length), 1, out);
        if (data)
            fwrite(data, 1, n, out);
        free(data);
    }
    if (ferror(out))
        ok = false;
    if (!fclose(out) && ok && parents(path)) {
        char hash[65], *tmp;
        Com_SHA256(buf, size, hash);
        if (asprintf(&tmp, "%s.XXXXXX", path) >= 0) {
            int fd = mkstemp(tmp);
            if (fd >= 0) {
                FILE *f = fdopen(fd, "wb");
                if (f) {
                    bool written = fwrite(hash, 1, 64, f) == 64 && fwrite(buf, 1, size, f) == size;
                    if (!fclose(f) && written && !rename(tmp, path)) {
                        if (!strncmp(strrchr(path, '/') + 1, "00", 2))
                            trim(u->cache);
                    }
                } else
                    close(fd);
                unlink(tmp);
            }
            free(tmp);
        }
    }
    free(buf);
}

typedef struct {
    char *data;
    size_t size;
    char *owned;
} Output;
// GCC 12+ notes carry the absolute compile directory after the four header words. Clang notes carry none (the source
// path stays as given), so they are valid as they are and come back byte for byte. Anything else is damaged.
static bool relocate(Output *o) {
    if (o->size < 20 || memcmp(o->data, "oncg", 4))
        return false;
    uint32_t len;
    memcpy(&len, o->data + 16, 4);
    if (len < 2 || len > o->size - 20 || o->data[20] != '/' || o->data[19 + len])
        return o->size >= 32;
    char *cwd = getcwd(NULL, 0);
    if (!cwd)
        return false;
    uint32_t n = strlen(cwd) + 1;
    char *buf = malloc(o->size - len + n);
    if (!buf)
        fatal("gcno");
    memcpy(buf, o->data, 16);
    memcpy(buf + 16, &n, 4);
    memcpy(buf + 20, cwd, n);
    memcpy(buf + 20 + n, o->data + 20 + len, o->size - 20 - len);
    free(cwd);
    o->size = o->size - len + n;
    o->owned = o->data = buf;
    return true;
}
static bool decode(Unit *u, Words *deps, Output *outputs, char *buf, size_t size) {
    if (size < 65)
        return false;
    char hash[65];
    Com_SHA256(buf + 64, size - 64, hash);
    if (memcmp(buf, hash, 64))
        return false;
    char *p = buf + 64, *end = buf + size;
    while (p < end && *p) {
        char *nul = memchr(p, 0, end - p);
        if (!nul || end - nul < 66 || nul[65])
            return false;
        char *name = local_path(u, p);
        const char *id = digest(name);
        add(deps, name);
        free(name);
        if (!id || memcmp(id, nul + 1, 64))
            return false;
        p = nul + 66;
    }
    if (!deps->n || p == end)
        return false;
    p++;
    for (size_t i = 0; i < u->outs.n; i++) {
        uint64_t len;
        if ((size_t)(end - p) < sizeof(len))
            return false;
        memcpy(&len, p, sizeof(len));
        p += sizeof(len);
        if (len == UINT64_MAX)
            continue;
        char *name = u->outs.v[i];
        if (len > (size_t)(end - p) || ends(name, ".failed") || ends(name, ".err"))
            return false;
        outputs[i] = (Output){p, len, NULL};
        if (ends(name, ".gcno") && !relocate(&outputs[i]))
            return false;
        p += len;
    }
    return p == end;
}
static bool remove_if_present(const char *name) {
    return !unlink(name) || errno == ENOENT;
}
static bool restore(Unit *u, const char *path, Words *deps) {
    if (!path)
        return false;
    size_t size;
    char *buf = read_file(path, &size);
    if (!buf)
        return false;
    Output *outputs = calloc(u->outs.n, sizeof(Output));
    if (!outputs)
        fatal("outputs");
    bool ok = decode(u, deps, outputs, buf, size);
    for (size_t i = 0; i < u->outs.n; i++) {
        Output *o = &outputs[i];
        if (ok)
            ok = o->data ? write_file(u->outs.v[i], o->data, o->size)
                         : remove_if_present(u->outs.v[i]);
        free(o->owned);
    }
    free(outputs);
    free(buf);
    for (size_t i = 0; ok && i < u->drops.n; i++)
        ok = remove_if_present(u->drops.v[i]);
    if (ok)
        ok = depfile(u->dep, u->target ? u->target : u->outs.v[0], deps);
    if (ok)
        utimensat(AT_FDCWD, path, NULL, 0);
    else
        clear(deps);
    return ok;
}

static bool parse(Unit *u, char **args) {
    while (*args && strcmp(*args, "--")) {
        char *flag = *args++, *value = *args++;
        if (!value || !*value)
            return false;
        if (!strcmp(flag, "--base"))
            u->base = value;
        else if (!strcmp(flag, "--root"))
            u->root = value;
        else if (!strcmp(flag, "--compiler"))
            u->compiler = value;
        else if (!strcmp(flag, "--objcache"))
            u->cache = value;
        else if (!strcmp(flag, "--depfile"))
            u->dep = value;
        else if (!strcmp(flag, "--dep-target"))
            u->target = value;
        else if (!strcmp(flag, "--map")) {
            char *sep = strchr(value, '=');
            if (!sep || sep == value || !sep[1])
                return false;
            *sep = 0;
            add(&u->maps, value);
            add(&u->maps, sep + 1);
        } else if (!strcmp(flag, "--out"))
            add(&u->outs, value);
        else if (!strcmp(flag, "--drop"))
            add(&u->drops, value);
        else if (strcmp(flag, "--source"))
            return false;
    }
    if (!u->base || !*args || !args[1])
        return false;
    u->steps = args + 1;
    for (char **p = u->steps; *p; p++)
        if (!strcmp(*p, "---") && (p == u->steps || !p[1] || !strcmp(p[1], "---")))
            return false;
    return true;
}

static int execute(char **cmd) {
    pid_t child = fork();
    if (child < 0) {
        perror("fork");
        return 1;
    }
    if (!child) {
        if (dup2(STDERR_FILENO, STDOUT_FILENO) < 0)
            _exit(1);
        execvp(*cmd, cmd);
        perror(*cmd);
        _exit(127);
    }
    int status;
    while (waitpid(child, &status, 0) < 0)
        if (errno != EINTR) {
            perror("waitpid");
            return 1;
        }
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}
static int run(Unit *u, Words *deps) {
    char *path = manifest(u);
    bool hit = restore(u, path, deps);
    int code = 0;
    char *marker;
    if (asprintf(&marker, "%s.failed", u->base) < 0)
        fatal("marker");
    struct stat previous;
    bool stale = !stat(marker, &previous);
    if (!hit) {
        for (char **p = u->steps; *p;) {
            char **start = p;
            while (*p && strcmp(*p, "---"))
                p++;
            char *separator = *p;
            *p = NULL;
            code = execute(start);
            *p = separator;
            if (separator)
                p++;
            if (code)
                break;
        }
        if (!code && !collect(u, deps)) {
            fprintf(stderr, "unitstep: invalid depfile %s\n", u->dep);
            code = 1;
        }
    }
    if (!code) {
        struct stat now;
        if (!stat(marker, &now) && (!stale || previous.st_ino != now.st_ino ||
                                    previous.st_ctim.tv_sec != now.st_ctim.tv_sec ||
                                    previous.st_ctim.tv_nsec != now.st_ctim.tv_nsec)) {
            fprintf(stderr, "unitstep: step wrote a failure marker %s\n", marker);
            code = 1;
        } else if (!remove_if_present(marker)) {
            perror(marker);
            code = 1;
        }
        if (!hit && !code)
            store(u, path, deps);
    }
    free(marker);
    free(path);
    return code;
}

static int unit(char **args, Words *all) {
    Unit u = {0};
    Words deps = {0};
    int code = 1;
    if (!parse(&u, args))
        fprintf(stderr, "unitstep: invalid unit arguments\n");
    else
        code = run(&u, &deps);
    if (!code && all)
        for (size_t i = 0; i < deps.n; i++) {
            size_t j = 0;
            for (; j < all->n; j++)
                if (!strcmp(all->v[j], deps.v[i]))
                    break;
            if (j == all->n)
                add(all, deps.v[i]);
        }
    clear(&u.maps);
    clear(&u.outs);
    clear(&u.drops);
    clear(&deps);
    return code;
}

static int group(char **args) {
    char *dep = NULL, *target = NULL;
    while (*args && strcmp(*args, "@unit")) {
        if (!args[1])
            return 1;
        if (!strcmp(*args, "--group-depfile"))
            dep = args[1];
        else if (!strcmp(*args, "--group-target"))
            target = args[1];
        else
            return 1;
        args += 2;
    }
    if (!*args || (!dep != !target))
        return 1;
    Words all = {0};
    int code = 0;
    do {
        char **block = ++args;
        while (*args && strcmp(*args, "@unit"))
            args++;
        char *next = *args;
        *args = NULL;
        int rc = unit(block, dep ? &all : NULL);
        if (!code)
            code = rc;
        *args = next;
        if (!next)
            break;
    } while (true);
    if (!code && dep && !depfile(dep, target, &all)) {
        perror(dep);
        code = 1;
    }
    clear(&all);
    return code;
}
int main(int argc, char **argv) {
    if (argc < 2)
        return 1;
    if (argv[1][0] != '@' && strncmp(argv[1], "--group", 7))
        return unit(argv + 1, NULL);
    Words words = {0};
    for (int i = 1; i < argc; i++) {
        if (i == argc - 1 && argv[i][0] == '@' && strcmp(argv[i], "@unit")) {
            FILE *file = fopen(argv[i] + 1, "r");
            if (!file)
                fatal(argv[i] + 1);
            char *line = NULL;
            size_t cap = 0;
            while (getline(&line, &cap, file) >= 0) {
                line[strcspn(line, "\r\n")] = 0;
                add(&words, line);
            }
            if (ferror(file))
                fatal(argv[i] + 1);
            free(line);
            fclose(file);
        } else
            add(&words, argv[i]);
    }
    int rc = words.n ? group(words.v) : 1;
    if (rc == 1)
        fprintf(stderr, "unitstep: group failed\n");
    clear(&words);
    return rc;
}
