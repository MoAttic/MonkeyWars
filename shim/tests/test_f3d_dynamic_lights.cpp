// SPDX-License-Identifier: GPL-3.0-or-later
// Compiles and links patched Fast3D dynamic lighting shaders under Desktop OpenGL or OpenGL ES 3.0,
// verifies BeginDynamicLightFrame uniform packing, and checks GPU readback for wall-mine grazing wrap
// illumination and per-light shadow casting control.
#include "../fast3d/f3d_dynamic_lights.h"
#include "../fast3d/f3d_opaque_alpha.h"
#include <cstdlib>
extern "C" {
#include "../gfx/n64c_particle_lights.h"
}
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static int failures, checks;
#define CHECK(c)                                                              \
    do {                                                                      \
        ++checks;                                                             \
        if (!(c)) {                                                           \
            ++failures;                                                       \
            std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c);         \
        }                                                                     \
    } while (0)

constexpr int kW = 64, kH = 64;

static GLuint (*pCreateShader)(GLenum);
static void (*pShaderSource)(GLuint, GLsizei, const GLchar* const*, const GLint*);
static void (*pCompileShader)(GLuint);
static void (*pGetShaderiv)(GLuint, GLenum, GLint*);
static void (*pGetShaderInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*);
static void (*pDeleteShader)(GLuint);
static GLuint (*pCreateProgram)(void);
static void (*pAttachShader)(GLuint, GLuint);
static void (*pLinkProgram)(GLuint);
static void (*pGetProgramiv)(GLuint, GLenum, GLint*);
static void (*pGetProgramInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*);
static void (*pDeleteProgram)(GLuint);
static void (*pUseProgram)(GLuint);
static GLint (*pGetAttribLocation)(GLuint, const GLchar*);
static GLint (*pGetUniformLocation)(GLuint, const GLchar*);
static void (*pUniform1i)(GLint, GLint);
static void (*pUniform3fv)(GLint, GLsizei, const GLfloat*);
static void (*pUniform4fv)(GLint, GLsizei, const GLfloat*);
static void (*pGenVertexArrays)(GLsizei, GLuint*);
static void (*pBindVertexArray)(GLuint);
static void (*pDeleteVertexArrays)(GLsizei, const GLuint*);
static void (*pGenBuffers)(GLsizei, GLuint*);
static void (*pBindBuffer)(GLenum, GLuint);
static void (*pBufferData)(GLenum, GLsizeiptr, const void*, GLenum);
static void (*pDeleteBuffers)(GLsizei, const GLuint*);
static void (*pEnableVertexAttribArray)(GLuint);
static void (*pVertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*);
static void (*pViewport)(GLint, GLint, GLsizei, GLsizei);
static void (*pClearColor)(GLfloat, GLfloat, GLfloat, GLfloat);
static void (*pClear)(GLbitfield);
static void (*pDrawArrays)(GLenum, GLint, GLsizei);
static void (*pReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*);
static GLenum (*pGetError)(void);
static const GLubyte* (*pGetString)(GLenum);

template <typename T> static void load_gl(T& fn, const char* name)
{
    fn = reinterpret_cast<T>(SDL_GL_GetProcAddress(name));
}

static GLuint compile_stage(GLenum type, const std::string& src, const char* label)
{
    GLuint sh = pCreateShader(type);
    const GLchar* ptr = src.c_str();
    const GLint len = static_cast<GLint>(src.size());
    pShaderSource(sh, 1, &ptr, &len);
    pCompileShader(sh);
    GLint ok = 0;
    pGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024] = {};
        pGetShaderInfoLog(sh, sizeof log, nullptr, log);
        std::fprintf(stderr, "%s compile error: %s\n", label, log);
        pDeleteShader(sh);
        return 0;
    }
    return sh;
}

