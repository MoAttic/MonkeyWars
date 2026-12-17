// SPDX-License-Identifier: GPL-3.0-or-later
// What the OpenGL host must provide before Fast3D runs: OpenGL 3.0 (or OpenGL ES 3.0) and the core shader, buffer and
// framebuffer entry points. A host that offers less (Windows' GDI Generic driver reports 1.1.0 and loads none of them)
// is refused with a message, because the renderer would call a NULL function pointer at its first GL call.
#pragma once
#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

typedef enum { F3D_GL_OK = 0, F3D_GL_OLD_VERSION, F3D_GL_MISSING_PROC } F3dGlStatus;

// Core entry points the renderer calls without a check (the 2.0 shader API, buffers, textures and framebuffers).
static const char *const f3d_gl_required_procs[] = {
    "glCreateShader", "glShaderSource", "glCompileShader", "glGetShaderiv", "glGetShaderInfoLog",
    "glDeleteShader", "glCreateProgram", "glAttachShader", "glLinkProgram", "glGetProgramiv",
    "glUseProgram", "glDeleteProgram", "glGetAttribLocation", "glGetUniformLocation", "glEnableVertexAttribArray",
    "glVertexAttribPointer", "glUniform1i", "glGenBuffers", "glBindBuffer", "glBufferData",
    "glDeleteBuffers", "glActiveTexture", "glGenFramebuffers", "glBindFramebuffer", "glDeleteFramebuffers",
    "glFramebufferTexture2D", "glCheckFramebufferStatus", "glGenRenderbuffers", "glBindRenderbuffer",
    "glRenderbufferStorage", "glFramebufferRenderbuffer", "glBlitFramebuffer", NULL};

// Reads "3.3.0 NVIDIA", "OpenGL ES 3.0 Mesa" or "1.1.0" into major, minor and whether it is OpenGL ES.
static inline bool f3d_gl_parse_version(const char *version, int *major, int *minor, bool *es)
{
    if (!version)
        return false;
    bool is_es = false;
    if (!strncmp(version, "OpenGL ES", 9)) {
        is_es = true;
        version += 9;
        if (*version == '-') // "OpenGL ES-CM 1.1" and "OpenGL ES-CL 1.1"
            while (*version && *version != ' ')
                version++;
    }
    while (*version == ' ')
        version++;
    if (!isdigit((unsigned char)*version))
        return false;
    int maj = 0, min = 0;
    while (isdigit((unsigned char)*version) && maj < 1000)
        maj = maj * 10 + (*version++ - '0');
    if (*version == '.') {
        version++;
        while (isdigit((unsigned char)*version) && min < 1000)
            min = min * 10 + (*version++ - '0');
    }
    *major = maj;
    *minor = min;
    *es = is_es;
    return true;
}

// OpenGL 3.0 or newer, or OpenGL ES 3.0 or newer.
static inline bool f3d_gl_version_supported(const char *version)
{
    int major, minor;
    bool es;
    return f3d_gl_parse_version(version, &major, &minor, &es) && major >= 3;
}

typedef void *(*F3dGlLoader)(const char *name, void *context);

// Judges the version first (a 1.1.0 driver is refused without looking at the pointers), then the entry points. On
// F3D_GL_MISSING_PROC the first absent name is copied to missing.
static inline F3dGlStatus f3d_gl_check(const char *renderer, const char *version, F3dGlLoader load, void *context,
                                       char *missing, size_t capacity)
{
    (void)renderer;
    if (missing && capacity)
        missing[0] = '\0';
    if (!f3d_gl_version_supported(version))
        return F3D_GL_OLD_VERSION;
    for (size_t i = 0; f3d_gl_required_procs[i]; i++) {
        if (!load(f3d_gl_required_procs[i], context)) {
            if (missing && capacity)
                snprintf(missing, capacity, "%s", f3d_gl_required_procs[i]);
            return F3D_GL_MISSING_PROC;
        }
    }
    return F3D_GL_OK;
}

// "GDI Generic 1.1.0": the renderer name and the leading number of the version string.
static inline void f3d_gl_driver_label(const char *renderer, const char *version, char *out, size_t capacity)
{
    if (!out || !capacity)
        return;
    char number[32] = "unknown version";
    if (version && *version) {
        const char *v = version;
        if (!strncmp(v, "OpenGL ES", 9)) {
            v += 9;
            while (*v == ' ')
                v++;
        }
        size_t n = 0;
        while (v[n] && v[n] != ' ' && n < sizeof number - 1)
            n++;
        if (n) {
            memcpy(number, v, n);
            number[n] = '\0';
        }
    }
    snprintf(out, capacity, "%s %s", renderer && *renderer ? renderer : "unknown renderer", number);
}

