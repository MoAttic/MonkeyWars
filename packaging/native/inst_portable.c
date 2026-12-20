/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _POSIX_C_SOURCE 200809L
#include "packaging/native/inst_portable.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

static size_t trimmed(const char *dir)
{
    size_t length = strlen(dir);
    while (length > 1 && (dir[length - 1] == '/' || dir[length - 1] == '\\'))
        length--;
    return length;
}

static bool join(char *out, size_t capacity, const char *dir, const char *name)
{
    const int n = snprintf(out, capacity, "%.*s/%s", (int)trimmed(dir), dir, name);
    return n > 0 && (size_t)n < capacity;
}

static bool is_file(const char *path)
{
    struct stat info;
    return !stat(path, &info) && S_ISREG(info.st_mode);
}

bool inst_portable_requested(const char *program_dir, bool flag)
{
    char marker[4096];
    if (flag)
        return true;
    return program_dir && *program_dir && join(marker, sizeof marker, program_dir, INST_PORTABLE_MARKER) &&
           is_file(marker);
}

int inst_portable_user_dir(const char *program_dir, char *out, size_t capacity)
{
    if (!program_dir || !*program_dir || !out)
        return -1;
    return join(out, capacity, program_dir, INST_PORTABLE_USER) ? 0 : -1;
}

static bool rom_name(const char *name)
{
    const char *dot = strrchr(name, '.');
    return dot && dot != name &&
           (!strcasecmp(dot, ".z64") || !strcasecmp(dot, ".v64") || !strcasecmp(dot, ".n64"));
}

bool inst_portable_auto_rom(const char *program_dir, bool extracted, char *rom, size_t capacity)
{
    if (extracted || !program_dir || !*program_dir || !rom || !capacity)
        return false;
    DIR *dir = opendir(program_dir);
    if (!dir)
        return false;
    char best[256] = "";
    for (const struct dirent *entry; (entry = readdir(dir));) {
        char path[4096];
        if (!rom_name(entry->d_name) || strlen(entry->d_name) >= sizeof best ||
            !join(path, sizeof path, program_dir, entry->d_name) || !is_file(path))
            continue;
        if (!best[0] || strcmp(entry->d_name, best) < 0)
            snprintf(best, sizeof best, "%s", entry->d_name);
    }
    closedir(dir);
    return best[0] && join(rom, capacity, program_dir, best);
}
