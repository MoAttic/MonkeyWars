// SPDX-License-Identifier: GPL-3.0-or-later
// Mesa on Windows. The DLLs Mesa's D3D12 GL driver (libgallium_wgl.dll) loads from its own directory: a missing one is
// not reported by Mesa. dxil.dll absent leaves the shaders unsigned, every pipeline state is refused with E_INVALIDARG
// and Mesa calls _exit(0x80070057) at the first draw. And the software OpenGL the game carries (mesa-dist-win's
// opengl32.dll and libgallium_wgl.dll, run as llvmpipe) in a software folder beside the game. It is not beside the game
// itself, where Windows would load it ahead of the system opengl32.dll and hide every hardware driver.
#pragma once
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static const char *const f3d_mesa_sibling_dlls[] = {"dxil.dll"};

// Returns the first sibling DLL of the driver at galliumPath that exists() does not find, or NULL when all are there.
static inline const char *f3d_mesa_missing_dll(const char *galliumPath, bool (*exists)(const char *))
{
    const char *slash = strrchr(galliumPath, '\\');
    const char *fwd = strrchr(galliumPath, '/');
    if (fwd > slash)
        slash = fwd;
    int dirLen = slash ? (int)(slash - galliumPath) + 1 : 0;
    for (size_t i = 0; i < sizeof f3d_mesa_sibling_dlls / sizeof *f3d_mesa_sibling_dlls; i++) {
        char path[1024];
        snprintf(path, sizeof path, "%.*s%s", dirLen, galliumPath, f3d_mesa_sibling_dlls[i]);
        if (!exists(path))
            return f3d_mesa_sibling_dlls[i];
    }
    return NULL;
}

// Whether the renderer string is Mesa's D3D12 driver, the one that needs f3d_mesa_sibling_dlls (llvmpipe does not).
static inline bool f3d_mesa_is_d3d12(const char *renderer)
{
    return renderer && !strncmp(renderer, "D3D12", 5);
}

// The folder of the bundled software OpenGL, inside the game's folder.
#define F3D_MESA_SOFTWARE_DIR "software"

// The bundled software OpenGL: the entry DLL SDL loads and the gallium driver it imports from its own folder.
static const char *const f3d_mesa_software_dlls[] = {"opengl32.dll", "libgallium_wgl.dll"};

// <base>software\<name>, base being the game's folder (SDL_GetBasePath, which ends in a separator). The separator added
// after a base without one is the one the base already uses, '\' by default. False when base is NULL or it does not fit.
static inline bool f3d_mesa_software_path(const char *base, const char *name, char *out, size_t capacity)
{
    if (!base || !name || !out || !capacity)
        return false;
    const size_t length = strlen(base);
    const char sep = strchr(base, '\\') || !strchr(base, '/') ? '\\' : '/';
    const bool ends = length && (base[length - 1] == '\\' || base[length - 1] == '/');
    const int written = snprintf(out, capacity, "%s%s%s%c%s", base, length && !ends ? (sep == '/' ? "/" : "\\") : "",
                                 F3D_MESA_SOFTWARE_DIR, sep, name);
    return written >= 0 && (size_t)written < capacity;
}

// The first DLL of the software bundle exists() does not find under base, or NULL when the bundle is whole.
static inline const char *f3d_mesa_software_missing(const char *base, bool (*exists)(const char *))
{
    for (size_t i = 0; i < sizeof f3d_mesa_software_dlls / sizeof *f3d_mesa_software_dlls; i++) {
        char path[1024];
        if (!f3d_mesa_software_path(base, f3d_mesa_software_dlls[i], path, sizeof path) || !exists(path))
            return f3d_mesa_software_dlls[i];
    }
    return NULL;
}
