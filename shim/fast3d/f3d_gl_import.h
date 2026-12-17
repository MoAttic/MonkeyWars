// SPDX-License-Identifier: GPL-3.0-or-later
// The x86_64 Windows game imports no opengl32.dll. A static import would bind every GL 1.1 call to the System32 DLL at
// process start, so the software OpenGL in the game's software folder could never serve a context. Instead
// f3d_gl_import_win.c gives each opengl32 export (f3d_gl_exports_win.h) a thunk named like the export and its __imp_
// pointer, and the window binds them to the library SDL loaded once a context passes f3d_gl_check.
#pragma once
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void *(*F3dGlImportResolve)(const char *name, void *context);

// Points every export at resolve(name, context). A name it does not resolve aborts with a message when called. Returns
// how many it resolved.
size_t f3d_gl_import_bind(F3dGlImportResolve resolve, void *context);

// The number of exports, and each one's name (NULL past the end).
size_t f3d_gl_import_count(void);
const char *f3d_gl_import_name(size_t index);

#ifdef __cplusplus
}
#endif
