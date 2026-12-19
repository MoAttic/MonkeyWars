// SPDX-License-Identifier: GPL-3.0-or-later
// The world pass on real OpenGL and OpenGL ES (SDL's offscreen driver, Mesa's software rasterizer): level meshes that meet
// a fraction of a pixel apart leave pixels no triangle centre covers, and the cartridge's fog coloured clear shows
// through them as single red pixels along the seam (f3d_world_target.h). The test draws such a scene with a red clear,
// proves the raw world picture holds those pixels, and checks that the composite of F3dWorldTarget holds none of them
// at the native size, at half size with the smooth blit and at double size with the area filter. It also checks what
// the seal must leave alone: the clear where nothing was drawn, a gap three pixels wide, and a concave crease.
//
// Regression: the seal ran only inside the world target, which draws a view only at a render scale other than 100, so
// at the default scale VM 5000 drew every view unsealed. The VM scene draws the seams Artist read there at the native
// scale, into a game surface, and seals them in place (F3dWorldTarget::SealInPlace).
//
// Regression: every scene above is drawn at the N64 scale, where a seam is one pixel wide. The S21 Ultra draws Level 27
// at 2400x1080, 4.5 times that scale, and its wall seams are slits 2 pixels wide the whole view high, which the seal
// left red. The S21 scenes draw them at that scale, single view and split screen, single sampled and multisampled.
#ifdef USE_OPENGLES
#include <GLES3/gl3.h>
#else
#define GL_GLEXT_PROTOTYPES
#include <SDL3/SDL_opengl.h>
#endif
#include <SDL3/SDL.h>
#include "../fast3d/f3d_msaa_gl.h"
#include "../fast3d/f3d_world_target.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {
// The GL seam the seal's copies, clears and draws go through (the test links with --wrap for each): while recording is
// on, every blit is kept with its rectangles and mask, every clear with its mask, and every draw with the scissor and
// the viewport in force.
struct Blit {
    std::array<int, 4> source, destination;
    GLbitfield mask;
};
struct Draw {
    bool scissor;
    std::array<int, 4> box, viewport;
};
bool recording = false;
std::vector<Blit> blits;
std::vector<GLbitfield> clears;
std::vector<Draw> draws;
} // namespace

extern "C" {
void __real_glBlitFramebuffer(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);
void __real_glClear(GLbitfield);
void __real_glDrawArrays(GLenum, GLint, GLsizei);
void __wrap_glClear(GLbitfield mask)
{
    if (recording) clears.push_back(mask);
    __real_glClear(mask);
}
void __wrap_glBlitFramebuffer(GLint sx0, GLint sy0, GLint sx1, GLint sy1, GLint dx0, GLint dy0, GLint dx1, GLint dy1,
                              GLbitfield mask, GLenum filter)
{
    if (recording) blits.push_back({{sx0, sy0, sx1, sy1}, {dx0, dy0, dx1, dy1}, mask});
    __real_glBlitFramebuffer(sx0, sy0, sx1, sy1, dx0, dy0, dx1, dy1, mask, filter);
}
void __wrap_glDrawArrays(GLenum mode, GLint first, GLsizei count)
{
    if (recording) {
        GLint box[4] = {}, view[4] = {};
        glGetIntegerv(GL_SCISSOR_BOX, box);
        glGetIntegerv(GL_VIEWPORT, view);
        draws.push_back({glIsEnabled(GL_SCISSOR_TEST) == GL_TRUE, {box[0], box[1], box[2], box[3]},
                         {view[0], view[1], view[2], view[3]}});
    }
    __real_glDrawArrays(mode, first, count);
}
}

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

using Rgb = std::array<int, 3>;
// The view's fog colour 0xF8 red packed to RGBA5551 (0xF801) and expanded: the pixel vm5000_red_2.png shows.
constexpr Rgb kFog{255, 0, 0};
constexpr Rgb kFloor{40, 90, 70}, kWall{30, 60, 110}, kPanelLeft{50, 80, 120}, kPanelRight{60, 100, 90};

// The world pictures are kW x kH. The seam scene fills rows below kTop; the rows from kTop up hold the clear, except
// the slot quads in rows kSlotY0 to kSlotY1.
constexpr int kW = 320, kH = 200, kTop = 150, kSlotY0 = 160, kSlotY1 = 190, kSlotX = 200, kSlotWidth = 3;
// The sub-pixel distance between meshes that should meet: a T junction vertex off the long edge.
constexpr float kGap = 0.12f;

struct Vertex {
    float x, y, depth; // world pixels (origin bottom left) and window depth
};

GLuint scene_program = 0, scene_vao = 0, scene_vbo = 0;
GLint scene_size = -1, scene_color = -1;

void prepare_scene()
{
    const char* vertex = R"(
        layout(location = 0) in vec3 position;
        uniform vec2 size;
        void main() { gl_Position = vec4(position.xy / size * 2.0 - 1.0, position.z * 2.0 - 1.0, 1.0); }
    )";
    const char* fragment = R"(
        uniform vec3 flat_color;
        out vec4 color_out;
        void main() { color_out = vec4(flat_color, 1.0); }
    )";
    scene_program = N64c::BuildGlProgram("test scene", N64c::WorldShaderVersion(), vertex, fragment);
    check(scene_program != 0, "the scene program builds");
    scene_size = glGetUniformLocation(scene_program, "size");
    scene_color = glGetUniformLocation(scene_program, "flat_color");
    glGenVertexArrays(1, &scene_vao);
    glGenBuffers(1, &scene_vbo);
}

void fill(const std::vector<Vertex>& triangles, Rgb color)
{
    glUniform3f(scene_color, color[0] / 255.0f, color[1] / 255.0f, color[2] / 255.0f);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(triangles.size() * sizeof(Vertex)), triangles.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)triangles.size());
}

// A quad from its four corners in order around it.
std::vector<Vertex> quad(Vertex a, Vertex b, Vertex c, Vertex d)
{
    return {a, b, c, a, c, d};
}

// The floor's far edge: a near horizontal seam rising one row every 6.3 pixels, the slope of the VM's floor ticks.
float floor_edge(float x)
{
    return 40.0f + x / 6.3f;
}

// The panel seam: a near vertical edge leaning one column every 7 rows.
float panel_edge(float y)
{
    return 150.0f + (y - 100.0f) / 7.0f;
}

// The fog coloured fill, which leaves depth at the clear, then depth tested opaque surfaces.
void begin_scene()
{
    glClearColor(kFog[0] / 255.0f, kFog[1] / 255.0f, kFog[2] / 255.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glViewport(0, 0, kW, kH);
    glUseProgram(scene_program);
    glUniform2f(scene_size, (float)kW, (float)kH);
    glBindVertexArray(scene_vao);
    glBindBuffer(GL_ARRAY_BUFFER, scene_vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
}

// The clear and the meshes as the cartridge draws them into the world pass. The wall and the right panel sit kGap off
// the edges they should share.
void draw_seam_scene()
{
    begin_scene();
    // A floor receding from the bottom of the picture to the wall.
    fill(quad({0, 0, 0.20f}, {kW, 0, 0.22f}, {kW, floor_edge(kW), 0.62f}, {0, floor_edge(0), 0.60f}), kFloor);
    // The wall above it, slanted in depth.
    fill(quad({0, floor_edge(0) + kGap, 0.60f}, {kW, floor_edge(kW) + kGap, 0.62f}, {kW, 100, 0.66f}, {0, 100, 0.64f}),
         kWall);
    // Two wall panels at different depths meeting on a near vertical seam.
    fill(quad({0, 100, 0.50f}, {panel_edge(100), 100, 0.50f}, {panel_edge(kTop), kTop, 0.50f}, {0, kTop, 0.50f}),
         kPanelLeft);
    fill(quad({panel_edge(100) + kGap, 100, 0.70f}, {kW, 100, 0.72f}, {kW, kTop, 0.72f},
              {panel_edge(kTop) + kGap, kTop, 0.70f}),
         kPanelRight);
    // Two quads a whole three pixels apart: a gap the RDP shows too.
    fill(quad({100, kSlotY0, 0.40f}, {kSlotX, kSlotY0, 0.40f}, {kSlotX, kSlotY1, 0.40f}, {100, kSlotY1, 0.40f}), kWall);
    fill(quad({kSlotX + kSlotWidth, kSlotY0, 0.40f}, {300, kSlotY0, 0.40f}, {300, kSlotY1, 0.40f},
              {kSlotX + kSlotWidth, kSlotY1, 0.40f}),
         kWall);
    glDisable(GL_DEPTH_TEST);
}

// A concave crease: two planes meeting on a shared edge, each farther toward the crease, steep in depth.
void draw_crease_scene()
{
    begin_scene();
    const float crease = 161.37f;
    fill(quad({0, 0, 0.10f}, {crease, 0, 0.95f}, {crease + 20, kH, 0.95f}, {0, kH, 0.10f}), kFloor);
    fill(quad({crease, 0, 0.95f}, {kW, 0, 0.30f}, {kW, kH, 0.30f}, {crease + 20, kH, 0.95f}), kWall);
    glDisable(GL_DEPTH_TEST);
}

// The seams Artist read on VM 5000 at the native scale, each drawn with its meshes apart by gap times its width (zero:
// the meshes share their edges and no pixel shows the clear).
// - A ceiling split on a shallow diagonal, one row every 8.8 pixels as from (571,0) to (835,30), that crosses the top
//   edge of the view, where a pixel has no neighbour above it.
// - A vertical seam at x 83, rows 22 to 28, beside a wall receding steeply toward it: 0.02 of depth a pixel, 0.97 at
//   the pixel beside the seam, so that pixel plus twice the slope lies past the clear.
// - A horizontal seam above a floor just as steep (0.97 on the row beside the seam), under a flat wall at 0.97.
// - A vertical seam ending on a horizontal one: the pixel where they meet has a gap on both sides along both axes.
// - A pillar crossing the top edge with the clear on both sides of it: real geometry, whose pixels stay.
float ceiling_edge(float x)
{
    return 203.0f - (x - 100.0f) * (30.0f / 264.0f);
}

void draw_vm_scene(float gap)
{
    begin_scene();
    const float diagonal = 0.125f * gap, seam = 0.05f * gap;
    const auto ceiling = [](float x) { return 0.84f + (x - 100.0f) * 0.0002f; };
    fill(quad({100, ceiling_edge(100) + diagonal, ceiling(100)}, {kW, ceiling_edge(kW) + diagonal, ceiling(kW)},
              {kW, 210, ceiling(kW)}, {100, 210, ceiling(100)}),
         kWall);
    fill(quad({100, 150, ceiling(100)}, {kW, 150, ceiling(kW)}, {kW, ceiling_edge(kW) - diagonal, ceiling(kW)},
              {100, ceiling_edge(100) - diagonal, ceiling(100)}),
         kPanelLeft);
    fill(quad({20, 150, 0.50f}, {60, 150, 0.50f}, {50, 210, 0.50f}, {30, 210, 0.50f}), kPanelRight);

    fill(quad({40, 22, 0.10f}, {83.5f - seam, 22, 0.99f}, {83.5f - seam, 29, 0.99f}, {40, 29, 0.10f}), kWall);
    fill(quad({83.5f + seam, 22, 0.60f}, {130, 22, 0.60f}, {130, 29, 0.60f}, {83.5f + seam, 29, 0.60f}), kPanelRight);

    fill(quad({140, 60, 0.77f}, {200, 60, 0.77f}, {200, 70.5f - seam, 0.99f}, {140, 70.5f - seam, 0.99f}), kFloor);
    fill(quad({140, 70.5f + seam, 0.97f}, {200, 70.5f + seam, 0.97f}, {200, 80, 0.97f}, {140, 80, 0.97f}), kWall);

    fill(quad({200, 20, 0.40f}, {300, 20, 0.40f}, {300, 40.5f - seam, 0.40f}, {200, 40.5f - seam, 0.40f}), kFloor);
    fill(quad({200, 40.5f + seam, 0.45f}, {250.5f - seam, 40.5f + seam, 0.45f}, {250.5f - seam, 60, 0.45f},
              {200, 60, 0.45f}),
         kPanelLeft);
    fill(quad({250.5f + seam, 40.5f + seam, 0.50f}, {300, 40.5f + seam, 0.50f}, {300, 60, 0.50f},
              {250.5f + seam, 60, 0.50f}),
         kPanelRight);
    glDisable(GL_DEPTH_TEST);
}

void draw_vm_seams()
{
    draw_vm_scene(1.0f);
}

void draw_vm_joined()
{
    draw_vm_scene(0.0f);
}

struct Target {
    GLuint framebuffer = 0, color = 0, depth = 0;
    int width = 0, height = 0;
};

// A colour image as Fast3D makes a single sampled one: the colour texture (RGB8 for a game surface) and a
// DEPTH24_STENCIL8 depth texture with nearest filtering and no compare, which the in place seal reads.
Target make_target(int w, int h, bool rgb = false)
{
    Target t;
    t.width = w;
    t.height = h;
    glGenTextures(1, &t.color);
    glBindTexture(GL_TEXTURE_2D, t.color);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, rgb ? GL_RGB8 : GL_RGBA8, w, h, 0, rgb ? GL_RGB : GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glGenTextures(1, &t.depth);
    glBindTexture(GL_TEXTURE_2D, t.depth);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_NONE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH24_STENCIL8, w, h, 0, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, nullptr);
    glBindTexture(GL_TEXTURE_2D, 0);
    glGenFramebuffers(1, &t.framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, t.framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.color, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, t.depth, 0);
    check(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE, "the target framebuffer is complete");
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    return t;
}

void free_target(Target& t)
{
    glDeleteFramebuffers(1, &t.framebuffer);
    glDeleteTextures(1, &t.color);
    glDeleteTextures(1, &t.depth);
}

N64c::F3dWorldSurface surface_of(const Target& t)
{
    return {t.color, t.depth, t.width, t.height};
}

struct Picture {
    int width, height;
    std::vector<uint8_t> rgba;
    Rgb at(int x, int y) const
    {
        const uint8_t* p = &rgba[((size_t)y * width + x) * 4];
        return {p[0], p[1], p[2]};
    }
};

Picture read(const Target& t)
{
    Picture p{t.width, t.height, std::vector<uint8_t>((size_t)t.width * t.height * 4)};
    glBindFramebuffer(GL_READ_FRAMEBUFFER, t.framebuffer);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, t.width, t.height, GL_RGBA, GL_UNSIGNED_BYTE, p.rgba.data());
    return p;
}

