// SPDX-License-Identifier: GPL-3.0-or-later
// Character Select's metallic UI frame on desktop OpenGL 3.3 and OpenGL ES 3.0 at non integer upscales.
// The cartridge draws a large menu image as horizontal strips (Combine_DrawTextureRectangleChunks: one clamped texture
// rectangle per 2 KB of rows) and lays frame images side by side, and fades the frame widgets with prim alpha 110 and
// the cells with prim alpha 80. Every strip and every widget then goes through the Fast3D 2D enhance shader on its own.
// The frame must come out as one seamless picture: a flat image stays flat across every strip join and widget join,
// a graded image matches the same image drawn as one rectangle, and the strip rectangles cover every pixel exactly
// once, with and without 4x multisampling, at 2400x1080 and 1920x1080, stretched (7.5x and 6x by 4.5x) and pillarboxed
// (4.5x).
#ifdef USE_OPENGLES
#include <GLES3/gl3.h>
#else
#define GL_GLEXT_PROTOTYPES
#include <SDL3/SDL_opengl.h>
#endif
#include <SDL3/SDL.h>
#include "../fast3d/f3d_2d_enhance.h"
#include "../fast3d/f3d_shader_gl.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {
int failures = 0;
int checks = 0;

void check(bool ok, const char* what)
{
    ++checks;
    if (!ok) {
        ++failures;
        std::fprintf(stderr, "FAIL: %s\n", what);
    }
}

// The frame image: 64 texels wide (a 16-bit stride of 64), so one strip holds 0x800 / 64 = 32 rows.
constexpr uint32_t kImgW = 64, kImgH = 120, kStripRows = 32;
// Two frame images side by side on the 320x240 screen, the second starting where the first ends, each scaled onto
// quarter pixel (10.2) screen edges so every join falls between target pixels.
constexpr float kPanelX0 = 40.25f, kPanelW = 54.75f, kPanelY0 = 20.25f, kRowH = 0.8125f;
float panel_x(int i) { return kPanelX0 + (float)i * kPanelW; }
float row_y(uint32_t row) { return kPanelY0 + (float)row * kRowH; }
// The backdrop behind the faded frame (the rock).
constexpr float kBackdrop[3] = {150.0f / 255.0f, 130.0f / 255.0f, 110.0f / 255.0f};

struct Target {
    const char* name;
    int width, height;
    int view_x, view_w; // the 320x240 screen's horizontal span in the target
};

const Target kTargets[] = {
    {"2400x1080 stretched 7.5x4.5", 2400, 1080, 0, 2400},
    {"2400x1080 pillarboxed 4.5x", 2400, 1080, 480, 1440},
    {"1920x1080 stretched 6x4.5", 1920, 1080, 0, 1920},
    {"1920x1080 pillarboxed 4.5x", 1920, 1080, 240, 1440},
};

std::vector<uint8_t> make_image(bool graded)
{
    std::vector<uint8_t> rgba(kImgW * kImgH * 4u);
    for (uint32_t y = 0; y < kImgH; ++y) {
        for (uint32_t x = 0; x < kImgW; ++x) {
            uint8_t* p = &rgba[(y * kImgW + x) * 4u];
            // Flat brushed metal, or a gentle vertical sheen of about half a level per row.
            const int base = graded ? 92 + (int)(y * 64u / kImgH) + (int)(x / 16u) : 150;
            p[0] = (uint8_t)base;
            p[1] = (uint8_t)(base + 2);
            p[2] = (uint8_t)(base + 8);
            p[3] = 255;
        }
    }
    return rgba;
}

GLuint upload(uint32_t w, uint32_t h, const uint8_t* rgba)
{
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)w, (GLsizei)h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    return tex;
}