static GLuint build_program(const char* label)
{
#ifdef USE_OPENGLES
    std::string vs =
        "#version 300 es\n"
        "in vec4 aVtxPos;\n"
        "void main() {\n"
        "    gl_Position = aVtxPos;\n"
        "}\n";
    std::string fs =
        "#version 300 es\n"
        "precision highp float;\n"
        "out vec4 vOutColor;\n"
        "void main() {\n"
        "    vec3 texel = vec3(0.25, 0.25, 0.25);\n"
        "    texel = clamp(texel, 0.0, 1.0);\n"
        "    vOutColor = vec4(texel, 1.0);\n"
        "}\n";
#else
    std::string vs =
        "#version 120\n"
        "attribute vec4 aVtxPos;\n"
        "void main() {\n"
        "    gl_Position = aVtxPos;\n"
        "}\n";
    std::string fs =
        "#version 120\n"
        "void main() {\n"
        "    vec3 texel = vec3(0.25, 0.25, 0.25);\n"
        "    texel = clamp(texel, 0.0, 1.0);\n"
        "    gl_FragColor = vec4(texel, 1.0);\n"
        "}\n";
#endif
    CHECK(N64c::PatchVertexShaderDynamicLights(vs));
    CHECK(N64c::PatchFragmentShaderDynamicLights(fs));
    CHECK(fs.find("uniform vec4 uDynLightParams[16];") != std::string::npos);

    GLuint vsh = compile_stage(GL_VERTEX_SHADER, vs, label);
    GLuint fsh = compile_stage(GL_FRAGMENT_SHADER, fs, label);
    if (!vsh || !fsh) {
        if (vsh) pDeleteShader(vsh);
        if (fsh) pDeleteShader(fsh);
        return 0;
    }
    GLuint prg = pCreateProgram();
    pAttachShader(prg, vsh);
    pAttachShader(prg, fsh);
    pLinkProgram(prg);
    pDeleteShader(vsh);
    pDeleteShader(fsh);
    GLint ok = 0;
    pGetProgramiv(prg, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024] = {};
        pGetProgramInfoLog(prg, sizeof log, nullptr, log);
        std::fprintf(stderr, "%s link error: %s\n", label, log);
        pDeleteProgram(prg);
        return 0;
    }
    return prg;
}

static void verify_begin_frame_packing()
{
    const N64cParticleLight* mine = n64c_particle_light(1034);
    const N64cParticleLight* spark = n64c_particle_light(1283);
    CHECK(mine != nullptr && spark != nullptr);

    n64c_lights_reset();
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    n64c_lights_add_ex(10.0f, 20.0f, -30.0f, mine->radius, mine->tint[0], mine->tint[1], mine->tint[2],
                       mine->intensity, mine->falloff, mine->wrap, mine->spec_scale, mine->flags);
    n64c_lights_add_ex(100.0f, 20.0f, -30.0f, spark->radius, spark->tint[0], spark->tint[1], spark->tint[2],
                       spark->intensity, spark->falloff, spark->wrap, spark->spec_scale, spark->flags);
    n64c_lights_commit_frame();

    N64c::BeginDynamicLightFrame();
    CHECK(N64c::g_dyn_light_count == 2);
    CHECK(std::fabs(N64c::g_dyn_params[0] - mine->falloff) < 1e-3f);
    CHECK(std::fabs(N64c::g_dyn_params[1] - 1.0f) < 1e-3f); /* shadow-casting */
    CHECK(std::fabs(N64c::g_dyn_params[2] - mine->wrap) < 1e-3f);
    CHECK(std::fabs(N64c::g_dyn_params[3] - mine->spec_scale) < 1e-3f);
    CHECK(std::fabs(N64c::g_dyn_params[4] - spark->falloff) < 1e-3f);
    CHECK(std::fabs(N64c::g_dyn_params[5] - 0.0f) < 1e-3f); /* sparks do not cast shadows */
    N64c::EndDynamicLightFrame();
}

/* The red hammer glow (a viewmodel light) reaches the first person weapon pass and nothing else: the world, other
 * characters and the third person model of the player holding it take only the world lights. The viewmodel light is
 * added first and still packs after the world light, so the world draws' count stops before it. */