// The criterion Tinker read the VM capture with: a pixel far redder than it is green or blue.
bool reddish(Rgb c)
{
    return c[0] > 120 && c[0] > c[1] + 60 && c[0] > c[2] + 60;
}

// Any resolved pixel carrying fog red, down to one sample out of eight against any combination of the four scene
// surfaces (every surface colour has R <= 60, G >= R + 30 and B >= R + 30).
bool part_red(Rgb c)
{
    return c[0] > 62 || c[0] + 20 > c[1] || c[0] + 20 > c[2];
}

int part_red_below(const Picture& p, int rows)
{
    int count = 0;
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < p.width; ++x)
            count += part_red(p.at(x, y)) ? 1 : 0;
    return count;
}

int reddish_below(const Picture& p, int rows)
{
    int count = 0;
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < p.width; ++x)
            count += reddish(p.at(x, y)) ? 1 : 0;
    return count;
}

bool same(Rgb a, Rgb b, int tolerance = 0)
{
    for (int i = 0; i < 3; ++i)
        if (std::abs(a[i] - b[i]) > tolerance) return false;
    return true;
}

// Whether c is one of the surface colours or the mean of two of them (a sealed pixel's neighbours).
bool surface_or_mean(Rgb c)
{
    const Rgb surfaces[] = {kFloor, kWall, kPanelLeft, kPanelRight};
    for (const Rgb& a : surfaces) {
        if (same(c, a)) return true;
        for (const Rgb& b : surfaces)
            if (same(c, {(a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2}, 1)) return true;
    }
    return false;
}

// The world picture through F3dWorldTarget into a native target of tw x th, as the world pass composites it.
Picture composite(N64c::F3dWorldTarget& world, int tw, int th, bool area, bool smooth, void (*scene)())
{
    Target native = make_target(tw, th);
    glBindFramebuffer(GL_FRAMEBUFFER, native.framebuffer);
    world.SetSmooth(smooth);
    check(world.Begin(kW, kH, area), "the world pass begins");
    world.Bind();
    scene();
    world.End(tw, th, {0, 0, tw, th}, area);
    GLint bound = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &bound);
    check((GLuint)bound == native.framebuffer, "the composite leaves the native target bound");
    Picture p = read(native);
    free_target(native);
    return p;
}

// The scene drawn straight into a game surface and sealed there inside clip, as the native scale draws a view.
Picture in_place(N64c::F3dWorldTarget& world, void (*scene)(), N64c::F3dWorldRect clip)
{
    Target surface = make_target(kW, kH, true);
    glBindFramebuffer(GL_FRAMEBUFFER, surface.framebuffer);
    scene();
    world.SealInPlace(surface_of(surface), clip);
    GLint bound = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &bound);
    check((GLuint)bound == surface.framebuffer, "the seal leaves the game surface bound");
    Picture p = read(surface);
    free_target(surface);
    return p;
}

Picture raw_picture(void (*scene)())
{
    Target t = make_target(kW, kH, true);
    scene();
    Picture p = read(t);
    free_target(t);
    return p;
}

// The VM 5000 seams at the native scale. The joined scene's clear pixels are the real sky: the sealed picture must hold
// exactly those, and differ from the raw one exactly at its seam pixels.
void vm_seams_at_native_scale(N64c::F3dWorldTarget& world)
{
    const Picture raw = raw_picture(draw_vm_seams), joined = raw_picture(draw_vm_joined);
    int seams = 0, top_row = 0, junction = 0, sky_kept = 0;
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x) {
            const bool seam = reddish(raw.at(x, y)) && !reddish(joined.at(x, y));
            seams += seam;
            top_row += seam && y == kH - 1;
            sky_kept += reddish(joined.at(x, y)) && reddish(raw.at(x, y));
        }
    junction = reddish(raw.at(250, 40)) && reddish(raw.at(249, 40)) && reddish(raw.at(250, 41));
    bool vertical = true;
    for (int y = 22; y <= 28; ++y) vertical = vertical && reddish(raw.at(83, y)) && !reddish(raw.at(82, y));
    std::printf("world_seal: VM scene holds %d seam pixels, %d on the top edge\n", seams, top_row);
    check(seams >= 40, "the VM scene reproduces the seam pixels");
    check(top_row >= 2, "the ceiling seam crosses the top edge with a run of gap pixels");
    check(vertical, "the vertical seam is a seven pixel red line at x 83");
    check(reddish(raw.at(150, 70)), "the steep floor seam shows the clear");
    check(junction == 1, "the junction pixel has a gap on both sides along both axes");
    check(sky_kept > 1000, "the joined scene keeps the clear as sky");

    const auto compare = [&](const Picture& sealed, const char* what) {
        int red = 0, lost_sky = 0, changed = 0, wrong = 0;
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x) {
                const bool sky = reddish(joined.at(x, y));
                const bool seam = reddish(raw.at(x, y)) && !sky;
                red += reddish(sealed.at(x, y)) && !sky;
                lost_sky += sky && !same(sealed.at(x, y), raw.at(x, y));
                const bool differs = !same(sealed.at(x, y), raw.at(x, y));
                changed += differs;
                wrong += differs != seam;
                if (differs != seam && wrong <= 4)
                    std::fprintf(stderr, "world_seal: %s: pixel %d,%d %s\n", what, x, y,
                                 seam ? "is a seam left as drawn" : "changed off a seam");
            }
        std::printf("world_seal: %s: %d seam pixels red, %d changed, %d sky pixels lost, %d changed off a seam\n", what,
                    red, changed, lost_sky, wrong);
        check(red == 0, "no seam pixel stays red");
        check(lost_sky == 0, "the sky beside real geometry keeps its pixels");
        check(wrong == 0, "the seal changes exactly the seam pixels");
    };
    compare(in_place(world, draw_vm_seams, {0, 0, kW, kH}), "native in place");
    compare(composite(world, kW, kH, false, false, draw_vm_seams), "native world target");

    // Only the clip is sealed: the junction to its right keeps its seam, every pixel outside stays as drawn.
    const Picture clipped = in_place(world, draw_vm_seams, {0, 0, 200, kH});
    int inside_red = 0, outside_changed = 0;
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x) {
            if (x < 200) inside_red += reddish(clipped.at(x, y)) && !reddish(joined.at(x, y));
            else outside_changed += !same(clipped.at(x, y), raw.at(x, y));
        }
    check(inside_red == 0, "every seam inside the clip is sealed");
    check(outside_changed == 0, "no pixel outside the clip changes");
    check(reddish(clipped.at(250, 40)), "the junction outside the clip keeps its seam");

    // Scaled composites: the seams leave no red pixel the joined scene does not have.
    for (const bool area : {false, true}) {
        const int tw = area ? kW / 2 : kW * 2, th = area ? kH / 2 : kH * 2;
        const Picture seams_scaled = composite(world, tw, th, area, !area, draw_vm_seams);
        const Picture joined_scaled = composite(world, tw, th, area, !area, draw_vm_joined);
        int extra = 0;
        for (int y = 0; y < th; ++y)
            for (int x = 0; x < tw; ++x)
                extra += reddish(seams_scaled.at(x, y)) && !reddish(joined_scaled.at(x, y));
        std::printf("world_seal: VM scene %s: %d red pixels past the joined scene\n", area ? "area half" : "smooth double",
                    extra);
        check(extra == 0, "the scaled composite holds no seam red pixel");
    }
}

// A wall seam seen past the edge of a nearer pillar, as the camera runs along the wall. The wall is two coplanar quads
// near 0.99 that leave a sub-pixel gap at 100.5, so column 100 (row 100 transposed) shows the clear. The pillar at 0.97
// slides across the wall from one side, its edge at `edge`. It sits at about a third of the wall's distance, and a seam
// pixel must be sealed wherever its edge is.
struct PillarFrame {
    float edge;
    bool left, transpose;
    float center = 100.5f;
};
PillarFrame pillar_frame;

void draw_pillar_scene(float gap)
{
    begin_scene();
    const PillarFrame f = pillar_frame;
    const auto at = [&](float along, float across, float depth) {
        return f.transpose ? Vertex{across, along, depth} : Vertex{along, across, depth};
    };
    const auto wall = [](float along) { return 0.985f + (along - 20.0f) * (0.005f / 160.0f); };
    const float seam = 0.05f * gap;
    const float low = f.center - seam, high = f.center + seam;
    fill(quad(at(20, 20, wall(20)), at(low, 20, wall(low)), at(low, 60, wall(low)), at(20, 60, wall(20))), kWall);
    fill(quad(at(high, 20, wall(high)), at(180, 20, wall(180)), at(180, 60, wall(180)), at(high, 60, wall(high))),
         kPanelLeft);
    const float x0 = f.left ? 10.0f : f.edge, x1 = f.left ? f.edge : 190.0f;
    fill(quad(at(x0, 10, 0.97f), at(x1, 10, 0.97f), at(x1, 70, 0.97f), at(x0, 70, 0.97f)), kPanelRight);
    glDisable(GL_DEPTH_TEST);
}

void draw_pillar_seam()
{
    draw_pillar_scene(1.0f);
}

void draw_pillar_joined()
{
    draw_pillar_scene(0.0f);
}

