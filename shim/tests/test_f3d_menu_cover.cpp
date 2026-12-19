// SPDX-License-Identifier: GPL-3.0-or-later
// The rock cover of the Enhanced Menus options pages on real OpenGL 3.3 and OpenGL ES 3.0 (SDL's offscreen driver,
// Mesa's software rasterizer). Each frame is drawn as the menu code and the renderer draw it: what lies under the page
// (a parent page's black pane and ghost rows in magenta, or the paused match in green), the page's rock with its
// console hole, the inset that plugs the hole at the rock's opacity, the cover (F3dMenuCover with PlanMenuCover), then
// the page's own widgets (the glass panel, or the metal console with its OPTIONS pane and right panel).
//
// The frameless main menu Options pages (Options, Display, Graphics, Sound, Game Options) must show only rock in the
// lower left quadrant beside their panel, with no black box and no ghost. Pause Options must show no live arena
// anywhere and a lower left console pane of scanlines over the whole opening, with no rock sliver above the rail. The
// test also draws the plan of 5e6319cdb (the cover copied before the inset, a black pane in the inset's box) and checks
// that the same reads see its black boxes, ghosts, arena and sliver.
//
// With MENU_COVER_SHOTS set to a directory, every frame is written there as a binary PPM for the contact sheet.
#ifdef USE_OPENGLES
#include <GLES3/gl3.h>
#else
#define GL_GLEXT_PROTOTYPES
#include <SDL3/SDL_opengl.h>
#endif
#include <SDL3/SDL.h>
#include "../fast3d/f3d_menu_cover.h"
#include "f3d_marker_calls.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {
int failures = 0;
int checks = 0;

void check(bool ok, const std::string& what)
{
    ++checks;
    if (!ok) {
        ++failures;
        std::fprintf(stderr, "FAIL: %s\n", what.c_str());
    }
}

#ifdef USE_OPENGLES
const char* kVersion = "#version 300 es\nprecision highp float;\nprecision highp int;\n";
const char* kApi = "gles3";
#else
const char* kVersion = "#version 330 core\n";
const char* kApi = "gl33";
#endif

using Rgb = std::array<int, 3>;
constexpr Rgb kMagenta{255, 0, 255}, kArena{30, 200, 40}, kMetal{120, 122, 128}, kText{225, 150, 30};

// A box of menu pixels, right and bottom exclusive, fractional where the console art is.
struct Box {
    float left, top, right, bottom;
};

// The deterministic rock: value noise in brown, with a few dark cracks. Every texel has a red above its green above its
// blue and a brightest channel of at least 92, so a black, magenta or green pixel can never be rock.
float hash(int x, int y)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffff) / 65535.0f;
}

float noise(float x, float y)
{
    const int x0 = (int)std::floor(x), y0 = (int)std::floor(y);
    const float fx = x - (float)x0, fy = y - (float)y0;
    const float a = hash(x0, y0), b = hash(x0 + 1, y0), c = hash(x0, y0 + 1), d = hash(x0 + 1, y0 + 1);
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy;
}

std::array<uint8_t, 4> rock_at(float column, float row)
{
    float v = 0.5f * noise(column / 16.0f, row / 16.0f) + 0.3f * noise(column / 6.0f, row / 6.0f) +
              0.2f * noise(column / 2.0f, row / 2.0f);
    const float crack = std::fabs(std::sin(column * 0.045f + row * 0.11f) * 40.0f + row * 0.4f - column * 0.35f);
    if (std::fmod(crack, 37.0f) < 1.2f)
        v *= 0.55f;
    const float r = 120.0f + 95.0f * v, g = 0.78f * r, b = 0.52f * r;
    return {(uint8_t)r, (uint8_t)g, (uint8_t)b, 255};
}

// The rock art (284x183 from row 18) with its console hole, and the inset (67x73 at column 18, row 128) that plugs it.
constexpr int kRockColumns = 284, kRockRows = 183, kRockTop = 18;
constexpr Box kOpening{18, 128, 85, 201};

std::vector<uint8_t> rock_texels()
{
    std::vector<uint8_t> texels(kRockColumns * kRockRows * 4);
    for (int y = 0; y < kRockRows; ++y)
        for (int x = 0; x < kRockColumns; ++x) {
            auto px = rock_at((float)x, (float)(y + kRockTop));
            if (x >= kOpening.left && x < kOpening.right && y + kRockTop >= kOpening.top)
                px[3] = 0;
            std::copy(px.begin(), px.end(), texels.begin() + (y * kRockColumns + x) * 4);
        }
    return texels;
}

std::vector<uint8_t> inset_texels()
{
    const int w = (int)(kOpening.right - kOpening.left), h = (int)(kOpening.bottom - kOpening.top);
    std::vector<uint8_t> texels(w * h * 4);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const auto px = rock_at(kOpening.left + (float)x, kOpening.top + (float)y);
            std::copy(px.begin(), px.end(), texels.begin() + (y * w + x) * 4);
        }
    return texels;
}

