// SPDX-License-Identifier: GPL-3.0-or-later
// The OpenGL capability gate: a host below OpenGL 3.0 or without the core entry points is refused with a message,
// before any Fast3D call can reach a NULL function pointer.
#include "../fast3d/f3d_gl_caps.h"
#include <assert.h>

static const char *absent;
static void *loader(const char *name, void *context)
{
    (void)context;
    if (absent && !strcmp(name, absent))
        return NULL;
    return (void *)loader;
}
static void *loader_none(const char *name, void *context)
{
    (void)name;
    (void)context;
    return NULL;
}

static void version_cases(void)
{
    int major = -1, minor = -1;
    bool es = true;
    assert(f3d_gl_parse_version("3.3.0 NVIDIA 551.23", &major, &minor, &es) && major == 3 && minor == 3 && !es);
    assert(f3d_gl_parse_version("4.6.0", &major, &minor, &es) && major == 4 && minor == 6 && !es);
    assert(f3d_gl_parse_version("4.1 Metal - 88", &major, &minor, &es) && major == 4 && minor == 1);
    assert(f3d_gl_parse_version("OpenGL ES 3.0 Mesa 23", &major, &minor, &es) && major == 3 && minor == 0 && es);
    assert(f3d_gl_parse_version("1.1.0", &major, &minor, &es) && major == 1 && minor == 1 && !es);
    assert(!f3d_gl_parse_version(NULL, &major, &minor, &es));
    assert(!f3d_gl_parse_version("", &major, &minor, &es));
    assert(!f3d_gl_parse_version("garbage", &major, &minor, &es));

    assert(f3d_gl_version_supported("3.0"));
    assert(f3d_gl_version_supported("3.3.0"));
    assert(f3d_gl_version_supported("4.6.0"));
    assert(f3d_gl_version_supported("10.0.0"));
    assert(f3d_gl_version_supported("OpenGL ES 3.0"));
    assert(f3d_gl_version_supported("OpenGL ES 3.2 V@0502.0"));
    assert(!f3d_gl_version_supported("1.1.0"));
    assert(!f3d_gl_version_supported("2.1 Mesa"));
    assert(!f3d_gl_version_supported("OpenGL ES 2.0"));
    assert(!f3d_gl_version_supported("OpenGL ES-CM 1.1"));
    assert(!f3d_gl_version_supported(NULL));
    assert(!f3d_gl_version_supported("?"));
}

static void check_cases(void)
{
    char missing[64];
    absent = NULL;
    assert(f3d_gl_check("NVIDIA GeForce", "3.3.0", loader, NULL, missing, sizeof missing) == F3D_GL_OK);
    assert(f3d_gl_check("Mesa Intel", "4.6.0", loader, NULL, missing, sizeof missing) == F3D_GL_OK);
    assert(f3d_gl_check("Mali", "OpenGL ES 3.0", loader, NULL, missing, sizeof missing) == F3D_GL_OK);
    // The version is judged first: the GDI driver has neither.
    assert(f3d_gl_check("GDI Generic", "1.1.0", loader_none, NULL, missing, sizeof missing) == F3D_GL_OLD_VERSION);
    assert(f3d_gl_check("GDI Generic", "1.1.0", loader, NULL, missing, sizeof missing) == F3D_GL_OLD_VERSION);
    assert(f3d_gl_check(NULL, NULL, loader, NULL, missing, sizeof missing) == F3D_GL_OLD_VERSION);

    // Every required entry point, one at a time, is refused by name.
    size_t n = 0;
    for (; f3d_gl_required_procs[n]; n++) {
        absent = f3d_gl_required_procs[n];
        assert(f3d_gl_check("Driver", "3.3.0", loader, NULL, missing, sizeof missing) == F3D_GL_MISSING_PROC);
        assert(!strcmp(missing, absent));
    }
    assert(n >= 20);
    absent = NULL;
    assert(f3d_gl_check("Driver", "4.6.0", loader_none, NULL, missing, sizeof missing) == F3D_GL_MISSING_PROC);
    assert(!strcmp(missing, "glCreateShader"));
    // The names the crash report showed must all be required.
    const char *const named[] = {"glCreateShader", "glCreateProgram", "glGenFramebuffers", "glBindFramebuffer",
                                 "glGenBuffers", "glBindBuffer", "glActiveTexture"};
    for (size_t i = 0; i < sizeof named / sizeof *named; i++) {
        bool found = false;
        for (size_t j = 0; f3d_gl_required_procs[j]; j++)
            found = found || !strcmp(named[i], f3d_gl_required_procs[j]);
        assert(found);
    }
}