// Regression: the seal predicted the wall's depth at a seam pixel from the wall pixel beside it and the pixel past
// that. When the pixel past it was the pillar, that step was the jump to the pillar, not the wall's slope: the
// prediction ran past the clear and the seam stayed red in the frames where the pillar's edge sat two pixels off the
// seam. Running along a wall, every nearer edge sweeping across a seam showed it as a 1 px red line for a frame.
void seam_beside_nearer_pillar(N64c::F3dWorldTarget& world)
{
    int frames = 0, red_frames = 0, red_pixels = 0, wrong_pixels = 0, seam_pixels = 0;
    for (const bool transpose : {false, true})
        for (const bool left : {true, false})
            for (float edge = left ? 90.0f : 101.0f; left ? edge < 100.45f : edge <= 111.0f; edge += 0.5f) {
                pillar_frame = {edge, left, transpose};
                // The wall recedes toward a pillar on the right. With its edge in (102.5, 103.5] only two wall pixels
                // lie between the gap and the pillar: no step of the wall's own is left to carry, and the far pixel
                // reads as behind both its sides, as it did before this test. Its seam must still close.
                const bool band = !left && edge > 102.5f && edge <= 103.5f;
                const Picture raw = raw_picture(draw_pillar_seam), joined = raw_picture(draw_pillar_joined);
                const Picture sealed = in_place(world, draw_pillar_seam, {0, 0, kW, kH});
                const Picture target = composite(world, kW, kH, false, false, draw_pillar_seam);
                int red = 0, wrong = 0, seams = 0;
                for (int y = 0; y < kH; ++y)
                    for (int x = 0; x < kW; ++x) {
                        const bool seam = reddish(raw.at(x, y)) && !reddish(joined.at(x, y));
                        seams += seam;
                        for (const Picture* p : {&sealed, &target}) {
                            const bool differs = !same(p->at(x, y), raw.at(x, y));
                            red += reddish(p->at(x, y)) && !reddish(joined.at(x, y));
                            wrong += differs != seam && !band;
                            if (differs != seam && !band && wrong_pixels + wrong <= 8)
                                std::fprintf(stderr, "world_seal: pillar %s %s edge %.2f %s: pixel %d,%d %s\n",
                                             left ? "left" : "right", transpose ? "horizontal" : "vertical", edge,
                                             p == &sealed ? "in place" : "world target", x, y,
                                             seam ? "is a seam left as drawn" : "changed off a seam");
                        }
                    }
                ++frames;
                red_frames += red > 0;
                red_pixels += red;
                wrong_pixels += wrong;
                seam_pixels += seams;
                if (red > 0 && red_frames <= 4)
                    std::fprintf(stderr, "world_seal: pillar %s of a %s seam, edge %.2f: %d seam pixels red\n",
                                 left ? "left" : "right", transpose ? "horizontal" : "vertical", edge, red / 2);
            }
    std::printf("world_seal: pillar sweep: %d frames, %d seam pixels, %d frames with a red seam, %d red, "
                "%d changed off a seam\n",
                frames, seam_pixels, red_frames, red_pixels, wrong_pixels);
    check(seam_pixels >= frames * 30, "every pillar frame holds a seam the length of the wall");
    check(red_frames == 0, "no frame of the pillar sweep leaves the seam red");
    check(wrong_pixels == 0, "the seal changes exactly the seam pixels in every pillar frame");
}

// The in place seal reads the surface where it is: it copies nothing out of it, shades only the clip into a cleared
// image the clip's size and copies that image back over the clip. It used to copy the whole surface's colour and depth
// out, shade the whole surface and copy the whole surface back through a scissor for every view, so a four view split
// screen moved the surface four times over. Later it shaded the clip of a sealed image the size of the whole surface,
// which a tile based GPU loads and stores whole for every view.
void in_place_seal_touches_only_its_clip(N64c::F3dWorldTarget& world)
{
    Target surface = make_target(kW, kH, true);
    glBindFramebuffer(GL_FRAMEBUFFER, surface.framebuffer);
    draw_vm_seams();
    const auto seal = [&](N64c::F3dWorldRect clip, N64c::F3dWorldRect region, const char* what) {
        blits.clear();
        clears.clear();
        draws.clear();
        recording = true;
        world.SealInPlace(surface_of(surface), clip);
        recording = false;
        const std::array<int, 4> image{0, 0, region.width, region.height};
        const std::array<int, 4> rect{region.x, region.y, region.x + region.width, region.y + region.height};
        const bool uses_invalidate = world.UsesInvalidateFramebuffer();
        const bool one_copy = blits.size() == 1 && blits[0].mask == GL_COLOR_BUFFER_BIT &&
                              blits[0].source == image && blits[0].destination == rect;
        const bool discard_ok = uses_invalidate ? clears.empty() : (clears.size() == 1 && clears[0] == GL_COLOR_BUFFER_BIT);
        const bool one_draw = draws.size() == 1 && !draws[0].scissor && draws[0].viewport == image;
        if (!one_copy || !discard_ok || !one_draw)
            std::fprintf(stderr, "world_seal: %s: %zu copies, %zu clears, %zu draws (invalidate=%d)\n", what,
                         blits.size(), clears.size(), draws.size(), uses_invalidate ? 1 : 0);
        check(one_copy, "the seal's one copy brings the sealed image of the clip back over the clip, and no depth");
        check(discard_ok, "the sealed image is invalidated (or cleared when invalidate is unavailable)");
        check(one_draw, "the seal shades an image the size of the clip, and nothing more");
        return one_copy && one_draw ? (long)region.width * region.height : 0L;
    };
    const int hw = kW / 2, hh = kH / 2;
    const N64c::F3dWorldRect quarters[] = {{0, 0, hw, hh}, {hw, 0, kW - hw, hh}, {0, hh, hw, kH - hh},
                                           {hw, hh, kW - hw, kH - hh}};
    long copied = 0;
    for (const N64c::F3dWorldRect& quarter : quarters) copied += seal(quarter, quarter, "split screen view");
    std::printf("world_seal: a four view split screen shades and copies %ld pixels of a %d pixel surface\n", copied,
                kW * kH);
    check(copied == (long)kW * kH, "four views shade and copy the surface's pixels once between them");
    seal({-8, -8, kW + 16, kH + 16}, {0, 0, kW, kH}, "clip past the surface");
    if (world.UsesInvalidateFramebuffer()) {
        world.ForceInvalidateUnsupported();
        seal(quarters[0], quarters[0], "clear fallback when invalidate unsupported");
        world.ResetMsaaCaps();
    }
    // Zero-copy full-surface color texture swap: eliminates the copy-back glBlitFramebuffer on 1P full-surface seals.
    {
        Target ref_surface = make_target(kW, kH, true);
        glBindFramebuffer(GL_FRAMEBUFFER, ref_surface.framebuffer);
        draw_vm_seams();
        world.SealInPlace(surface_of(ref_surface), {0, 0, kW, kH});
        const Picture ref_pic = read(ref_surface);
        free_target(ref_surface);

        Target swap_surface = make_target(kW, kH, true);
        glBindFramebuffer(GL_FRAMEBUFFER, swap_surface.framebuffer);
        draw_vm_seams();
        int swap_calls = 0;
        struct SwapCtx {
            Target* target;
            int* calls;
        } ctx{&swap_surface, &swap_calls};
        world.SetColorSwapper(
            [](void* user, GLuint fbo, GLuint old_tex, GLuint new_tex, int samples) -> bool {
                auto* c = static_cast<SwapCtx*>(user);
                if (samples != 1 || fbo != c->target->framebuffer || old_tex != c->target->color) return false;
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
                glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, new_tex, 0);
                c->target->color = new_tex;
                ++(*c->calls);
                return true;
            },
            &ctx);
        blits.clear();
        draws.clear();
        recording = true;
        world.SealInPlace(surface_of(swap_surface), {0, 0, kW, kH});
        recording = false;
        world.SetColorSwapper(nullptr, nullptr);
        check(glGetError() == GL_NO_ERROR, "zero-copy single-sampled swap produces no GL error");
        check(swap_calls == 1, "full-surface single-sampled seal invokes color swapper once");
        check(blits.empty(), "full-surface single-sampled swap skips glBlitFramebuffer copy-back");
        check(draws.size() == 1, "full-surface single-sampled swap executes one seal draw");
        const Picture swapped_pic = read(swap_surface);
        int diff = 0;
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x)
                diff += !same(swapped_pic.at(x, y), ref_pic.at(x, y));
        check(diff == 0, "zero-copy single-sampled swap matches blitted seal bit-for-bit");
        free_target(swap_surface);
    }
    blits.clear();
    recording = true;
    world.SealInPlace(surface_of(surface), {kW, 0, 10, kH});
    recording = false;
    check(blits.empty(), "a clip outside the surface seals nothing");
    free_target(surface);
}

void set_reach(N64c::F3dWorldTarget& world, N64c::F3dSealReach reach);