// The Fast3D fragment shader shape for TEXEL0 * PRIMITIVE (colour and alpha), patched exactly as the renderer patches
// it, or a flat counting shader for the coverage pass.
GLuint build_program(bool counting)
{
#ifdef USE_OPENGLES
    const std::string ver = "#version 300 es\nprecision highp float;\n";
#else
    const std::string ver = "#version 330 core\n";
#endif
    const std::string vs = ver +
                           "in vec4 aVtxPos;\n"
                           "in vec2 aTexCoord0;\n"
                           "out vec2 vTexCoord0;\n"
                           "void main() {\n"
                           "    vTexCoord0 = aTexCoord0;\n"
                           "    gl_Position = aVtxPos;\n"
                           "}\n";
    std::string fs;
    if (counting) {
        fs = ver + "out vec4 vOutColor;\nin vec2 vTexCoord0;\n"
                   "void main() { vOutColor = vec4(16.0 / 255.0, 16.0 / 255.0, 16.0 / 255.0, 1.0); }\n";
    } else {
        fs = ver + "out vec4 vOutColor;\n"
                   "in vec2 vTexCoord0;\n"
                   "uniform sampler2D uTex0;\n"
                   "uniform int texture_width[2];\n"
                   "uniform int texture_height[2];\n"
                   "uniform vec4 uPrimColor;\n"
                   "vec4 hookTexture2D(in int id, sampler2D tex, in vec2 uv, in vec2 texSize) {\n"
                   "    return texture(tex, uv);\n"
                   "}\n"
                   "void main() {\n"
                   "    vec2 texSize0 = vec2(texture_width[0], texture_height[0]);\n"
                   "    vec2 vTexCoordAdj0 = vTexCoord0;\n"
                   "    vec4 texVal0 = hookTexture2D(0, uTex0, vTexCoordAdj0, texSize0);\n"
                   "    vec4 texel = texVal0 * uPrimColor;\n"
                   "    texel = clamp(texel, 0.0, 1.0);\n"
                   "    vOutColor = texel;\n"
                   "}\n";
        check(N64c::PatchFragmentShader2DEnhance(fs, true, true, false), "the 2D enhance patch applies to the frame shader");
    }
    return N64c::BuildGlProgram(counting ? "frame seams count" : "frame seams 2d", "", vs.c_str(), fs.c_str());
}

struct Tile {
    uint32_t cms = 2, cmt = 2; // G_TX_CLAMP on both axes, as the chunked strips set them
};

// One texture rectangle: screen rectangle in 320x240 units, its texture and texture size, drawn as Fast3D draws a
// rectangle (two triangles, UVs normalised by the texture size) with the 2D state MakeDraw2DState gives it.
struct Rect {
    float x0, y0, x1, y1;
    GLuint tex;
    uint32_t tex_w, tex_h;
};

class Renderer {
  public:
    Renderer()
    {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        program = build_program(false);
        counter = build_program(true);
        check(program != 0 && counter != 0, "frame seam programs compile and link");
    }
    ~Renderer()
    {
        glDeleteProgram(program);
        glDeleteProgram(counter);
        glDeleteBuffers(1, &vbo);
        glDeleteVertexArrays(1, &vao);
    }

