/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_local.h"
#include <stdio.h>
#include <string.h>

static char paths[2][SYS_PATH_SIZE];

static bool is_separator(char c) {
    return c == '/' || c == '\\';
}

/* Both user folders from one root. A refusal leaves no path behind and its reason in the SDL error. */
static bool init_from_root(const char *root) {
    Sys_PathsShutdown();
    if (!root || !root[0])
        return SDL_SetError("the user folder has no path");
    size_t len = strlen(root);
    while (len > 1 && is_separator(root[len - 1])) {
        if (len == 3 && root[1] == ':')
            break;
        --len;
    }
    if (len >= SYS_PATH_SIZE)
        return SDL_SetError("the path of the user folder is too long");
    int data = snprintf(paths[SYS_PATH_DATA], SYS_PATH_SIZE, "%.*s", (int)len, root);
    int config = snprintf(paths[SYS_PATH_CONFIG], SYS_PATH_SIZE, "%.*s/config", (int)len, root);
    const bool data_fits = data > 0 && data < SYS_PATH_SIZE;
    const bool config_fits = config > 0 && config < SYS_PATH_SIZE;
    const bool fits = data_fits && config_fits;
    if (!fits) {
        Sys_PathsShutdown();
        return SDL_SetError("the path of the user folder is too long");
    }
    const bool made = SDL_CreateDirectory(paths[SYS_PATH_DATA]) && SDL_CreateDirectory(paths[SYS_PATH_CONFIG]);
    if (!made)
        Sys_PathsShutdown();
    return made;
}

/* Android is no desktop: its compiler defines __linux__ too, but an app has no HOME and no XDG folder. SDL defines
 * SDL_PLATFORM_LINUX for the desktop alone. */
#ifndef SDL_PLATFORM_LINUX
/* Makes the folders under the one SDL names for the program, on Android the private storage of the app. */
static bool init_from_pref(const char *application_id) {
    char *path = SDL_GetPrefPath("", application_id);
    if (!path)
        return false;
    bool ok = init_from_root(path);
    SDL_free(path);
    return ok;
}
#endif

bool Sys_PathsInit(const char *application_id) {
    Sys_PathsShutdown();
    if (!application_id || !application_id[0])
        return SDL_InvalidParamError("application_id");
    const char *launcher_data = SDL_getenv("RECOMPLAUNCHER_DATA");
    if (launcher_data && launcher_data[0])
        return init_from_root(launcher_data);
#ifdef SDL_PLATFORM_LINUX
    char root[SYS_PATH_SIZE];
    const char *base = SDL_getenv("XDG_DATA_HOME");
    int length;
    if (base && base[0] == '/') {
        length = snprintf(root, sizeof root, "%s/%s", base, application_id);
    } else {
        const char *home_directory = SDL_getenv("HOME");
        if (!home_directory || home_directory[0] != '/')
            return SDL_SetError("neither XDG_DATA_HOME nor HOME names a folder");
        length = snprintf(root, sizeof root, "%s/.local/share/%s", home_directory, application_id);
    }
    if (length <= 0 || length >= (int)sizeof root)
        return SDL_SetError("the path of the user folder is too long");
    return init_from_root(root);
#elif defined(_WIN32)
    const char *local_app_data = SDL_getenv("LOCALAPPDATA");
    if (local_app_data && local_app_data[0]) {
        char root[SYS_PATH_SIZE];
        int length = snprintf(root, sizeof root, "%s\\%s", local_app_data, application_id);
        if (length <= 0 || length >= (int)sizeof root)
            return SDL_SetError("the path of the user folder is too long");
        return init_from_root(root);
    }
    return init_from_pref(application_id);
#else
    return init_from_pref(application_id);
#endif
}
void Sys_PathsShutdown(void) {
    memset(paths, 0, sizeof(paths));
}
const char *Sys_UserPath(Sys_PathKind kind) {
    return (unsigned)kind < 2 && paths[kind][0] ? paths[kind] : NULL;
}
bool Sys_ReadFile(const char *path, void *buffer, size_t capacity, size_t *size) {
    if (!size)
        return false;
    *size = 0;
    const bool no_room = !buffer && capacity;
    if (!path || no_room)
        return false;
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
    if (!path)
        return NULL;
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
    const bool no_bytes = !buffer && size;
    if (!path || !*path || no_bytes)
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
