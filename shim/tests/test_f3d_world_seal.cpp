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
// The GL seam the seal's copies and draws go through (the test links with --wrap for both): while recording is on,
// every blit is kept with its rectangles and mask, and every draw with the scissor in force.
struct Blit {
    std::array<int, 4> source, destination;
    GLbitfield mask;
};
struct Draw {
    bool scissor;
    std::array<int, 4> box;
};
bool recording = false;
std::vector<Blit> blits;
std::vector<Draw> draws;
} // namespace

extern "C" {
void __real_glBlitFramebuffer(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);
void __real_glDrawArrays(GLenum, GLint, GLsizei);
void __wrap_glBlitFramebuffer(GLint sx0, GLint sy0, GLint sx1, GLint sy1, GLint dx0, GLint dy0, GLint dx1, GLint dy1,
                              GLbitfield mask, GLenum filter)
{
    if (recording) blits.push_back({{sx0, sy0, sx1, sy1}, {dx0, dy0, dx1, dy1}, mask});
    __real_glBlitFramebuffer(sx0, sy0, sx1, sy1, dx0, dy0, dx1, dy1, mask, filter);
}
void __wrap_glDrawArrays(GLenum mode, GLint first, GLsizei count)
{
    if (recording) {
        GLint box[4] = {};
        glGetIntegerv(GL_SCISSOR_BOX, box);
        draws.push_back({glIsEnabled(GL_SCISSOR_TEST) == GL_TRUE, {box[0], box[1], box[2], box[3]}});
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

// The in place seal reads the surface where it is: it copies nothing out of it, shades only the clip and copies only
// the clip back. It used to copy the whole surface's colour and depth out, shade the whole surface and copy the whole
// surface back through a scissor for every view, so a four view split screen moved the surface four times over.
void in_place_seal_touches_only_its_clip(N64c::F3dWorldTarget& world)
{
    Target surface = make_target(kW, kH, true);
    glBindFramebuffer(GL_FRAMEBUFFER, surface.framebuffer);
    draw_vm_seams();
    const auto seal = [&](N64c::F3dWorldRect clip, N64c::F3dWorldRect region, const char* what) {
        blits.clear();
        draws.clear();
        recording = true;
        world.SealInPlace(surface_of(surface), clip);
        recording = false;
        const std::array<int, 4> rect{region.x, region.y, region.x + region.width, region.y + region.height};
        const bool one_copy = blits.size() == 1 && blits[0].mask == GL_COLOR_BUFFER_BIT &&
                              blits[0].source == rect && blits[0].destination == rect;
        const bool one_draw = draws.size() == 1 && draws[0].scissor &&
                              draws[0].box == std::array<int, 4>{region.x, region.y, region.width, region.height};
        if (!one_copy || !one_draw)
            std::fprintf(stderr, "world_seal: %s: %zu copies, %zu draws\n", what, blits.size(), draws.size());
        check(one_copy, "the seal's one copy brings the sealed colour of the clip back, and no depth");
        check(one_draw, "the seal shades the clip alone");
        return one_copy ? (long)region.width * region.height : 0L;
    };
    const int hw = kW / 2, hh = kH / 2;
    const N64c::F3dWorldRect quarters[] = {{0, 0, hw, hh}, {hw, 0, kW - hw, hh}, {0, hh, hw, kH - hh},
                                           {hw, hh, kW - hw, kH - hh}};
    long copied = 0;
    for (const N64c::F3dWorldRect& quarter : quarters) copied += seal(quarter, quarter, "split screen view");
    std::printf("world_seal: a four view split screen copies %ld pixels of a %d pixel surface\n", copied, kW * kH);
    check(copied == (long)kW * kH, "four views copy the surface's pixels once between them");
    seal({-8, -8, kW + 16, kH + 16}, {0, 0, kW, kH}, "clip past the surface");
    blits.clear();
    recording = true;
    world.SealInPlace(surface_of(surface), {kW, 0, 10, kH});
    recording = false;
    check(blits.empty(), "a clip outside the surface seals nothing");
    free_target(surface);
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

            const std::array<int, 4> rect{v.x, v.y, v.x + v.width, v.y + v.height};
            check(blits.size() == 1 && blits[0].mask == GL_COLOR_BUFFER_BIT && blits[0].source == rect &&
                      blits[0].destination == rect,
                  "split screen view seals with one clipped colour blit");
            check(draws.size() == 1 && draws[0].scissor &&
                      draws[0].box == std::array<int, 4>{v.x, v.y, v.width, v.height},
                  "split screen view shades its clip alone");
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

        // Fallback when MSAA textures are unsupported or absent: no GL errors, bound target preserved, pixels intact.
        MsaaTarget surface = make_msaa_target(msaa, kW, kH, 4);
        glBindFramebuffer(GL_FRAMEBUFFER, surface.framebuffer);
        draw_seam_scene();
        const Picture before = resolve_msaa(surface);
        glBindFramebuffer(GL_FRAMEBUFFER, surface.framebuffer);
        while (glGetError() != GL_NO_ERROR) {}
        world.ForceMsaaUnsupported();
        world.SealInPlace({surface.color, surface.depth, surface.width, surface.height, surface.samples},
                          {0, 0, kW, kH});
        world.ResetMsaaCaps();
        world.SealInPlace({0, 0, surface.width, surface.height, surface.samples}, {0, 0, kW, kH});
        check(glGetError() == GL_NO_ERROR, "unsupported MSAA seal fallback produces no GL error");
        GLint bound = 0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &bound);
        check((GLuint)bound == surface.framebuffer, "unsupported MSAA seal fallback leaves surface bound");
        const Picture after = resolve_msaa(surface);
        bool unchanged = true;
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x)
                unchanged = unchanged && same(before.at(x, y), after.at(x, y));
        check(unchanged, "unsupported MSAA seal fallback leaves surface pixels untouched");
        free_msaa_target(surface);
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
    seam_beside_nearer_pillar(world);
    in_place_seal_touches_only_its_clip(world);
    split_screen_views_seal_in_place(world);
    msaa_seams_sealed_before_resolve(world);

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
