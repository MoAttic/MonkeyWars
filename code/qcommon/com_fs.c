/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The search path of the VFS (see com_fs.h): mod directory and packs over the base pack. */
#define _XOPEN_SOURCE 700
#include "com_fs.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

bool Com_FsValidName(const char *relative) {
    if (!relative || !*relative || *relative == '/')
        return false;
    const char *component = relative;
    for (const char *p = relative;; ++p) {
        if (*p == '\\' || *p == ':')
            return false;
        if (*p == '/' || !*p) {
            size_t length = (size_t)(p - component);
            if (!length || (length == 1 && component[0] == '.') ||
                (length == 2 && component[0] == '.' && component[1] == '.'))
                return false;
            component = p + 1;
        }
        if (!*p)
            break;
    }
    return true;
}

bool Com_FsValidGame(const char *fs_game) {
    if (!fs_game || !*fs_game || *fs_game == '.' || strlen(fs_game) > 63 || !strcmp(fs_game, COM_FS_BASE))
        return false;
    for (const char *p = fs_game; *p; p++)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '_' ||
              *p == '-' || *p == '.'))
            return false;
    return true;
}

static bool is_dir(const char *path) {
    struct stat st;
    return !stat(path, &st) && S_ISDIR(st.st_mode);
}

static bool is_file(const char *path) {
    struct stat st;
    return !stat(path, &st) && S_ISREG(st.st_mode);
}

static char *join(const char *a, const char *b) {
    size_t la = strlen(a), lb = strlen(b);
    char *out = malloc(la + lb + 2);
    if (out) {
        memcpy(out, a, la);
        out[la] = '/';
        memcpy(out + la + 1, b, lb + 1);
    }
    return out;
}

static bool push(Com_FsSearch *search, char *path, Com_Zip *zip) {
    if (!path)
        return false;
    if (search->count == search->capacity) {
        size_t capacity = search->capacity ? search->capacity * 2 : 8;
        Com_FsMount *grown = realloc(search->mounts, capacity * sizeof *grown);
        if (!grown) {
            free(path);
            Com_ZipClose(zip);
            return false;
        }
        search->mounts = grown;
        search->capacity = capacity;
    }
    search->mounts[search->count++] = (Com_FsMount){path, zip};
    return true;
}

bool Com_FsAppendDirectory(Com_FsSearch *search, const char *path) {
    return is_dir(path) && push(search, strdup(path), NULL);
}

void Com_FsSearchFree(Com_FsSearch *search) {
    for (size_t i = 0; i < search->count; i++) {
        free(search->mounts[i].path);
        Com_ZipClose(search->mounts[i].zip);
    }
    free(search->mounts);
    *search = (Com_FsSearch){0};
}

static int compare(const void *a, const void *b) {
    return strcmp(*(char *const *)b, *(char *const *)a); /* descending: the name that sorts last first */
}

static bool is_pack(const char *name) {
    size_t n = strlen(name);
    return (n > 4 && (!strcmp(name + n - 4, ".pk3") || !strcmp(name + n - 4, ".zip")));
}

static bool mount_mod(Com_FsSearch *search, const char *dir) {
    if (!push(search, strdup(dir), NULL))
        return false;
    DIR *d = opendir(dir);
    if (!d)
        return true;
    char **names = NULL;
    size_t count = 0, capacity = 0;
    for (struct dirent *e; (e = readdir(d));) {
        if (!is_pack(e->d_name))
            continue;
        if (count == capacity) {
            char **grown = realloc(names, (capacity ? capacity * 2 : 8) * sizeof *names);
            if (!grown)
                break;
            names = grown;
            capacity = capacity ? capacity * 2 : 8;
        }
        if ((names[count] = strdup(e->d_name)))
            count++;
    }
    closedir(d);
    if (count)
        qsort(names, count, sizeof *names, compare);
    for (size_t i = 0; i < count; i++) {
        char *path = join(dir, names[i]);
        Com_Zip *zip = path && is_file(path) ? Com_ZipOpen(path, NULL, 0) : NULL;
        if (zip)
            push(search, path, zip); /* a pack that does not open is skipped */
        else
            free(path);
        free(names[i]);
    }
    free(names);
    return true;
}

