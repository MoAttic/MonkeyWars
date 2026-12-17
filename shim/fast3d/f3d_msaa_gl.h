// SPDX-License-Identifier: GPL-3.0-or-later
// Runtime probe and entry points for multisampled textures and per-sample masking (OpenGL 3.2 and OpenGL ES 3.1).
// The includer has the GL or GLES3 header in scope before this file.
#pragma once
#include "f3d_gl_caps.h"
#include <SDL3/SDL_video.h>
#include <algorithm>

#ifndef GL_TEXTURE_2D_MULTISAMPLE
#define GL_TEXTURE_2D_MULTISAMPLE 0x9100
#endif
#ifndef GL_TEXTURE_BINDING_2D_MULTISAMPLE
#define GL_TEXTURE_BINDING_2D_MULTISAMPLE 0x9104
#endif
#ifndef GL_MAX_COLOR_TEXTURE_SAMPLES
#define GL_MAX_COLOR_TEXTURE_SAMPLES 0x910E
#endif
#ifndef GL_MAX_DEPTH_TEXTURE_SAMPLES
#define GL_MAX_DEPTH_TEXTURE_SAMPLES 0x910F
#endif
#ifndef GL_SAMPLE_MASK
#define GL_SAMPLE_MASK 0x8E51
#endif

#ifdef USE_OPENGLES
#define N64C_MSAA_GL_CALL GL_APIENTRY
#elif defined(APIENTRY)
#define N64C_MSAA_GL_CALL APIENTRY
#else
#define N64C_MSAA_GL_CALL
#endif

namespace N64c {
// Multisample texture storage and sampler2DMS require OpenGL 3.2 or OpenGL ES 3.1.
inline bool F3dMsaaVersionSupported(const char* version)
{
    int major = 0, minor = 0;
    bool es = false;
    if (!f3d_gl_parse_version(version, &major, &minor, &es)) return false;
    if (es) return major > 3 || (major == 3 && minor >= 1);
    return major > 3 || (major == 3 && minor >= 2);
}

// Per-sample fragment shading (gl_SampleID) is core in OpenGL 4.0 and OpenGL ES 3.2.
inline bool F3dSampleShadingVersionSupported(const char* version)
{
    int major = 0, minor = 0;
    bool es = false;
    if (!f3d_gl_parse_version(version, &major, &minor, &es)) return false;
    if (es) return major > 3 || (major == 3 && minor >= 2);
    return major >= 4;
}

// glInvalidateFramebuffer is core in OpenGL 4.3 and OpenGL ES 3.0.
inline bool F3dInvalidateVersionSupported(const char* version)
{
    int major = 0, minor = 0;
    bool es = false;
    if (!f3d_gl_parse_version(version, &major, &minor, &es)) return false;
    if (es) return major >= 3;
    return major > 4 || (major == 4 && minor >= 3);
}

class F3dMsaaGl {
  public:
    using Tex2DMultisampleFn = void(N64C_MSAA_GL_CALL*)(GLenum, GLsizei, GLenum, GLsizei, GLsizei, GLboolean);
    using SampleMaskiFn = void(N64C_MSAA_GL_CALL*)(GLuint, GLbitfield);

    bool Init()
    {
        if (probed) return available;
        probed = true;
        available = false;
        sample_shading = false;
        max_samples = 0;
        const char* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
        if (!F3dMsaaVersionSupported(version)) return false;
#ifdef USE_OPENGLES
        tex_2d_ms = reinterpret_cast<Tex2DMultisampleFn>(SDL_GL_GetProcAddress("glTexStorage2DMultisample"));
#else
        tex_2d_ms = reinterpret_cast<Tex2DMultisampleFn>(SDL_GL_GetProcAddress("glTexImage2DMultisample"));
#endif
        sample_mask_i = reinterpret_cast<SampleMaskiFn>(SDL_GL_GetProcAddress("glSampleMaski"));
        if (!tex_2d_ms || !sample_mask_i) return false;

        GLint color_samples = 0, depth_samples = 0;
        glGetIntegerv(GL_MAX_COLOR_TEXTURE_SAMPLES, &color_samples);
        glGetIntegerv(GL_MAX_DEPTH_TEXTURE_SAMPLES, &depth_samples);
        max_samples = std::min(std::min(color_samples, depth_samples), 32);
        available = max_samples > 1;
        sample_shading = available && F3dSampleShadingVersionSupported(version);
        return available;
    }

    bool Supported(int samples)
    {
        return Init() && samples > 1 && samples <= max_samples;
    }

    bool SampleShadingSupported()
    {
        return Init() && sample_shading;
    }

    int MaxSamples()
    {
        return Init() ? max_samples : 0;
    }

    // Simulates a context without GL 3.2 or GLES 3.1 multisample texture support so fallback paths stay testable.
    void ForceUnsupported()
    {
        probed = true;
        available = false;
        sample_shading = false;
        max_samples = 0;
        tex_2d_ms = nullptr;
        sample_mask_i = nullptr;
    }

    // Simulates a GL 3.2 / GLES 3.1 context without per-sample gl_SampleID shading so the glSampleMaski path stays testable.
    void ForceSampleShadingUnsupported()
    {
        Init();
        sample_shading = false;
    }

    void Reset() { *this = {}; }

    // Allocates fixed-sample-location storage on GL_TEXTURE_2D_MULTISAMPLE. Leaves texture bound there.
    // Callers generate a fresh texture name when resizing or changing sample count (GLES 3.1 storage is immutable).
    void AllocateTexture(GLuint texture, int samples, GLenum internal_format, int width, int height) const
    {
        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, texture);
        tex_2d_ms(GL_TEXTURE_2D_MULTISAMPLE, samples, internal_format, width, height, GL_TRUE);
    }

    void SetSampleMask(GLbitfield mask) const { sample_mask_i(0, mask); }

  private:
    bool probed = false;
    bool available = false;
    bool sample_shading = false;
    int max_samples = 0;
    Tex2DMultisampleFn tex_2d_ms = nullptr;
    SampleMaskiFn sample_mask_i = nullptr;
};
} // namespace N64c
