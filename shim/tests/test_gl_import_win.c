// SPDX-License-Identifier: GPL-3.0-or-later
// The x86_64 Windows game links no opengl32.dll: every opengl32 export is a thunk bound at run time to the library SDL
// loaded (the system one, or the bundled software one). Linked without opengl32, run under wine.
#include "../fast3d/f3d_gl_import.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

// The two shapes callers use: GLEW declares GL 1.1 plain extern (a direct call to glClear), <GL/gl.h> declares it
// dllimport (an indirect call through __imp_glClear). <windows.h> declares wglGetProcAddress dllimport.
extern void APIENTRY glClear(unsigned mask);
extern void APIENTRY glViewport(int x, int y, int width, int height);
__declspec(dllimport) void APIENTRY glFlush(void);

static unsigned cleared;
static int viewport[4];
static int flushed;
static const char *asked;
static void APIENTRY fake_clear(unsigned mask) { cleared = mask; }
static void APIENTRY fake_clear_other(unsigned mask) { cleared = mask + 1000; }
static void APIENTRY fake_viewport(int x, int y, int width, int height)
{
    viewport[0] = x;
    viewport[1] = y;
    viewport[2] = width;
    viewport[3] = height;
}
static void APIENTRY fake_flush(void) { flushed++; }
static INT_PTR WINAPI fake_extension(void) { return 42; }
static PROC WINAPI fake_get_proc(LPCSTR name)
{
    asked = name;
    return fake_extension;
}

static int resolved;
static void *resolve(const char *name, void *context)
{
    resolved++;
    const int other = context != NULL;
    if (!strcmp(name, "glClear"))
        return other ? (void *)fake_clear_other : (void *)fake_clear;
    if (!strcmp(name, "glViewport"))
        return (void *)fake_viewport;
    if (!strcmp(name, "glFlush"))
        return (void *)fake_flush;
    if (!strcmp(name, "wglGetProcAddress"))
        return (void *)fake_get_proc;
    return NULL;
}

int main(void)
{
    // The table is opengl32's whole export list: GL 1.1 and the wgl entry points GLEW reaches for.
    const size_t count = f3d_gl_import_count();
    assert(count >= 360);
    int saw_clear = 0, saw_get_proc = 0, saw_current_dc = 0;
    for (size_t i = 0; i < count; i++) {
        const char *name = f3d_gl_import_name(i);
        assert(name && *name);
        saw_clear += !strcmp(name, "glClear");
        saw_get_proc += !strcmp(name, "wglGetProcAddress");
        saw_current_dc += !strcmp(name, "wglGetCurrentDC");
    }
    assert(saw_clear == 1 && saw_get_proc == 1 && saw_current_dc == 1);
    assert(!f3d_gl_import_name(count));

    // Bound: each name the resolver knows goes to it, whichever way the caller reaches it.
    assert(f3d_gl_import_bind(resolve, NULL) == 4);
    assert(resolved == (int)count);
    glClear(0x4100);
    assert(cleared == 0x4100);
    glViewport(1, 2, 640, 480);
    assert(viewport[0] == 1 && viewport[1] == 2 && viewport[2] == 640 && viewport[3] == 480);
    glFlush();
    assert(flushed == 1);
    const PROC extension = wglGetProcAddress("glCreateShader");
    assert(extension == fake_extension && !strcmp(asked, "glCreateShader") && extension() == 42);

    // Rebinding after the window reopens on another library replaces every pointer.
    assert(f3d_gl_import_bind(resolve, (void *)1) == 4);
    glClear(7);
    assert(cleared == 1007);
    puts("gl import thunks: ok");
    return 0;
}