// The seal skips a pixel whose 3 x 3 tiles of 16 x 16 hold nothing drawn (the sky around the meshes). A surface of 1000 x
// 600 holds two seamed meshes in two corners and the depth clear everywhere else: the seal with the tile flags on must
// leave every pixel as the seal with them off does, and it must have sealed the seams (the picture changes).
// The scene of the tile skip tests, drawn into the framebuffer bound at w x h. Variant 0 is two flat seamed meshes in
// two corners. Variant 1 adds what the drawn pixel skip must tell apart: a flat seamed mesh in the middle (its tiles
// span far less than kGap), a plane whose depth slopes by more than kGap per tile, and a nearer block standing on it.
void draw_tile_scene(int w, int h, int variant)
{
    glClearColor(kFog[0] / 255.0f, kFog[1] / 255.0f, kFog[2] / 255.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glViewport(0, 0, w, h);
    glUseProgram(scene_program);
    glUniform2f(scene_size, (float)w, (float)h);
    glBindVertexArray(scene_vao);
    glBindBuffer(GL_ARRAY_BUFFER, scene_vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    // Each pair of quads leaves a slit that covers the pixel centres of one row (y 300.5): the two edges sit either
    // side of it, so that row holds the clear and the seal has a gap to close.
    fill(quad({0, 0, 0.5f}, {450, 0, 0.5f}, {450, 300.45f, 0.5f}, {0, 300.45f, 0.5f}), kWall);
    fill(quad({0, 300.65f, 0.5f}, {450, 300.65f, 0.5f}, {450, 600, 0.5f}, {0, 600, 0.5f}), kWall);
    fill(quad({800, 60, 0.4f}, {900, 60, 0.4f}, {900, 300.45f, 0.4f}, {800, 300.45f, 0.4f}), kFloor);
    fill(quad({800, 300.65f, 0.4f}, {900, 300.65f, 0.4f}, {900, 540, 0.4f}, {800, 540, 0.4f}), kFloor);
    if (variant >= 1) {
        // A flat mesh with a slit at y 480.5, its depth the same in every tile around it.
        fill(quad({500, 400, 0.3f}, {700, 400, 0.3f}, {700, 480.45f, 0.3f}, {500, 480.45f, 0.3f}), kPanelLeft);
        fill(quad({500, 480.65f, 0.3f}, {700, 480.65f, 0.3f}, {700, 560, 0.3f}, {500, 560, 0.3f}), kPanelLeft);
        // A plane receding 0.06 over 200 rows (3e-4 a row, far over kGap in a tile), with a nearer block on it.
        fill(quad({500, 100, 0.2f}, {700, 100, 0.2f}, {700, 300, 0.26f}, {500, 300, 0.26f}), kPanelRight);
        fill(quad({580, 150, 0.15f}, {620, 150, 0.15f}, {620, 250, 0.15f}, {580, 250, 0.15f}), kFloor);
    }
    glDisable(GL_DEPTH_TEST);
}

void tile_skip_is_exact(N64c::F3dWorldTarget& world, N64c::F3dSealReach reach, int variant)
{
    const int w = 1000, h = 600;
    const auto draw_scene = [&](Target& t) {
        glBindFramebuffer(GL_FRAMEBUFFER, t.framebuffer);
        draw_tile_scene(w, h, variant);
    };
    set_reach(world, reach);
    const auto sealed = [&](bool tiles, size_t* seal_draws, Picture* raw_out) {
        Target surface = make_target(w, h, true);
        draw_scene(surface);
        if (raw_out) *raw_out = read(surface);
        world.SetSealTileSkip(tiles);
        draws.clear();
        blits.clear();
        clears.clear();
        recording = true;
        world.SealInPlace(surface_of(surface), {0, 0, w, h});
        recording = false;
        *seal_draws = draws.size();
        if (tiles && draws.size() > 1) {
            check(blits.empty(), "a seal with the tile ranges copies back by a draw that skips the clean pixels");
            // The seal leaves the clean pixels unwritten: an invalidated image would hand them back as stale tile
            // memory on a tile GPU (Adreno, Mali), so it takes a defined clear instead.
            bool cleared_color = false;
            for (const GLbitfield mask : clears) cleared_color |= (mask & GL_COLOR_BUFFER_BIT) != 0;
            check(cleared_color, "a seal that leaves clean pixels unwritten clears its image, never invalidates it");
        }
        check(glGetError() == GL_NO_ERROR, "the seal with or without the tile flags raises no GL error");
        const Picture picture = read(surface);
        free_target(surface);
        return picture;
    };
    size_t draws_on = 0, draws_off = 0;
    Picture raw;
    const Picture with_tiles = sealed(true, &draws_on, &raw);
    const Picture without_tiles = sealed(false, &draws_off, nullptr);
    // The tile grid drawn by the fragment shader (the compute seal off) is the other way the tiles are sealed.
    // The compute seal is off unless asked for: it measured 4.5 times the grid on a native 8K AMD Radeon.
    static bool default_checked = false;
    if (!default_checked) {
        default_checked = true;
        check(!world.SealComputeEnabled(), "the compute seal is off until it is asked for");
        check(world.SealSwapEnabled(), "the image swap of a large seal is on until it is switched off");
        world.SetSealSwap(false);
        check(!world.SealSwapEnabled(), "the image swap turns off when asked");
        world.SetSealSwap(true);
    }
    world.SetSealCompute(false);
    size_t draws_grid = 0;
    const Picture with_grid = sealed(true, &draws_grid, nullptr);
    world.SetSealCompute(true);
    check(world.SealComputeEnabled(), "the compute seal turns on when asked for");
    world.SetSealCompute(false);
    world.SetSealTileSkip(true);
    int differing = 0, changed = 0, grid_differing = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            differing += !same(with_tiles.at(x, y), without_tiles.at(x, y));
            grid_differing += !same(with_grid.at(x, y), without_tiles.at(x, y));
            changed += !same(with_tiles.at(x, y), raw.at(x, y));
        }
    check(grid_differing == 0, "the tile grid drawn by the fragment shader matches the seal without the tile flags");
    std::printf("world_seal: tile skip variant %d at reach %d x %d: on %zu draws, off %zu draws, %d pixels differ, %d pixels sealed\n",
                variant, reach.x, reach.y, draws_on, draws_off, differing, changed);
    // The three range passes and the clean copy back are four more draws, and only when on. A GL that cannot draw to
    // float colour takes none of them and must still match.
    // With the compute seal (OpenGL 4.3) the seal is a dispatch, not a draw: the three range passes and the copy back.
    check((draws_on == 5 || draws_on == 4 || draws_on == 1) && draws_off == 1,
          "the tile ranges are four more draws, or three and the compute seal, and only when on");
    if (draws_on == 1) std::fprintf(stderr, "world_seal: this GL draws no float colour, the tile ranges were not taken\n");
    check(differing == 0, "the seal with the tile flags matches the seal without them pixel for pixel");
    check(changed > 0, "the seal closed the seams of the scene, so the comparison is not of two untouched pictures");
    set_reach(world, {1, 1}); // the reach every later scene of this test is written for
}

// The area composite of a world target takes the sealed pixels of the dirty tiles and the unsealed colour of the clean
// ones. Its picture must match the composite of a seal with the tile ranges off, pixel for pixel, for the exact 2x
// reduction and for a ratio that takes the general loop.
void tile_skip_area_is_exact(N64c::F3dWorldTarget& world, N64c::F3dSealReach reach, int variant)
{
    const int w = 1000, h = 600;
    set_reach(world, reach);
    const auto composed = [&](bool tiles, int tw, int th, size_t* area_draws) {
        Target native = make_target(tw, th);
        glBindFramebuffer(GL_FRAMEBUFFER, native.framebuffer);
        world.SetSmooth(false);
        world.SetSealTileSkip(tiles);
        check(world.Begin(w, h, true), "the world pass begins");
        world.Bind();
        draw_tile_scene(w, h, variant);
        draws.clear();
        recording = true;
        world.End(tw, th, {0, 0, tw, th}, true);
        recording = false;
        *area_draws = draws.size();
        check(glGetError() == GL_NO_ERROR, "the area composite with or without the tile ranges raises no GL error");
        const Picture picture = read(native);
        free_target(native);
        return picture;
    };
    const int sizes[][2] = {{w / 2, h / 2}, {w * 2 / 5, h * 2 / 5}};
    for (const auto& size : sizes) {
        size_t draws_on = 0, draws_off = 0;
        const Picture with_tiles = composed(true, size[0], size[1], &draws_on);
        const Picture without_tiles = composed(false, size[0], size[1], &draws_off);
        int differing = 0;
        for (int y = 0; y < size[1]; ++y)
            for (int x = 0; x < size[0]; ++x) differing += !same(with_tiles.at(x, y), without_tiles.at(x, y));
        std::printf("world_seal: area composite variant %d at %d x %d, reach %d x %d: on %zu draws, off %zu draws, %d pixels differ\n",
                    variant, size[0], size[1], reach.x, reach.y, draws_on, draws_off, differing);
        check((draws_on == 5 || draws_on == 4 || draws_on == 2) && draws_off == 2,
              "the tile ranges are three more draws, or two and the compute seal, and only when on");
        check(differing == 0, "the area composite with the tile ranges matches the one without them pixel for pixel");
    }
    world.SetSealTileSkip(true);
    set_reach(world, {1, 1});
}

// A two-view and a four-view split screen frame drawn onto one game surface: each view clears its own viewport/scissor
// to fog red, draws two wall quads separated by a sub-pixel seam, and seals in place over its own clip. Every view must
// seal cleanly with zero pixels altered outside its clip.
void split_screen_views_seal_in_place(N64c::F3dWorldTarget& world)
{
    const auto draw_view_scene = [](const N64c::F3dWorldRect& v, float gap) {
        glEnable(GL_SCISSOR_TEST);
        glScissor(v.x, v.y, v.width, v.height);
        glClearColor(kFog[0] / 255.0f, kFog[1] / 255.0f, kFog[2] / 255.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        glDepthMask(GL_TRUE);
        glViewport(v.x, v.y, v.width, v.height);
        glUseProgram(scene_program);
        glUniform2f(scene_size, (float)v.width, (float)v.height);
        glBindVertexArray(scene_vao);
        glBindBuffer(GL_ARRAY_BUFFER, scene_vbo);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);

        const float w = (float)v.width, h = (float)v.height;
        const float y0 = h * 0.15f, y1 = h * 0.80f;
        const float x_bot = w * 0.45f, x_top = w * 0.55f;
        const float g = kGap * gap;
        fill(quad({w * 0.10f, y0, 0.50f}, {x_bot, y0, 0.50f}, {x_top, y1, 0.50f}, {w * 0.10f, y1, 0.50f}), kPanelLeft);
        fill(quad({x_bot + g, y0, 0.70f}, {w * 0.90f, y0, 0.72f}, {w * 0.90f, y1, 0.72f}, {x_top + g, y1, 0.70f}),
             kPanelRight);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_SCISSOR_TEST);
    };

    const auto run_split = [&](const std::vector<N64c::F3dWorldRect>& views, const char* name) {
        Target joined_target = make_target(kW, kH, true);
        for (const auto& v : views) draw_view_scene(v, 0.0f);
        const Picture joined = read(joined_target);
        free_target(joined_target);

        Target surface = make_target(kW, kH, true);
        for (const auto& v : views) draw_view_scene(v, 1.0f);
        const Picture raw = read(surface);

        long copied_pixels = 0;
        for (size_t i = 0; i < views.size(); ++i) {
            const auto& v = views[i];
            int view_raw_seams = 0;
            for (int y = v.y; y < v.y + v.height; ++y)
                for (int x = v.x; x < v.x + v.width; ++x)
                    view_raw_seams += reddish(raw.at(x, y)) && !reddish(joined.at(x, y));
            check(view_raw_seams >= 6, "split screen view holds fog red wall seam pixels before sealing");

            const Picture before = read(surface);
            blits.clear();
            draws.clear();
            recording = true;
            glBindFramebuffer(GL_FRAMEBUFFER, surface.framebuffer);
            world.SealInPlace(surface_of(surface), v);
            recording = false;

            const std::array<int, 4> image{0, 0, v.width, v.height};
            const std::array<int, 4> rect{v.x, v.y, v.x + v.width, v.y + v.height};
            check(blits.size() == 1 && blits[0].mask == GL_COLOR_BUFFER_BIT && blits[0].source == image &&
                      blits[0].destination == rect,
                  "split screen view seals with one colour blit of its clip's image");
            check(draws.size() == 1 && !draws[0].scissor && draws[0].viewport == image,
                  "split screen view shades an image the size of its clip alone");
            copied_pixels += (long)v.width * v.height;

            const Picture after = read(surface);
            int outside_changed = 0;
            for (int y = 0; y < kH; ++y)
                for (int x = 0; x < kW; ++x) {
                    const bool in_view = x >= v.x && x < v.x + v.width && y >= v.y && y < v.y + v.height;
                    if (!in_view && !same(after.at(x, y), before.at(x, y))) ++outside_changed;
                }
            check(outside_changed == 0, "sealing one split screen view changes no pixel outside its clip");
        }

        const Picture sealed = read(surface);
        int red = 0, lost_sky = 0, wrong = 0;
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x) {
                const bool sky = reddish(joined.at(x, y));
                const bool seam = reddish(raw.at(x, y)) && !sky;
                red += reddish(sealed.at(x, y)) && !sky;
                lost_sky += sky && !same(sealed.at(x, y), raw.at(x, y));
                wrong += (!same(sealed.at(x, y), raw.at(x, y))) != seam;
            }
        std::printf("world_seal: %s (%zu views): %d red seams left, %d sky lost, %d off-seam, %ld pixels copied\n",
                    name, views.size(), red, lost_sky, wrong, copied_pixels);
        check(red == 0, "every split screen view holds zero fog red seam pixels after sealing");
        check(lost_sky == 0, "split screen fog red sky stays untouched in every view");
        check(wrong == 0, "split screen seal changes exactly the seam pixels");
        check(copied_pixels == (long)kW * kH, "split screen views copy the surface pixels once between them");
        free_target(surface);
    };

    const int hw = kW / 2, hh = kH / 2;
    run_split({{0, 0, hw, kH}, {hw, 0, kW - hw, kH}}, "2-view vertical");
    run_split({{0, 0, kW, hh}, {0, hh, kW, kH - hh}}, "2-view horizontal");
    run_split({{0, 0, hw, hh}, {hw, 0, kW - hw, hh}, {0, hh, hw, kH - hh}, {hw, hh, kW - hw, kH - hh}},
              "4-view quadrants");
}

struct MsaaTarget {
    GLuint framebuffer = 0, color = 0, depth = 0;
    int width = 0, height = 0, samples = 0;
};

MsaaTarget make_msaa_target(const N64c::F3dMsaaGl& msaa, int w, int h, int samples)
{
    MsaaTarget t;
    t.width = w;
    t.height = h;
    t.samples = samples;
    glGenTextures(1, &t.color);
    msaa.AllocateTexture(t.color, samples, GL_RGBA8, w, h);
    glGenTextures(1, &t.depth);
    msaa.AllocateTexture(t.depth, samples, GL_DEPTH24_STENCIL8, w, h);
    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, 0);
    glGenFramebuffers(1, &t.framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, t.framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D_MULTISAMPLE, t.color, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D_MULTISAMPLE, t.depth, 0);
    check(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE, "the MSAA target framebuffer is complete");
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    return t;
}

void free_msaa_target(MsaaTarget& t)
{
    glDeleteFramebuffers(1, &t.framebuffer);
    glDeleteTextures(1, &t.color);
    glDeleteTextures(1, &t.depth);
}

Picture resolve_msaa(const MsaaTarget& t)
{
    Target resolved = make_target(t.width, t.height);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, t.framebuffer);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, resolved.framebuffer);
    glDisable(GL_SCISSOR_TEST);
    glBlitFramebuffer(0, 0, t.width, t.height, 0, 0, t.width, t.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, resolved.framebuffer);
    Picture p = read(resolved);
    free_target(resolved);
    return p;
}

Picture raw_msaa_picture(const N64c::F3dMsaaGl& msaa, int samples, void (*scene)())
{
    MsaaTarget t = make_msaa_target(msaa, kW, kH, samples);
    scene();
    Picture p = resolve_msaa(t);
    free_msaa_target(t);
    return p;
}

Picture in_place_msaa(N64c::F3dWorldTarget& world, const N64c::F3dMsaaGl& msaa, int samples, void (*scene)(),
                      N64c::F3dWorldRect clip)
{
    MsaaTarget surface = make_msaa_target(msaa, kW, kH, samples);
    glBindFramebuffer(GL_FRAMEBUFFER, surface.framebuffer);
    scene();
    while (glGetError() != GL_NO_ERROR) {}
    world.SealInPlace({surface.color, surface.depth, surface.width, surface.height, surface.samples}, clip);
    check(glGetError() == GL_NO_ERROR, "the MSAA seal produces no GL error");
    GLint bound = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &bound);
    check((GLuint)bound == surface.framebuffer, "the MSAA seal leaves the game surface bound");
    Picture p = resolve_msaa(surface);
    free_msaa_target(surface);
    return p;
}