static void label_and_layers(void)
{
    char label[128];
    f3d_gl_driver_label("GDI Generic", "1.1.0", label, sizeof label);
    assert(!strcmp(label, "GDI Generic 1.1.0"));
    f3d_gl_driver_label("NVIDIA GeForce RTX 4070", "3.3.0 NVIDIA 551.23", label, sizeof label);
    assert(!strcmp(label, "NVIDIA GeForce RTX 4070 3.3.0"));
    f3d_gl_driver_label(NULL, NULL, label, sizeof label);
    assert(!strcmp(label, "unknown renderer unknown version"));
    f3d_gl_driver_label("GDI Generic", "1.1.0", label, 8);
    assert(strlen(label) == 7);

    assert(!strcmp(f3d_gl_translation_layer("D3D12 (NVIDIA GeForce)", "4.6 (Compatibility Profile) Mesa 24.1"), "Mesa D3D12"));
    assert(!strcmp(f3d_gl_translation_layer("ANGLE (NVIDIA)", "OpenGL ES 3.0 (ANGLE 2.1)"), "ANGLE"));
    assert(!strcmp(f3d_gl_translation_layer("llvmpipe (LLVM 15)", "4.5 (Core Profile) Mesa 23"), "Mesa"));
    assert(!f3d_gl_translation_layer("NVIDIA GeForce RTX 4070", "4.6.0 NVIDIA 551.23"));
    assert(!f3d_gl_translation_layer("GDI Generic", "1.1.0"));
    assert(!f3d_gl_translation_layer(NULL, NULL));
    // A layer never rejects a driver that reports 3.0 or newer.
    assert(f3d_gl_version_supported("4.6 (Compatibility Profile) Mesa 24.1"));
    assert(f3d_gl_version_supported("OpenGL ES 3.0 (ANGLE 2.1)"));
}

static void message_cases(void)
{
    char text[1024];
    f3d_gl_format_error(F3D_GL_OLD_VERSION, "GDI Generic", "1.1.0", NULL, true, text, sizeof text);
    assert(strstr(text, "MonkeyWars requires OpenGL 3.0 or newer"));
    assert(strstr(text, "GDI Generic 1.1.0"));
    assert(strstr(text, "update your graphics drivers"));
    assert(strstr(text, "Compatibility Pack"));
    f3d_gl_format_error(F3D_GL_OLD_VERSION, "llvmpipe", "2.1 Mesa", NULL, false, text, sizeof text);
    assert(strstr(text, "llvmpipe 2.1"));
    assert(strstr(text, "update your graphics drivers"));
    assert(!strstr(text, "Compatibility Pack"));
    f3d_gl_format_error(F3D_GL_MISSING_PROC, "Odd GPU", "3.3.0", "glGenFramebuffers", false, text, sizeof text);
    assert(strstr(text, "glGenFramebuffers"));
    assert(strstr(text, "Odd GPU 3.3.0"));
    assert(strstr(text, "OpenGL 3.0 or newer"));
    // The one-line log diagnostic names the renderer and version.
    f3d_gl_format_log(F3D_GL_OLD_VERSION, "GDI Generic", "1.1.0", NULL, text, sizeof text);
    assert(!strcmp(text, "boot-gl: unsupported OpenGL: renderer=GDI Generic version=1.1.0 (OpenGL 3.0 or newer is required)"));
    f3d_gl_format_log(F3D_GL_MISSING_PROC, "Odd GPU", "3.3.0", "glBindBuffer", text, sizeof text);
    assert(strstr(text, "renderer=Odd GPU version=3.3.0"));
    assert(strstr(text, "missing glBindBuffer"));
    // Truncation never overruns.
    char small[16];
    f3d_gl_format_error(F3D_GL_OLD_VERSION, "GDI Generic", "1.1.0", NULL, true, small, sizeof small);
    assert(strlen(small) == sizeof small - 1);
}

