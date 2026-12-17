// SPDX-License-Identifier: GPL-3.0-or-later
#define SDL_USE_BUILTIN_OPENGL_DEFINITIONS
#define GL_GLEXT_PROTOTYPES
#include <SDL3/SDL_egl.h>
#include <SDL3/SDL_opengl.h>
#include "../fast3d/f3d_area_blit.h"
#include <array>
#include <cstdio>
#include <cstdlib>

static void check(bool ok, const char* what)
{
    if (!ok) {
        std::fprintf(stderr, "%s: EGL %x GL %x\n", what, eglGetError(), glGetError());
        std::exit(1);
    }
}

int main()
{
    auto display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    check(eglInitialize(display, nullptr, nullptr), "initialize EGL");
    check(eglBindAPI(EGL_OPENGL_API), "bind OpenGL");
    const EGLint config_attributes[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
                                       EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE};
    EGLConfig config;
    EGLint count;
    check(eglChooseConfig(display, config_attributes, &config, 1, &count) && count, "choose config");
    const EGLint surface_attributes[] = {EGL_WIDTH, 3, EGL_HEIGHT, 4, EGL_NONE};
    auto surface = eglCreatePbufferSurface(display, config, surface_attributes);
    const EGLint context_attributes[] = {EGL_CONTEXT_MAJOR_VERSION_KHR, 3, EGL_CONTEXT_MINOR_VERSION_KHR, 3, EGL_NONE};
    auto context = eglCreateContext(display, config, EGL_NO_CONTEXT, context_attributes);
    check(eglMakeCurrent(display, surface, surface, context), "make current");

    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    std::array<unsigned char, 3 * 4 * 4> source{};
    for (unsigned i = 0; i < source.size(); ++i)
        source[i] = (i / 12) % 2 ? 184 : 160;
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 3, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, source.data());

    N64c::F3dAreaBlit blit;
    std::array<unsigned char, 3 * 4 * 4> output{};
    check(blit.Draw(texture, {0, 0, 3, 4}, {0, 0, 3, 4}, false), "raw VI draw");
    glReadPixels(0, 0, 3, 4, GL_RGBA, GL_UNSIGNED_BYTE, output.data());
    check(output[16] == 184 && output[28] == 160, "raw pair preserves 24 levels of contrast");
    check(blit.Draw(texture, {0, 0, 3, 4}, {0, 0, 3, 4}, false, true), "restored VI draw");
    glReadPixels(0, 0, 3, 4, GL_RGBA, GL_UNSIGNED_BYTE, output.data());
    check(glGetError() == GL_NO_ERROR, "read output");
    check(output[16] == 178 && output[28] == 166, "restoration halves adjacent row contrast");
    blit.Destroy();
    glDeleteTextures(1, &texture);
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroyContext(display, context);
    eglDestroySurface(display, surface);
    eglTerminate(display);
    std::puts("VI restoration: raw and restored dither pair passed");
}