void msaa_version_probe_checks()
{
    check(N64c::F3dMsaaVersionSupported("3.2.0"), "OpenGL 3.2 supports multisample textures");
    check(N64c::F3dMsaaVersionSupported("3.3.0 Mesa 24.0"), "OpenGL 3.3 supports multisample textures");
    check(N64c::F3dMsaaVersionSupported("4.6.0 NVIDIA"), "OpenGL 4.6 supports multisample textures");
    check(!N64c::F3dMsaaVersionSupported("3.1.0 Mesa"), "OpenGL 3.1 does not support multisample textures");
    check(!N64c::F3dMsaaVersionSupported("3.0.0"), "OpenGL 3.0 does not support multisample textures");
    check(N64c::F3dMsaaVersionSupported("OpenGL ES 3.1 Mesa 24.0"), "OpenGL ES 3.1 supports multisample textures");
    check(N64c::F3dMsaaVersionSupported("OpenGL ES 3.2"), "OpenGL ES 3.2 supports multisample textures");
    check(!N64c::F3dMsaaVersionSupported("OpenGL ES 3.0 Mesa"), "OpenGL ES 3.0 does not support multisample textures");
    check(!N64c::F3dMsaaVersionSupported("OpenGL ES 2.0"), "OpenGL ES 2.0 does not support multisample textures");
    check(!N64c::F3dMsaaVersionSupported(nullptr), "null version string does not support multisample textures");
    check(N64c::F3dSampleShadingVersionSupported("4.0.0"), "OpenGL 4.0 supports per-sample shading");
    check(N64c::F3dSampleShadingVersionSupported("4.6.0 NVIDIA"), "OpenGL 4.6 supports per-sample shading");
    check(!N64c::F3dSampleShadingVersionSupported("3.3.0 Mesa 24.0"), "OpenGL 3.3 falls back to sample masks");
    check(!N64c::F3dSampleShadingVersionSupported("3.2.0"), "OpenGL 3.2 falls back to sample masks");
    check(N64c::F3dSampleShadingVersionSupported("OpenGL ES 3.2 Mesa 24.0"), "OpenGL ES 3.2 supports per-sample shading");
    check(!N64c::F3dSampleShadingVersionSupported("OpenGL ES 3.1 Mesa 24.0"), "OpenGL ES 3.1 falls back to sample masks");
    check(!N64c::F3dSampleShadingVersionSupported(nullptr), "null version string does not support per-sample shading");
    check(N64c::F3dInvalidateVersionSupported("4.3.0"), "OpenGL 4.3 supports glInvalidateFramebuffer");
    check(N64c::F3dInvalidateVersionSupported("4.6.0 NVIDIA"), "OpenGL 4.6 supports glInvalidateFramebuffer");
    check(!N64c::F3dInvalidateVersionSupported("4.2.0 Mesa"), "OpenGL 4.2 falls back to glClear");
    check(N64c::F3dInvalidateVersionSupported("OpenGL ES 3.0 Mesa 24.0"), "OpenGL ES 3.0 supports glInvalidateFramebuffer");
    check(!N64c::F3dInvalidateVersionSupported("OpenGL ES 2.0"), "OpenGL ES 2.0 falls back to glClear");
    check(!N64c::F3dInvalidateVersionSupported(nullptr), "null version string falls back to glClear");
}

// Multisampled scenes: sub-pixel cracks uncover part of a pixel's samples and resolve to part fog red pixels unless the
// seal runs per sample index before the resolve.
void msaa_seams_sealed_before_resolve(N64c::F3dWorldTarget& world)
{
    msaa_version_probe_checks();

    N64c::F3dMsaaGl msaa;
    check(msaa.Init(), "context supports multisample textures for MSAA seal testing");
    if (!msaa.Init()) return;

    int tested_levels = 0;
    for (int samples : {2, 4, 8}) {
        if (!msaa.Supported(samples)) continue;
        ++tested_levels;

        const Picture raw = raw_msaa_picture(msaa, samples, draw_seam_scene);
        const int raw_part_red = part_red_below(raw, kTop);
        std::printf("world_seal: MSAA %dx raw seam scene holds %d part fog red pixels\n", samples, raw_part_red);
        check(raw_part_red >= 20, "MSAA raw seam scene reproduces part fog red pixels after resolve");

        const Picture sealed = in_place_msaa(world, msaa, samples, draw_seam_scene, {0, 0, kW, kH});
        const int sealed_part_red = part_red_below(sealed, kTop);
        std::printf("world_seal: MSAA %dx sealed seam scene holds %d part fog red pixels\n", samples, sealed_part_red);
        check(sealed_part_red == 0, "MSAA sealed seam scene holds zero part fog red pixels after resolve");

        bool clear_kept = true;
        for (int y = kTop + 1; y < kSlotY0 - 1; ++y)
            for (int x = 0; x < kW; ++x)
                clear_kept = clear_kept && same(sealed.at(x, y), kFog);
        check(clear_kept, "MSAA seal keeps the clear where no mesh was drawn");

        bool slot_kept = true;
        for (int y = kSlotY0 + 2; y < kSlotY1 - 2; ++y)
            for (int x = kSlotX; x < kSlotX + kSlotWidth; ++x)
                slot_kept = slot_kept && same(sealed.at(x, y), kFog);
        check(slot_kept, "MSAA seal keeps a gap three pixels wide");

        const Picture vm_raw = raw_msaa_picture(msaa, samples, draw_vm_seams);
        const Picture vm_joined = raw_msaa_picture(msaa, samples, draw_vm_joined);
        const Picture vm_sealed = in_place_msaa(world, msaa, samples, draw_vm_seams, {0, 0, kW, kH});
        int vm_raw_seams = 0, vm_sealed_red = 0, vm_lost_sky = 0;
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x) {
                const bool sky = part_red(vm_joined.at(x, y));
                vm_raw_seams += part_red(vm_raw.at(x, y)) && !sky;
                vm_sealed_red += part_red(vm_sealed.at(x, y)) && !sky;
                vm_lost_sky += sky && !same(vm_sealed.at(x, y), vm_raw.at(x, y));
            }
        std::printf("world_seal: MSAA %dx VM scene: %d raw seam pixels, %d red after seal, %d sky changed\n", samples,
                    vm_raw_seams, vm_sealed_red, vm_lost_sky);
        check(vm_raw_seams >= 30, "MSAA VM scene reproduces part red seam pixels");
        check(vm_sealed_red == 0, "MSAA VM scene leaves zero part red seam pixels after resolve");
        check(vm_lost_sky == 0, "MSAA VM scene keeps sky and anti-aliased sky edges");

        const Picture vm_clipped = in_place_msaa(world, msaa, samples, draw_vm_seams, {0, 0, 200, kH});
        int inside_red = 0, outside_changed = 0;
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x) {
                if (x < 200) inside_red += part_red(vm_clipped.at(x, y)) && !part_red(vm_joined.at(x, y));
                else outside_changed += !same(vm_clipped.at(x, y), vm_raw.at(x, y));
            }
        check(inside_red == 0, "MSAA clipped seal closes every seam inside the clip");
        check(outside_changed == 0, "MSAA clipped seal touches no pixel outside the clip");

        const Picture crease = in_place_msaa(world, msaa, samples, draw_crease_scene, {0, 0, kW, kH});
        check(part_red_below(crease, kH) == 0, "MSAA concave crease holds no part fog red pixel");
    }
    check(tested_levels >= 1 && msaa.Supported(4), "MSAA 4x seal was tested");

    if (msaa.Supported(4)) {
        // Place the crack at 100.375 so it hits a 4x MSAA sample directly (0.375 on Mesa's rotated grid), proving the
        // raw pillar frames carry part red seams and the MSAA seal removes every one.
        int pillar_raw_red_frames = 0, pillar_red_frames = 0, pillar_frames = 0;
        for (const bool transpose : {false, true})
            for (const bool left : {true, false})
                for (float edge = left ? 96.0f : 101.0f; left ? edge < 100.30f : edge <= 106.0f; edge += 0.5f) {
                    pillar_frame = {edge, left, transpose, 100.375f};
                    const Picture raw = raw_msaa_picture(msaa, 4, draw_pillar_seam);
                    const Picture joined = raw_msaa_picture(msaa, 4, draw_pillar_joined);
                    const Picture sealed = in_place_msaa(world, msaa, 4, draw_pillar_seam, {0, 0, kW, kH});
                    int raw_red = 0, red = 0;
                    for (int y = 0; y < kH; ++y)
                        for (int x = 0; x < kW; ++x) {
                            const bool sky = part_red(joined.at(x, y));
                            raw_red += part_red(raw.at(x, y)) && !sky;
                            red += part_red(sealed.at(x, y)) && !sky;
                        }
                    ++pillar_frames;
                    pillar_raw_red_frames += raw_red > 0;
                    pillar_red_frames += red > 0;
                }
        std::printf("world_seal: MSAA 4x pillar sweep: %d frames, %d raw red, %d with part red seam after seal\n",
                    pillar_frames, pillar_raw_red_frames, pillar_red_frames);
        check(pillar_raw_red_frames >= 20, "MSAA 4x pillar sweep reproduces part red seam frames before seal");
        check(pillar_red_frames == 0, "MSAA 4x pillar sweep leaves zero part red seam frames");

        // Verify view-sized MSAA target + single-pass per-sample shading (when supported) and glSampleMaski fallback.
        {
            const N64c::F3dWorldRect quarter{kW / 2, kH / 2, kW - kW / 2, kH - kH / 2};
            const std::array<int, 4> qimage{0, 0, quarter.width, quarter.height};
            const Picture vm_joined_ref = raw_msaa_picture(msaa, 4, draw_vm_joined);
            const auto check_msaa_path = [&](bool force_mask_fallback, const char* label) {
                MsaaTarget surface = make_msaa_target(msaa, kW, kH, 4);
                glBindFramebuffer(GL_FRAMEBUFFER, surface.framebuffer);
                draw_vm_seams();
                const Picture raw_q = resolve_msaa(surface);
                glBindFramebuffer(GL_FRAMEBUFFER, surface.framebuffer);
                while (glGetError() != GL_NO_ERROR) {}
                if (force_mask_fallback) world.ForceMsaaSampleShadingUnsupported();
                blits.clear();
                clears.clear();
                draws.clear();
                recording = true;
                world.SealInPlace({surface.color, surface.depth, surface.width, surface.height, surface.samples},
                                  quarter);
                recording = false;
                if (force_mask_fallback) world.ResetMsaaCaps();
                check(glGetError() == GL_NO_ERROR, "view-sized MSAA seal produces no GL error");
                const size_t expected_draws =
                    (!force_mask_fallback && msaa.SampleShadingSupported()) ? 2u : (size_t)(2 * 4);
                const bool discard_ok = world.UsesInvalidateFramebuffer()
                                            ? clears.empty()
                                            : (clears.size() == 1 && clears[0] == GL_COLOR_BUFFER_BIT);
                check(discard_ok, "view-sized MSAA seal invalidates (or clears) its view target once");
                check(draws.size() == expected_draws, "MSAA seal uses expected draw count for path");
                check(!draws.empty() && !draws[0].scissor && draws[0].viewport == qimage,
                      "MSAA seal shades only the view-sized clip target");
                const Picture sealed_q = resolve_msaa(surface);
                int q_inside_red = 0, q_outside_changed = 0;
                for (int y = 0; y < kH; ++y)
                    for (int x = 0; x < kW; ++x) {
                        const bool in_q = x >= quarter.x && x < quarter.x + quarter.width && y >= quarter.y &&
                                          y < quarter.y + quarter.height;
                        if (in_q) q_inside_red += part_red(sealed_q.at(x, y)) && !part_red(vm_joined_ref.at(x, y));
                        else if (!same(sealed_q.at(x, y), raw_q.at(x, y))) {
                            if (q_outside_changed < 6) {
                                const Rgb a = raw_q.at(x, y), b = sealed_q.at(x, y);
                                std::fprintf(stderr, "world_seal: MSAA %s outside (%d,%d) raw=(%d,%d,%d) sealed=(%d,%d,%d)\n",
                                             label, x, y, a[0], a[1], a[2], b[0], b[1], b[2]);
                            }
                            ++q_outside_changed;
                        }
                    }
                if (q_outside_changed > 0 && draws.size() >= 2) {
                    std::fprintf(stderr, "world_seal: MSAA %s draw[1] scissor=%d box=%d,%d,%d,%d vp=%d,%d,%d,%d\n",
                                 label, draws[1].scissor ? 1 : 0, draws[1].box[0], draws[1].box[1], draws[1].box[2],
                                 draws[1].box[3], draws[1].viewport[0], draws[1].viewport[1], draws[1].viewport[2],
                                 draws[1].viewport[3]);
                }
                std::printf("world_seal: MSAA 4x %s quarter clip: %zu draws, %d inside red, %d outside changed\n",
                            label, draws.size(), q_inside_red, q_outside_changed);
                check(q_inside_red == 0, "view-sized MSAA seal closes every seam inside its clip");
                check(q_outside_changed == 0, "view-sized MSAA seal leaves pixels outside its clip untouched");
                free_msaa_target(surface);
            };
            check_msaa_path(false, msaa.SampleShadingSupported() ? "sample-shading" : "sample-mask");
            if (msaa.SampleShadingSupported()) check_msaa_path(true, "sample-mask-fallback");

            // Zero-copy full-surface MSAA color texture swap: eliminates the entire copy_ms pass (1 draw total on GL 4.0+).
            {
                MsaaTarget surface = make_msaa_target(msaa, kW, kH, 4);
                glBindFramebuffer(GL_FRAMEBUFFER, surface.framebuffer);
                draw_vm_seams();
                int swap_calls = 0;
                struct MsaaSwapCtx {
                    MsaaTarget* target;
                    int* calls;
                } ctx{&surface, &swap_calls};
                world.SetColorSwapper(
                    [](void* user, GLuint fbo, GLuint old_tex, GLuint new_tex, int samples) -> bool {
                        auto* c = static_cast<MsaaSwapCtx*>(user);
                        if (samples <= 1 || fbo != c->target->framebuffer || old_tex != c->target->color) return false;
                        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
                        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D_MULTISAMPLE,
                                               new_tex, 0);
                        c->target->color = new_tex;
                        ++(*c->calls);
                        return true;
                    },
                    &ctx);
                while (glGetError() != GL_NO_ERROR) {}
                draws.clear();
                recording = true;
                world.SealInPlace({surface.color, surface.depth, surface.width, surface.height, surface.samples},
                                  {0, 0, kW, kH});
                recording = false;
                world.SetColorSwapper(nullptr, nullptr);
                check(glGetError() == GL_NO_ERROR, "zero-copy MSAA swap produces no GL error");
                check(swap_calls == 1, "full-surface MSAA seal invokes color swapper once");
                const size_t expected_swap_draws = msaa.SampleShadingSupported() ? 1u : 4u;
                check(draws.size() == expected_swap_draws, "full-surface MSAA swap skips copy_ms pass completely");
                const Picture sealed_full = resolve_msaa(surface);
                int red_left = 0;
                for (int y = 0; y < kH; ++y)
                    for (int x = 0; x < kW; ++x)
                        red_left += part_red(sealed_full.at(x, y)) && !part_red(vm_joined_ref.at(x, y));
                check(red_left == 0, "zero-copy MSAA swap closes every seam with zero red pixels");
                free_msaa_target(surface);
            }
        }

        // Regression: without multisample textures (OpenGL ES 3.0, a refused storage) the surface's colour and depth
        // are renderbuffers or cannot be read per sample, and the seal returned without a word, every seam left red.
        // Now it resolves the clip, seals it and draws it back over every sample: no GL error, the surface stays
        // bound, no part red seam pixel resolves, and every pixel off a seam resolves as it did.
        for (const bool textures : {true, false}) {
            MsaaTarget surface = make_msaa_target(msaa, kW, kH, 4);
            glBindFramebuffer(GL_FRAMEBUFFER, surface.framebuffer);
            draw_seam_scene();
            const Picture before = resolve_msaa(surface);
            glBindFramebuffer(GL_FRAMEBUFFER, surface.framebuffer);
            while (glGetError() != GL_NO_ERROR) {}
            if (textures) world.ForceMsaaUnsupported();
            const N64c::F3dWorldSurface given{textures ? surface.color : 0u, textures ? surface.depth : 0u,
                                              surface.width, surface.height, surface.samples};
            world.SealInPlace(given, {0, 0, kW, kH});
            world.ResetMsaaCaps();
            check(glGetError() == GL_NO_ERROR, "unsupported MSAA seal fallback produces no GL error");
            GLint bound = 0;
            glGetIntegerv(GL_FRAMEBUFFER_BINDING, &bound);
            check((GLuint)bound == surface.framebuffer, "unsupported MSAA seal fallback leaves surface bound");
            // The resolved depth is one sample's: a pixel a sub-pixel seam leaves partly open keeps its tint, and
            // each pixel left wholly open is sealed.
            const Picture after = resolve_msaa(surface);
            int off_seam = 0, open_before = 0, open_after = 0;
            for (int y = 0; y < kH; ++y)
                for (int x = 0; x < kW; ++x) {
                    off_seam += !part_red(before.at(x, y)) && !same(before.at(x, y), after.at(x, y), 1);
                    if (y >= kTop) continue;
                    open_before += same(before.at(x, y), kFog);
                    open_after += same(after.at(x, y), kFog);
                }
            std::printf("world_seal: MSAA 4x %s fallback: %d part red before, %d after, %d wholly open before, %d "
                        "after, %d changed off a seam\n",
                        textures ? "unsupported texture" : "no texture", part_red_below(before, kTop),
                        part_red_below(after, kTop), open_before, open_after, off_seam);
            check(open_after == 0, "the MSAA fallback seals every wholly open seam pixel");
            check(part_red_below(after, kTop) <= part_red_below(before, kTop), "the MSAA fallback adds no red pixel");
            check(off_seam == 0, "the MSAA fallback resolves every pixel off a seam as before");
            free_msaa_target(surface);
        }
    }
}