static void verify_viewmodel_light_scope()
{
    const N64cHeldWeaponLight* hammer = n64c_held_weapon_light(0);
    const N64cParticleLight* glow = n64c_held_weapon_light_profile(hammer, 4);
    const N64cParticleLight* mine = n64c_particle_light(1034);
    CHECK(glow != nullptr && mine != nullptr && (glow->flags & N64C_LIGHT_VIEWMODEL) != 0);
    if (!glow || !mine)
        return;

    n64c_lights_reset();
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    n64c_lights_add_ex(0.0f, 40.0f, -10.0f, glow->radius, glow->tint[0], glow->tint[1], glow->tint[2],
                       glow->intensity, glow->falloff, glow->wrap, glow->spec_scale, glow->flags);
    n64c_lights_add_ex(300.0f, 20.0f, -30.0f, mine->radius, mine->tint[0], mine->tint[1], mine->tint[2],
                       mine->intensity, mine->falloff, mine->wrap, mine->spec_scale, mine->flags);
    n64c_lights_commit_frame();

    N64c::BeginDynamicLightFrame();
    CHECK(N64c::g_dyn_light_count == 2);
    CHECK(N64c::g_dyn_world_light_count == 1);
    CHECK(N64c::DynamicLightCount(false) == 1);
    CHECK(N64c::DynamicLightCount(true) == 2);
    /* Slot 0, the only one a world or character draw reads, is the mine. The red glow is slot 1. */
    CHECK(std::fabs(N64c::g_dyn_pos_rad[0] - 300.0f) < 1e-3f);
    CHECK(std::fabs(N64c::g_dyn_pos_rad[4] - 0.0f) < 1e-3f && std::fabs(N64c::g_dyn_pos_rad[5] - 40.0f) < 1e-3f);
    CHECK(N64c::g_dyn_col_int[4] > 0.9f && N64c::g_dyn_col_int[5] < 0.2f);
    N64c::EndDynamicLightFrame();

    /* A frame holding only the hammer glow lights nothing outside the weapon pass. */
    n64c_lights_reset();
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    n64c_lights_add_ex(0.0f, 40.0f, -10.0f, glow->radius, glow->tint[0], glow->tint[1], glow->tint[2],
                       glow->intensity, glow->falloff, glow->wrap, glow->spec_scale, glow->flags);
    n64c_lights_commit_frame();
    N64c::BeginDynamicLightFrame();
    CHECK(N64c::DynamicLightCount(false) == 0 && N64c::DynamicLightCount(true) == 1);
    N64c::EndDynamicLightFrame();
    n64c_lights_reset();
}

/* The window seal before every swap (f3d_opaque_alpha.h): an RGBA8 framebuffer whose pixels a blend left at alpha 64
 * (as the GLES surfaces and the Android RGBA8888 window keep it) comes out at alpha 255 with its colour untouched, a
 * scissor box set by the last draw does not limit it, and the colour mask, clear colour and scissor test come back. */
static_assert(N64c::kGlColorWritemask == GL_COLOR_WRITEMASK && N64c::kGlColorClearValue == GL_COLOR_CLEAR_VALUE &&
                  N64c::kGlScissorTest == GL_SCISSOR_TEST && N64c::kGlColorBufferBit == GL_COLOR_BUFFER_BIT,
              "the opaque alpha step names the GL enums");
