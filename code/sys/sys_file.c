/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_local.h"
#include <stdio.h>
#include <string.h>

static char paths[2][SYS_PATH_SIZE];
#if defined(__linux__)
static bool linux_path(char *path, const char *variable, const char *fallback,
                       const char *application_id) {
    const char *base = SDL_getenv(variable);
    int length;
    if (base && base[0] == '/') {
        length = snprintf(path, SYS_PATH_SIZE, "%s/%s", base, application_id);
    } else {
        const char *home_directory = SDL_getenv("HOME");
        if (!home_directory || home_directory[0] != '/')
            return false;
        length =
            snprintf(path, SYS_PATH_SIZE, "%s/%s/%s", home_directory, fallback, application_id);
    }
    return length > 0 && length < SYS_PATH_SIZE && SDL_CreateDirectory(path);
}
#endif
bool Sys_PathsInit(const char *application_id) {
    const char *launcher_data = SDL_getenv("RECOMPLAUNCHER_DATA");
    if (launcher_data && launcher_data[0]) {
        size_t len = strlen(launcher_data);
        while (len > 1 && (launcher_data[len - 1] == '/' || launcher_data[len - 1] == '\\')) {
            if (len == 3 && launcher_data[1] == ':')
                break;
            --len;
        }
        int data = snprintf(paths[SYS_PATH_DATA], SYS_PATH_SIZE, "%.*s", (int)len, launcher_data);
        int config = snprintf(paths[SYS_PATH_CONFIG], SYS_PATH_SIZE, "%.*s/config", (int)len, launcher_data);
        return data > 0 && data < SYS_PATH_SIZE && config > 0 && config < SYS_PATH_SIZE &&
               SDL_CreateDirectory(paths[SYS_PATH_DATA]) && SDL_CreateDirectory(paths[SYS_PATH_CONFIG]);
    }
#if defined(__linux__)
    if (!linux_path(paths[SYS_PATH_CONFIG], "XDG_CONFIG_HOME", ".config", application_id) ||
        !linux_path(paths[SYS_PATH_DATA], "XDG_DATA_HOME", ".local/share", application_id))
        return false;
    return true;
#else
    char *path = SDL_GetPrefPath("", application_id);
    if (!path)
        return false;
    int config = snprintf(paths[SYS_PATH_CONFIG], SYS_PATH_SIZE, "%sconfig", path);
    int data = snprintf(paths[SYS_PATH_DATA], SYS_PATH_SIZE, "%s", path);
    SDL_free(path);
    return config > 0 && config < SYS_PATH_SIZE && data > 0 && data < SYS_PATH_SIZE &&
           SDL_CreateDirectory(paths[0]) && SDL_CreateDirectory(paths[1]);
#endif
}
void Sys_PathsShutdown(void) {
    memset(paths, 0, sizeof(paths));
}
const char *Sys_UserPath(Sys_PathKind kind) {
    return (unsigned)kind < 2 && paths[kind][0] ? paths[kind] : NULL;
}
bool Sys_ReadFile(const char *path, void *buffer, size_t capacity, size_t *size) {
    *size = 0;
    SDL_IOStream *stream = SDL_IOFromFile(path, "rb");
    if (!stream)
        return false;
    Sint64 length = SDL_GetIOSize(stream);
    bool success = length >= 0 && (uint64_t)length <= capacity;
    if (success) {
        *size = SDL_ReadIO(stream, buffer, (size_t)length);
        success = *size == (size_t)length;
    }
    bool closed = SDL_CloseIO(stream);
    if (!success || !closed) {
        *size = 0;
        return false;
    }
    return true;
}
void *Sys_LoadFile(const char *path, size_t maximum, size_t *size) {
    if (!size)
        return NULL;
    *size = 0;
    SDL_IOStream *stream = SDL_IOFromFile(path, "rb");
    if (!stream)
        return NULL;
    Sint64 length = SDL_GetIOSize(stream);
    if (length <= 0 || (uint64_t)length > maximum) {
        SDL_CloseIO(stream);
        return NULL;
    }
    void *bytes = Sys_Alloc((size_t)length);
    bool read = bytes && SDL_ReadIO(stream, bytes, (size_t)length) == (size_t)length;
    bool closed = SDL_CloseIO(stream);
    if (!read || !closed) {
        Sys_Free(bytes);
        return NULL;
    }
    *size = (size_t)length;
    return bytes;
}
bool Sys_CreateDirectory(const char *path) {
    return path && *path && SDL_CreateDirectory(path);
}
bool Sys_WriteFile(const char *path, const void *buffer, size_t size) {
    if (!path || !*path)
        return false;
    /* The caller owns this destination. Never truncate its last complete file on failure. */
    char temporary[SYS_PATH_SIZE + 5];
    int length = snprintf(temporary, sizeof(temporary), "%s.tmp", path);
    if (length < 0 || (size_t)length >= sizeof(temporary))
        return false;
    SDL_IOStream *stream = SDL_IOFromFile(temporary, "wb");
    if (!stream)
        return false;
    const size_t requested = size - (Sys_IfaceFault("file") && size ? 1 : 0);
    bool written = SDL_WriteIO(stream, buffer, requested) == size;
    bool closed = SDL_CloseIO(stream);
    if (written && closed && SDL_RenamePath(temporary, path))
        return true;
    (void)SDL_RemovePath(temporary);
    return false;
}
