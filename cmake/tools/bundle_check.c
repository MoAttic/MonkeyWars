/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Check the Linux program tree without loading any of its binaries. */
#define _POSIX_C_SOURCE 200809L
#include "host_run.h"

#include <dirent.h>
#include <errno.h>
#include <regex.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct Library {
    struct Library *next;
    char *name;
    int needed;
} Library;

static Library *libraries;
static regex_t system_lib;
static unsigned machine;
static int errors;
static jmp_buf stopped; /* a tree that cannot be read ends the run with 2 */

static void fatal(const char *path) {
    perror(path);
    longjmp(stopped, 2);
}

static void reject(const char *path, const char *reason) {
    (void)fprintf(stderr, "bundle_check: %s: %s\n", path, reason);
    ++errors;
}

static unsigned elf_kind(const char *path) {
    FILE *f = fopen(path, "rb");
    unsigned char h[20] = {0};
    if (!f) fatal(path);
    size_t n = fread(h, 1, sizeof h, f);
    if (fclose(f)) fatal(path);
    int elf = n == sizeof h && !memcmp(h, "\177ELF", 4);
    int classed = h[4] == 1 || h[4] == 2;
    if (!elf || !classed || h[5] != 1) {
        reject(path, "expected a little-endian ELF file");
        return 0;
    }
    return ((unsigned)h[4] << 16U) | ((unsigned)h[19] << 8U) | (unsigned)h[18];
}

static void inspect(const char *path, int executable);

static void need(const char *owner, const char *name) {
    if (strchr(name, '/') || !*name) {
        reject(owner, "invalid library name");
        return;
    }
    if (!regexec(&system_lib, name, 0, NULL, 0)) return;
    for (Library *lib = libraries; lib; lib = lib->next) {
        if (strcmp(name, lib->name) != 0) continue;
        if (!lib->needed) {
            lib->needed = 1;
            char path[512];
            snprintf(path, sizeof path, "lib/%s", name);
            if (elf_kind(path) != machine) reject(path, "ELF class or machine mismatch");
            else inspect(path, 0);
        }
        return;
    }
    (void)fprintf(stderr, "bundle_check: %s needs missing library %s\n", owner, name);
    ++errors;
}

/* Takes one line of readelf: a needed library, or a library search path, of which paths counts those of the executable. */
static void dynamic_entry(const char *path, int executable, char *line, int *paths) {
    char *tag = strchr(line, '(');
    if (!tag) return;
    int dependency = !strncmp(tag, "(NEEDED)", 8);
    if (!dependency && strncmp(tag, "(RPATH)", 7) != 0 && strncmp(tag, "(RUNPATH)", 9) != 0) return;
    char *start = strchr(tag, '['), *end = strrchr(tag, ']');
    if (!start || !end || end <= start) {
        reject(path, "malformed dynamic entry");
        return;
    }
    *end = 0;
    if (dependency) {
        need(path, start + 1);
    } else if (executable) {
        ++*paths;
        if (*paths > 1 || strcmp(start + 1, "$ORIGIN/lib") != 0) reject(path, "expected only $ORIGIN/lib");
    }
}

static void inspect(const char *path, int executable) {
    FILE *out = tmpfile();
    if (!out) fatal("tmpfile");
    char *args[] = {"readelf", "-dW", "--", (char *)path, NULL};
    if (!Host_Run(args, out, NULL)) reject(path, "readelf failed");
    if (fseek(out, 0, SEEK_SET)) fatal(path);
    char *line = NULL;
    size_t cap = 0;
    int paths = 0;
    while (getline(&line, &cap, out) >= 0) dynamic_entry(path, executable, line, &paths);
    /* getline also stops when memory is gone, which is not the end of the entries. */
    if (!feof(out) || ferror(out) || fclose(out)) fatal(path);
    if (executable && !paths) reject(path, "missing $ORIGIN/lib");
    free(line);
}

static void add_library(const char *name) {
    Library *lib = calloc(1, sizeof *lib);
    if (!lib) fatal("library");
    lib->name = strdup(name);
    if (!lib->name) fatal("library");
    lib->next = libraries;
    libraries = lib;
}

/* Lists the files of lib/. A tree without the folder bundles none. */
static void list_libraries(void) {
    DIR *dir = opendir("lib");
    if (!dir && errno != ENOENT) fatal("lib");
    if (!dir) return;
    for (;;) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (!entry) {
            if (errno) fatal("lib");
            break;
        }
        const char *name = entry->d_name;
        if (strcmp(name, ".") != 0 && strcmp(name, "..") != 0) add_library(name);
    }
    if (closedir(dir)) fatal("lib");
}

/* Checks that a bundled library is needed and has its copyright file. */
static void judge_library(Library *lib) {
    if (!lib->needed) reject(lib->name, "bundled but not needed");
    char *suffix = strstr(lib->name, ".so");
    if (suffix) *suffix = 0;
    char path[512];
    snprintf(path, sizeof path, "licenses/%s/copyright", lib->name);
    struct stat st;
    if (stat(path, &st) || !S_ISREG(st.st_mode)) reject(path, "missing copyright");
}

int main(int argc, char **argv) {
    int named = argc == 4 && !strcmp(argv[2], "--exe");
    if (argc != 2 && !named) {
        (void)fputs("usage: bundle_check TREE [--exe NAME]\n", stderr);
        return 2;
    }
    if (chdir(argv[1])) fatal(argv[1]);
    const char *exe = argc == 4 ? argv[3] : "monkeywars.bin";
    errors = 0;
    libraries = NULL;
    if (setjmp(stopped)) return 2;
    if (regcomp(&system_lib, "^(ld-linux.*|linux-gate|libc|libm|libpthread|libdl|librt|libGL|libEGL|"
                "libGLX|libOpenGL|libGLdispatch)\\.so(\\..*)?$", REG_EXTENDED | REG_NOSUB)) return 2;
    list_libraries();
    machine = elf_kind(exe);
    if (machine) inspect(exe, 1);
    while (libraries) {
        Library *lib = libraries;
        libraries = lib->next;
        judge_library(lib);
        free(lib->name);
        free(lib);
    }
    regfree(&system_lib);
    (void)printf("bundle_check: %s: %d errors\n", exe, errors);
    return errors != 0;
}