// The S21 Ultra's red slits (Level 27, 2400x1080, MSAA off, render scale 100). The world is drawn at 4.5 times the N64
// scale, so a T junction gap of 0.4 N64 pixel down a wall is a razor straight slit 2 pixels wide from the top of the
// view to the bottom. Every seal before closed runs of exactly 1 pixel and left all of them red.
constexpr float kScale = 4.5f;
constexpr int kHiW = 600, kHiH = 360;
// The reach the in place seal takes on the S21 surface: 2400x1080 from the cartridge's 320x240 image.
const N64c::F3dSealReach kS21Reach = N64c::F3dSealReachFor(1080, 320, 240);

void set_reach(N64c::F3dWorldTarget& world, N64c::F3dSealReach reach)
{
    world.SetSealReach(reach);
}

// A view of x0,y0 w x h pixels: the fog fill (depth at the clear) inside its scissor, then depth tested meshes whose
// vertices are given in the view's N64 pixels.
struct View {
    int x, y, width, height;
};
View current_view{0, 0, kHiW, kHiH};

void begin_view(View v)
{
    current_view = v;
    glEnable(GL_SCISSOR_TEST);
    glScissor(v.x, v.y, v.width, v.height);
    glClearColor(kFog[0] / 255.0f, kFog[1] / 255.0f, kFog[2] / 255.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glViewport(v.x, v.y, v.width, v.height);
    glUseProgram(scene_program);
    glUniform2f(scene_size, (float)v.width / kScale, (float)v.height / kScale);
    glBindVertexArray(scene_vao);
    glBindBuffer(GL_ARRAY_BUFFER, scene_vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
}

void end_view()
{
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
}

// The Level 27 seams at 4.5 times the N64 scale, each mesh apart by gap times its width (zero: joined, no clear shows).
// - The slit of the owner's capture: two coplanar wall panels the whole wall high, 0.45 N64 pixel apart (2 pixels).
// - A wider vertical seam, 0.9 N64 pixel (4 pixels), beside a wall receding steeply toward it at a grazing angle: its
//   surface carried across the run lies past the clear.
// - A slot 1.6 N64 pixels wide (7 pixels): an opening the RDP shows too, whose clear stays.
// - A horizontal seam 0.55 N64 pixel tall (2 to 3 rows).
// - A 45 degree seam 0.4 N64 pixel across and a 30 degree seam 0.45 across, runs of 2 to 3 pixels on both axes.
// - A shallow ceiling seam 0.4 N64 pixel tall crossing the top edge of the view, a run cut by the edge.
// - A pillar crossing the top edge with the clear on both sides of it, and the clear around every mesh: the sky.
void draw_s21_scene(float gap)
{
    begin_view({0, 0, kHiW, kHiH});
    fill(quad({2, 4, 0.60f}, {30, 4, 0.60f}, {30, 44, 0.60f}, {2, 44, 0.60f}), kWall);
    const float slit = 30 + 0.45f * gap, wide = 52 + 0.9f * gap;
    fill(quad({slit, 4, 0.60f}, {52, 4, 0.60f}, {52, 44, 0.60f}, {slit, 44, 0.60f}), kPanelLeft);
    fill(quad({wide, 4, 0.995f}, {72, 4, 0.70f}, {72, 44, 0.70f}, {wide, 44, 0.995f}), kPanelRight);
    fill(quad({73.6f, 4, 0.60f}, {90, 4, 0.60f}, {90, 44, 0.60f}, {73.6f, 44, 0.60f}), kWall);
    fill(quad({90, 4, 0.55f}, {130, 4, 0.55f}, {130, 20, 0.55f}, {90, 20, 0.55f}), kFloor);
    fill(quad({90, 20 + 0.55f * gap, 0.55f}, {130, 20 + 0.55f * gap, 0.55f}, {130, 44, 0.55f}, {90, 44, 0.55f}),
         kPanelLeft);

    const float d45 = 0.4f * 1.41421356f * gap;
    fill({{2, 48, 0.50f}, {32, 48, 0.50f}, {32, 78, 0.50f}}, kFloor);
    fill({{2, 48 + d45, 0.50f}, {32, 78 + d45, 0.50f}, {2, 78 + d45, 0.50f}}, kWall);
    const float rise = 50.0f * 0.57735027f, d30 = 0.45f / 0.8660254f * gap;
    fill({{40, 48, 0.45f}, {90, 48, 0.45f}, {90, 48 + rise, 0.45f}}, kPanelRight);
    fill({{40, 48 + d30, 0.45f}, {90, 48 + rise + d30, 0.45f}, {40, 48 + rise + d30, 0.45f}}, kPanelLeft);
    // Each diagonal and ceiling seam ends behind a nearer frame, as a level's seams end at other geometry. Where a
    // seam ends on the silhouette instead, its last pixels have the clear beside them and keep it, as sky would.
    const auto frame = [](float x0, float y0, float x1, float y1) {
        fill(quad({x0, y0, 0.30f}, {x1, y0, 0.30f}, {x1, y1, 0.30f}, {x0, y1, 0.30f}), kFloor);
    };
    frame(1.5f, 46, 4, 52);
    frame(30, 74, 33.5f, 80);
    frame(39.5f, 46.5f, 42.5f, 51);
    frame(87, 73, 90, 80);
    frame(94.6f, 71, 97, 78);

    fill(quad({91.5f, 46, 0.40f}, {93, 46, 0.40f}, {93, 90, 0.40f}, {91.5f, 90, 0.40f}), kFloor);

    const auto ceiling = [](float x) { return 74.0f + (x - 95.0f) * (10.0f / 38.0f); };
    const float dc = 0.4f * gap;
    fill(quad({95, 60, 0.84f}, {133.4f, 60, 0.84f}, {133.4f, ceiling(133.4f), 0.84f}, {95, ceiling(95), 0.84f}), kWall);
    fill(quad({95, ceiling(95) + dc, 0.84f}, {133.4f, ceiling(133.4f) + dc, 0.84f}, {133.4f, 90, 0.84f},
              {95, 90, 0.84f}),
         kPanelRight);
    end_view();
}

void draw_s21_seams()
{
    draw_s21_scene(1.0f);
}

void draw_s21_joined()
{
    draw_s21_scene(0.0f);
}

Picture raw_hi(void (*scene)(), int w = kHiW, int h = kHiH)
{
    Target t = make_target(w, h, true);
    scene();
    Picture p = read(t);
    free_target(t);
    return p;
}

Picture in_place_hi(N64c::F3dWorldTarget& world, void (*scene)(), const std::vector<N64c::F3dWorldRect>& clips,
                    int w = kHiW, int h = kHiH)
{
    Target surface = make_target(w, h, true);
    glBindFramebuffer(GL_FRAMEBUFFER, surface.framebuffer);
    scene();
    for (const N64c::F3dWorldRect& clip : clips) world.SealInPlace(surface_of(surface), clip);
    Picture p = read(surface);
    free_target(surface);
    return p;
}

// Seam pixels left red, sky pixels changed and pixels changed off a seam, against the raw and joined pictures. A seam
// pixel is fog red in the raw picture and not in the joined one; a sky pixel is fog red in both.
// Also seam pixels left wholly open (the fog colour itself) and pixels changed off a seam alone.
struct SealCount {
    int seams = 0, red = 0, lost_sky = 0, wrong = 0, open = 0, off = 0;
};

SealCount count_seal(const Picture& raw, const Picture& joined, const Picture& sealed, const char* what,
                     bool (*fog)(Rgb) = reddish)
{
    SealCount c;
    for (int y = 0; y < raw.height; ++y)
        for (int x = 0; x < raw.width; ++x) {
            const bool sky = fog(joined.at(x, y));
            const bool seam = fog(raw.at(x, y)) && !sky;
            const bool differs = !same(sealed.at(x, y), raw.at(x, y));
            c.seams += seam;
            c.red += fog(sealed.at(x, y)) && !sky;
            c.lost_sky += sky && differs;
            c.wrong += differs != seam;
            c.open += seam && same(sealed.at(x, y), kFog);
            c.off += differs && !seam;
            if (differs != seam && c.wrong <= 4)
                std::fprintf(stderr, "world_seal: %s: pixel %d,%d %s\n", what, x, y,
                             seam ? "is a seam left as drawn" : "changed off a seam");
        }
    std::printf("world_seal: %s: %d seam pixels, %d red after the seal (%d wholly open), %d sky changed, %d changed off "
                "a seam, %d seams left\n",
                what, c.seams, c.red, c.open, c.lost_sky, c.off, c.wrong - c.off);
    return c;
}

void s21_wide_seams(N64c::F3dWorldTarget& world)
{
    std::printf("world_seal: S21 reach %dx%d\n", kS21Reach.x, kS21Reach.y);
    check(kS21Reach.x == 5 && kS21Reach.y == 5, "2400x1080 from 320x240 closes runs up to 5 pixels");
    const Picture raw = raw_hi(draw_s21_seams), joined = raw_hi(draw_s21_joined);
    // The slit of the capture: 2 pixels wide on every row of the wall.
    int slit_rows = 0;
    for (int y = 20; y < 196; ++y) {
        int run = 0;
        for (int x = 125; x < 145; ++x) run += reddish(raw.at(x, y));
        slit_rows += run == 2;
    }
    std::printf("world_seal: S21 slit 2 pixels wide on %d of 176 rows\n", slit_rows);
    check(slit_rows == 176, "the scene reproduces the 2 pixel slit down the whole wall");
    int top_edge = 0;
    for (int x = 427; x < kHiW; ++x) top_edge += reddish(raw.at(x, kHiH - 1)) && !reddish(joined.at(x, kHiH - 1));
    std::printf("world_seal: S21 ceiling seam crosses the top edge on %d pixels\n", top_edge);
    check(top_edge >= 2, "the ceiling seam crosses the top edge with a run of gap pixels");

    set_reach(world, kS21Reach);
    const SealCount in_place = count_seal(raw, joined, in_place_hi(world, draw_s21_seams, {{0, 0, kHiW, kHiH}}),
                                          "S21 in place");
    check(in_place.seams >= 1000, "the S21 scene holds the wide seams");
    check(in_place.red == 0, "no S21 seam pixel stays red in place");
    check(in_place.lost_sky == 0, "the S21 sky and the 7 pixel slot keep the clear in place");
    check(in_place.wrong == 0, "the S21 seal in place changes exactly the seam pixels");

    // The world target at another render scale reads the same picture.
    Target native = make_target(kHiW, kHiH);
    glBindFramebuffer(GL_FRAMEBUFFER, native.framebuffer);
    check(world.Begin(kHiW, kHiH, false), "the world pass begins at the S21 size");
    world.Bind();
    draw_s21_seams();
    world.End(kHiW, kHiH, {0, 0, kHiW, kHiH}, false);
    const SealCount target = count_seal(raw, joined, read(native), "S21 world target");
    free_target(native);
    check(target.red == 0 && target.lost_sky == 0 && target.wrong == 0, "the S21 world target seals exactly the seams");

    // A reach of 1 is the N64 scale's: there the same seams are wide gaps the RDP shows too, and stay.
    set_reach(world, {1, 1});
    const SealCount narrow = count_seal(raw, joined, in_place_hi(world, draw_s21_seams, {{0, 0, kHiW, kHiH}}),
                                        "S21 at reach 1");
    check(narrow.red > 0, "a reach of 1 leaves the wide seams as drawn");
}

// The owner's split screen: two views one above the other, each with a slit 2 pixels wide down the whole view and one
// 3 pixels wide, each view sealed over its own clip. Nothing outside a view's clip changes.
void draw_s21_split_scene(float gap)
{
    for (const View v : {View{0, 0, kHiW, kHiH / 2 - 4}, View{0, kHiH / 2 + 4, kHiW, kHiH / 2 - 4}}) {
        begin_view(v);
        const float top = v.height / kScale;
        fill(quad({0, 0, 0.60f}, {60, 0, 0.62f}, {60, top, 0.62f}, {0, top, 0.60f}), kWall);
        fill(quad({60 + 0.45f * gap, 0, 0.62f}, {100, 0, 0.64f}, {100, top, 0.64f}, {60 + 0.45f * gap, top, 0.62f}),
             kPanelLeft);
        fill(quad({100 + 0.7f * gap, 0, 0.64f}, {kHiW / kScale, 0, 0.66f}, {kHiW / kScale, top, 0.66f},
                  {100 + 0.7f * gap, top, 0.64f}),
             kPanelRight);
        end_view();
    }
}

void draw_s21_split_seams()
{
    draw_s21_split_scene(1.0f);
}

void draw_s21_split_joined()
{
    draw_s21_split_scene(0.0f);
}

void s21_split_screen_slits(N64c::F3dWorldTarget& world)
{
    const Picture raw = raw_hi(draw_s21_split_seams), joined = raw_hi(draw_s21_split_joined);
    set_reach(world, kS21Reach);
    const int h = kHiH / 2 - 4;
    const Picture sealed = in_place_hi(world, draw_s21_split_seams, {{0, 0, kHiW, h}, {0, kHiH / 2 + 4, kHiW, h}});
    const SealCount c = count_seal(raw, joined, sealed, "S21 split screen");
    check(c.seams >= 4 * h, "each split screen view holds a slit the whole view high");
    check(c.red == 0, "no split screen slit stays red");
    check(c.lost_sky == 0 && c.wrong == 0, "the split screen seal changes exactly the slit pixels");
    // The bottom view alone: the top view's slits stay as drawn, every pixel outside the clip too.
    const Picture bottom = in_place_hi(world, draw_s21_split_seams, {{0, kHiH / 2 + 4, kHiW, h}});
    int outside_changed = 0, inside_red = 0;
    for (int y = 0; y < kHiH; ++y)
        for (int x = 0; x < kHiW; ++x) {
            if (y >= kHiH / 2 + 4) inside_red += reddish(bottom.at(x, y)) && !reddish(joined.at(x, y));
            else outside_changed += !same(bottom.at(x, y), raw.at(x, y));
        }
    check(inside_red == 0, "the bottom view's slits are sealed");
    check(outside_changed == 0, "sealing the bottom view changes no pixel of the top view");
}

// At the N64 scale (reach 1): a 45 degree seam 0.95 pixel across leaves a staircase two pixels thick on some rows,
// where no pixel has a nearer surface on both sides along an axis and the junction rule wanted every gap beside a
// pixel sealed straight. Two quads touching at a corner leave the clear between them, which stays. A seam beside a
// wall receding so steeply toward it (0.999 at the seam, 0.02 a pixel) that the wall carried one step reaches the
// clear stays red unless a cleared pixel takes no carry.
void draw_native_diagonal_scene(float gap)
{
    begin_scene();
    // The seam runs a fifth of a pixel below the pixel centres' diagonal, so it opens two centres on most rows.
    const float d = 0.95f * 1.41421356f * gap, low = -0.2f;
    fill(quad({20, 10, 0.50f}, {120, 10, 0.50f}, {120, 120 + low, 0.50f}, {20, 20 + low, 0.50f}), kFloor);
    fill(quad({20, 20 + low + d, 0.50f}, {120, 120 + low + d, 0.50f}, {120, 130, 0.50f}, {20, 130, 0.50f}), kWall);
    fill(quad({17, 15, 0.30f}, {23, 15, 0.30f}, {23, 25, 0.30f}, {17, 25, 0.30f}), kPanelLeft);
    fill(quad({117, 115, 0.30f}, {123, 115, 0.30f}, {123, 125, 0.30f}, {117, 125, 0.30f}), kPanelLeft);
    fill(quad({150, 20, 0.40f}, {200, 20, 0.40f}, {200, 70, 0.40f}, {150, 70, 0.40f}), kPanelLeft);
    fill(quad({200, 70, 0.40f}, {250, 70, 0.40f}, {250, 120, 0.40f}, {200, 120, 0.40f}), kPanelRight);
    const float seam = 0.05f * gap;
    fill(quad({200, 140, 0.60f}, {260.5f - seam, 140, 0.60f}, {260.5f - seam, 180, 0.60f}, {200, 180, 0.60f}), kWall);
    fill(quad({260.5f + seam, 140, 0.999f}, {300, 140, 0.209f}, {300, 180, 0.209f}, {260.5f + seam, 180, 0.999f}),
         kPanelRight);
    glDisable(GL_DEPTH_TEST);
}

void draw_native_diagonal_seams()
{
    draw_native_diagonal_scene(1.0f);
}

void draw_native_diagonal_joined()
{
    draw_native_diagonal_scene(0.0f);
}

void native_diagonal_and_grazing_seams(N64c::F3dWorldTarget& world)
{
    const Picture raw = raw_picture(draw_native_diagonal_seams), joined = raw_picture(draw_native_diagonal_joined);
    int thick = 0;
    for (int y = 30; y < 110; ++y) {
        int run = 0;
        for (int x = 20; x < 120; ++x) run += reddish(raw.at(x, y));
        thick += run >= 2;
    }
    std::printf("world_seal: native 45 degree seam two pixels thick on %d rows\n", thick);
    check(thick >= 15, "the 45 degree seam leaves a staircase two pixels thick");
    check(reddish(raw.at(260, 160)), "the seam beside the grazing wall shows the clear");
    set_reach(world, {1, 1});
    const SealCount c = count_seal(raw, joined, in_place(world, draw_native_diagonal_seams, {0, 0, kW, kH}),
                                   "native diagonal and grazing");
    check(c.red == 0, "no native diagonal or grazing seam pixel stays red");
    check(c.lost_sky == 0, "the clear between quads touching at a corner stays");
    check(c.wrong == 0, "the native seal changes exactly the diagonal and grazing seam pixels");
}

// Multisampled at the S21 scale: per sample through multisample textures, and resolved where the surface's colour and
// depth are renderbuffers (OpenGL ES 3.0, a driver refusing multisample texture storage).
struct MsaaRenderbuffers {
    GLuint framebuffer = 0, color = 0, depth = 0;
};

MsaaRenderbuffers make_msaa_renderbuffers(int w, int h, int samples)
{
    MsaaRenderbuffers t;
    glGenRenderbuffers(1, &t.color);
    glBindRenderbuffer(GL_RENDERBUFFER, t.color);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_RGBA8, w, h);
    glGenRenderbuffers(1, &t.depth);
    glBindRenderbuffer(GL_RENDERBUFFER, t.depth);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH24_STENCIL8, w, h);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glGenFramebuffers(1, &t.framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, t.framebuffer);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, t.color);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, t.depth);
    check(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE, "the MSAA renderbuffers are complete");
    return t;
}

