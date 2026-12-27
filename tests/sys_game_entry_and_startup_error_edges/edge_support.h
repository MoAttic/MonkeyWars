/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Shared by the startup edge tests: a private scratch tree, in process runs on poisoned memory with
 * their output captured, an open descriptor count and a digest of what a run left behind. */
#ifndef EDGE_SUPPORT_H
#define EDGE_SUPPORT_H

#include <dirent.h>
#include <fcntl.h>
#include <ftw.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <SDL3/SDL.h>

#include "../test_text.h"
#include "test_check.h"

enum { EDGE_PATH = 512, EDGE_OUTPUT = 32768 };

static char edge_root[EDGE_PATH];

/* A link time stub of --wrap=symbol, and the symbol it stands in for. */
#define EDGE_STUB(type, symbol, ...)                                                               \
    type stub_##symbol(__VA_ARGS__) __asm__("__wrap_" #symbol);                                    \
    type stub_##symbol(__VA_ARGS__)
#define EDGE_REAL(type, symbol, ...) type real_##symbol(__VA_ARGS__) __asm__("__real_" #symbol)

static int edge_unlink(const char *path, const struct stat *info, int kind, struct FTW *walk) {
    (void)info;
    (void)kind;
    (void)walk;
    return remove(path);
}

static int edge_remove_tree(const char *path) {
    return nftw(path, edge_unlink, 16, (int)((unsigned)FTW_DEPTH | (unsigned)FTW_PHYS));
}

static void edge_cleanup(void) {
    if (edge_root[0])
        (void)edge_remove_tree(edge_root);
    edge_root[0] = '\0';
}

/* Makes the scratch tree and takes every display and launcher setting of the host out of the run.
 */
static inline void edge_begin(void) {
    const char *base = getenv("TMPDIR");
    Test_Text(edge_root, sizeof edge_root, "%s/mw-edges-XXXXXX", base && base[0] ? base : "/tmp");
    Test_Check(mkdtemp(edge_root) != nullptr, "scratch folder");
    Test_Check(!unsetenv("DISPLAY") && !unsetenv("WAYLAND_DISPLAY") &&
                   !unsetenv("RECOMPLAUNCHER_DATA") && !unsetenv("SDL_VIDEODRIVER") &&
                   !setenv("HOME", edge_root, 1) && !setenv("XDG_DATA_HOME", edge_root, 1) &&
                   !setenv("XDG_CONFIG_HOME", edge_root, 1),
               "environment");
}

static void edge_path(char *out, size_t capacity, const char *folder, const char *name) {
    Test_Check(snprintf(out, capacity, "%s/%s", folder, name) < (int)capacity, "path fits");
}

static void edge_mkdirs(const char *path) {
    char part[EDGE_PATH];
    Test_Check(snprintf(part, sizeof part, "%s", path) < (int)sizeof part, "path fits");
    for (char *p = part + 1; *p; ++p) {
        if (*p != '/')
            continue;
        *p = '\0';
        (void)mkdir(part, 0755);
        *p = '/';
    }
    (void)mkdir(part, 0755);
}

static inline void edge_write(const char *folder, const char *name, const char *text) {
    char path[EDGE_PATH];
    edge_mkdirs(folder);
    edge_path(path, sizeof path, folder, name);
    FILE *file = fopen(path, "wb");
    Test_Check(file && fputs(text, file) >= 0 && !fclose(file), name);
}

static inline bool edge_exists(const char *folder, const char *name) {
    char path[EDGE_PATH];
    struct stat info;
    edge_path(path, sizeof path, folder, name);
    return stat(path, &info) == 0;
}

static int edge_open_fds(void) {
    DIR *dir = opendir("/proc/self/fd");
    if (!dir)
        abort();
    int count = 0;
    for (const struct dirent *entry; (entry = readdir(dir)) != nullptr;)
        count += entry->d_name[0] != '.';
    (void)closedir(dir);
    return count;
}

/* Leaves a known byte on the stack and in freed heap blocks, so a read of unset memory differs
 * between patterns. */
[[gnu::noinline]] static void edge_poison_stack(int pattern) {
    volatile unsigned char block[192 * 1024];
    for (size_t i = 0; i < sizeof block; ++i)
        block[i] = (unsigned char)pattern;
}