static void verify_opaque_alpha()
{
    void (*gen_framebuffers)(GLsizei, GLuint*) = nullptr;
    void (*bind_framebuffer)(GLenum, GLuint) = nullptr;
    void (*gen_renderbuffers)(GLsizei, GLuint*) = nullptr;
    void (*bind_renderbuffer)(GLenum, GLuint) = nullptr;
    void (*renderbuffer_storage)(GLenum, GLenum, GLsizei, GLsizei) = nullptr;
    void (*framebuffer_renderbuffer)(GLenum, GLenum, GLenum, GLuint) = nullptr;
    void (*delete_framebuffers)(GLsizei, const GLuint*) = nullptr;
    void (*delete_renderbuffers)(GLsizei, const GLuint*) = nullptr;
    void (*scissor)(GLint, GLint, GLsizei, GLsizei) = nullptr;
    load_gl(gen_framebuffers, "glGenFramebuffers");
    load_gl(bind_framebuffer, "glBindFramebuffer");
    load_gl(gen_renderbuffers, "glGenRenderbuffers");
    load_gl(bind_renderbuffer, "glBindRenderbuffer");
    load_gl(renderbuffer_storage, "glRenderbufferStorage");
    load_gl(framebuffer_renderbuffer, "glFramebufferRenderbuffer");
    load_gl(delete_framebuffers, "glDeleteFramebuffers");
    load_gl(delete_renderbuffers, "glDeleteRenderbuffers");
    load_gl(scissor, "glScissor");
    const N64c::OpaqueAlphaGl& gl = N64c::OpaqueAlphaGlCurrent();
    CHECK(gl.Complete() && gen_framebuffers && bind_framebuffer && gen_renderbuffers && renderbuffer_storage &&
          framebuffer_renderbuffer && scissor);
    if (!gl.Complete() || !gen_framebuffers || !renderbuffer_storage || !scissor)
        return;
    GLuint fbo = 0, rb = 0;
    gen_framebuffers(1, &fbo);
    gen_renderbuffers(1, &rb);
    bind_renderbuffer(GL_RENDERBUFFER, rb);
    renderbuffer_storage(GL_RENDERBUFFER, GL_RGBA8, 8, 8);
    bind_framebuffer(GL_FRAMEBUFFER, fbo);
    framebuffer_renderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb);
    pViewport(0, 0, 8, 8);
    gl.clear_color(0.2f, 0.4f, 0.6f, 0.25f);
    gl.clear(GL_COLOR_BUFFER_BIT);
    gl.enable(GL_SCISSOR_TEST);
    scissor(4, 0, 4, 8);           /* the last draw's scissor covers only the right half */
    gl.color_mask(1, 1, 1, 0);     /* and left the alpha channel masked */
    CHECK(N64c::OpaqueAlpha(gl));
    unsigned char left[4] = {}, right[4] = {};
    pReadPixels(0, 3, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, left);  /* the column at the left edge, outside the scissor */
    pReadPixels(7, 3, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, right);
    CHECK(left[3] == 255 && right[3] == 255);
    CHECK(std::abs((int)left[0] - 51) <= 1 && std::abs((int)left[1] - 102) <= 1 && std::abs((int)left[2] - 153) <= 1);
    GLboolean mask[4] = {};
    float clear[4] = {};
    gl.get_booleanv(GL_COLOR_WRITEMASK, mask);
    gl.get_floatv(GL_COLOR_CLEAR_VALUE, clear);
    CHECK(mask[0] && mask[1] && mask[2] && !mask[3]);
    CHECK(std::fabs(clear[3] - 0.25f) < 1e-3f && gl.is_enabled(GL_SCISSOR_TEST));
    gl.color_mask(1, 1, 1, 1);
    gl.disable(GL_SCISSOR_TEST);
    bind_framebuffer(GL_FRAMEBUFFER, 0);
    delete_framebuffers(1, &fbo);
    delete_renderbuffers(1, &rb);

    /* A missing entry point is reported, never a crash. */
    N64c::OpaqueAlphaGl missing = gl;
    missing.clear = nullptr;
    CHECK(!N64c::OpaqueAlpha(missing));
}