    // Renders the rectangles into a width x height target (4x multisampled when msaa) and reads it back, top row first.
    std::vector<uint8_t> Render(const Target& t, const std::vector<Rect>& rects, uint8_t prim_alpha, bool msaa,
                                bool counting)
    {
        GLuint fbo = 0, color = 0, resolve_fbo = 0, resolve_tex = 0;
        glGenFramebuffers(1, &fbo);
        glGenRenderbuffers(1, &color);
        glBindRenderbuffer(GL_RENDERBUFFER, color);
        if (msaa)
            glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_RGBA8, t.width, t.height);
        else
            glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, t.width, t.height);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, color);
        check(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE, "frame seam target is complete");
        glViewport(0, 0, t.width, t.height);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_SCISSOR_TEST);
        if (counting)
            glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        else
            glClearColor(kBackdrop[0], kBackdrop[1], kBackdrop[2], 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glViewport(t.view_x, 0, t.view_w, t.height);
        glEnable(GL_BLEND);
        if (counting)
            glBlendFunc(GL_ONE, GL_ONE);
        else
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        const GLuint prog = counting ? counter : program;
        glUseProgram(prog);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        const GLint pos = glGetAttribLocation(prog, "aVtxPos");
        const GLint uv = glGetAttribLocation(prog, "aTexCoord0");
        if (pos >= 0) {
            glEnableVertexAttribArray((GLuint)pos);
            glVertexAttribPointer((GLuint)pos, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
        }
        if (uv >= 0) {
            glEnableVertexAttribArray((GLuint)uv);
            glVertexAttribPointer((GLuint)uv, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(4 * sizeof(float)));
        }
        for (const Rect& r : rects)
            DrawRect(prog, r, prim_alpha, counting);

        GLuint read_fbo = fbo;
        if (msaa) {
            glGenFramebuffers(1, &resolve_fbo);
            glGenTextures(1, &resolve_tex);
            glBindTexture(GL_TEXTURE_2D, resolve_tex);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, t.width, t.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, resolve_fbo);
            glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, resolve_tex, 0);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
            glBlitFramebuffer(0, 0, t.width, t.height, 0, 0, t.width, t.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            read_fbo = resolve_fbo;
        }
        std::vector<uint8_t> gl_rows((size_t)t.width * t.height * 4u);
        glBindFramebuffer(GL_FRAMEBUFFER, read_fbo);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, t.width, t.height, GL_RGBA, GL_UNSIGNED_BYTE, gl_rows.data());
        std::vector<uint8_t> top_first(gl_rows.size());
        const size_t row = (size_t)t.width * 4u;
        for (int y = 0; y < t.height; ++y)
            std::copy_n(&gl_rows[(size_t)(t.height - 1 - y) * row], row, &top_first[(size_t)y * row]);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDeleteFramebuffers(1, &fbo);
        glDeleteRenderbuffers(1, &color);
        if (resolve_fbo)
            glDeleteFramebuffers(1, &resolve_fbo);
        if (resolve_tex)
            glDeleteTextures(1, &resolve_tex);
        check(glGetError() == GL_NO_ERROR, "frame seam render has no GL error");
        return top_first;
    }

  private:
    void DrawRect(GLuint prog, const Rect& r, uint8_t prim_alpha, bool counting)
    {
        const float nx0 = r.x0 / 160.0f - 1.0f, nx1 = r.x1 / 160.0f - 1.0f;
        const float ny0 = 1.0f - r.y0 / 120.0f, ny1 = 1.0f - r.y1 / 120.0f;
        const float verts[6 * 6] = {
            nx0, ny0, 0.0f, 1.0f, 0.0f, 0.0f, nx0, ny1, 0.0f, 1.0f, 0.0f, 1.0f, nx1, ny1, 0.0f, 1.0f, 1.0f, 1.0f,
            nx0, ny0, 0.0f, 1.0f, 0.0f, 0.0f, nx1, ny1, 0.0f, 1.0f, 1.0f, 1.0f, nx1, ny0, 0.0f, 1.0f, 1.0f, 0.0f,
        };
        glBufferData(GL_ARRAY_BUFFER, sizeof verts, verts, GL_DYNAMIC_DRAW);
        if (!counting) {
            const bool used[2] = {true, false};
            const uint32_t tw[2] = {r.tex_w, 0}, th[2] = {r.tex_h, 0};
            const Tile tiles[8] = {};
            const uint32_t effective[2] = {0, 1};
            // TEXEL0 * PRIMITIVE alpha, 1 cycle, G_BL_1MA blending: the menu image combiner.
            const uint64_t comb_tex_prim = (1ull << 16) | (7ull << 19) | (3ull << 22) | (7ull << 25);
            const N64c::Draw2DState state =
                N64c::MakeDraw2DState(used, tw, th, tw, th, tiles, effective, false, true, true, false, comb_tex_prim,
                                      0u, {255, 255, 255, prim_alpha}, {0, 0, 0, 255});
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, r.tex);
            glUniform1i(glGetUniformLocation(prog, "uTex0"), 0);
            const GLint wv[2] = {(GLint)r.tex_w, 1}, hv[2] = {(GLint)r.tex_h, 1};
            glUniform1iv(glGetUniformLocation(prog, "texture_width"), 2, wv);
            glUniform1iv(glGetUniformLocation(prog, "texture_height"), 2, hv);
            glUniform4f(glGetUniformLocation(prog, "uPrimColor"), 1.0f, 1.0f, 1.0f, prim_alpha / 255.0f);
            glUniform4fv(glGetUniformLocation(prog, "u2dUvClamp"), 2, state.uv_clamp);
            glUniform1f(glGetUniformLocation(prog, "u2dShadowStrength"), state.shadow_strength);
            glUniform2f(glGetUniformLocation(prog, "u2dShadowOffset"), state.shadow_offset[0], state.shadow_offset[1]);
        }
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }

    GLuint vao = 0, vbo = 0, program = 0, counter = 0;
};