Picture resolve_framebuffer(GLuint framebuffer, int w, int h)
{
    Target resolved = make_target(w, h);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, resolved.framebuffer);
    glDisable(GL_SCISSOR_TEST);
    glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    Picture p = read(resolved);
    free_target(resolved);
    return p;
}

void s21_multisampled_seams(N64c::F3dWorldTarget& world)
{
    const auto renderbuffer_picture = [&](void (*scene)(), bool seal) {
        MsaaRenderbuffers t = make_msaa_renderbuffers(kHiW, kHiH, 4);
        scene();
        if (seal) {
            glBindFramebuffer(GL_FRAMEBUFFER, t.framebuffer);
            while (glGetError() != GL_NO_ERROR) {}
            world.SealInPlace({0, 0, kHiW, kHiH, 4}, {0, 0, kHiW, kHiH});
            check(glGetError() == GL_NO_ERROR, "the resolved MSAA seal produces no GL error");
            GLint bound = 0;
            glGetIntegerv(GL_FRAMEBUFFER_BINDING, &bound);
            check((GLuint)bound == t.framebuffer, "the resolved MSAA seal leaves the surface bound");
        }
        Picture p = resolve_framebuffer(t.framebuffer, kHiW, kHiH);
        glDeleteFramebuffers(1, &t.framebuffer);
        glDeleteRenderbuffers(1, &t.color);
        glDeleteRenderbuffers(1, &t.depth);
        return p;
    };
    set_reach(world, kS21Reach);
    const Picture raw = renderbuffer_picture(draw_s21_seams, false);
    const Picture joined = renderbuffer_picture(draw_s21_joined, false);
    const SealCount rb = count_seal(raw, joined, renderbuffer_picture(draw_s21_seams, true),
                                    "S21 MSAA 4x renderbuffers", part_red);
    // A renderbuffer's samples cannot be read: its resolved depth is one sample's, so a seam pixel only partly open
    // keeps its tint, the softened line multisampling leaves. Every wholly open pixel, the full red of the slit, goes.
    check(rb.seams >= 1000, "the multisampled S21 scene holds part red seams");
    check(rb.open == 0, "no multisampled renderbuffer seam pixel stays wholly fog red");
    check(rb.off == 0, "the multisampled renderbuffer seal changes no pixel off a seam");
    check(rb.lost_sky == 0, "the multisampled renderbuffer sky and its anti-aliased edges stay");

    N64c::F3dMsaaGl msaa;
    if (!msaa.Supported(4)) {
        std::printf("world_seal: no 4x multisample textures here: the per sample S21 seal is not tested\n");
        return;
    }
    const auto texture_picture = [&](void (*scene)(), bool seal) {
        MsaaTarget t = make_msaa_target(msaa, kHiW, kHiH, 4);
        scene();
        if (seal) {
            glBindFramebuffer(GL_FRAMEBUFFER, t.framebuffer);
            world.SealInPlace({t.color, t.depth, t.width, t.height, t.samples}, {0, 0, kHiW, kHiH});
        }
        Picture p = resolve_msaa(t);
        free_msaa_target(t);
        return p;
    };
    const Picture traw = texture_picture(draw_s21_seams, false), tjoined = texture_picture(draw_s21_joined, false);
    const SealCount tex = count_seal(traw, tjoined, texture_picture(draw_s21_seams, true), "S21 MSAA 4x per sample",
                                     part_red);
    check(tex.red == 0, "no multisampled S21 seam resolves part red per sample");
    check(tex.lost_sky == 0, "the multisampled S21 sky and its anti-aliased edges stay per sample");
}