// The software fallback: the system library first, the bundled software library only when asked for or when the system
// library cannot run the renderer, and never twice.
static void fallback_cases(void)
{
    assert(f3d_gl_first_library(false, true) == F3D_GL_LIBRARY_SYSTEM);
    assert(f3d_gl_first_library(false, false) == F3D_GL_LIBRARY_SYSTEM);
    assert(f3d_gl_first_library(true, true) == F3D_GL_LIBRARY_SOFTWARE);
    // r_renderer software without the bundle still opens the system library rather than nothing.
    assert(f3d_gl_first_library(true, false) == F3D_GL_LIBRARY_SYSTEM);

    // A system driver that passes is kept: a hardware GPU is never replaced by the software library.
    assert(f3d_gl_next_step(true, F3D_GL_OK, F3D_GL_LIBRARY_SYSTEM, true) == F3D_GL_STEP_RUN);
    assert(f3d_gl_next_step(true, F3D_GL_OK, F3D_GL_LIBRARY_SYSTEM, false) == F3D_GL_STEP_RUN);
    assert(f3d_gl_next_step(true, F3D_GL_OK, F3D_GL_LIBRARY_SOFTWARE, true) == F3D_GL_STEP_RUN);
    // GDI Generic 1.1.0, a missing entry point or no context at all moves to the bundled software library.
    assert(f3d_gl_next_step(true, F3D_GL_OLD_VERSION, F3D_GL_LIBRARY_SYSTEM, true) == F3D_GL_STEP_RETRY_SOFTWARE);
    assert(f3d_gl_next_step(true, F3D_GL_MISSING_PROC, F3D_GL_LIBRARY_SYSTEM, true) == F3D_GL_STEP_RETRY_SOFTWARE);
    assert(f3d_gl_next_step(false, F3D_GL_OK, F3D_GL_LIBRARY_SYSTEM, true) == F3D_GL_STEP_RETRY_SOFTWARE);
    // Without the bundle, or when the software library itself fails, the host is refused with the dialog.
    assert(f3d_gl_next_step(true, F3D_GL_OLD_VERSION, F3D_GL_LIBRARY_SYSTEM, false) == F3D_GL_STEP_REFUSE);
    assert(f3d_gl_next_step(false, F3D_GL_OK, F3D_GL_LIBRARY_SYSTEM, false) == F3D_GL_STEP_REFUSE);
    assert(f3d_gl_next_step(true, F3D_GL_OLD_VERSION, F3D_GL_LIBRARY_SOFTWARE, true) == F3D_GL_STEP_REFUSE);
    assert(f3d_gl_next_step(false, F3D_GL_OK, F3D_GL_LIBRARY_SOFTWARE, true) == F3D_GL_STEP_REFUSE);

    char line[512];
    f3d_gl_format_fallback(true, "GDI Generic", "1.1.0", "C:\\Games\\MonkeyWars\\software\\opengl32.dll", line,
                           sizeof line);
    assert(!strcmp(line, "boot-gl: the system OpenGL (GDI Generic 1.1.0) cannot run MonkeyWars; using the software "
                         "OpenGL C:\\Games\\MonkeyWars\\software\\opengl32.dll"));
    f3d_gl_format_fallback(false, NULL, NULL, "C:\\MW\\software\\opengl32.dll", line, sizeof line);
    assert(!strcmp(line, "boot-gl: the system OpenGL opened no context; using the software OpenGL "
                         "C:\\MW\\software\\opengl32.dll"));
    f3d_gl_format_fallback(false, NULL, NULL, NULL, line, sizeof line);
    assert(!strcmp(line, "boot-gl: the system OpenGL opened no context; using the software OpenGL ?"));
    char small[12];
    f3d_gl_format_fallback(true, "GDI Generic", "1.1.0", "x", small, sizeof small);
    assert(strlen(small) == sizeof small - 1);
}

int main(void)
{
    version_cases();
    check_cases();
    label_and_layers();
    message_cases();
    fallback_cases();
    return 0;
}