// The two frame images as the cartridge draws them (strips of kStripRows rows, each its own texture), or as one
// rectangle each from one texture (the seamless reference).
struct Frame {
    std::vector<GLuint> textures;
    std::vector<Rect> rects;
    ~Frame()
    {
        if (!textures.empty())
            glDeleteTextures((GLsizei)textures.size(), textures.data());
    }
};

void build_frame(Frame& frame, const std::vector<uint8_t>& image, bool strips)
{
    for (int i = 0; i < 2; ++i) {
        if (!strips) {
            const GLuint tex = upload(kImgW, kImgH, image.data());
            frame.textures.push_back(tex);
            frame.rects.push_back({panel_x(i), row_y(0), panel_x(i + 1), row_y(kImgH), tex, kImgW, kImgH});
            continue;
        }
        for (uint32_t y = 0; y < kImgH; y += kStripRows) {
            const uint32_t rows = std::min(kStripRows, kImgH - y);
            const GLuint tex = upload(kImgW, rows, &image[(size_t)y * kImgW * 4u]);
            frame.textures.push_back(tex);
            frame.rects.push_back({panel_x(i), row_y(y), panel_x(i + 1), row_y(y + rows), tex, kImgW, rows});
        }
    }
}

// The target pixels inside both frame images, less the outermost pixel ring.
struct Region {
    int x0, y0, x1, y1;
};

Region frame_region(const Target& t)
{
    const float sx = (float)t.view_w / 320.0f, sy = (float)t.height / 240.0f;
    return {t.view_x + (int)(panel_x(0) * sx) + 2, (int)(row_y(0) * sy) + 2, t.view_x + (int)(panel_x(2) * sx) - 1,
            (int)(row_y(kImgH) * sy) - 1};
}

int max_delta(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b, const Target& t, const Region& r)
{
    int worst = 0;
    for (int y = r.y0; y < r.y1; ++y)
        for (int x = r.x0; x < r.x1; ++x)
            for (int c = 0; c < 3; ++c) {
                const size_t i = ((size_t)y * t.width + x) * 4u + c;
                worst = std::max(worst, std::abs((int)a[i] - (int)b[i]));
            }
    return worst;
}

