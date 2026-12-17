// SPDX-License-Identifier: GPL-3.0-or-later
// The opengl32.dll exports as thunks bound at run time (f3d_gl_import.h). Each export gets the two symbols the import
// library would have given it: __imp_<name>, the pointer a dllimport call reads, and <name>, a jump through it for a
// plain extern call (GLEW declares GL 1.1 that way under mingw). x86_64 PE only.
#include "f3d_gl_import.h"
#include "f3d_gl_exports_win.h"
#include <stdio.h>
#include <stdlib.h>

#if !defined(_WIN64) || !defined(__x86_64__)
#error "f3d_gl_import_win.c is the x86_64 Windows OpenGL import table"
#endif

static void f3d_gl_unbound(void)
{
    fputs("boot-gl: an OpenGL entry point the loaded opengl32.dll does not provide was called\n", stderr);
    fflush(stderr);
    abort();
}

#define F3D_GL_POINTER(name) void *__imp_##name = (void *)f3d_gl_unbound;
F3D_GL_EXPORTS(F3D_GL_POINTER)

#define F3D_GL_THUNK(name)                                                                                             \
    __asm__(".text\n\t.p2align 4\n\t.globl " #name "\n\t.def " #name "; .scl 2; .type 32; .endef\n" #name              \
            ":\n\tjmp *__imp_" #name "(%rip)\n");
F3D_GL_EXPORTS(F3D_GL_THUNK)

#define F3D_GL_NAME(name) #name,
static const char *const f3d_gl_names[] = {F3D_GL_EXPORTS(F3D_GL_NAME)};
#define F3D_GL_SLOT(name) &__imp_##name,
static void **const f3d_gl_slots[] = {F3D_GL_EXPORTS(F3D_GL_SLOT)};

size_t f3d_gl_import_bind(F3dGlImportResolve resolve, void *context)
{
    size_t bound = 0;
    for (size_t i = 0; i < sizeof f3d_gl_names / sizeof *f3d_gl_names; i++) {
        void *address = resolve ? resolve(f3d_gl_names[i], context) : NULL;
        *f3d_gl_slots[i] = address ? address : (void *)f3d_gl_unbound;
        bound += address != NULL;
    }
    return bound;
}

size_t f3d_gl_import_count(void) { return sizeof f3d_gl_names / sizeof *f3d_gl_names; }

const char *f3d_gl_import_name(size_t index) { return index < f3d_gl_import_count() ? f3d_gl_names[index] : NULL; }