static void edge_poison(int pattern) {
    edge_poison_stack(pattern);
    for (size_t size = 16; size <= 1048576u; size *= 2) {
        void *block = malloc(size);
        if (!block)
            abort();
        /* A volatile pointer keeps the fill before the free from being dropped as dead. */
        static void *(*const volatile fill)(void *, int, size_t) = memset;
        (void)fill(block, pattern, size);
        free(block);
    }
}

static int edge_saved_out = -1, edge_saved_err = -1;

/* A run that ends the process instead of returning shows what it said, and fails. */
static void edge_ended_early(void) {
    if (edge_saved_err < 0)
        return;
    char path[EDGE_PATH], block[4096];
    edge_path(path, sizeof path, edge_root, "output.txt");
    const int file = open(path, O_RDONLY);
    for (ssize_t got; file >= 0 && (got = read(file, block, sizeof block)) > 0;)
        if (write(edge_saved_err, block, (size_t)got) != got)
            break;
    _exit(121);
}

static char **edge_environment(void) {
    size_t count = 0;
    while (environ[count])
        ++count;
    char **kept = (char **)calloc(count + 1, sizeof *kept);
    if (!kept)
        abort();
    for (size_t i = 0; i < count; ++i)
        Test_Check((kept[i] = strdup(environ[i])) != nullptr, "environment");
    return kept;
}

static void edge_environment_restore(char **kept) {
    Test_Check(!clearenv(), "environment");
    for (size_t i = 0; kept[i]; ++i) {
        char *equals = strchr(kept[i], '=');
        if (equals) {
            *equals = '\0';
            Test_Check(!setenv(kept[i], equals + 1, 1), "environment");
        }
        free(kept[i]);
    }
    free((void *)kept);
}

/**
 * Runs a scenario in this process on poisoned memory, with stdout and stderr captured into output.
 * The environment is put back and SDL is shut down after it, and the run fails when a descriptor
 * stays open.
 *
 * @return The exit code of the scenario.
 */
static int edge_run(int (*scenario)(void *), void *context, int pattern, char *output,
                    size_t capacity) {
    static bool watched;
    if (!watched)
        Test_Check(!atexit(edge_ended_early), "exit watch");
    watched = true;
    char path[EDGE_PATH];
    edge_path(path, sizeof path, edge_root, "output.txt");
    Test_Flush(nullptr);
    const int out =
        open(path, (int)((unsigned)O_WRONLY | (unsigned)O_CREAT | (unsigned)O_TRUNC), 0644);
    Test_Check(out >= 0, "capture file");
    char **const environment = edge_environment();
    const int saved_out = dup(STDOUT_FILENO), saved_err = dup(STDERR_FILENO);
    if (saved_out < 0 || saved_err < 0)
        abort();
    edge_saved_out = saved_out;
    edge_saved_err = saved_err;
    if (dup2(out, STDOUT_FILENO) < 0 || dup2(out, STDERR_FILENO) < 0 || close(out))
        abort();
    edge_poison(pattern);
    const int before = edge_open_fds();
    const int code = scenario(context);
    /* Sys_Init leaves SDL's D-Bus connections open when SDL_Init fails: only SDL_Quit closes them. */
    SDL_Quit();
    const int after = edge_open_fds();
    Test_Flush(nullptr);
    if (dup2(saved_out, STDOUT_FILENO) < 0 || dup2(saved_err, STDERR_FILENO) < 0)
        abort();
    if (close(saved_out) || close(saved_err))
        abort();
    edge_saved_out = edge_saved_err = -1;
    edge_environment_restore(environment);
    FILE *file = fopen(path, "rb");
    Test_Check(file != nullptr, "captured output");
    const size_t got = fread(output, 1, capacity - 1, file);
    output[got] = '\0';
    Test_Close(file);
    if (after != before) {
        (void)fprintf(stderr, "descriptors: %d before, %d after\n%s", before, after, output);
        Test_Check(false, "the run leaves no descriptor open");
    }
    return code;
}

static inline uint64_t edge_hash(uint64_t hash, const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; ++i)
        hash = (hash ^ bytes[i]) * UINT64_C(0x100000001b3);
    return hash;
}

#endif
