// SPDX-License-Identifier: GPL-3.0-or-later
// Compiles and links Fast3D OpenGL ES 3.0 3D model and weapon shaders with dynamic lighting patched in,
// transforms 3D vertices through an arm64-safe packed bone matrix (negative rotation and negative translation),
// renders with depth testing enabled in a real OpenGL ES 3.0 offscreen context, and checks readback pixels.
extern "C" {
#include "../core/n64c_gu.h"
}
#include "../fast3d/f3d_dynamic_lights.h"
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

constexpr int kW = 128, kH = 128;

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
static void (*pUniform1iv)(GLint, GLsizei, const GLint*);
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
static void (*pGenTextures)(GLsizei, GLuint*);
static void (*pActiveTexture)(GLenum);
static void (*pBindTexture)(GLenum, GLuint);
static void (*pTexParameteri)(GLenum, GLenum, GLint);
static void (*pTexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*);
static void (*pDeleteTextures)(GLsizei, const GLuint*);
static void (*pViewport)(GLint, GLint, GLsizei, GLsizei);
static void (*pEnable)(GLenum);
static void (*pDisable)(GLenum);
static void (*pDepthFunc)(GLenum);
static void (*pDepthMask)(GLboolean);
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

static GLuint build_gles3_model_program(bool with_alpha, const char* label)
{
    std::string vs =
        "#version 300 es\n"
        "in vec4 aVtxPos;\n"
        "in vec2 aTexCoord0;\n"
        "out vec2 vTexCoord0;\n" +
        std::string(with_alpha ? "in vec4 aInput1;\nout vec4 vInput1;\n" : "in vec3 aInput1;\nout vec3 vInput1;\n") +
        "void main() {\n"
        "    vTexCoord0 = aTexCoord0;\n"
        "    vInput1 = aInput1;\n"
        "    gl_Position = aVtxPos;\n"
        "    gl_Position.z = aVtxPos.z * 0.3;\n"
        "}\n";
    std::string fs =
        "#version 300 es\n"
        "precision highp float;\n"
        "out vec4 vOutColor;\n"
        "in vec2 vTexCoord0;\n" +
        std::string(with_alpha ? "in vec4 vInput1;\n" : "in vec3 vInput1;\n") +
        "uniform sampler2D uTex0;\n"
        "uniform int texture_width[2];\n"
        "uniform int texture_height[2];\n"
        "uniform int texture_filtering[2];\n"
        "#define TEX_OFFSET(off) texture(tex, texCoord - off / texSize)\n"
        "#define WRAP(x, low, high) mod((x)-(low), (high)-(low)) + (low)\n"
        "vec4 filter3point(in sampler2D tex, in vec2 texCoord, in vec2 texSize) {\n"
        "    vec2 offset = fract(texCoord*texSize - vec2(0.5));\n"
        "    offset -= step(1.0, offset.x + offset.y);\n"
        "    vec4 c0 = TEX_OFFSET(offset);\n"
        "    vec4 c1 = TEX_OFFSET(vec2(offset.x - sign(offset.x), offset.y));\n"
        "    vec4 c2 = TEX_OFFSET(vec2(offset.x, offset.y - sign(offset.y)));\n"
        "    return c0 + abs(offset.x)*(c1-c0) + abs(offset.y)*(c2-c0);\n"
        "}\n"
        "vec4 hookTexture2D(in int id, sampler2D tex, in vec2 uv, in vec2 texSize) {\n"
        "    if (texture_filtering[id] == 2) return filter3point(tex, uv, texSize);\n"
        "    return texture(tex, uv);\n"
        "}\n"
        "void main() {\n"
        "    vec2 texSize0 = vec2(texture_width[0], texture_height[0]);\n"
        "    vec4 texVal0 = hookTexture2D(0, uTex0, vTexCoord0, texSize0);\n" +
        std::string(with_alpha ? "    vec4 texel = texVal0 * vInput1;\n"
                               : "    vec3 texel = texVal0.rgb * vInput1;\n") +
        "    texel = WRAP(texel, -0.51, 1.51);\n"
        "    texel = clamp(texel, 0.0, 1.0);\n" +
        std::string(with_alpha ? "    vOutColor = texel;\n" : "    vOutColor = vec4(texel, 1.0);\n") +
        "}\n";

    CHECK(N64c::PatchVertexShaderDynamicLights(vs));
    CHECK(N64c::PatchFragmentShaderDynamicLights(fs));
    CHECK(vs.find("in vec3 aDynPos;") != std::string::npos);
    CHECK(vs.find("out vec3 vDynPos;") != std::string::npos);
    CHECK(fs.find("in vec3 vDynPos;") != std::string::npos);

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

static void pack_pose_affine(u32 out[16], const f32 m[4][4])
{
    u32* hi = out;
    u32* lo = out + 8;
    for (int r = 0; r < 4; ++r) {
        const u32 e0 = n64c_f32_to_u32(m[r][0] * 65536.0f);
        const u32 e1 = n64c_f32_to_u32(m[r][1] * 65536.0f);
        *hi++ = (e0 & 0xFFFF0000u) | (e1 >> 16);
        *lo++ = (e0 << 16) | (e1 & 0xFFFFu);
        const u32 e2 = n64c_f32_to_u32(m[r][2] * 65536.0f);
        const u32 e3 = (r == 3) ? 65536u : 0u;
        *hi++ = (e2 & 0xFFFF0000u) | (e3 >> 16);
        *lo++ = (e2 << 16) | (e3 & 0xFFFFu);
    }
}

int main()
{
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_Window* window = SDL_CreateWindow("gles3 model", kW, kH, SDL_WINDOW_OPENGL);
    SDL_GLContext ctx = window ? SDL_GL_CreateContext(window) : nullptr;
    if (!ctx) {
        std::fprintf(stderr, "GLES3 context: %s\n", SDL_GetError());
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
    load_gl(pUniform1iv, "glUniform1iv");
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
    load_gl(pGenTextures, "glGenTextures");
    load_gl(pActiveTexture, "glActiveTexture");
    load_gl(pBindTexture, "glBindTexture");
    load_gl(pTexParameteri, "glTexParameteri");
    load_gl(pTexImage2D, "glTexImage2D");
    load_gl(pDeleteTextures, "glDeleteTextures");
    load_gl(pViewport, "glViewport");
    load_gl(pEnable, "glEnable");
    load_gl(pDisable, "glDisable");
    load_gl(pDepthFunc, "glDepthFunc");
    load_gl(pDepthMask, "glDepthMask");
    load_gl(pClearColor, "glClearColor");
    load_gl(pClear, "glClear");
    load_gl(pDrawArrays, "glDrawArrays");
    load_gl(pReadPixels, "glReadPixels");
    load_gl(pGetError, "glGetError");
    load_gl(pGetString, "glGetString");

    std::printf("gles3 context: %s\n", reinterpret_cast<const char*>(pGetString(GL_VERSION)));

    GLuint opaque_prg = build_gles3_model_program(false, "gles3-opaque-model");
    GLuint alpha_prg = build_gles3_model_program(true, "gles3-alpha-model");
    CHECK(opaque_prg != 0);
    CHECK(alpha_prg != 0);

    // Pack and unpack a 3D bone transform with negative rotation and negative translation
    // (the exact case arm64 fcvtzu zeroed before the packMtx fix).
    const f32 bone_in[4][4] = {
        {-1.0f, 0.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, -1.0f, 0.0f},
        {-2.0f, -1.0f, -5.0f, 1.0f},
    };
    u32 packed[16] = {};
    f32 bone[4][4] = {};
    pack_pose_affine(packed, bone_in);
    guMtxL2F(bone, packed);
    CHECK(std::fabs(bone[0][0] + 1.0f) < 1e-4f);
    CHECK(std::fabs(bone[2][2] + 1.0f) < 1e-4f);
    CHECK(std::fabs(bone[3][0] + 2.0f) < 1e-4f);
    CHECK(std::fabs(bone[3][1] + 1.0f) < 1e-4f);
    CHECK(std::fabs(bone[3][2] + 5.0f) < 1e-4f);

    // Transform a local triangle into world space using the unpacked negative-axis bone matrix,
    // then project into clip space to cover the center of the viewport.
    const f32 local_tri[3][3] = {
        {-2.0f, 0.25f, 0.0f},
        {-3.5f, 2.25f, 0.0f},
        {-0.5f, 2.25f, 0.0f},
    };
    const f32 uvs[3][2] = {{0.5f, 0.5f}, {0.0f, 1.0f}, {1.0f, 1.0f}};
    std::vector<float> vbo;
    for (int i = 0; i < 3; ++i) {
        const f32 wx = local_tri[i][0] * bone[0][0] + local_tri[i][1] * bone[1][0] + local_tri[i][2] * bone[2][0] + bone[3][0];
        const f32 wy = local_tri[i][0] * bone[0][1] + local_tri[i][1] * bone[1][1] + local_tri[i][2] * bone[2][1] + bone[3][1];
        const f32 wz = local_tri[i][0] * bone[0][2] + local_tri[i][1] * bone[1][2] + local_tri[i][2] * bone[2][2] + bone[3][2];
        // Simple pinhole projection from origin looking down -Z: clip = (wx, wy, 0.2 * -wz, -wz)
        vbo.push_back(wx * 2.0f);
        vbo.push_back(wy * 2.0f);
        vbo.push_back(0.2f * (-wz));
        vbo.push_back(-wz);
        vbo.push_back(uvs[i][0]);
        vbo.push_back(uvs[i][1]);
        vbo.push_back(0.8f);
        vbo.push_back(0.6f);
        vbo.push_back(0.4f);
        vbo.push_back(wx);
        vbo.push_back(wy);
        vbo.push_back(wz);
        vbo.push_back(0.0f);
        vbo.push_back(0.0f);
        vbo.push_back(1.0f);
    }

    GLuint tex = 0, vao = 0, buf = 0;
    const uint8_t white[4 * 4] = {
        255, 220, 180, 255, 255, 220, 180, 255,
        255, 220, 180, 255, 255, 220, 180, 255,
    };
    pGenTextures(1, &tex);
    pActiveTexture(GL_TEXTURE0);
    pBindTexture(GL_TEXTURE_2D, tex);
    pTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    pTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    pTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);

    pGenVertexArrays(1, &vao);
    pBindVertexArray(vao);
    pGenBuffers(1, &buf);
    pBindBuffer(GL_ARRAY_BUFFER, buf);
    pBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vbo.size() * sizeof(float)), vbo.data(), GL_STREAM_DRAW);

    const GLint loc_pos = pGetAttribLocation(opaque_prg, "aVtxPos");
    const GLint loc_uv = pGetAttribLocation(opaque_prg, "aTexCoord0");
    const GLint loc_in1 = pGetAttribLocation(opaque_prg, "aInput1");
    const GLint loc_dpos = pGetAttribLocation(opaque_prg, "aDynPos");
    const GLint loc_dnrm = pGetAttribLocation(opaque_prg, "aDynNrm");
    CHECK(loc_pos >= 0 && loc_uv >= 0 && loc_in1 >= 0 && loc_dpos >= 0 && loc_dnrm >= 0);

    const GLsizei stride = 15 * sizeof(float);
    pEnableVertexAttribArray(static_cast<GLuint>(loc_pos));
    pVertexAttribPointer(static_cast<GLuint>(loc_pos), 4, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(0));
    pEnableVertexAttribArray(static_cast<GLuint>(loc_uv));
    pVertexAttribPointer(static_cast<GLuint>(loc_uv), 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(4 * sizeof(float)));
    pEnableVertexAttribArray(static_cast<GLuint>(loc_in1));
    pVertexAttribPointer(static_cast<GLuint>(loc_in1), 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(6 * sizeof(float)));
    pEnableVertexAttribArray(static_cast<GLuint>(loc_dpos));
    pVertexAttribPointer(static_cast<GLuint>(loc_dpos), 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(9 * sizeof(float)));
    pEnableVertexAttribArray(static_cast<GLuint>(loc_dnrm));
    pVertexAttribPointer(static_cast<GLuint>(loc_dnrm), 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(12 * sizeof(float)));

    pUseProgram(opaque_prg);
    pUniform1i(pGetUniformLocation(opaque_prg, "uTex0"), 0);
    const GLint dims[2] = {2, 2};
    const GLint filt[2] = {2, 2};
    pUniform1iv(pGetUniformLocation(opaque_prg, "texture_width"), 2, dims);
    pUniform1iv(pGetUniformLocation(opaque_prg, "texture_height"), 2, dims);
    pUniform1iv(pGetUniformLocation(opaque_prg, "texture_filtering"), 2, filt);

    const GLint u_en = pGetUniformLocation(opaque_prg, "uDynEnabled");
    const GLint u_lc = pGetUniformLocation(opaque_prg, "uDynLightCount");
    const GLint u_lp = pGetUniformLocation(opaque_prg, "uDynLightPosRad");
    const GLint u_li = pGetUniformLocation(opaque_prg, "uDynLightColInt");
    const GLint u_cc = pGetUniformLocation(opaque_prg, "uDynCasterCount");
    const GLint u_cp = pGetUniformLocation(opaque_prg, "uDynCameraPos");
    const GLint u_wp = pGetUniformLocation(opaque_prg, "uDynWeaponPass");
    CHECK(u_en >= 0 && u_lc >= 0 && u_lp >= 0 && u_li >= 0 && u_cc >= 0 && u_cp >= 0 && u_wp >= 0);

    const float light_pos_rad[4] = {0.0f, 1.0f, 0.0f, 40.0f};
    const float light_col_int[4] = {1.0f, 0.9f, 0.8f, 1.0f};
    const float cam_pos[3] = {0.0f, 0.0f, 0.0f};
    pUniform1i(u_en, 1);
    pUniform1i(u_lc, 1);
    pUniform4fv(u_lp, 1, light_pos_rad);
    pUniform4fv(u_li, 1, light_col_int);
    pUniform1i(u_cc, 0);
    pUniform3fv(u_cp, 1, cam_pos);

    pViewport(0, 0, kW, kH);
    pEnable(GL_DEPTH_TEST);
    pDepthFunc(GL_LEQUAL);
    pDepthMask(GL_TRUE);

    std::vector<uint8_t> pixels(kW * kH * 4, 0);
    for (int weapon_pass = 0; weapon_pass <= 1; ++weapon_pass) {
        pUniform1i(u_wp, weapon_pass);
        pClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        pClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        pDrawArrays(GL_TRIANGLES, 0, 3);
        CHECK(pGetError() == GL_NO_ERROR);
        pReadPixels(0, 0, kW, kH, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        int lit = 0;
        for (int i = 0; i < kW * kH; ++i) {
            if (pixels[i * 4 + 0] > 80 && pixels[i * 4 + 1] > 40) ++lit;
        }
        CHECK(lit > 500);
    }

    pDeleteBuffers(1, &buf);
    pDeleteVertexArrays(1, &vao);
    pDeleteTextures(1, &tex);
    pDeleteProgram(opaque_prg);
    pDeleteProgram(alpha_prg);
    SDL_GL_DestroyContext(ctx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    std::printf("f3d_gles3_model: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
