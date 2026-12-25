/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Check the Linux program tree without loading any of its binaries. */
#define _POSIX_C_SOURCE 200809L
#include <dirent.h>
#include <errno.h>
#include <regex.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

typedef struct Library {
    struct Library *next;
    char *name;
    int needed;
} Library;

static Library *libraries;
static regex_t system_lib;
static unsigned machine;
static int errors;

static void fatal(const char *path) {
    perror(path);
    exit(2);
}

static void reject(const char *path, const char *reason) {
    (void)fprintf(stderr, "bundle_check: %s: %s\n", path, reason);
    ++errors;
}

static unsigned elf_kind(const char *path) {
    FILE *f = fopen(path, "rb");
    unsigned char h[20];
    if (!f) fatal(path);
    size_t n = fread(h, 1, sizeof h, f);
    if (fclose(f)) fatal(path);
    if (n != sizeof h || memcmp(h, "\177ELF", 4) != 0 || (h[4] != 1 && h[4] != 2) || h[5] != 1) {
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
            (void)snprintf(path, sizeof path, "lib/%s", name);
            if (elf_kind(path) != machine) reject(path, "ELF class or machine mismatch");
            else inspect(path, 0);
        }
        return;
    }
    (void)fprintf(stderr, "bundle_check: %s needs missing library %s\n", owner, name);
    ++errors;
}

static void inspect(const char *path, int executable) {
    FILE *out = tmpfile();
    if (!out) fatal("tmpfile");
    char *args[] = {"readelf", "-dW", "--", (char *)path, NULL};
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions) ||
        posix_spawn_file_actions_adddup2(&actions, fileno(out), STDOUT_FILENO)) fatal("readelf");
    pid_t pid;
    int status;
    if (posix_spawnp(&pid, args[0], &actions, NULL, args, environ) || waitpid(pid, &status, 0) != pid ||
        !WIFEXITED(status) || WEXITSTATUS(status))
        reject(path, "readelf failed");
    (void)posix_spawn_file_actions_destroy(&actions);
    if (fseek(out, 0, SEEK_SET)) fatal(path);
    char *line = NULL;
    size_t cap = 0;
    int paths = 0;
    while (getline(&line, &cap, out) >= 0) {
        char *tag = strchr(line, '(');
        if (!tag) continue;
        int dependency = !strncmp(tag, "(NEEDED)", 8);
        if (!dependency && strncmp(tag, "(RPATH)", 7) != 0 && strncmp(tag, "(RUNPATH)", 9) != 0) continue;
        char *start = strchr(tag, '['), *end = strrchr(tag, ']');
        if (!start || !end || end <= start) {
            reject(path, "malformed dynamic entry");
            continue;
        }
        *end = 0;
        if (dependency) need(path, start + 1);
        else if (executable && (++paths > 1 || strcmp(start + 1, "$ORIGIN/lib") != 0))
            reject(path, "expected only $ORIGIN/lib");
    }
    /* getline also stops when memory is gone, which is not the end of the entries. */
    if (!feof(out) || ferror(out) || fclose(out)) fatal(path);
    if (executable && !paths) reject(path, "missing $ORIGIN/lib");
    free(line);
}

int main(int argc, char **argv) {
    if (argc != 2 && !(argc == 4 && !strcmp(argv[2], "--exe"))) {
        (void)fputs("usage: bundle_check TREE [--exe NAME]\n", stderr);
        return 2;
    }
    if (chdir(argv[1])) fatal(argv[1]);
    const char *exe = argc == 4 ? argv[3] : "monkeywars.bin";
    if (regcomp(&system_lib, "^(ld-linux.*|linux-gate|libc|libm|libpthread|libdl|librt|libGL|libEGL|"
                "libGLX|libOpenGL|libGLdispatch)\\.so(\\..*)?$", REG_EXTENDED | REG_NOSUB)) return 2;
    DIR *dir = opendir("lib");
    if (!dir && errno != ENOENT) fatal("lib");
    if (dir) {
        for (;;) {
            errno = 0;
            struct dirent *entry = readdir(dir);
            if (!entry) {
                if (errno) fatal("lib");
                break;
            }
            const char *name = entry->d_name;
            if (!strcmp(name, ".") || !strcmp(name, "..")) continue;
            Library *lib = calloc(1, sizeof *lib);
            if (!lib) fatal("library");
            lib->name = strdup(name);
            if (!lib->name) fatal("library");
            lib->next = libraries;
            libraries = lib;
        }
        if (closedir(dir)) fatal("lib");
    }
    machine = elf_kind(exe);
    if (machine) inspect(exe, 1);
    while (libraries) {
        Library *lib = libraries;
        libraries = lib->next;
        if (!lib->needed) reject(lib->name, "bundled but not needed");
        char *suffix = strstr(lib->name, ".so");
        if (suffix) *suffix = 0;
        char path[512];
        (void)snprintf(path, sizeof path, "licenses/%s/copyright", lib->name);
        struct stat st;
        if (stat(path, &st) || !S_ISREG(st.st_mode)) reject(path, "missing copyright");
        free(lib->name);
        free(lib);
    }
    regfree(&system_lib);
    (void)printf("bundle_check: %s: %d errors\n", exe, errors);
    return errors != 0;
}