GLuint texture_of(int w, int h, const std::vector<uint8_t>& texels)
{
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, texels.data());
    return texture;
}

// Draws rectangles of target pixels (row 0 first, as the renderer's surfaces), textured or flat, alpha blended.
struct Painter {
    GLuint program = 0, vao = 0;
    GLint rect = -1, size = -1, tint = -1, textured = -1;
    uint32_t width = 0, height = 0;

    void Prepare()
    {
        const char* vertex = R"(
            uniform vec4 rect;
            uniform vec2 size;
            out vec2 v_uv;
            void main() {
                vec2 corner = vec2((gl_VertexID & 1) != 0 ? 1.0 : 0.0, (gl_VertexID & 2) != 0 ? 1.0 : 0.0);
                gl_Position = vec4(mix(rect.xy, rect.zw, corner) / size * 2.0 - 1.0, 0.0, 1.0);
                v_uv = corner;
            }
        )";
        const char* fragment = R"(
            uniform sampler2D art;
            uniform vec4 tint;
            uniform int textured;
            in vec2 v_uv;
            out vec4 color_out;
            void main() { color_out = textured != 0 ? texture(art, v_uv) * tint : tint; }
        )";
        program = N64c::BuildGlProgram("test painter", kVersion, vertex, fragment);
        check(program != 0, "the painter program builds");
        rect = glGetUniformLocation(program, "rect");
        size = glGetUniformLocation(program, "size");
        tint = glGetUniformLocation(program, "tint");
        textured = glGetUniformLocation(program, "textured");
        glGenVertexArrays(1, &vao);
    }
    void Begin(uint32_t w, uint32_t h)
    {
        width = w;
        height = h;
        glViewport(0, 0, (GLsizei)w, (GLsizei)h);
        glDisable(GL_SCISSOR_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    void Draw(const N64c::PanelArea& area, GLuint texture, Rgb color, float alpha) const
    {
        glUseProgram(program);
        glBindVertexArray(vao);
        glUniform4f(rect, (float)area.x0, (float)area.y0, (float)area.x1, (float)area.y1);
        glUniform2f(size, (float)width, (float)height);
        glUniform4f(tint, color[0] / 255.0f, color[1] / 255.0f, color[2] / 255.0f, alpha);
        glUniform1i(textured, texture ? 1 : 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
};

// A box of menu pixels on the surface, with fractional edges kept to the pixel.
N64c::PanelArea menu_box(const Box& box, uint32_t w, uint32_t h, float k)
{
    const auto frame = N64c::WideFrameSpan(0.0f, (float)w, (float)w, std::max(k, 1.0f));
    const auto rows = N64c::MenuRowsOf(h, k);
    const auto column = [&](float c) { return (int32_t)std::lround(frame.x + frame.w * c / 284.0f); };
    const auto row = [&](float r) { return (int32_t)std::lround(rows.origin + rows.pitch * r); };
    return {column(box.left), row(box.top), column(box.right), row(box.bottom)};
}

struct Page {
    const char* name;
    const char* file;
    bool framed;   // Pause Options: the metal console over the paused match
    Box panel;     // the glass panel (the right panel on Pause Options)
    int text_rows; // rows of caption bars in the panel
};

// The panels as the Tinker captures place them (2400x1080, menu column = (x - 480) / 5.07, row = y / 4.865).
const Page kPages[] = {
    {"Options", "options", false, {73, 52, 230, 172}, 6},
    {"Display", "display", false, {11, 31, 273, 188}, 7},
    {"Graphics", "graphics", false, {20, 31, 272, 192}, 8},
    {"Sound", "sound", false, {43, 44, 240, 172}, 4},
    {"Game Options", "game", false, {43, 43, 240, 171}, 4},
    {"Pause Options", "pause", true, {100, 18, 272, 206}, 5},
};

struct Aspect {
    const char* name;
    const char* file;
    uint32_t w, h;
};
const Aspect kAspects[] = {{"4:3", "4x3", 1440, 1080},
                           {"16:9", "16x9", 1920, 1080},
                           {"20:9", "20x9", 2400, 1080},
                           {"21:9", "21x9", 2520, 1080}};

// The console's metal (the left bar art drawn full height, the right bar), around the OPTIONS opening and the lower
// left opening. The lower left opening reaches from row 128.9 to the rail at row 209.5, as measured on the capture.
constexpr Box kOptionsOpening{18, 12, 84.1f, 95};
constexpr Box kLowerOpening{17.9f, 128.9f, 84.1f, 209.5f};

void draw_console(const Painter& paint, uint32_t w, uint32_t h, float k)
{
    const Box metal[] = {
        {2, 0, 17.9f, 222},                    // left rail
        {84.1f, 0, 100, 222},                  // inner rail
        {17.9f, 0, 84.1f, 12},                 // top rail
        {17.9f, 95, 84.1f, 128.9f},            // divider
        {17.9f, 209.5f, 84.1f, 222},           // bottom rail
        {272, 0, 282, 222},                    // right bar
    };
    for (const Box& box : metal)
        paint.Draw(menu_box(box, w, h, k), 0, kMetal, 1.0f);
    // The cartridge's OPTIONS pane in its opening: scanlines of dark amber and near black, and its caption.
    for (int r = 12; r < 95; ++r) {
        const Rgb color = r % 2 ? Rgb{35, 24, 3} : Rgb{3, 3, 3};
        paint.Draw(menu_box({18, (float)r, 84.1f, (float)r + 1}, w, h, k), 0, color, 1.0f);
    }
    paint.Draw(menu_box({36, 50, 66, 57}, w, h, k), 0, kText, 1.0f);
}

void draw_panel(const Painter& paint, const Page& page, uint32_t w, uint32_t h, float k)
{
    paint.Draw(menu_box(page.panel, w, h, k), 0, {22, 15, 2}, 0.62f);
    for (int r = (int)page.panel.top; r < (int)page.panel.bottom; r += 2)
        paint.Draw(menu_box({page.panel.left, (float)r, page.panel.right, (float)r + 1}, w, h, k), 0, {62, 42, 6},
                   0.5f);
    const float pitch = (page.panel.bottom - page.panel.top) / (float)(page.text_rows + 2);
    for (int i = 0; i < page.text_rows; ++i) {
        const float top = page.panel.top + pitch * (float)(i + 1);
        paint.Draw(menu_box({page.panel.left + 6, top, page.panel.right - 6, top + 5}, w, h, k), 0, kText, 0.9f);
    }
}

// What is under the page: the paused match, or a parent page's black inset pane and rows in the 4:3 frame.
void draw_under(const Painter& paint, const Page& page, uint32_t w, uint32_t h, float k)
{
    if (page.framed) {
        paint.Draw({0, 0, (int32_t)w, (int32_t)h}, 0, kArena, 1.0f);
        for (int r = 0; r < 222; r += 9)
            paint.Draw(menu_box({-60, (float)r, 344, (float)r + 1}, w, h, k), 0, {10, 90, 20}, 1.0f);
        return;
    }
    paint.Draw({0, 0, (int32_t)w, (int32_t)h}, 0, {12, 10, 8}, 1.0f);
    paint.Draw(menu_box(kOpening, w, h, k), 0, {0, 0, 0}, 1.0f);
    for (int i = 0; i < 6; ++i) {
        const float top = 120.0f + 13.0f * (float)i;
        paint.Draw(menu_box({8, top, 160, top + 6}, w, h, k), 0, kMagenta, 0.8f);
    }
}

struct Picture {
    uint32_t w = 0, h = 0;
    std::vector<uint8_t> rgba;
    Rgb at(uint32_t x, uint32_t y) const
    {
        const uint8_t* p = &rgba[((size_t)y * w + x) * 4];
        return {p[0], p[1], p[2]};
    }
};

bool is_black(const Rgb& c) { return std::max({c[0], c[1], c[2]}) < 40; }
bool is_magenta(const Rgb& c) { return c[0] > 140 && c[2] > 140 && c[1] < 100; }
bool is_arena(const Rgb& c) { return c[1] > c[0] + 40 && c[1] > c[2] + 40; }
bool is_rock(const Rgb& c) { return c[0] >= c[1] && c[1] >= c[2] && c[0] >= 60 && !is_magenta(c); }
bool near_rgb(const Rgb& c, const float* expected, int tolerance)
{
    for (int i = 0; i < 3; ++i)
        if (std::abs(c[i] - (int)std::lround(expected[i] * 255.0f)) > tolerance)
            return false;
    return true;
}

struct Scene {
    GLuint rock = 0, inset = 0;
    Painter paint;
    N64c::F3dMenuCover cover;
};

// One frame of `page` on a w x h surface. `regressed` draws the plan of 5e6319cdb instead of the fixed one.
Picture render(Scene& scene, const Page& page, const Aspect& aspect, bool regressed)
{
    const uint32_t w = aspect.w, h = aspect.h;
    const float k = N64c::WideScaleX(w, h);
    GLuint target = 0, framebuffer = 0;
    glGenTextures(1, &target);
    glBindTexture(GL_TEXTURE_2D, target);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)w, (GLsizei)h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
    check(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE, "the surface framebuffer is complete");

    Painter& paint = scene.paint;
    paint.Begin(w, h);
    draw_under(paint, page, w, h, k);

    // The rock and its inset, as the menu code tags them (n64c_f3d_menu_art), then the renderer's plan.
    using Art = N64c::MenuArt;
    const auto drawn = N64c::MenuBackdropFromArt({{0, 10, Art::Rock, 18, 201, 0, 284},
                                                  {10, 20, Art::Inset, 128, 201, 18, 85}});
    N64c::MenuFrameEdges after_rock;
    if (page.framed) {
        after_rock.Note(false, 2, drawn.layer_end * 8 + 64);
        after_rock.Note(true, 282, drawn.layer_end * 8 + 96);
    }
    after_rock.DropBefore(drawn.layer_end * 8);
    N64c::MenuBackdrop rock = N64c::SolidBackdrop(drawn, after_rock);
    if (regressed) {
        // 5e6319cdb: the cover ends with the rock, before its inset, and cuts nothing.
        rock = drawn;
        rock.layer_end = rock.end;
        rock.inset = false;
        rock.opening_left = rock.opening_top = rock.opening_right = rock.opening_bottom = 0;
    }
    const auto target_size = N64c::MenuCoverTarget(true, w, h, w, h);
    const auto plan = N64c::PlanMenuCover(rock, w, h, k, target_size, {{}, page.framed, true});
    check(bool(plan), std::string("the cover is planned for ") + page.name);

    paint.Draw(menu_box({0, 18, 284, 201}, w, h, k), scene.rock, {255, 255, 255}, 1.0f);
    if (regressed) {
        scene.cover.Draw(plan, false);
        paint.Begin(w, h);
        paint.Draw(menu_box(kOpening, w, h, k), 0, {0, 0, 0}, 1.0f); // the black inset pane
    } else {
        paint.Draw(menu_box(kOpening, w, h, k), scene.inset, {255, 255, 255}, 1.0f); // the plug, at the rock's opacity
        scene.cover.Draw(plan, false);
        paint.Begin(w, h);
    }
    if (page.framed)
        draw_console(paint, w, h, k);
    draw_panel(paint, page, w, h, k);

    Picture picture;
    picture.w = w;
    picture.h = h;
    picture.rgba.resize((size_t)w * h * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, (GLsizei)w, (GLsizei)h, GL_RGBA, GL_UNSIGNED_BYTE, picture.rgba.data());
    check(glGetError() == GL_NO_ERROR, std::string("no GL error drawing ") + page.name);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteTextures(1, &target);
    return picture;
}

void save(const Picture& picture, const std::string& name)
{
    const char* dir = std::getenv("MENU_COVER_SHOTS");
    if (!dir || !*dir)
        return;
    const std::string path = std::string(dir) + "/" + kApi + "_" + name + ".ppm";
    FILE* file = std::fopen(path.c_str(), "wb");
    if (!file) {
        check(false, "the shot " + path + " opens for writing");
        return;
    }
    std::fprintf(file, "P6\n%u %u\n255\n", picture.w, picture.h);
    std::vector<uint8_t> row(picture.w * 3);
    for (uint32_t y = 0; y < picture.h; ++y) {
        for (uint32_t x = 0; x < picture.w; ++x)
            for (int c = 0; c < 3; ++c)
                row[x * 3 + c] = picture.rgba[((size_t)y * picture.w + x) * 4 + c];
        std::fwrite(row.data(), 1, row.size(), file);
    }
    std::fclose(file);
}

struct Counts {
    size_t black = 0, magenta = 0, arena = 0, not_rock = 0, pane_misses = 0, lit = 0, dark = 0;
};

bool inside(const N64c::PanelArea& a, uint32_t x, uint32_t y, int margin)
{
    return (int)x >= a.x0 - margin && (int)x < a.x1 + margin && (int)y >= a.y0 - margin && (int)y < a.y1 + margin;
}

Counts read(const Picture& picture, const Page& page)
{
    const uint32_t w = picture.w, h = picture.h;
    const float k = N64c::WideScaleX(w, h);
    const auto panel = menu_box(page.panel, w, h, k);
    const auto opening = menu_box(kLowerOpening, w, h, k);
    const auto console = menu_box({2, 0, 100, 222}, w, h, k);
    Counts counts;
    for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x) {
            const Rgb c = picture.at(x, y);
            counts.magenta += is_magenta(c);
            counts.arena += is_arena(c);
            if (page.framed) {
                // Beside the console on the left there is only zoomed rock.
                if ((int)x < console.x0 - 1) {
                    counts.black += is_black(c);
                    counts.not_rock += !is_rock(c);
                }
                // Inside the lower left opening there is only the pane's glass, down to the rail.
                if ((int)x > opening.x0 + 1 && (int)x < opening.x1 - 2 && (int)y > opening.y0 + 1 &&
                    (int)y < opening.y1 - 2) {
                    const bool lit = near_rgb(c, N64c::kConsolePaneLit, 2);
                    const bool dark = near_rgb(c, N64c::kConsolePaneDark, 2);
                    counts.lit += lit;
                    counts.dark += dark;
                    counts.pane_misses += !lit && !dark;
                }
            } else if (x < w / 2 && y >= h / 2 && !inside(panel, x, y, 2)) {
                // The lower left quadrant beside the panel: only zoomed rock.
                counts.black += is_black(c);
                counts.not_rock += !is_rock(c);
            }
        }
    return counts;
}

// The inset's edges. The cartridge's inset is its own texture rectangle magnified about five times, so the filter
// darkens a line along each edge of its box, which the cover zooms to the thin dark lines measured on the main menu
// (x 121 and 576 from y 630 down on a 1920x1080 capture: the box's columns 18 and 85 and its row 128). The plan names
// the box in the copy wherever no hole is cut, with a band of half a menu row, and the copy bridges it: on a linear
// gradient surface with a two texel black line round the box, every texel of the copy is the gradient again within a
// step, and the texels away from the box are copied unchanged.
void check_inset_seam()
{
    using Art = N64c::MenuArt;
    const auto drawn = N64c::MenuBackdropFromArt({{0, 10, Art::Rock, 18, 201, 0, 284},
                                                  {10, 20, Art::Inset, 128, 201, 18, 85}});
    constexpr uint32_t w = 1973, h = 1110;
    const float k = N64c::WideScaleX(w, h);
    const auto target_size = N64c::MenuCoverTarget(true, w, h, w, h);
    const auto plan = N64c::PlanMenuCover(drawn, w, h, k, target_size, {{}, false, false});
    const auto opening = N64c::MenuOpeningArea(drawn, w, h, k);
    check(bool(plan) && !plan.seam.Empty(), "the main menu's inset box is bridged in the copy");
    check(plan.seam.x0 == opening.x0 - (int)plan.area.x && plan.seam.y0 == opening.y0 - (int)plan.area.y &&
              plan.seam.x1 == opening.x1 - (int)plan.area.x && plan.seam.y1 == opening.y1 - (int)plan.area.y,
          "the bridged box is the inset's box in the copy's texels");
    check(plan.seam_band == 3, "the bridge spans half a menu row (2.5 texels at 1110 rows) on each side of an edge");
    std::printf("menu_cover (%s): inset seam box %d,%d to %d,%d in a %ux%u copy, band %d\n", kApi, plan.seam.x0,
                plan.seam.y0, plan.seam.x1, plan.seam.y1, plan.area.width, plan.area.height, plan.seam_band);
    // With the 3D panel kept the hole is cut and filled instead: nothing to bridge.
    const auto kept = N64c::PlanMenuCover(drawn, w, h, k, target_size, {{}, true, false});
    check(!kept.cut.hole.Empty() && kept.seam.Empty(), "a cut hole is not bridged as well");

    // The surface: a linear gradient with a black line two texels wide on each side of every edge of the box.
    std::vector<uint8_t> px((size_t)w * h * 4);
    const auto gradient = [&](int x, int y) {
        return std::array<int, 3>{40 + x * 160 / (int)w, 30 + y * 180 / (int)h, 90};
    };
    const auto on_line = [&](int x, int y) {
        const bool rows = y >= opening.y0 - 2 && y < opening.y1 + 2, columns = x >= opening.x0 - 2 && x < opening.x1 + 2;
        return (rows && (std::abs(x - opening.x0) <= 1 || std::abs(x - opening.x1) <= 1)) ||
               (columns && (std::abs(y - opening.y0) <= 1 || std::abs(y - opening.y1) <= 1));
    };
    for (int y = 0; y < (int)h; ++y)
        for (int x = 0; x < (int)w; ++x) {
            const auto g = gradient(x, y);
            uint8_t* p = &px[((size_t)y * w + x) * 4];
            p[0] = on_line(x, y) ? 0 : (uint8_t)g[0];
            p[1] = on_line(x, y) ? 0 : (uint8_t)g[1];
            p[2] = on_line(x, y) ? 0 : (uint8_t)g[2];
            p[3] = 255;
        }
    GLuint surface = 0, framebuffer = 0;
    glGenTextures(1, &surface);
    glBindTexture(GL_TEXTURE_2D, surface);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)w, (GLsizei)h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, surface, 0);
    N64c::F3dMenuCover cover;
    check(cover.Warmup(), "the cover programs build for the seam check");
    cover.Draw(plan, true);
    check(cover.Texture() != 0, "the copy exists");

    // Read the copy back.
    GLuint copy_read = 0;
    glGenFramebuffers(1, &copy_read);
    glBindFramebuffer(GL_FRAMEBUFFER, copy_read);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, cover.Texture(), 0);
    const uint32_t cw = plan.area.width, ch = plan.area.height;
    std::vector<uint8_t> copy((size_t)cw * ch * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, (GLsizei)cw, (GLsizei)ch, GL_RGBA, GL_UNSIGNED_BYTE, copy.data());
    int worst_line = 0, worst_away = 0, dark = 0;
    for (uint32_t y = 0; y < ch; ++y)
        for (uint32_t x = 0; x < cw; ++x) {
            const int sx = (int)(x + plan.area.x), sy = (int)(y + plan.area.y);
            const auto g = gradient(sx, sy);
            const uint8_t* p = &copy[((size_t)y * cw + x) * 4];
            const int d = std::max({std::abs(p[0] - g[0]), std::abs(p[1] - g[1]), std::abs(p[2] - g[2])});
            if (on_line(sx, sy))
                worst_line = std::max(worst_line, d);
            else
                worst_away = std::max(worst_away, d);
            dark += p[2] < 45;
        }
    std::printf("menu_cover (%s): inset seam bridged: worst %d on the line, %d away from it, %d dark texels\n", kApi,
                worst_line, worst_away, dark);
    check(dark == 0, "no dark line of the inset's edges is left in the copy");
    check(worst_line <= 2, "the bridged line continues the surface across it");
    check(worst_away <= 2, "the copy away from the line is the surface as drawn");
    check(glGetError() == GL_NO_ERROR, "no GL error bridging the inset seam");
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &copy_read);
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteTextures(1, &surface);
    cover.Destroy();
}