// The weapon: a quad near the lower right corner, drawn over the cleared depth into the bound framebuffer.
void draw_weapon_quad()
{
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glViewport(0, 0, kW, kH);
    glUseProgram(scene_program);
    glUniform2f(scene_size, (float)kW, (float)kH);
    glBindVertexArray(scene_vao);
    glBindBuffer(GL_ARRAY_BUFFER, scene_vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    fill(quad({230, 100, 0.10f}, {310, 100, 0.10f}, {310, 190, 0.10f}, {230, 190, 0.10f}), kFloor);
    glDisable(GL_DEPTH_TEST);
}

// The cartridge clears the depth of a view before it draws the weapon (a whole view in a split screen, a region of the
// surface). F3dTargetSync seals the world in place before that clear (SealBeforeDepthClear), so the seal reads the depth
// the walls were drawn with. This draws that sequence on the game surface in both orders: sealed first, the picture
// the weapon is drawn over holds no seam pixel; cleared first, the depth holds nothing and every seam stays red.
void weapon_depth_clear_after_the_seal(N64c::F3dWorldTarget& world)
{
    const Picture joined = raw_picture(draw_vm_joined);
    const auto seam_pixels = [&](const Picture& p) {
        int seams = 0;
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x) seams += reddish(p.at(x, y)) && !reddish(joined.at(x, y));
        return seams;
    };
    const auto weapon_over = [&](bool seal_first) {
        Target surface = make_target(kW, kH, true);
        glBindFramebuffer(GL_FRAMEBUFFER, surface.framebuffer);
        draw_vm_seams();
        const auto clear_depth = [] {
            glDisable(GL_SCISSOR_TEST);
            glDepthMask(GL_TRUE);
            glClear(GL_DEPTH_BUFFER_BIT);
        };
        if (seal_first) {
            world.SealInPlace(surface_of(surface), {0, 0, kW, kH});
            clear_depth();
        } else {
            clear_depth();
            world.SealInPlace(surface_of(surface), {0, 0, kW, kH});
        }
        glBindFramebuffer(GL_FRAMEBUFFER, surface.framebuffer);
        draw_weapon_quad();
        Picture p = read(surface);
        free_target(surface);
        return p;
    };
    const int sealed_seams = seam_pixels(weapon_over(true));
    const int cleared_first_seams = seam_pixels(weapon_over(false));
    std::printf("world_seal: weapon depth clear: %d seam pixels sealed first, %d when the clear comes first\n",
                sealed_seams, cleared_first_seams);
    check(cleared_first_seams >= 20, "a depth clear before the seal leaves the seams red (the order that must not occur)");
    check(sealed_seams == 0, "the seal before the weapon's depth clear leaves no seam pixel red");
}

// The same sequence at a render scale other than 100, where the view is drawn in the world target and the composite
// seals it: the world target seals itself before the weapon's depth clear (SealBeforeClear, which F3dTargetSync asks
// for), so the composite holds no seam pixel. With the clear first, End reads a wiped depth and the seams stay red.
// Half size with the smooth blit and double size with the area filter, the two scales the composite runs at.
void world_target_weapon_depth_clear(N64c::F3dWorldTarget& world)
{
    struct Scale {
        int width, height;
        bool area, smooth;
        const char* name;
    };
    for (const Scale& s : {Scale{kW / 2, kH / 2, false, true, "half"}, Scale{kW * 2, kH * 2, true, false, "double"}}) {
        const Picture joined = composite(world, s.width, s.height, s.area, s.smooth, draw_vm_joined);
        const auto seam_pixels = [&](const Picture& p) {
            int seams = 0;
            for (int y = 0; y < s.height; ++y)
                for (int x = 0; x < s.width; ++x) seams += reddish(p.at(x, y)) && !reddish(joined.at(x, y));
            return seams;
        };
        const auto run_view = [&](bool seal_first) {
            Target native = make_target(s.width, s.height);
            glBindFramebuffer(GL_FRAMEBUFFER, native.framebuffer);
            world.SetSmooth(s.smooth);
            check(world.Begin(kW, kH, s.area), "the world pass begins");
            world.Bind();
            draw_vm_seams();
            if (seal_first) {
                world.SealBeforeClear(s.width, s.height, {0, 0, s.width, s.height});
                world.Bind();
            }
            glDisable(GL_SCISSOR_TEST);
            glDepthMask(GL_TRUE);
            glClear(GL_DEPTH_BUFFER_BIT);
            draw_weapon_quad();
            world.End(s.width, s.height, {0, 0, s.width, s.height}, s.area);
            Picture p = read(native);
            free_target(native);
            return p;
        };
        const int sealed_first = seam_pixels(run_view(true));
        const int cleared_first = seam_pixels(run_view(false));
        std::printf("world_seal: world target %s, weapon depth clear: %d seam pixels sealed first, %d when the clear "
                    "comes first\n", s.name, sealed_first, cleared_first);
        check(cleared_first >= 10, "a depth clear before the world target's seal leaves the seams red");
        check(sealed_first == 0, "the world target sealed before the weapon's depth clear leaves no seam pixel red");
    }
}

void run()
{
    prepare_scene();
    N64c::F3dWorldTarget world;
    check(world.Warmup(), "the seal and area programs build");

    // The defect: the raw world picture holds fog red pixels along both seams.
    Target raw_target = make_target(kW, kH);
    draw_seam_scene();
    const Picture raw = read(raw_target);
    free_target(raw_target);
    const int raw_red = reddish_below(raw, kTop);
    std::printf("world_seal: raw world picture holds %d fog red pixels along the seams\n", raw_red);
    check(raw_red >= 20, "the scene reproduces the fog red seam pixels");

    // The composite at the native size: no fog red pixel among the meshes, every pixel a surface or a sealed mean.
    const Picture sealed = composite(world, kW, kH, false, false, draw_seam_scene);
    check(reddish_below(sealed, kTop) == 0, "the native composite holds no fog red pixel among the meshes");
    int changed = 0, foreign = 0;
    for (int y = 0; y < kTop; ++y) {
        for (int x = 0; x < kW; ++x) {
            const Rgb c = sealed.at(x, y);
            changed += same(c, raw.at(x, y)) ? 0 : 1;
            foreign += surface_or_mean(c) ? 0 : 1;
        }
    }
    std::printf("world_seal: native composite changed %d pixels, %d not a surface or a mean of two\n", changed, foreign);
    check(changed == raw_red, "the seal changes exactly the fog red seam pixels");
    check(foreign == 0, "each sealed pixel is the mean of the surfaces beside it");

    // What the seal leaves: the clear where nothing was drawn, and a gap wider than a pixel.
    bool clear_kept = true;
    for (int y = kTop + 1; y < kSlotY0 - 1; ++y)
        for (int x = 0; x < kW; ++x)
            clear_kept = clear_kept && same(sealed.at(x, y), kFog);
    check(clear_kept, "the clear stays where no mesh was drawn");
    bool slot_kept = true;
    for (int y = kSlotY0 + 2; y < kSlotY1 - 2; ++y)
        for (int x = kSlotX; x < kSlotX + kSlotWidth; ++x)
            slot_kept = slot_kept && same(sealed.at(x, y), kFog);
    check(slot_kept, "a gap three pixels wide keeps the clear");

    // The VM's case: a world at half the window, scaled up with the smooth blit.
    const Picture smooth = composite(world, kW * 2, kH * 2, false, true, draw_seam_scene);
    check(reddish_below(smooth, kTop * 2 - 2) == 0, "the smooth half scale composite holds no fog red pixel");
    // A world at twice the window, reduced with the area filter.
    const Picture area = composite(world, kW / 2, kH / 2, true, false, draw_seam_scene);
    check(reddish_below(area, kTop / 2 - 1) == 0, "the area filtered composite holds no fog red pixel");

    // A concave crease is a surface, never a gap: every pixel keeps the colour of its own plane.
    const Picture crease = composite(world, kW, kH, false, false, draw_crease_scene);
    bool planes_kept = true;
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x)
            planes_kept = planes_kept && (same(crease.at(x, y), kFloor) || same(crease.at(x, y), kWall));
    check(planes_kept, "a concave crease keeps the colour of each plane");
    const Picture crease_in_place = in_place(world, draw_crease_scene, {0, 0, kW, kH});
    bool planes_kept_in_place = true;
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x)
            planes_kept_in_place = planes_kept_in_place &&
                                   (same(crease_in_place.at(x, y), kFloor) || same(crease_in_place.at(x, y), kWall));
    check(planes_kept_in_place, "a concave crease sealed in place keeps the colour of each plane");

    // The first scene drawn at the native scale into the game surface, where the VM draws it.
    const Picture native = in_place(world, draw_seam_scene, {0, 0, kW, kH});
    int native_changed = 0;
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x) {
            const bool differs = !same(native.at(x, y), raw.at(x, y));
            native_changed += differs;
            if (differs && (y >= kTop || !reddish(raw.at(x, y))))
                std::fprintf(stderr, "world_seal: in place seal changed pixel %d,%d off a seam\n", x, y);
        }
    check(reddish_below(native, kTop) == 0, "the in place seal holds no fog red pixel among the meshes");
    check(native_changed == raw_red, "the in place seal changes exactly the fog red seam pixels");

    vm_seams_at_native_scale(world);
    weapon_depth_clear_after_the_seal(world);
    world_target_weapon_depth_clear(world);
    seam_beside_nearer_pillar(world);
    in_place_seal_touches_only_its_clip(world);
    for (int variant = 0; variant < 2; ++variant) {
        tile_skip_is_exact(world, {2, 2}, variant);
        tile_skip_is_exact(world, {N64c::kMaxSealReach, N64c::kMaxSealReach}, variant); // the widest reach (8K)
        tile_skip_area_is_exact(world, {2, 2}, variant);
        tile_skip_area_is_exact(world, {N64c::kMaxSealReach, N64c::kMaxSealReach}, variant);
    }
    split_screen_views_seal_in_place(world);
    msaa_seams_sealed_before_resolve(world);
    native_diagonal_and_grazing_seams(world);
    s21_wide_seams(world);
    s21_split_screen_slits(world);
    s21_multisampled_seams(world);
    set_reach(world, {1, 1});

    world.Destroy();
    glDeleteProgram(scene_program);
    glDeleteBuffers(1, &scene_vbo);
    glDeleteVertexArrays(1, &scene_vao);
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
    SDL_Window* window = SDL_CreateWindow("world seal", 64, 64, SDL_WINDOW_OPENGL);
    SDL_GLContext ctx = window ? SDL_GL_CreateContext(window) : nullptr;
    if (!ctx) {
        std::fprintf(stderr, "%s context: %s\n", api_name, SDL_GetError());
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    std::printf("world_seal (%s): renderer %s version %s\n", api_name, (const char*)glGetString(GL_RENDERER),
                (const char*)glGetString(GL_VERSION));
    run();
    std::printf("world_seal (%s): %d checks, %d failures\n", api_name, checks, failures);
    SDL_GL_DestroyContext(ctx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return failures != 0 ? 1 : 0;
}
