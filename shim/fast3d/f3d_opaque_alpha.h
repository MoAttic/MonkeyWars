// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <SDL3/SDL.h>
#include <cstdint>

// Android composites the game's window surface (RGBA8888, SurfaceView) with its alpha channel, and on OpenGL ES the
// game's framebuffers are RGBA too (f3d_gles_rgba.h), so a pass that blends leaves alpha below one in the pixels it
// touched. The compositor then shows the black behind the window through them: a thin dark seam along the edge of
// such a draw, the left edge line of the Galaxy S21 Ultra report. Desktop windows show RGB alone, which is why only the
// phone showed it. The picture is opaque, so before every swap the whole drawable's alpha is written to one and its
// colour is left as it is. The GL entry points come in a table so the step is the same on GL and GLES and a unit test
// can fake them.
namespace N64c {
struct OpaqueAlphaGl {
    using Enum = unsigned int;
    using Boolean = unsigned char;
    using Bitfield = unsigned int;
    void (*get_booleanv)(Enum, Boolean*) = nullptr;
    void (*get_floatv)(Enum, float*) = nullptr;
    Boolean (*is_enabled)(Enum) = nullptr;
    void (*enable)(Enum) = nullptr;
    void (*disable)(Enum) = nullptr;
    void (*color_mask)(Boolean, Boolean, Boolean, Boolean) = nullptr;
    void (*clear_color)(float, float, float, float) = nullptr;
    void (*clear)(Bitfield) = nullptr;
    bool Complete() const
    {
        return get_booleanv && get_floatv && is_enabled && enable && disable && color_mask && clear_color && clear;
    }
};

// The GL enum values the step uses, identical in OpenGL and OpenGL ES.
inline constexpr unsigned int kGlColorWritemask = 0x0C23, kGlColorClearValue = 0x0C22, kGlScissorTest = 0x0C11,
                              kGlColorBufferBit = 0x00004000;

// Writes alpha one over the whole bound draw framebuffer: only the alpha channel is written, the scissor test is off
// for the clear, and the colour mask, the clear colour and the scissor test are left as they were.
inline bool OpaqueAlpha(const OpaqueAlphaGl& gl)
{
    if (!gl.Complete())
        return false;
    OpaqueAlphaGl::Boolean mask[4] = {1, 1, 1, 1};
    float clear[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    gl.get_booleanv(kGlColorWritemask, mask);
    gl.get_floatv(kGlColorClearValue, clear);
    const bool scissor = gl.is_enabled(kGlScissorTest) != 0;
    if (scissor)
        gl.disable(kGlScissorTest);
    gl.color_mask(0, 0, 0, 1);
    gl.clear_color(0.0f, 0.0f, 0.0f, 1.0f);
    gl.clear(kGlColorBufferBit);
    gl.color_mask(mask[0], mask[1], mask[2], mask[3]);
    gl.clear_color(clear[0], clear[1], clear[2], clear[3]);
    if (scissor)
        gl.enable(kGlScissorTest);
    return true;
}

// The table from the current context (SDL_GL_GetProcAddress), looked up once per process.
inline const OpaqueAlphaGl& OpaqueAlphaGlCurrent()
{
    static const OpaqueAlphaGl table = [] {
        OpaqueAlphaGl gl;
        gl.get_booleanv = reinterpret_cast<decltype(gl.get_booleanv)>(SDL_GL_GetProcAddress("glGetBooleanv"));
        gl.get_floatv = reinterpret_cast<decltype(gl.get_floatv)>(SDL_GL_GetProcAddress("glGetFloatv"));
        gl.is_enabled = reinterpret_cast<decltype(gl.is_enabled)>(SDL_GL_GetProcAddress("glIsEnabled"));
        gl.enable = reinterpret_cast<decltype(gl.enable)>(SDL_GL_GetProcAddress("glEnable"));
        gl.disable = reinterpret_cast<decltype(gl.disable)>(SDL_GL_GetProcAddress("glDisable"));
        gl.color_mask = reinterpret_cast<decltype(gl.color_mask)>(SDL_GL_GetProcAddress("glColorMask"));
        gl.clear_color = reinterpret_cast<decltype(gl.clear_color)>(SDL_GL_GetProcAddress("glClearColor"));
        gl.clear = reinterpret_cast<decltype(gl.clear)>(SDL_GL_GetProcAddress("glClear"));
        return gl;
    }();
    return table;
}
} // namespace N64c