void run()
{
    check_inset_seam();
    Scene scene;
    scene.paint.Prepare();
    scene.rock = texture_of(kRockColumns, kRockRows, rock_texels());
    const int inset_w = (int)(kOpening.right - kOpening.left), inset_h = (int)(kOpening.bottom - kOpening.top);
    scene.inset = texture_of(inset_w, inset_h, inset_texels());
    check(scene.cover.Warmup(), "the menu cover programs build");

    for (const Aspect& aspect : kAspects)
        for (const Page& page : kPages) {
            const std::string where = std::string(page.name) + " at " + aspect.name + " (" + kApi + ")";
            const Picture picture = render(scene, page, aspect, false);
            save(picture, std::string(page.file) + "_" + aspect.file);
            const Counts counts = read(picture, page);
            std::printf("menu_cover (%s): %-13s %-5s black=%zu ghost=%zu arena=%zu not_rock=%zu pane_misses=%zu "
                        "lit=%zu dark=%zu\n",
                        kApi, page.name, aspect.name, counts.black, counts.magenta, counts.arena, counts.not_rock,
                        counts.pane_misses, counts.lit, counts.dark);
            check(counts.magenta == 0, where + ": no ghost of what lies under the page");
            check(counts.arena == 0, where + ": no live arena shows anywhere");
            check(counts.black == 0, where + ": no black box beside the panel or the console");
            check(counts.not_rock == 0, where + ": only zoomed rock beside the panel or the console");
            if (page.framed) {
                check(counts.pane_misses == 0, where + ": the console pane fills the lower left opening to the rail");
                check(counts.lit > 0 && counts.dark > 0, where + ": the console pane shows its scanlines");
            }
        }

    // The plan of 5e6319cdb, which the Tinker captures show, is what these reads refuse.
    for (const Aspect& aspect : kAspects)
        for (const Page& page : {kPages[1], kPages[5]}) {
            const Picture picture = render(scene, page, aspect, true);
            save(picture, std::string("regressed_") + page.file + "_" + aspect.file);
            const Counts counts = read(picture, page);
            std::printf("menu_cover (%s): 5e6319cdb %-13s %-5s black=%zu ghost=%zu arena=%zu not_rock=%zu "
                        "pane_misses=%zu\n",
                        kApi, page.name, aspect.name, counts.black, counts.magenta, counts.arena, counts.not_rock,
                        counts.pane_misses);
            const std::string where = std::string("5e6319cdb ") + page.name + " at " + aspect.name;
            if (page.framed) {
                check(counts.arena > 1000, where + ": the reads see the arena through the open hole");
                check(counts.pane_misses > 100, where + ": the reads see the rock sliver under the short pane");
            } else {
                check(counts.black > 1000 && counts.magenta > 100,
                      where + ": the reads see the black box and the ghost");
            }
        }

    // S21 Ultra 20:9 (2400x1080) resize cache-miss redo check: caching a rock cover at 2268x1080 (before nav bar
    // hides) then resizing to 2400x1080 must miss the cache (WouldHit == false), redraw cleanly with matching rock
    // and inset across the bottom-left opening, and hit the cache on the next 2400x1080 frame.
    {
        N64c::F3dMenuCover s21_cover;
        check(s21_cover.Warmup(), "S21 20:9 cover warmup");
        const Aspect before{"20:9 pre-immersive", "20x9_pre", 2268, 1080};
        const Aspect after{"20:9 S21", "20x9_s21", 2400, 1080};
        const auto run_s21 = [&](const Aspect& a, uint64_t key, bool expect_hit) {
            const float k = N64c::WideScaleX(a.w, a.h);
            N64c::MenuBackdrop rock;
            rock.first = 1;
            rock.end = 10;
            rock.layer_end = 15;
            rock.top = kRockTop * 4u;
            rock.bottom = (kRockTop + kRockRows) * 4u;
            rock.inset = true;
            rock.opening_left = (unsigned)kOpening.left;
            rock.opening_top = (unsigned)kOpening.top;
            rock.opening_right = (unsigned)kOpening.right;
            rock.opening_bottom = (unsigned)kOpening.bottom;
            rock = N64c::SolidBackdrop(rock, {});
            const auto target = N64c::MenuCoverTarget(true, a.w, a.h, a.w, a.h, true);
            const auto pass = N64c::PlanMenuCover(rock, a.w, a.h, k, target, {{}, false, true});
            check(s21_cover.WouldHit(pass, key) == expect_hit,
                  std::string("S21 20:9 WouldHit matches expected for ") + a.name);
            GLuint fb = 0, color = 0;
            glGenTextures(1, &color);
            glBindTexture(GL_TEXTURE_2D, color);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)a.w, (GLsizei)a.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glGenFramebuffers(1, &fb);
            glBindFramebuffer(GL_FRAMEBUFFER, fb);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
            glViewport(0, 0, (GLsizei)a.w, (GLsizei)a.h);
            glDisable(GL_SCISSOR_TEST);
            glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            scene.paint.Begin(a.w, a.h);
            scene.paint.Draw(menu_box({0, (float)kRockTop, (float)kRockColumns, (float)(kRockTop + kRockRows)}, a.w,
                                      a.h, k),
                             scene.rock, {255, 255, 255}, 1.0f);
            scene.paint.Draw(menu_box(kOpening, a.w, a.h, k), scene.inset, {255, 255, 255}, 1.0f);
            s21_cover.Draw(pass, false, key);
            Picture pic{a.w, a.h, std::vector<uint8_t>((size_t)a.w * a.h * 4u)};
            glReadPixels(0, 0, (GLsizei)a.w, (GLsizei)a.h, GL_RGBA, GL_UNSIGNED_BYTE, pic.rgba.data());
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glDeleteFramebuffers(1, &fb);
            glDeleteTextures(1, &color);
            return pic;
        };
        (void)run_s21(before, 0x1111ull, false);
        const Picture after_redo = run_s21(after, 0x2222ull, false);
        const Picture after_hit = run_s21(after, 0x2222ull, true);
        check(after_redo.rgba == after_hit.rgba, "S21 20:9 cached cover matches redrawn cover identically");
        size_t non_rock = 0;
        for (uint32_t y = 520; y < 1040; y += 8)
            for (uint32_t x = 80; x < 800; x += 8)
                if (!is_rock(after_redo.at(x, y)))
                    ++non_rock;
        check(non_rock == 0, "S21 20:9 bottom-left rock+inset region after resize redo is uniform clean rock");
        s21_cover.Destroy();
    }

    // A multisampled surface (r_msaa 2 and 4) with the scissor test on while the caller's tracked state says it is off
    // (a backend that has not yet set the scissor): the cover copies the rock out with no GL error, draws it over the
    // whole surface with no clipped black frame, and does so with the 4:3 area starting right of the origin.
    for (const int samples : {2, 4}) {
        const Aspect a{"20:9 S21", "20x9_msaa", 2400, 1080};
        const float k = N64c::WideScaleX(a.w, a.h);
        N64c::MenuBackdrop rock;
        rock.first = 1;
        rock.end = 10;
        rock.layer_end = 15;
        rock.top = kRockTop * 4u;
        rock.bottom = (kRockTop + kRockRows) * 4u;
        rock.inset = true;
        rock.opening_left = (unsigned)kOpening.left;
        rock.opening_top = (unsigned)kOpening.top;
        rock.opening_right = (unsigned)kOpening.right;
        rock.opening_bottom = (unsigned)kOpening.bottom;
        rock = N64c::SolidBackdrop(rock, {});
        const auto target = N64c::MenuCoverTarget(true, a.w, a.h, a.w, a.h, true);
        const auto pass = N64c::PlanMenuCover(rock, a.w, a.h, k, target, {{}, false, true});
        const std::string where = std::string("MSAA ") + std::to_string(samples) + " at 20:9 (" + kApi + ")";
        check(pass.area.x > 0, where + ": the rock area starts right of the origin");
        GLuint fb = 0, color = 0, flat_fb = 0, flat = 0;
        glGenRenderbuffers(1, &color);
        glBindRenderbuffer(GL_RENDERBUFFER, color);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_RGBA8, (GLsizei)a.w, (GLsizei)a.h);
        glGenFramebuffers(1, &fb);
        glBindFramebuffer(GL_FRAMEBUFFER, fb);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, color);
        GLint got = 0;
        glGetIntegerv(GL_SAMPLES, &got);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE || got < 2) {
            std::printf("menu_cover (%s): %s unavailable on this driver (samples %d), skipped\n", kApi, where.c_str(),
                        (int)got);
        } else {
            N64c::F3dMenuCover cover;
            check(cover.Warmup(), where + ": cover warmup");
            glViewport(0, 0, (GLsizei)a.w, (GLsizei)a.h);
            glDisable(GL_SCISSOR_TEST);
            glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            scene.paint.Begin(a.w, a.h);
            scene.paint.Draw(menu_box({0, (float)kRockTop, (float)kRockColumns, (float)(kRockTop + kRockRows)}, a.w,
                                      a.h, k),
                             scene.rock, {255, 255, 255}, 1.0f);
            scene.paint.Draw(menu_box(kOpening, a.w, a.h, k), scene.inset, {255, 255, 255}, 1.0f);
            while (glGetError() != GL_NO_ERROR) {
            }
            // The scissor is on in the GL and a small box, and the tracked state reads it as off.
            glEnable(GL_SCISSOR_TEST);
            glScissor(10, 10, 20, 20);
            N64c::F3dMenuCoverState state;
            state.draw_fbo = fb;
            state.read_fbo = 0;
            state.viewport[2] = (GLint)a.w;
            state.viewport[3] = (GLint)a.h;
            state.scissor[2] = (GLint)a.w;
            state.scissor[3] = (GLint)a.h;
            state.scissor_enabled = false;
            state.samples = samples;
            cover.Draw(pass, false, 0x3333ull, &state);
            check(glGetError() == GL_NO_ERROR, where + ": the cover raises no GL error");
            glDisable(GL_SCISSOR_TEST);
            // Resolve to read the picture back (equal rectangles).
            glGenTextures(1, &flat);
            glBindTexture(GL_TEXTURE_2D, flat);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)a.w, (GLsizei)a.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glGenFramebuffers(1, &flat_fb);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, flat_fb);
            glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, flat, 0);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, fb);
            glBlitFramebuffer(0, 0, (GLint)a.w, (GLint)a.h, 0, 0, (GLint)a.w, (GLint)a.h, GL_COLOR_BUFFER_BIT,
                              GL_NEAREST);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, flat_fb);
            Picture pic{a.w, a.h, std::vector<uint8_t>((size_t)a.w * a.h * 4u)};
            glReadPixels(0, 0, (GLsizei)a.w, (GLsizei)a.h, GL_RGBA, GL_UNSIGNED_BYTE, pic.rgba.data());
            size_t non_rock = 0, sampled = 0;
            for (uint32_t y = 520; y < 1040; y += 8)
                for (uint32_t x = 80; x < 800; x += 8) {
                    ++sampled;
                    if (!is_rock(pic.at(x, y)))
                        ++non_rock;
                }
            // The window's four quarters hold rock too: a clipped cover leaves a black frame outside its scissor.
            for (const std::array<uint32_t, 2>& corner :
                 {std::array<uint32_t, 2>{300, 200}, {a.w - 300, 200}, {300, a.h - 200}, {a.w - 300, a.h - 200}}) {
                ++sampled;
                if (!is_rock(pic.at(corner[0], corner[1])))
                    ++non_rock;
            }
            std::printf("menu_cover (%s): %s non_rock=%zu of %zu\n", kApi, where.c_str(), non_rock, sampled);
            check(non_rock == 0, where + ": the cover fills the surface with rock, no clipped black frame");
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glDeleteFramebuffers(1, &flat_fb);
            glDeleteTextures(1, &flat);
            cover.Destroy();
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDeleteFramebuffers(1, &fb);
        glDeleteRenderbuffers(1, &color);
    }

    scene.cover.Destroy();
    glDeleteTextures(1, &scene.rock);
    glDeleteTextures(1, &scene.inset);
    glDeleteProgram(scene.paint.program);
    glDeleteVertexArrays(1, &scene.paint.vao);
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
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
#endif
    SDL_Window* window = SDL_CreateWindow("menu cover", 64, 64, SDL_WINDOW_OPENGL);
    SDL_GLContext ctx = window ? SDL_GL_CreateContext(window) : nullptr;
    if (!ctx) {
        std::fprintf(stderr, "%s context: %s\n", kApi, SDL_GetError());
        if (window)
            SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    std::printf("menu_cover (%s): renderer %s\n", kApi, (const char*)glGetString(GL_RENDERER));
    run();
    std::printf("menu_cover (%s): %d checks, %d failures\n", kApi, checks, failures);
    SDL_GL_DestroyContext(ctx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return failures != 0 ? 1 : 0;
}