// Names a compatibility layer that serves OpenGL over another API, or NULL for a native driver. Only for the log: a layer
// that reports OpenGL 3.0 or newer passes the gate like any driver.
static inline const char *f3d_gl_translation_layer(const char *renderer, const char *version)
{
    const bool has_renderer = renderer != NULL, has_version = version != NULL;
    if (has_renderer && strstr(renderer, "ANGLE"))
        return "ANGLE";
    if (has_version && strstr(version, "ANGLE"))
        return "ANGLE";
    const bool mesa = (has_version && strstr(version, "Mesa")) || (has_renderer && strstr(renderer, "llvmpipe"));
    if (mesa && has_renderer && !strncmp(renderer, "D3D12", 5))
        return "Mesa D3D12";
    if (mesa)
        return "Mesa";
    return NULL;
}

// The text of the error dialog.
static inline void f3d_gl_format_error(F3dGlStatus status, const char *renderer, const char *version, const char *missing,
                                       bool windows, char *out, size_t capacity)
{
    if (!out || !capacity)
        return;
    char label[160];
    f3d_gl_driver_label(renderer, version, label, sizeof label);
    char first[320];
    if (status == F3D_GL_MISSING_PROC)
        snprintf(first, sizeof first, "MonkeyWars requires OpenGL 3.0 or newer, but the graphics driver (%s) does not provide %s.",
                 label, missing && *missing ? missing : "a required function");
    else
        snprintf(first, sizeof first, "MonkeyWars requires OpenGL 3.0 or newer, but this system provides %s.", label);
    snprintf(out, capacity, "%s\n\nPlease update your graphics drivers%s.", first,
             windows ? " or install the Microsoft OpenCL and OpenGL Compatibility Pack from the Microsoft Store" : "");
}

// The OpenGL library a window opens: the system one (opengl32.dll from System32, libGL elsewhere) or the bundled
// software one (Mesa llvmpipe; on Windows software\opengl32.dll beside the game, elsewhere LIBGL_ALWAYS_SOFTWARE).
typedef enum { F3D_GL_LIBRARY_SYSTEM = 0, F3D_GL_LIBRARY_SOFTWARE } F3dGlLibrary;

// The first library: the software one only when r_renderer software asks for it and it is there to load.
static inline F3dGlLibrary f3d_gl_first_library(bool software_requested, bool software_available)
{
    return software_requested && software_available ? F3D_GL_LIBRARY_SOFTWARE : F3D_GL_LIBRARY_SYSTEM;
}

typedef enum { F3D_GL_STEP_RUN = 0, F3D_GL_STEP_RETRY_SOFTWARE, F3D_GL_STEP_REFUSE } F3dGlStep;

// What follows opening a library: run on a context that passes f3d_gl_check. A system library that opened no context or
// failed the check is replaced by the software one once, when it is there. Anything else is refused.
static inline F3dGlStep f3d_gl_next_step(bool opened, F3dGlStatus status, F3dGlLibrary in_use, bool software_available)
{
    if (opened && status == F3D_GL_OK)
        return F3D_GL_STEP_RUN;
    if (in_use == F3D_GL_LIBRARY_SYSTEM && software_available)
        return F3D_GL_STEP_RETRY_SOFTWARE;
    return F3D_GL_STEP_REFUSE;
}

// The one log line of a move to the software library.
static inline void f3d_gl_format_fallback(bool opened, const char *renderer, const char *version, const char *library,
                                          char *out, size_t capacity)
{
    if (!out || !capacity)
        return;
    const char *path = library && *library ? library : "?";
    if (!opened) {
        snprintf(out, capacity, "boot-gl: the system OpenGL opened no context; using the software OpenGL %s", path);
        return;
    }
    char label[160];
    f3d_gl_driver_label(renderer, version, label, sizeof label);
    snprintf(out, capacity, "boot-gl: the system OpenGL (%s) cannot run MonkeyWars; using the software OpenGL %s",
             label, path);
}

// The one log line that names what was detected.
static inline void f3d_gl_format_log(F3dGlStatus status, const char *renderer, const char *version, const char *missing,
                                     char *out, size_t capacity)
{
    if (!out || !capacity)
        return;
    const char *r = renderer && *renderer ? renderer : "?", *v = version && *version ? version : "?";
    if (status == F3D_GL_MISSING_PROC)
        snprintf(out, capacity, "boot-gl: unsupported OpenGL: renderer=%s version=%s missing %s (OpenGL 3.0 or newer is required)",
                 r, v, missing && *missing ? missing : "a required function");
    else
        snprintf(out, capacity, "boot-gl: unsupported OpenGL: renderer=%s version=%s (OpenGL 3.0 or newer is required)", r, v);
}