int flat_spread(const std::vector<uint8_t>& px, const Target& t, const Region& r, int* worst_y)
{
    int lo[3] = {255, 255, 255}, hi[3] = {0, 0, 0};
    const uint8_t* centre = &px[((size_t)((r.y0 + r.y1) / 2) * t.width + (r.x0 + r.x1) / 2) * 4u];
    int worst = 0;
    *worst_y = -1;
    for (int y = r.y0; y < r.y1; ++y)
        for (int x = r.x0; x < r.x1; ++x)
            for (int c = 0; c < 3; ++c) {
                const int v = px[((size_t)y * t.width + x) * 4u + c];
                lo[c] = std::min(lo[c], v);
                hi[c] = std::max(hi[c], v);
                const int d = std::abs(v - (int)centre[c]);
                if (d > worst) {
                    worst = d;
                    *worst_y = y;
                }
            }
    return std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]});
}

void run_frame_seams()
{
    Renderer renderer;
    const std::vector<uint8_t> flat = make_image(false);
    const std::vector<uint8_t> graded = make_image(true);
    Frame flat_strips, graded_strips, graded_whole;
    build_frame(flat_strips, flat, true);
    build_frame(graded_strips, graded, true);
    build_frame(graded_whole, graded, false);
    char what[256];

    for (const Target& t : kTargets) {
        const Region region = frame_region(t);
        // The strip rectangles and the widget rectangles cover every pixel of the frame exactly once.
        for (const bool msaa : {false, true}) {
            const auto counted = renderer.Render(t, flat_strips.rects, 255, msaa, true);
            int gaps = 0, overlaps = 0;
            for (int y = region.y0; y < region.y1; ++y)
                for (int x = region.x0; x < region.x1; ++x) {
                    const int v = counted[((size_t)y * t.width + x) * 4u];
                    gaps += v < 15;
                    overlaps += v > 17;
                }
            std::printf("frame_seams %s%s: coverage gaps=%d overlaps=%d\n", t.name, msaa ? " msaa4" : "", gaps,
                        overlaps);
            std::snprintf(what, sizeof what, "%s%s: strip and widget rectangles cover every frame pixel exactly once",
                          t.name, msaa ? " msaa4" : "");
            check(gaps == 0 && overlaps == 0, what);
        }
        for (const uint8_t alpha : {(uint8_t)255, (uint8_t)110, (uint8_t)80}) {
            for (const bool msaa : {false, true}) {
                const auto px = renderer.Render(t, flat_strips.rects, alpha, msaa, false);
                int worst_y = -1;
                const int spread = flat_spread(px, t, region, &worst_y);
                std::printf("frame_seams %s alpha %u%s: flat frame spread=%d (worst row %d)\n", t.name, alpha,
                            msaa ? " msaa4" : "", spread, worst_y);
                std::snprintf(what, sizeof what,
                              "%s alpha %u%s: flat frame stays flat across every strip join and widget join", t.name,
                              alpha, msaa ? " msaa4" : "");
                check(spread <= 1, what);
            }
            const auto strips = renderer.Render(t, graded_strips.rects, alpha, false, false);
            const auto whole = renderer.Render(t, graded_whole.rects, alpha, false, false);
            const int delta = max_delta(strips, whole, t, region);
            std::printf("frame_seams %s alpha %u: graded strips vs one rectangle max delta=%d\n", t.name, alpha, delta);
            std::snprintf(what, sizeof what, "%s alpha %u: graded frame drawn as strips matches it drawn whole", t.name,
                          alpha);
            check(delta <= 2, what);
        }
    }
}
} // namespace

int main()
{
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
#ifdef USE_OPENGLES
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    const char* api_name = "gles3";
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    const char* api_name = "gl33";
#endif
    SDL_Window* window = SDL_CreateWindow("frame seams", 320, 240, SDL_WINDOW_OPENGL);
    SDL_GLContext ctx = window ? SDL_GL_CreateContext(window) : nullptr;
    if (!ctx) {
        std::fprintf(stderr, "%s context: %s\n", api_name, SDL_GetError());
        if (window)
            SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    run_frame_seams();

    std::printf("f3d_frame_seams (%s): %d checks, %d failures\n", api_name, checks, failures);
    SDL_GL_DestroyContext(ctx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return failures != 0 ? 1 : 0;
}