int main()
{
    verify_begin_frame_packing();
    verify_viewmodel_light_scope();

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
#ifdef USE_OPENGLES
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    const char* api_label = "gles3-dyn-lights";
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    const char* api_label = "gl-dyn-lights";
#endif
    SDL_Window* window = SDL_CreateWindow(api_label, kW, kH, SDL_WINDOW_OPENGL);
    SDL_GLContext ctx = window ? SDL_GL_CreateContext(window) : nullptr;
    if (!ctx) {
        std::fprintf(stderr, "%s context: %s\n", api_label, SDL_GetError());
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    load_gl(pCreateShader, "glCreateShader");
    load_gl(pShaderSource, "glShaderSource");
    load_gl(pCompileShader, "glCompileShader");
    load_gl(pGetShaderiv, "glGetShaderiv");
    load_gl(pGetShaderInfoLog, "glGetShaderInfoLog");
    load_gl(pDeleteShader, "glDeleteShader");
    load_gl(pCreateProgram, "glCreateProgram");
    load_gl(pAttachShader, "glAttachShader");
    load_gl(pLinkProgram, "glLinkProgram");
    load_gl(pGetProgramiv, "glGetProgramiv");
    load_gl(pGetProgramInfoLog, "glGetProgramInfoLog");
    load_gl(pDeleteProgram, "glDeleteProgram");
    load_gl(pUseProgram, "glUseProgram");
    load_gl(pGetAttribLocation, "glGetAttribLocation");
    load_gl(pGetUniformLocation, "glGetUniformLocation");
    load_gl(pUniform1i, "glUniform1i");
    load_gl(pUniform3fv, "glUniform3fv");
    load_gl(pUniform4fv, "glUniform4fv");
    load_gl(pGenVertexArrays, "glGenVertexArrays");
    load_gl(pBindVertexArray, "glBindVertexArray");
    load_gl(pDeleteVertexArrays, "glDeleteVertexArrays");
    load_gl(pGenBuffers, "glGenBuffers");
    load_gl(pBindBuffer, "glBindBuffer");
    load_gl(pBufferData, "glBufferData");
    load_gl(pDeleteBuffers, "glDeleteBuffers");
    load_gl(pEnableVertexAttribArray, "glEnableVertexAttribArray");
    load_gl(pVertexAttribPointer, "glVertexAttribPointer");
    load_gl(pViewport, "glViewport");
    load_gl(pClearColor, "glClearColor");
    load_gl(pClear, "glClear");
    load_gl(pDrawArrays, "glDrawArrays");
    load_gl(pReadPixels, "glReadPixels");
    load_gl(pGetError, "glGetError");
    load_gl(pGetString, "glGetString");

    std::printf("%s context: %s\n", api_label, reinterpret_cast<const char*>(pGetString(GL_VERSION)));

    GLuint prg = build_program(api_label);
    CHECK(prg != 0);
    if (!prg) {
        SDL_GL_DestroyContext(ctx);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    // Full-screen wall quad lying on Z=0 with normal (0, 0, +1), centered at world (40, 0, 0).
    // A wall mine sits at (0, 0, 1.024) at a sharp grazing angle.
    const float quad[6 * 10] = {
        -1.0f, -1.0f, 0.0f, 1.0f,   40.0f, 0.0f, 0.0f,   0.0f, 0.0f, 1.0f,
         1.0f, -1.0f, 0.0f, 1.0f,   40.0f, 0.0f, 0.0f,   0.0f, 0.0f, 1.0f,
         1.0f,  1.0f, 0.0f, 1.0f,   40.0f, 0.0f, 0.0f,   0.0f, 0.0f, 1.0f,
        -1.0f, -1.0f, 0.0f, 1.0f,   40.0f, 0.0f, 0.0f,   0.0f, 0.0f, 1.0f,
         1.0f,  1.0f, 0.0f, 1.0f,   40.0f, 0.0f, 0.0f,   0.0f, 0.0f, 1.0f,
        -1.0f,  1.0f, 0.0f, 1.0f,   40.0f, 0.0f, 0.0f,   0.0f, 0.0f, 1.0f,
    };

    GLuint vao = 0, buf = 0;
    if (pGenVertexArrays && pBindVertexArray) {
        pGenVertexArrays(1, &vao);
        pBindVertexArray(vao);
    }
    pGenBuffers(1, &buf);
    pBindBuffer(GL_ARRAY_BUFFER, buf);
    pBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(sizeof quad), quad, GL_STATIC_DRAW);

    const GLint loc_pos = pGetAttribLocation(prg, "aVtxPos");
    const GLint loc_dpos = pGetAttribLocation(prg, "aDynPos");
    const GLint loc_dnrm = pGetAttribLocation(prg, "aDynNrm");
    CHECK(loc_pos >= 0 && loc_dpos >= 0 && loc_dnrm >= 0);

    const GLsizei stride = 10 * sizeof(float);
    pEnableVertexAttribArray(static_cast<GLuint>(loc_pos));
    pVertexAttribPointer(static_cast<GLuint>(loc_pos), 4, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(0));
    pEnableVertexAttribArray(static_cast<GLuint>(loc_dpos));
    pVertexAttribPointer(static_cast<GLuint>(loc_dpos), 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(4 * sizeof(float)));
    pEnableVertexAttribArray(static_cast<GLuint>(loc_dnrm));
    pVertexAttribPointer(static_cast<GLuint>(loc_dnrm), 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(7 * sizeof(float)));

    pUseProgram(prg);
    const GLint u_en = pGetUniformLocation(prg, "uDynEnabled");
    const GLint u_lc = pGetUniformLocation(prg, "uDynLightCount");
    const GLint u_lp = pGetUniformLocation(prg, "uDynLightPosRad");
    const GLint u_li = pGetUniformLocation(prg, "uDynLightColInt");
    const GLint u_pm = pGetUniformLocation(prg, "uDynLightParams");
    const GLint u_cc = pGetUniformLocation(prg, "uDynCasterCount");
    const GLint u_cs = pGetUniformLocation(prg, "uDynCasters");
    const GLint u_cp = pGetUniformLocation(prg, "uDynCameraPos");
    const GLint u_wp = pGetUniformLocation(prg, "uDynWeaponPass");
    CHECK(u_en >= 0 && u_lc >= 0 && u_lp >= 0 && u_li >= 0 && u_pm >= 0 && u_cc >= 0 && u_cp >= 0 && u_wp >= 0);

    const float cam_pos[3] = {40.0f, 0.0f, 100.0f};
    pUniform1i(u_en, 1);
    pUniform1i(u_lc, 1);
    pUniform3fv(u_cp, 1, cam_pos);
    pUniform1i(u_wp, 0);
    pViewport(0, 0, kW, kH);

    auto render_center_rgb = [&](const float pos_rad[4], const float col_int[4], const float params[4],
                                 int caster_count, const float* casters, uint8_t out_rgb[3]) {
        pUniform4fv(u_lp, 1, pos_rad);
        pUniform4fv(u_li, 1, col_int);
        pUniform4fv(u_pm, 1, params);
        pUniform1i(u_cc, caster_count);
        if (caster_count > 0 && u_cs >= 0) pUniform4fv(u_cs, caster_count, casters);
        pClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        pClear(GL_COLOR_BUFFER_BIT);
        pDrawArrays(GL_TRIANGLES, 0, 6);
        CHECK(pGetError() == GL_NO_ERROR);
        uint8_t px[4] = {};
        pReadPixels(kW / 2, kH / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
        out_rgb[0] = px[0];
        out_rgb[1] = px[1];
        out_rgb[2] = px[2];
    };

    // Compare Wall Mine grazing wall illumination vs legacy flat default (r=170*1.5, int=1.15*1.5, falloff=2.0, wrap=0.22).
    const N64cParticleLight* mine = n64c_particle_light(1034);
    const float mine_pos_rad[4] = {0.0f, 0.0f, 1.024f, 1.0f / (mine->radius * N64C_LIGHT_BOOST_RADIUS)};
    const float mine_col_int[4] = {mine->tint[0], mine->tint[1], mine->tint[2], mine->intensity * N64C_LIGHT_BOOST_INTENSITY};
    const float mine_params[4] = {mine->falloff, 1.0f, mine->wrap, mine->spec_scale};
    const float flat_pos_rad[4] = {0.0f, 0.0f, 1.024f, 1.0f / (170.0f * N64C_LIGHT_BOOST_RADIUS)};
    const float flat_col_int[4] = {1.0f, 0.16f, 0.10f, 1.15f * N64C_LIGHT_BOOST_INTENSITY};
    const float flat_params[4] = {2.0f, 1.0f, 0.22f, 0.42f};

    uint8_t mine_rgb[3] = {}, flat_rgb[3] = {};
    render_center_rgb(mine_pos_rad, mine_col_int, mine_params, 0, nullptr, mine_rgb);
    render_center_rgb(flat_pos_rad, flat_col_int, flat_params, 0, nullptr, flat_rgb);
    std::printf("%s grazing wall: mine=(%u,%u,%u) flat=(%u,%u,%u)\n",
                api_label, mine_rgb[0], mine_rgb[1], mine_rgb[2], flat_rgb[0], flat_rgb[1], flat_rgb[2]);
    CHECK(mine_rgb[0] > flat_rgb[0] + 60);
    CHECK(mine_rgb[0] > mine_rgb[1] + 50);

    // Verify per-light shadow casting control: caster directly between light (40,0,80) and wall (40,0,0).
    const float front_pos_rad[4] = {40.0f, 0.0f, 80.0f, 1.0f / 300.0f};
    const float front_col_int[4] = {1.0f, 0.85f, 0.6f, 2.0f};
    const float caster[4] = {40.0f, 0.0f, 40.0f, 20.0f};
    const float shadow_on[4] = {1.6f, 1.0f, 0.25f, 0.5f};
    const float shadow_off[4] = {1.6f, 0.0f, 0.25f, 0.5f};
    uint8_t sh_on_rgb[3] = {}, sh_off_rgb[3] = {};
    render_center_rgb(front_pos_rad, front_col_int, shadow_on, 1, caster, sh_on_rgb);
    render_center_rgb(front_pos_rad, front_col_int, shadow_off, 1, caster, sh_off_rgb);
    std::printf("%s shadow gate: shadow_on=(%u,%u,%u) shadow_off=(%u,%u,%u)\n",
                api_label, sh_on_rgb[0], sh_on_rgb[1], sh_on_rgb[2], sh_off_rgb[0], sh_off_rgb[1], sh_off_rgb[2]);
    CHECK(sh_off_rgb[0] > sh_on_rgb[0] + 50);

    // Verify first-person weapon viewmodel pass attenuation & cap under a close Minigun muzzle flash:
    // world/wall pass (uDynWeaponPass=0) stays bright and punchy while the held weapon model
    // (uDynWeaponPass=1) gets warm bounce without washing out or clipping to white.
    const N64cParticleLight* minigun = n64c_particle_light(1017);
    CHECK(minigun != nullptr);
    const float mg_pos_rad[4] = {40.0f, 0.0f, 18.0f, 1.0f / (minigun->radius * N64C_LIGHT_BOOST_RADIUS)};
    const float mg_col_int[4] = {minigun->tint[0], minigun->tint[1], minigun->tint[2],
                                 minigun->intensity * N64C_LIGHT_BOOST_INTENSITY};
    const float mg_params[4] = {minigun->falloff, 1.0f, minigun->wrap, minigun->spec_scale};
    uint8_t mg_world_rgb[3] = {}, mg_weapon_rgb[3] = {}, mg_unlit_rgb[3] = {};
    pUniform1i(u_wp, 0);
    render_center_rgb(mg_pos_rad, mg_col_int, mg_params, 0, nullptr, mg_world_rgb);
    pUniform1i(u_wp, 1);
    render_center_rgb(mg_pos_rad, mg_col_int, mg_params, 0, nullptr, mg_weapon_rgb);
    pUniform1i(u_lc, 0);
    render_center_rgb(mg_pos_rad, mg_col_int, mg_params, 0, nullptr, mg_unlit_rgb);
    pUniform1i(u_lc, 1);
    pUniform1i(u_wp, 0);
    std::printf("%s minigun weapon-pass cap: world=(%u,%u,%u) weapon=(%u,%u,%u) unlit=(%u,%u,%u)\n",
                api_label,
                mg_world_rgb[0], mg_world_rgb[1], mg_world_rgb[2],
                mg_weapon_rgb[0], mg_weapon_rgb[1], mg_weapon_rgb[2],
                mg_unlit_rgb[0], mg_unlit_rgb[1], mg_unlit_rgb[2]);
    // World pass is punchy and bright.
    CHECK(mg_world_rgb[0] >= 220);
    // Weapon pass is clearly attenuated vs world pass and never clips near 255.
    CHECK(mg_world_rgb[0] > mg_weapon_rgb[0] + 80);
    CHECK(mg_weapon_rgb[0] < 160);
    // Weapon pass still shows warm muzzle bounce above unlit base and keeps amber hue (R > G > B).
    CHECK(mg_weapon_rgb[0] > mg_unlit_rgb[0] + 15);
    CHECK(mg_weapon_rgb[0] > mg_weapon_rgb[1] && mg_weapon_rgb[1] > mg_weapon_rgb[2]);

    verify_opaque_alpha();

    pDeleteBuffers(1, &buf);
    if (vao && pDeleteVertexArrays) pDeleteVertexArrays(1, &vao);
    pDeleteProgram(prg);
    SDL_GL_DestroyContext(ctx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    std::printf("%s: %d checks, %d failures\n", api_label, checks, failures);
    return failures != 0;
}
