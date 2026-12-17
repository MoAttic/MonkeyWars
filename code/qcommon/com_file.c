/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Com_FS*: file access through the VFS search path (com_fs.h). Directory mounts read through the platform's
 * file layer (Sys_*), packs through the zip reader. */
#include "com_public.h"
#include "sys/sys_public.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool Com_FSInit(Com_Filesystem *filesystem, const char *data_directory) {
    *filesystem = (Com_Filesystem){0};
    if (!data_directory || !*data_directory || strlen(data_directory) >= sizeof(filesystem->root))
        return false;
    memcpy(filesystem->root, data_directory, strlen(data_directory) + 1);
    return true; /* no mounts: every name resolves under root */
}

bool Com_FSStart(Com_Filesystem *filesystem, const char *user, const char *fs_game) {
    *filesystem = (Com_Filesystem){0};
    if (!user || !*user || strlen(user) + sizeof("/" COM_FS_BASE) >= sizeof(filesystem->root) ||
        !Com_FsSearchInit(&filesystem->search, user, fs_game))
        return false;
    snprintf(filesystem->root, sizeof(filesystem->root), "%s/%s", user, COM_FS_BASE);
    return true;
}

void Com_FSShutdown(Com_Filesystem *filesystem) {
    Com_FsSearchFree(&filesystem->search);
    filesystem->root[0] = 0;
}

bool Com_FSPath(const Com_Filesystem *filesystem, const char *relative, char *path,
                size_t capacity) {
    if (!filesystem->root[0] || !Com_FsValidName(relative))
        return false;
    int length = snprintf(path, capacity, "%s/%s", filesystem->root, relative);
    return length >= 0 && (size_t)length < capacity;
}

/* The on-disk path of a name a directory mount serves; for a name nothing serves, the base path (the file
 * layer then reports the miss, and platform file layers that stat differently still get their chance). */
static bool locate(const Com_Filesystem *filesystem, const char *relative, char *path, size_t capacity,
                   long *pack) {
    *pack = -1;
    long at = Com_FsLocate(&filesystem->search, relative);
    if (at >= 0 && filesystem->search.mounts[at].zip) {
        *pack = at;
        return true;
    }
    if (at >= 0)
        return Com_FsResolve(&filesystem->search, relative, path, capacity);
    return Com_FSPath(filesystem, relative, path, capacity);
}

bool Com_FSRead(const Com_Filesystem *filesystem, const char *relative, void *buffer,
                size_t capacity, size_t *size) {
    char path[4096];
    long pack;
    *size = 0;
    if (!Com_FsValidName(relative) || !locate(filesystem, relative, path, sizeof(path), &pack)) {
        Sys_Log("Com_FSRead: rejected invalid resource path");
        return false;
    }
    bool result;
    if (pack >= 0) {
        const Com_Zip *zip = filesystem->search.mounts[pack].zip;
        size_t got = 0;
        void *bytes = Com_ZipExtract((Com_Zip *)zip, (size_t)Com_ZipFind(zip, relative), capacity, &got, NULL, 0);
        result = bytes != NULL;
        if (result) {
            memcpy(buffer, bytes, got);
            *size = got;
        }
        free(bytes);
        snprintf(path, sizeof(path), "%s!%s", filesystem->search.mounts[pack].path, relative);
    } else {
        result = Sys_ReadFile(path, buffer, capacity, size);
    }
    Sys_Log("Com_FSRead: opening resource");
    Sys_Log(path);
    char detail[128];
    snprintf(detail, sizeof(detail), "Com_FSRead: %s; bytes=%zu; capacity=%zu",
             result ? "complete" : "failed", *size, capacity);
    Sys_Log(detail);
    return result;
}

void *Com_FSLoad(const Com_Filesystem *filesystem, const char *relative, size_t maximum,
                 size_t *size) {
    if (!size)
        return NULL;
    *size = 0;
    char path[4096];
    long pack;
    if (!Com_FsValidName(relative) || !locate(filesystem, relative, path, sizeof(path), &pack))
        return NULL;
    if (pack >= 0) {
        const Com_Zip *zip = filesystem->search.mounts[pack].zip;
        return Com_ZipExtract((Com_Zip *)zip, (size_t)Com_ZipFind(zip, relative), maximum, size, NULL, 0);
    }
    return Sys_LoadFile(path, maximum, size);
}