bool Com_FsSearchInit(Com_FsSearch *search, const char *user, const char *fs_game) {
    *search = (Com_FsSearch){0};
    if (!user || !*user)
        return false;
    char *base = join(user, COM_FS_BASE);
    if (!base || !is_dir(base)) {
        free(base);
        return false;
    }
    if (fs_game && *fs_game && Com_FsValidGame(fs_game)) {
        char *mods = join(user, COM_FS_MODS);
        char *mod = mods ? join(mods, fs_game) : NULL;
        free(mods);
        if (mod && is_dir(mod))
            mount_mod(search, mod);
        free(mod);
    }
    if (!push(search, base, NULL)) {
        Com_FsSearchFree(search);
        return false;
    }
    return true;
}

long Com_FsLocate(const Com_FsSearch *search, const char *relative) {
    if (!Com_FsValidName(relative))
        return -1;
    for (size_t i = 0; i < search->count; i++) {
        const Com_FsMount *m = &search->mounts[i];
        if (m->zip) {
            long at = Com_ZipFind(m->zip, relative);
            if (at >= 0 && !Com_ZipIsDirectory(m->zip, (size_t)at))
                return (long)i;
        } else {
            char *path = join(m->path, relative);
            bool found = path && is_file(path);
            free(path);
            if (found)
                return (long)i;
        }
    }
    return -1;
}

bool Com_FsResolve(const Com_FsSearch *search, const char *relative, char *path, size_t capacity) {
    long at = Com_FsLocate(search, relative);
    if (at < 0 || search->mounts[at].zip)
        return false;
    int n = snprintf(path, capacity, "%s/%s", search->mounts[at].path, relative);
    return n > 0 && (size_t)n < capacity;
}

void *Com_FsReadAll(const Com_FsSearch *search, const char *relative, size_t maximum, size_t *size) {
    *size = 0;
    long at = Com_FsLocate(search, relative);
    if (at < 0)
        return NULL;
    const Com_FsMount *m = &search->mounts[at];
    if (m->zip)
        return Com_ZipExtract(m->zip, (size_t)Com_ZipFind(m->zip, relative), maximum, size, NULL, 0);
    char *path = join(m->path, relative);
    FILE *f = path ? fopen(path, "rb") : NULL;
    free(path);
    if (!f)
        return NULL;
    uint8_t *bytes = NULL;
    if (!fseek(f, 0, SEEK_END)) {
        long end = ftell(f);
        if (end >= 0 && (unsigned long)end <= maximum && !fseek(f, 0, SEEK_SET) &&
            (bytes = malloc((size_t)end + 1))) {
            if (fread(bytes, 1, (size_t)end, f) != (size_t)end) {
                free(bytes);
                bytes = NULL;
            } else {
                bytes[end] = 0;
                *size = (size_t)end;
            }
        }
    }
    fclose(f);
    return bytes;
}

#if RAGE_NATIVE_SETTINGS
bool Com_FsSearchInitBase(Com_FsSearch *search, const char *user, const char *fs_game, const char *base) {
    *search = (Com_FsSearch){0};
    if (!user || !*user || !base || !is_dir(base))
        return false;
    if (Com_FsValidGame(fs_game)) {
        char *mods = join(user, COM_FS_MODS);
        char *mod = mods ? join(mods, fs_game) : NULL;
        free(mods);
        if (mod && is_dir(mod))
            mount_mod(search, mod);
        free(mod);
    }
    if (!Com_FsAppendDirectory(search, base)) {
        Com_FsSearchFree(search);
        return false;
    }
    return true;
}
#endif
