// SPDX-License-Identifier: GPL-3.0-or-later
// Render test of F3dTitleCompose on desktop OpenGL 3.3 and OpenGL ES 3.0, at the window sizes of every supported aspect:
// 4:3 (640x480, 1280x960), 16:10 (1280x800), 16:9 (1920x1080), 20:9 (2400x1080), 21:9 (2560x1080), 32:9 (3840x1080),
// square (1080x1080) and portrait (1080x2400).
//
// The Title surface is synthetic: a procedural rock, and the same rock under a precomposed splash with a baked dark 4:3
// ring whose lower rows darken the rock behind the prompt (as the cartridge's does), the TUROK and RAGE WARS logo with a
// baked drop shadow, and the PRESS ANY BUTTON prompt drawn over the ring at a blink strength. The clean rock texture is
// that rock alone, as the cover copies it. The test proves:
//   - the upscale: a step and a thin line magnified by the sprite filter never pass their neighbours (zero ringing
//     overshoot or undershoot) and rise monotonically across the step;
//   - the layout: the logo and the prompt are whole, centred and unstretched at every aspect, the logo in the clear
//     middle, and the prompt low at 85.5 percent of the height in the calm dark of the bottom fade;
//   - the vignette: no row is solid black, the top, bottom and radial fades are smooth, and the middle is clear;
//   - the rock: everywhere away from the sprites the output equals a CPU reference of the cover zoomed clean rock,
//     upscaled bilinearly from its menu pixels, softened, graded to calm stone and under the vignette, and no rock
//     sample lies past the texture (no mirror, no repeat, no bar);
//   - the lift: the logo keeps its colours under its soft matte grade with no bright ringing on its strokes, its box
//     shows no old rock, the prompt keeps its ink in its warm stone silver tint with the ring gone from under it, and a
//     half strength blink shows at half strength;
//   - the shadows: the logo casts a restrained contact shadow down and to the right with no dark soot round it, the
//     prompt a subtle dark one;
//   - fades in and out are proportional over the whole window with exact black at zero, colour flashes and brightness
//     gamma match the CPU reference, and dark fade frames are dithered.
// With a path argument it writes a contact sheet PNG of every aspect (for example .tmp/title_aspects_sheet.png).
#ifdef USE_OPENGLES
#include <GLES3/gl3.h>
#else
#define GL_GLEXT_PROTOTYPES
#include <SDL3/SDL_opengl.h>
#endif
#include <SDL3/SDL.h>
#include "../fast3d/f3d_title_compose.h"
#include "../fast3d/f3d_widescreen.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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

struct Rgb {
    float r, g, b;
};

// ---- Synthetic Title surface ---------------------------------------------------------------------------------------

// A 16:9 menu surface (1920x1110 at aspect scale 4/3), whose Title art rows the renderer finds with MenuRockArea.
constexpr uint32_t kSurfaceW = 1920, kSurfaceH = 1110;
constexpr float kSurfaceK = (16.0f / 9.0f) / (4.0f / 3.0f);

float hash2(int x, int y)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
}

float value_noise(float x, float y)
{
    const int xi = (int)std::floor(x), yi = (int)std::floor(y);
    const float fx = x - xi, fy = y - yi;
    const float sx = fx * fx * (3.0f - 2.0f * fx), sy = fy * fy * (3.0f - 2.0f * fy);
    const float a = hash2(xi, yi), b = hash2(xi + 1, yi), c = hash2(xi, yi + 1), d = hash2(xi + 1, yi + 1);
    return (a + (b - a) * sx) + ((c + (d - c) * sx) - (a + (b - a) * sx)) * sy;
}

// Warm stone with large boulders and fine grain, in art fractions so it reads the same at every surface size.
Rgb rock_color(float u, float v)
{
    float n = 0.0f, amp = 0.5f, freq = 6.0f;
    for (int octave = 0; octave < 5; ++octave) {
        n += amp * value_noise(u * freq * 1.64f, v * freq);
        amp *= 0.5f;
        freq *= 2.1f;
    }
    const float crack = std::clamp(std::fabs(value_noise(u * 14.0f, v * 9.0f) - 0.5f) * 14.0f, 0.0f, 1.0f);
    const float shade = (0.55f + 0.75f * n) * (0.7f + 0.3f * crack);
    return {0.50f * shade, 0.39f * shade, 0.29f * shade};
}

// A 5x7 font for the synthetic logo, prompt and contact sheet labels.
struct Glyph {
    char c;
    uint8_t rows[7];
};
constexpr Glyph kFont[] = {
    {'0', {14, 17, 19, 21, 25, 17, 14}}, {'1', {4, 12, 4, 4, 4, 4, 14}},     {'2', {14, 17, 1, 2, 4, 8, 31}},
    {'3', {30, 1, 1, 14, 1, 1, 30}},     {'4', {2, 6, 10, 18, 31, 2, 2}},    {'5', {31, 16, 30, 1, 1, 17, 14}},
    {'6', {6, 8, 16, 30, 17, 17, 14}},   {'7', {31, 1, 2, 4, 8, 8, 8}},      {'8', {14, 17, 17, 14, 17, 17, 14}},
    {'9', {14, 17, 17, 15, 1, 2, 12}},   {':', {0, 12, 12, 0, 12, 12, 0}},   {'x', {0, 0, 17, 10, 4, 10, 17}},
    {'A', {14, 17, 17, 31, 17, 17, 17}}, {'B', {30, 17, 17, 30, 17, 17, 30}}, {'E', {31, 16, 16, 30, 16, 16, 31}},
    {'G', {14, 17, 16, 23, 17, 17, 15}}, {'K', {17, 18, 20, 24, 20, 18, 17}}, {'N', {17, 25, 21, 19, 17, 17, 17}},
    {'O', {14, 17, 17, 17, 17, 17, 14}}, {'P', {30, 17, 17, 30, 16, 16, 16}}, {'R', {30, 17, 17, 30, 20, 18, 17}},
    {'S', {15, 16, 16, 14, 1, 1, 30}},   {'T', {31, 4, 4, 4, 4, 4, 4}},      {'U', {17, 17, 17, 17, 17, 17, 14}},
    {'W', {17, 17, 17, 21, 21, 21, 10}}, {'Y', {17, 17, 10, 4, 4, 4, 4}},
};

const Glyph* glyph(char c)
{
    for (const Glyph& g : kFont)
        if (g.c == c)
            return &g;
    return nullptr;
}

uint32_t text_columns(const char* text) { return (uint32_t)std::strlen(text) * 6u - 1u; }

// Calls put(x, y) for every pixel of `text` with its top left at (x0, y0), `scale` pixels per font pixel.
template <typename Put> void for_text(int x0, int y0, int scale, const char* text, Put put)
{
    for (size_t i = 0; text[i]; ++i) {
        const Glyph* g = glyph(text[i]);
        if (!g)
            continue;
        for (int row = 0; row < 7; ++row)
            for (int col = 0; col < 5; ++col) {
                if (!(g->rows[row] & (16 >> col)))
                    continue;
                for (int py = 0; py < scale; ++py)
                    for (int px = 0; px < scale; ++px)
                        put(x0 + ((int)i * 6 + col) * scale + px, y0 + row * scale + py);
            }
    }
}

// Draws text into an RGB float image.
void draw_text(std::vector<Rgb>& img, uint32_t w, uint32_t h, int x0, int y0, int scale, const char* text, Rgb color)
{
    for_text(x0, y0, scale, text, [&](int x, int y) {
        if (x >= 0 && y >= 0 && (uint32_t)x < w && (uint32_t)y < h)
            img[(size_t)y * w + (uint32_t)x] = color;
    });
}

// A box of the art in menu pixels (fractional ends allowed).
struct ArtBox {
    float x0, y0, x1, y1;
};

constexpr int kArtCols = (int)N64c::kTitleArtColumns, kArtRows = (int)N64c::kTitleArtRows;

// One line of synthetic text on the art: its menu pixels, their mask over the art, and its box.
struct ArtText {
    std::vector<std::array<int, 2>> pixels;
    std::vector<uint8_t> mask = std::vector<uint8_t>((size_t)kArtCols * kArtRows, 0);
    ArtBox box{};
    Rgb color{};
    bool ink(int x, int y) const { return x >= 0 && y >= 0 && x < kArtCols && y < kArtRows && mask[(size_t)y * kArtCols + x]; }
};

// The Title as the cartridge draws it: its art in menu pixels, magnified texel for texel onto the surface.
struct TitleSurface {
    N64c::MenuArea art;
    N64c::TitleArtPitch pitch{};
    std::vector<Rgb> rock_art; // kArtCols x kArtRows, the clean rock
    std::vector<Rgb> base_art; // kArtCols x kArtRows, the splash under the prompt: rock, ring, logo and its shadow
    std::vector<Rgb> rock;     // art.width x art.height, the clean rock the cover copies off the surface
    ArtText turok, rage, prompt;
};

// The baked ring on art row v (fractions), as the cartridge's: whole rows darken evenly from 0.27 of the art up to 0.1
// at the top and from 0.79 down to 0.1 at the bottom.
float ring(float v)
{
    const float top = std::clamp((0.27f - v) / 0.27f, 0.0f, 1.0f);
    const float bottom = std::clamp((v - 0.79f) / 0.21f, 0.0f, 1.0f);
    return 1.0f - 0.9f * std::max(top, bottom);
}

// Lays text centred across the art, `scale` menu pixels per font pixel, with its top on menu row `top`.
ArtText lay_text(const char* text, int scale, int top, Rgb color)
{
    ArtText t;
    t.color = color;
    const int tw = (int)text_columns(text) * scale, th = 7 * scale;
    const int x0 = (kArtCols - tw) / 2;
    for_text(x0, top, scale, text, [&](int x, int y) {
        t.pixels.push_back({x, y});
        t.mask[(size_t)y * kArtCols + x] = 1;
    });
    t.box = {(float)x0, (float)top, (float)(x0 + tw), (float)(top + th)};
    return t;
}

// The menu pixel an art texel of the surface shows.
std::array<int, 2> menu_pixel(const TitleSurface& s, uint32_t x, uint32_t y)
{
    return {std::min((int)((float)x / s.pitch.x), kArtCols - 1), std::min((int)((float)y / s.pitch.y), kArtRows - 1)};
}

TitleSurface make_title_surface()
{
    TitleSurface s;
    N64c::MenuBackdrop wallpaper;
    wallpaper.top = N64c::kMenuWallpaperTop;
    wallpaper.bottom = N64c::kMenuWallpaperBottom;
    s.art = N64c::MenuRockArea(wallpaper, kSurfaceW, kSurfaceH, kSurfaceK);
    s.pitch = N64c::TitleArtPitchOf(s.art);
    s.rock_art.resize((size_t)kArtCols * kArtRows);
    s.base_art.resize((size_t)kArtCols * kArtRows);
    for (int y = 0; y < kArtRows; ++y)
        for (int x = 0; x < kArtCols; ++x) {
            const float u = ((float)x + 0.5f) / kArtCols, v = ((float)y + 0.5f) / kArtRows;
            const Rgb r = rock_color(u, v);
            const float k = ring(v);
            s.rock_art[(size_t)y * kArtCols + x] = r;
            s.base_art[(size_t)y * kArtCols + x] = {r.r * k, r.g * k, r.b * k};
        }
    // The logo inside kTitleLogoInk, with a baked shadow two pixels down to the right that darkens the rock to 0.35.
    const auto& ink = N64c::kTitleLogoInk;
    s.turok = lay_text("TUROK", 6, (int)ink.y0 + 1, {0.86f, 0.16f, 0.10f});
    s.rage = lay_text("RAGE WARS", 3, (int)ink.y0 + 53, {0.72f, 0.74f, 0.80f});
    for (const ArtText* t : {&s.turok, &s.rage})
        for (const auto& p : t->pixels)
            for (int d = 1; d <= 2; ++d) {
                const size_t i = (size_t)(p[1] + d) * kArtCols + (size_t)(p[0] + d);
                const Rgb& r = s.rock_art[i];
                s.base_art[i] = {r.r * 0.35f, r.g * 0.35f, r.b * 0.35f};
            }
    for (const ArtText* t : {&s.turok, &s.rage})
        for (const auto& p : t->pixels)
            s.base_art[(size_t)p[1] * kArtCols + (size_t)p[0]] = t->color;
    // The prompt: white ink on kTitlePromptInk's rows, drawn over the ring by the splash's blink (make_splash).
    s.prompt = lay_text("PRESS ANY BUTTON", 1, (int)N64c::kTitlePromptInk.y0, {1.0f, 1.0f, 1.0f});
    // The clean rock as the cover copies it off the surface.
    s.rock.resize((size_t)s.art.width * s.art.height);
    for (uint32_t y = 0; y < s.art.height; ++y)
        for (uint32_t x = 0; x < s.art.width; ++x) {
            const auto [mx, my] = menu_pixel(s, x, y);
            s.rock[(size_t)y * s.art.width + x] = s.rock_art[(size_t)my * kArtCols + mx];
        }
    return s;
}

// The surface the cartridge leaves: black outside the art, the splash magnified inside, the prompt blended in at
// `blink`.
std::vector<Rgb> make_splash(const TitleSurface& s, float blink)
{
    std::vector<Rgb> art = s.base_art;
    for (const auto& p : s.prompt.pixels) {
        Rgb& c = art[(size_t)p[1] * kArtCols + (size_t)p[0]];
        c = {c.r + (s.prompt.color.r - c.r) * blink, c.g + (s.prompt.color.g - c.g) * blink,
             c.b + (s.prompt.color.b - c.b) * blink};
    }
    std::vector<Rgb> out((size_t)kSurfaceW * kSurfaceH, {0.0f, 0.0f, 0.0f});
    for (uint32_t y = 0; y < s.art.height; ++y)
        for (uint32_t x = 0; x < s.art.width; ++x) {
            const auto [mx, my] = menu_pixel(s, x, y);
            out[(size_t)(s.art.y + y) * kSurfaceW + s.art.x + x] = art[(size_t)my * kArtCols + mx];
        }
    return out;
}

// ---- GL helpers ----------------------------------------------------------------------------------------------------

uint8_t to_u8(float v) { return (uint8_t)std::clamp((int)std::lround(v * 255.0f), 0, 255); }

GLuint make_texture(uint32_t w, uint32_t h, const std::vector<Rgb>& img, float level = 1.0f, Rgb add = {0, 0, 0})
{
    std::vector<uint8_t> rgba((size_t)w * h * 4);
    for (size_t i = 0; i < (size_t)w * h; ++i) {
        rgba[i * 4 + 0] = to_u8(img[i].r * level + add.r);
        rgba[i * 4 + 1] = to_u8(img[i].g * level + add.g);
        rgba[i * 4 + 2] = to_u8(img[i].b * level + add.b);
        rgba[i * 4 + 3] = 255;
    }
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)w, (GLsizei)h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    return tex;
}

// The 8-bit texel values the GPU holds for an image, so the CPU reference filters exactly what the GPU filters.
std::vector<Rgb> quantized(const std::vector<Rgb>& img)
{
    std::vector<Rgb> out(img.size());
    for (size_t i = 0; i < img.size(); ++i)
        out[i] = {to_u8(img[i].r) / 255.0f, to_u8(img[i].g) / 255.0f, to_u8(img[i].b) / 255.0f};
    return out;
}

struct Target {
    const char* label;
    uint32_t width, height;
    GLuint tex = 0, fbo = 0;
    std::vector<uint8_t> px = {}; // RGBA, top row first
    const uint8_t* at(uint32_t x, uint32_t y) const { return &px[((size_t)y * width + x) * 4]; }
};

void make_target(Target& t)
{
    glGenTextures(1, &t.tex);
    glBindTexture(GL_TEXTURE_2D, t.tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)t.width, (GLsizei)t.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glGenFramebuffers(1, &t.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.tex, 0);
    check(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE, std::string(t.label) + ": target FBO");
}

void read_target(Target& t)
{
    std::vector<uint8_t> gl((size_t)t.width * t.height * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, (GLsizei)t.width, (GLsizei)t.height, GL_RGBA, GL_UNSIGNED_BYTE, gl.data());
    t.px.resize(gl.size());
    const size_t row = (size_t)t.width * 4;
    for (uint32_t y = 0; y < t.height; ++y)
        std::memcpy(&t.px[(size_t)y * row], &gl[(size_t)(t.height - 1 - y) * row], row);
}

struct Compose {
    N64c::F3dTitleCompose& compose;
    const TitleSurface& surface;
    GLuint rock_tex;
};

bool draw(const Compose& c, Target& t, GLuint fb_tex, float gamma, const N64c::CoverFade& fade)
{
    const N64c::TitleComposeSource source{fb_tex, kSurfaceW, kSurfaceH, c.surface.art, c.rock_tex};
    glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    glClearColor(0.25f, 0.75f, 0.25f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    const bool ok = c.compose.Draw(source, t.width, t.height, gamma, fade);
    GLint bound = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &bound);
    check((GLuint)bound == t.fbo, std::string(t.label) + ": the caller's framebuffer stays bound");
    read_target(t);
    return ok;
}

// ---- CPU reference -------------------------------------------------------------------------------------------------

// A bilinear sample with clamp to edge, as the compose's sampler takes it.
Rgb bilinear_clamp(const std::vector<Rgb>& img, int w, int h, float u, float v)
{
    const float tx = u * w - 0.5f, ty = v * h - 0.5f;
    const int x0 = (int)std::floor(tx), y0 = (int)std::floor(ty);
    const float fx = tx - x0, fy = ty - y0;
    const auto at = [&](int x, int y) {
        return img[(size_t)std::clamp(y, 0, h - 1) * w + (size_t)std::clamp(x, 0, w - 1)];
    };
    const Rgb a = at(x0, y0), b = at(x0 + 1, y0), c = at(x0, y0 + 1), d = at(x0 + 1, y0 + 1);
    const auto lerp2 = [&](float p, float q, float r, float s) {
        return (p * (1 - fx) + q * fx) * (1 - fy) + (r * (1 - fx) + s * fx) * fy;
    };
    return {lerp2(a.r, b.r, c.r, d.r), lerp2(a.g, b.g, c.g, d.g), lerp2(a.b, b.b, c.b, d.b)};
}

Rgb graded(const Rgb& c, const N64c::TitleGrade& grade)
{
    const auto g = N64c::TitleGradeColor(c.r, c.g, c.b, grade);
    return {g[0], g[1], g[2]};
}

// The window as the compose lays it out: the cover zoomed stone, softened, graded and under the vignette, and where
// each sprite lands.
struct WindowMap {
    N64c::MenuCoverWindow cover;
    N64c::TitleLayout layout;
    uint32_t width, height;
    float stone_x, stone_y, soften_u, soften_v;
    WindowMap(const TitleSurface& s, uint32_t w, uint32_t h)
        : cover(N64c::WallpaperCoverWindow({0, 0, s.art.width, s.art.height}, w, h)),
          layout(N64c::PlanTitleLayout(w, h)), width(w), height(h),
          stone_x((float)s.art.width / s.pitch.x / (float)kArtCols),
          stone_y((float)s.art.height / s.pitch.y / (float)kArtRows)
    {
        const float step = N64c::TitleRockSoftenStep(w, h);
        soften_u = step * cover.visible.x / (float)w * stone_x;
        soften_v = step * cover.visible.y / (float)h * stone_y;
    }
    std::array<float, 2> covered(float x, float y) const
    {
        return {cover.center.x + ((x + 0.5f) / width - 0.5f) * cover.visible.x,
                cover.center.y + ((y + 0.5f) / height - 0.5f) * cover.visible.y};
    }
    float shade(float x, float y) const
    {
        return N64c::TitleVignetteShade((x + 0.5f) / width, (y + 0.5f) / height, width, height);
    }
    // The backdrop at window pixel (x, y): the stone (the clean rock one texel per menu pixel) at the cover zoom,
    // softened by the 1-2-1 kernel, graded and under the vignette.
    Rgb backdrop(const std::vector<Rgb>& stone, float x, float y) const
    {
        const auto [u, v] = covered(x, y);
        Rgb c{0.0f, 0.0f, 0.0f};
        for (int j = -1; j <= 1; ++j)
            for (int i = -1; i <= 1; ++i) {
                const float k = (float)(2 - std::abs(i)) * (float)(2 - std::abs(j)) / 16.0f;
                const Rgb t = bilinear_clamp(stone, kArtCols, kArtRows, u * stone_x + (float)i * soften_u,
                                             v * stone_y + (float)j * soften_v);
                c = {c.r + t.r * k, c.g + t.g * k, c.b + t.b * k};
            }
        const Rgb g = graded(c, N64c::kTitleRockGrade);
        const float k = shade(x, y);
        return {g.r * k, g.g * k, g.b * k};
    }
    // The window box (x0, y0, x1, y1) a box of menu pixels covers through a sprite, grown by `pad` pixels.
    static std::array<int, 4> window_box(const N64c::TitleSprite& s, const N64c::TitleArtRect& from, const ArtBox& b,
                                         int pad)
    {
        const auto wx = [&](float c) { return s.x + (c - (float)from.x0) / (float)from.Width() * s.w; };
        const auto wy = [&](float r) { return s.y + (r - (float)from.y0) / (float)from.Height() * s.h; };
        return {(int)std::floor(wx(b.x0)) - pad, (int)std::floor(wy(b.y0)) - pad, (int)std::ceil(wx(b.x1)) + pad,
                (int)std::ceil(wy(b.y1)) + pad};
    }
    std::array<int, 4> logo_box(const ArtBox& b, int pad) const
    {
        return window_box(layout.logo, N64c::kTitleLogoBox, b, pad);
    }
    std::array<int, 4> prompt_box(const ArtBox& b, int pad) const
    {
        return window_box(layout.prompt, N64c::kTitlePromptBox, b, pad);
    }
    // The window pixel the centre of menu pixel (c, r) lands on through a sprite.
    static std::array<int, 2> window_pixel(const N64c::TitleSprite& s, const N64c::TitleArtRect& from, int c, int r)
    {
        return {(int)std::floor(s.x + ((float)c + 0.5f - (float)from.x0) / (float)from.Width() * s.w),
                (int)std::floor(s.y + ((float)r + 0.5f - (float)from.y0) / (float)from.Height() * s.h)};
    }
};

bool inside(const std::array<int, 4>& box, int x, int y)
{
    return x >= box[0] && x < box[2] && y >= box[1] && y < box[3];
}

ArtBox art_box(const N64c::TitleArtRect& b) { return {(float)b.x0, (float)b.y0, (float)b.x1, (float)b.y1}; }

// ---- Pure checks ---------------------------------------------------------------------------------------------------

// The layout at every aspect: whole, centred, unstretched, the logo in the clear middle and the prompt low in the calm
// dark of the bottom fade.
void check_layout(uint32_t w, uint32_t h, const char* label)
{
    const std::string name = label;
    const auto layout = N64c::PlanTitleLayout(w, h);
    const auto& lb = N64c::kTitleLogoBox;
    const auto& pb = N64c::kTitlePromptBox;
    const float aspect = N64c::kTitlePixelAspect;
    check(std::fabs(layout.logo.w / layout.logo.h - (float)lb.Width() * aspect / (float)lb.Height()) < 1e-3f &&
              std::fabs(layout.prompt.w / layout.prompt.h - (float)pb.Width() * aspect / (float)pb.Height()) < 1e-3f,
          name + ": the logo and the prompt keep the menu pixel's display aspect");
    const auto whole = [&](const N64c::TitleSprite& s) {
        return s.x >= 0.0f && s.y >= 0.0f && s.x + s.w <= (float)w && s.y + s.h <= (float)h;
    };
    check(whole(layout.logo) && whole(layout.prompt), name + ": the logo and the prompt lie whole inside the window");
    // The inks in window fractions.
    const auto ink = [&](const N64c::TitleSprite& s, const N64c::TitleArtRect& box, const N64c::TitleArtRect& i) {
        const auto b = WindowMap::window_box(s, box, art_box(i), 0);
        return std::array<float, 4>{(float)b[0] / w, (float)b[1] / h, (float)b[2] / w, (float)b[3] / h};
    };
    const auto logo = ink(layout.logo, lb, N64c::kTitleLogoInk);
    const auto prompt = ink(layout.prompt, pb, N64c::kTitlePromptInk);
    check(std::fabs(logo[0] + logo[2] - 1.0f) < 3.0f / w && std::fabs(prompt[0] + prompt[2] - 1.0f) < 3.0f / w,
          name + ": the logo and the prompt are centred across");
    check(logo[2] - logo[0] <= N64c::kTitleLayout.max_width + 3.0f / w, name + ": the logo stays inside its width");
    const auto& v = N64c::kTitleVignette;
    const float centre = (prompt[1] + prompt[3]) * 0.5f;
    const float above = prompt[1] - logo[3], below = 1.0f - prompt[3];
    const float under = N64c::TitleVignetteShade(0.5f, centre, w, h);
    std::printf("  %-22s logo ink %.3f..%.3f, prompt ink %.3f..%.3f (centre %.3f, light %.2f), room above %.3f "
                "below %.3f\n",
                label, logo[1], logo[3], prompt[1], prompt[3], centre, under, above, below);
    check(logo[1] >= 0.2f && logo[3] <= v.bottom_start + 0.02f, name + ": the logo stands in the clear middle");
    check(std::fabs(centre - 0.855f) <= 1.5f / h, name + ": PRESS ANY BUTTON is centred at 85.5 percent of the height");
    check(prompt[1] > v.bottom_start && under >= 0.3f && under <= 0.5f,
          name + ": PRESS ANY BUTTON rests in the calm dark of the bottom fade");
    check(above >= 0.1f && below >= 0.1f, name + ": PRESS ANY BUTTON keeps room below RAGE WARS and above the edge");
}

void check_vignette()
{
    const auto& v = N64c::kTitleVignette;
    for (const auto& size : {std::array<uint32_t, 2>{1920, 1080}, {1440, 1080}, {2400, 1080}, {2560, 1080},
                             {1080, 2400}}) {
        const uint32_t w = size[0], h = size[1];
        const std::string name = std::to_string(w) + "x" + std::to_string(h);
        const auto shade = [&](float x, float y) { return N64c::TitleVignetteShade(x, y, w, h); };
        check(std::fabs(shade(0.5f, 0.5f) - 1.0f) < 1e-6f &&
                  std::fabs(shade(0.5f, v.top_end) - 1.0f) < 1e-6f &&
                  std::fabs(shade(0.5f, v.bottom_start) - 1.0f) < 1e-6f,
              name + ": the vignette leaves the middle clear");
        float darkest = 1.0f;
        bool smooth = true;
        for (float y = 0.0f; y <= 1.0f; y += 0.001f)
            for (const float x : {0.0f, 0.1f, 0.25f, 0.5f}) {
                darkest = std::min(darkest, shade(x, y));
                const float dy = shade(x, std::min(y + 0.001f, 1.0f)) - shade(x, y);
                const float dx = shade(x + 0.001f, y) - shade(x, y);
                smooth = smooth && std::fabs(dy) < 0.01f && std::fabs(dx) < 0.01f &&
                         (y + 0.001f <= 0.5f ? dy >= 0.0f : dy <= 0.0f) && (x >= 0.5f || dx >= 0.0f);
            }
        check(darkest > 0.03f, name + ": no part of the window is a solid black slab (darkest " +
                                   std::to_string(darkest) + ")");
        check(shade(0.5f, 0.0f) < 0.2f && shade(0.5f, 1.0f) < 0.2f,
              name + ": the top and bottom edges fall to a calm dark");
        check(smooth, name + ": the top, bottom and radial fades are smooth and darken monotonically outward");
        check(std::fabs(shade(0.2f, 0.3f) - shade(0.8f, 0.3f)) < 1e-5f &&
                  std::fabs(shade(0.1f, 0.2f) - shade(0.9f, 0.2f)) < 1e-5f,
              name + ": the vignette is even across the width");
    }
    // The radial fade is a circle in pixels: on a 16:9 window a point 800 pixels from the centre darkens the same
    // whether it lies across or down (past the edge, with the top and bottom fades off), and it does darken.
    N64c::TitleVignette radial = v;
    radial.top_max = radial.bottom_max = 0.0f;
    const float across = N64c::TitleVignetteShade(0.5f + 800.0f / 1920.0f, 0.5f, 1920, 1080, radial);
    const float down = N64c::TitleVignetteShade(0.5f, 0.5f + 800.0f / 1080.0f, 1920, 1080, radial);
    check(std::fabs(across - down) < 1e-4f && across < 0.95f,
          "the radial fade is round in pixels, not stretched with the window");
}

// The grade: the rock is calmed, the logo kept close to its own colours, and grey stays grey.
void check_grade()
{
    const auto rock = N64c::TitleGradeColor(0.62f, 0.45f, 0.30f, N64c::kTitleRockGrade);
    const auto sat = [](const std::array<float, 3>& c) {
        const float hi = std::max({c[0], c[1], c[2]}), lo = std::min({c[0], c[1], c[2]});
        return hi > 0.0f ? (hi - lo) / hi : 0.0f;
    };
    const auto luma = [](const std::array<float, 3>& c) { return 0.299f * c[0] + 0.587f * c[1] + 0.114f * c[2]; };
    const std::array<float, 3> ochre{0.62f, 0.45f, 0.30f};
    std::printf("  rock grade: ochre (%.3f %.3f %.3f) to (%.3f %.3f %.3f), saturation %.2f to %.2f\n", ochre[0],
                ochre[1], ochre[2], rock[0], rock[1], rock[2], sat(ochre), sat(rock));
    check(sat(rock) > 0.74f * sat(ochre) && sat(rock) < 0.82f * sat(ochre),
          "the rock grade keeps a little more than three quarters of the stone's colour, calm but not washed out");
    check(luma(rock) > 0.83f * luma(ochre) && luma(rock) < 0.88f * luma(ochre),
          "the rock grade keeps faithful matte N64 stone luminance");
    check(rock[2] / rock[0] > ochre[2] / ochre[0], "the rock grade cools the stone");
    const auto grey = N64c::TitleGradeColor(0.5f, 0.5f, 0.5f, N64c::kTitleLogoGrade);
    check(std::fabs(grey[0] - 0.485f) < 1e-5f && grey[0] == grey[1] && grey[1] == grey[2],
          "the logo grade keeps mid grey neutral at its luminance");
    const auto red = N64c::TitleGradeColor(0.86f, 0.16f, 0.10f, N64c::kTitleLogoGrade);
    check(red[0] > 0.7f && red[0] < 0.86f && sat(red) < sat({0.86f, 0.16f, 0.10f}),
          "the logo grade turns the crimson matte without losing it");
}

// ---- The ringing free upscale --------------------------------------------------------------------------------------

// Magnifies a 16x4 premultiplied strip by 16 through kTitleUpscaleGlsl: a step from a quarter to three quarters at
// column 6, a one texel bright line at column 11 on the high plateau's level, and clear past column 13. Every output
// must lie inside its neighbours (no overshoot, no undershoot) and rise monotonically across the step.
void check_upscale()
{
#ifdef USE_OPENGLES
    const char* version = "#version 300 es\nprecision highp float;\nprecision highp int;\n";
#else
    const char* version = "#version 330 core\n";
#endif
    const char* vertex = R"(
        out vec2 v_uv;
        void main() {
            vec2 p = vec2(gl_VertexID == 1 ? 2.0 : 0.0, gl_VertexID == 2 ? 2.0 : 0.0);
            gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
            v_uv = p;
        }
    )";
    const std::string fragment = std::string(N64c::kTitleUpscaleGlsl) + R"(
        uniform sampler2D tex;
        in vec2 v_uv;
        out vec4 color_out;
        void main() {
            color_out = title_upscale(tex, v_uv, vec2(textureSize(tex, 0)));
        }
    )";
    const GLuint program = N64c::BuildGlProgram("title upscale test", version, vertex, fragment.c_str());
    check(program != 0, "the upscale test program builds");
    if (!program)
        return;
    constexpr int kW = 16, kH = 4, kZoom = 16;
    float level[kW];
    for (int x = 0; x < kW; ++x)
        level[x] = x < 6 ? 0.25f : x == 11 ? 1.0f : x < 13 ? 0.75f : 0.0f;
    std::vector<uint8_t> texels((size_t)kW * kH * 4);
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x)
            for (int c = 0; c < 4; ++c)
                texels[((size_t)y * kW + x) * 4 + c] = to_u8(level[x]);
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kW, kH, 0, GL_RGBA, GL_UNSIGNED_BYTE, texels.data());
    Target t{"upscale", kW * kZoom, kH * kZoom};
    make_target(t);
    glViewport(0, 0, (GLsizei)t.width, (GLsizei)t.height);
    GLuint vao = 0;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "tex"), 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    read_target(t);
    const uint32_t row = t.height / 2;
    int over = 0, worst = 0, dips = 0;
    for (uint32_t x = 0; x < t.width; ++x) {
        // The four texels nearest the sample are the two nearest columns on this flat strip.
        const float pos = ((float)x + 0.5f) / kZoom - 0.5f;
        const int c0 = std::clamp((int)std::floor(pos), 0, kW - 1), c1 = std::clamp(c0 + 1, 0, kW - 1);
        const int lo = std::min(to_u8(level[c0]), to_u8(level[c1])), hi = std::max(to_u8(level[c0]), to_u8(level[c1]));
        for (int c = 0; c < 4; ++c) {
            const int v = t.at(x, row)[c];
            const int d = std::max(lo - v, v - hi);
            if (d > 0)
                ++over;
            worst = std::max(worst, d);
        }
        if (x > 0 && pos < 6.5f && t.at(x, row)[0] < t.at(x - 1, row)[0])
            ++dips;
    }
    std::printf("  upscale: %d samples past their neighbours (worst %d), %d dips across the step\n", over, worst, dips);
    check(over == 0, "the sprite upscale has zero ringing overshoot or undershoot");
    check(dips == 0, "the sprite upscale rises monotonically across a step");
    const int mid = t.at(6 * kZoom, row)[0];
    check(mid > to_u8(0.25f) && mid < to_u8(0.75f), "the sprite upscale is smooth across a step, not nearest");
    // Unbind before deleting, so the compose never saves and restores a deleted program or vertex array.
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glUseProgram(0);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteFramebuffers(1, &t.fbo);
    glDeleteTextures(1, &t.tex);
    glDeleteTextures(1, &tex);
    glDeleteVertexArrays(1, &vao);
    glDeleteProgram(program);
    check(glGetError() == GL_NO_ERROR, "no GL errors across the upscale test");
}

void check_sheet()
{
    constexpr auto sheet = N64c::PlanTitleSheet();
    constexpr uint32_t pad = N64c::kTitleSheetPad;
    check(sheet.logo.width == N64c::kTitleLogoBox.Width() && sheet.logo.height == N64c::kTitleLogoBox.Height() &&
              sheet.prompt.width == N64c::kTitlePromptBox.Width() &&
              sheet.prompt.height == N64c::kTitlePromptBox.Height(),
          "the lift copies each box one texel per menu pixel");
    check(sheet.logo.x >= pad && sheet.logo.y >= pad && sheet.logo.y + sheet.logo.height + pad <= sheet.prompt.y &&
              sheet.prompt.y + sheet.prompt.height + pad <= sheet.height &&
              sheet.logo.x + sheet.logo.width + pad <= sheet.width &&
              sheet.prompt.x + sheet.prompt.width + pad <= sheet.width,
          "the logo and the prompt keep a padding of clear texels from each other and the sheet's edge");
    // The ring columns are pure rock beside each sprite, clear of the inset seam (columns 17 to 86 from row 110).
    const auto beside = [](const N64c::TitleRingTaps& t, const N64c::TitleArtRect& box, bool seam) {
        bool ok = true;
        for (const uint32_t c : {t.c0, t.c1, t.c2, t.c3})
            ok = ok && c < N64c::kTitleArtColumns && (c < box.x0 || c >= box.x1) && !(seam && c >= 17 && c <= 86);
        return ok;
    };
    check(beside(N64c::kTitleLogoRingTaps, N64c::kTitleLogoBox, N64c::kTitleLogoBox.y1 > 110) &&
              beside(N64c::kTitlePromptRingTaps, N64c::kTitlePromptBox, true),
          "the ring columns lie beside each sprite on pure rock, clear of the inset seam");
    const auto pitch = N64c::TitleArtPitchOf({240, 90, 1434, 900});
    check(std::fabs(pitch.x - 5.07f) < 0.01f && pitch.y == 5.0f, "a 1920x1110 surface draws a menu pixel 5.07x5 texels");
    const auto native = N64c::TitleArtPitchOf({0, 18, 282, 180});
    check(native.x == 1.0f && native.y == 1.0f, "a 284x222 surface draws a menu pixel one texel");
}

// ---- Render checks -------------------------------------------------------------------------------------------------

struct Scene {
    GLuint splash = 0, half = 0; // full and half strength blink
};

// The real splash at full brightness.
void check_scene(const Compose& c, Target& t, const Scene& scene, const std::vector<Rgb>& stone_q)
{
    const std::string name = t.label;
    check(draw(c, t, scene.splash, 1.0f, {}), name + ": compose draws");
    const WindowMap map(c.surface, t.width, t.height);
    const auto& s = c.surface;
    const float scale = map.layout.scale;                     // window pixels per menu row
    const float px = map.layout.scale / N64c::kTitleScaleAt1080; // window pixels per pixel at 1080p
    const auto& ls = N64c::kTitleLogoShadow;
    const auto& ps = N64c::kTitlePromptShadow;
    const int reach = (int)std::ceil((ls.dx + ls.dy + 3.0f * ls.radius) * px + 3.0f * scale) + 3;
    const int prompt_reach = (int)std::ceil((ps.dx + ps.dy + 3.0f * ps.radius) * px + 3.0f * scale) + 3;
    const auto logo_area = map.logo_box(art_box(N64c::kTitleLogoBox), reach);
    const auto prompt_area = map.prompt_box(art_box(N64c::kTitlePromptBox), prompt_reach);
    const auto backdrop = [&](float x, float y) { return map.backdrop(stone_q, x, y); };

    // Away from the sprites the window is the stone at the cover zoom: upscaled smoothly, softened, graded and under
    // the vignette.
    int worst = 0, bad = 0;
    uint32_t worst_x = 0, worst_y = 0;
    for (uint32_t y = 0; y < t.height; ++y)
        for (uint32_t x = 0; x < t.width; ++x) {
            if (inside(logo_area, (int)x, (int)y) || inside(prompt_area, (int)x, (int)y))
                continue;
            const Rgb want = backdrop((float)x, (float)y);
            const uint8_t* p = t.at(x, y);
            const int d = std::max({std::abs(p[0] - (int)to_u8(want.r)), std::abs(p[1] - (int)to_u8(want.g)),
                                    std::abs(p[2] - (int)to_u8(want.b))});
            if (d > 2)
                ++bad;
            if (d > worst) {
                worst = d;
                worst_x = x;
                worst_y = y;
            }
        }
    std::printf("  %-22s rock vs reference: worst %d at (%u, %u), %d pixels over 2\n", t.label, worst, worst_x, worst_y,
                bad);
    check(bad == 0, name + ": the window is the graded, softened stone under the vignette, with no ring, seam or bar");

    int outside = 0;
    for (uint32_t y = 0; y < t.height; y += 3)
        for (uint32_t x = 0; x < t.width; x += 3) {
            const auto [u, v] = map.covered((float)x, (float)y);
            if (u < 0.0f || u > 1.0f || v < 0.0f || v > 1.0f)
                ++outside;
        }
    check(outside == 0, name + ": no rock sample lies past the rock texture, so no mirror, repeat or bar");

    // The vignette: the top and bottom rows still show dim stone, with no solid black slab, and are calm beside the
    // middle.
    const auto row_mean = [&](uint32_t y) {
        double sum = 0.0;
        for (uint32_t x = 0; x < t.width; ++x)
            sum += t.at(x, y)[1];
        return sum / t.width;
    };
    const double top = row_mean(0), bottom = row_mean(t.height - 1), middle = row_mean(t.height / 2);
    std::printf("  %-22s row means: top %.1f, middle %.1f, bottom %.1f\n", t.label, top, middle, bottom);
    check(top > 0.5 && bottom > 0.5, name + ": the top and bottom edges are dim stone, not solid black slabs");
    check(top < 0.3 * middle && bottom < 0.3 * middle, name + ": the top and bottom edges fall to a calm dark");

    // The logo keeps its colours under its soft matte grade: the mean over its strokes' centre pixels matches the
    // graded art.
    const auto mean_ink = [&](const ArtText& text) {
        double sum[3] = {0, 0, 0};
        int n = 0;
        for (const auto& q : text.pixels) {
            if (!text.ink(q[0] - 1, q[1]) || !text.ink(q[0] + 1, q[1]) || !text.ink(q[0], q[1] - 1) ||
                !text.ink(q[0], q[1] + 1))
                continue;
            const auto [x, y] = WindowMap::window_pixel(map.layout.logo, N64c::kTitleLogoBox, q[0], q[1]);
            if (x < 0 || y < 0 || x >= (int)t.width || y >= (int)t.height)
                continue;
            const uint8_t* p = t.at((uint32_t)x, (uint32_t)y);
            for (int ch = 0; ch < 3; ++ch)
                sum[ch] += p[ch];
            ++n;
        }
        return std::array<float, 3>{(float)(sum[0] / std::max(n, 1)), (float)(sum[1] / std::max(n, 1)),
                                    (float)(sum[2] / std::max(n, 1))};
    };
    for (const ArtText* text : {&s.turok, &s.rage}) {
        const auto m = mean_ink(*text);
        const Rgb want = graded(text->color, N64c::kTitleLogoGrade);
        const float d = std::max({std::fabs(m[0] - 255.0f * want.r), std::fabs(m[1] - 255.0f * want.g),
                                  std::fabs(m[2] - 255.0f * want.b)});
        check(d <= 10.0f, name + ": the lifted logo keeps its graded colours (" + std::to_string((int)d) + " off)");
    }

    // No bright ringing on the logo's strokes: no pixel of the logo's box rises past its brightest graded colour or
    // the brightest backdrop under it, on any channel.
    {
        const auto box = map.logo_box(art_box(N64c::kTitleLogoBox), 0);
        float hi[3] = {0.0f, 0.0f, 0.0f};
        for (const ArtText* text : {&s.turok, &s.rage}) {
            const Rgb g = graded(text->color, N64c::kTitleLogoGrade);
            hi[0] = std::max(hi[0], 255.0f * g.r);
            hi[1] = std::max(hi[1], 255.0f * g.g);
            hi[2] = std::max(hi[2], 255.0f * g.b);
        }
        int past = 0;
        float worst_past = 0.0f;
        for (int y = std::max(box[1], 0); y < std::min(box[3], (int)t.height); ++y)
            for (int x = std::max(box[0], 0); x < std::min(box[2], (int)t.width); ++x) {
                const Rgb b = backdrop((float)x, (float)y);
                const float bound[3] = {std::max(hi[0], 255.0f * b.r), std::max(hi[1], 255.0f * b.g),
                                        std::max(hi[2], 255.0f * b.b)};
                const uint8_t* p = t.at((uint32_t)x, (uint32_t)y);
                for (int ch = 0; ch < 3; ++ch) {
                    const float d = (float)p[ch] - bound[ch];
                    worst_past = std::max(worst_past, d);
                    if (d > 3.0f)
                        ++past;
                }
            }
        std::printf("  %-22s logo overshoot: %d samples past their bound (worst %.1f)\n", t.label, past, worst_past);
        check(past == 0, name + ": the logo has zero bright ringing overshoot on its strokes");
    }

    // No old rock comes with the logo: inside its box, far from the letters and their shadows, the window is the
    // backdrop.
    const int far = (int)std::ceil(4.0f * scale);
    const auto turok = map.logo_box(s.turok.box, far + reach), rage = map.logo_box(s.rage.box, far + reach);
    const auto box = map.logo_box(art_box(N64c::kTitleLogoBox), 0);
    int bleed = 0, seen = 0;
    for (int y = std::max(box[1], 0); y < std::min(box[3], (int)t.height); y += 2)
        for (int x = std::max(box[0], 0); x < std::min(box[2], (int)t.width); x += 2) {
            if (inside(turok, x, y) || inside(rage, x, y))
                continue;
            const Rgb want = backdrop((float)x, (float)y);
            const uint8_t* p = t.at((uint32_t)x, (uint32_t)y);
            ++seen;
            if (std::abs(p[1] - (int)to_u8(want.g)) > 3)
                ++bleed;
        }
    std::printf("  %-22s logo box clear of old rock: %d of %d off\n", t.label, bleed, seen);
    check(seen > 0 && bleed == 0, name + ": the logo's box shows the backdrop, not the splash's rock");

    // The contact shadow, and no soot. The art is the letters and the splash's own baked shadow two menu pixels down
    // to the right of them. Wherever the four texels nearest a window pixel hold none of it, the sprite adds nothing,
    // and only the contact shadow may darken the stone: never past its strength, nothing above or left of the
    // letters, and a visible shade below and right of them.
    {
        std::vector<uint8_t> art((size_t)kArtCols * kArtRows, 0);
        const auto mark = [&](int x, int y) {
            if (x >= 0 && y >= 0 && x < kArtCols && y < kArtRows)
                art[(size_t)y * kArtCols + x] = 1;
        };
        for (const ArtText* text : {&s.turok, &s.rage})
            for (const auto& q : text->pixels)
                for (int d = 0; d <= 2; ++d)
                    mark(q[0] + d, q[1] + d);
        const auto at = [&](int x, int y) {
            return x >= 0 && y >= 0 && x < kArtCols && y < kArtRows && art[(size_t)y * kArtCols + x];
        };
        const auto& sprite = map.layout.logo;
        const auto& from = N64c::kTitleLogoBox;
        double lowest = 2.0, below_sum = 0.0, above_sum = 0.0;
        int below_n = 0, above_n = 0;
        for (int y = std::max(logo_area[1], 0); y < std::min(logo_area[3], (int)t.height); ++y)
            for (int x = std::max(logo_area[0], 0); x < std::min(logo_area[2], (int)t.width); ++x) {
                const float mx = (float)from.x0 + ((float)x + 0.5f - sprite.x) / sprite.w * (float)from.Width();
                const float my = (float)from.y0 + ((float)y + 0.5f - sprite.y) / sprite.h * (float)from.Height();
                const int tx = (int)std::floor(mx - 0.5f), ty = (int)std::floor(my - 0.5f);
                if (at(tx, ty) || at(tx + 1, ty) || at(tx, ty + 1) || at(tx + 1, ty + 1))
                    continue;
                const float want = 255.0f * backdrop((float)x, (float)y).g;
                if (want < 24.0f)
                    continue;
                const double ratio = t.at((uint32_t)x, (uint32_t)y)[1] / want;
                lowest = std::min(lowest, ratio);
                const int cx = (int)std::floor(mx), cy = (int)std::floor(my);
                bool below = false, above = false;
                for (int k = 1; k <= 3; ++k) {
                    below = below || at(cx - k, cy - k) || at(cx, cy - k);
                    above = above || at(cx + k, cy + k) || at(cx, cy + k);
                }
                if (below && !above) {
                    below_sum += 1.0 - ratio;
                    ++below_n;
                } else if (above && !below) {
                    above_sum += 1.0 - ratio;
                    ++above_n;
                }
            }
        const double below_mean = below_sum / std::max(below_n, 1), above_mean = above_sum / std::max(above_n, 1);
        std::printf("  %-22s logo shadow: lowest %.2f of the stone, shade %.3f below right (%d), %.3f above left "
                    "(%d)\n",
                    t.label, lowest, below_mean, below_n, above_mean, above_n);
        check(lowest >= 1.0 - ls.strength - 0.04,
              name + ": no dark soot round the logo, nothing darkens the stone past the contact shadow");
        check(above_n > 0 && above_mean <= 0.015, name + ": no dark halo above or left of the logo's letters");
        check(below_n > 0 && below_mean >= 0.018 && below_mean > above_mean + 0.015,
              name + ": the logo casts its contact shadow down and to the right");
    }

    // The prompt: whole ink in its warm stone silver, with the ring gone from under it.
    const auto pbox = map.prompt_box(s.prompt.box, 0);
    int brightest = 0;
    uint32_t bx = 0, by = 0;
    for (int y = std::max(pbox[1], 0); y < std::min(pbox[3], (int)t.height); ++y)
        for (int x = std::max(pbox[0], 0); x < std::min(pbox[2], (int)t.width); ++x)
            if (t.at((uint32_t)x, (uint32_t)y)[1] > brightest) {
                brightest = t.at((uint32_t)x, (uint32_t)y)[1];
                bx = (uint32_t)x;
                by = (uint32_t)y;
            }
    const uint8_t* peak = t.at(bx, by);
    const int tint_g = to_u8(N64c::kTitlePromptTint[1]);
    std::printf("  %-22s prompt peak (%d, %d, %d), tint green %d\n", t.label, peak[0], peak[1], peak[2], tint_g);
    check(std::abs(brightest - tint_g) <= 4, name + ": the prompt shows at its tint with no ringing past it");
    check(peak[0] > peak[1] && peak[1] > peak[2], name + ": the prompt is a warm stone silver");
    const auto psprite = map.prompt_box(art_box(N64c::kTitlePromptBox), 0);
    const auto pink = map.prompt_box(s.prompt.box, (int)std::ceil(2.0f * scale) + 2);
    double got = 0.0, want = 0.0;
    for (int y = std::max(psprite[1], 0); y < std::min(psprite[3], (int)t.height); ++y)
        for (int x = std::max(psprite[0], 0); x < std::min(psprite[2], (int)t.width); ++x) {
            if (inside(pink, x, y))
                continue;
            got += t.at((uint32_t)x, (uint32_t)y)[1];
            want += 255.0f * backdrop((float)x, (float)y).g;
        }
    std::printf("  %-22s prompt box %.3f of the backdrop beside the ink\n", t.label, want > 0.0 ? got / want : 0.0);
    check(want > 0.0 && std::fabs(got / want - 1.0) <= 0.02, name + ": no ring or old rock comes with the prompt");
    // The prompt's own shadow: just under the ink's bottom edges, at the shadow's offset, the rock is darker.
    double under = 0.0, rock_under = 0.0;
    for (const auto& q : s.prompt.pixels) {
        if (s.prompt.ink(q[0], q[1] + 1) || s.prompt.ink(q[0], q[1] + 2))
            continue;
        const auto [x0, y0] = WindowMap::window_pixel(map.layout.prompt, N64c::kTitlePromptBox, q[0], q[1]);
        // The darkest window row within the shadow's drop past the glyph's bottom edge, against the backdrop there.
        const int x = x0 + (int)std::lround(ps.dx * px);
        const int first = y0 + (int)std::ceil(0.5f * scale), last = y0 + (int)std::ceil(0.5f * scale + ps.dy * px);
        double ratio = 2.0, rock_at = 0.0;
        for (int y = first; y <= last; ++y) {
            if (x < 0 || y < 0 || x >= (int)t.width || y >= (int)t.height)
                continue;
            const double r = 255.0 * backdrop((float)x, (float)y).g;
            if (r > 0.0 && t.at((uint32_t)x, (uint32_t)y)[1] / r < ratio) {
                ratio = t.at((uint32_t)x, (uint32_t)y)[1] / r;
                rock_at = r;
            }
        }
        if (rock_at <= 0.0)
            continue;
        under += ratio * rock_at;
        rock_under += rock_at;
    }
    std::printf("  %-22s prompt shadow %.2f of the rock under the ink\n", t.label,
                rock_under > 0.0 ? under / rock_under : 1.0);
    check(rock_under > 0.0 && under / rock_under <= 0.8, name + ": the prompt has a dark drop shadow under its glyphs");

    // The blink: at half strength the prompt shows at half strength over the backdrop.
    const auto rise = [&]() {
        double sum = 0.0;
        for (int y = std::max(pbox[1], 0); y < std::min(pbox[3], (int)t.height); ++y)
            for (int x = std::max(pbox[0], 0); x < std::min(pbox[2], (int)t.width); ++x)
                sum += std::max(0.0f, t.at((uint32_t)x, (uint32_t)y)[1] - 255.0f * backdrop((float)x, (float)y).g);
        return sum;
    };
    const double full = rise();
    check(draw(c, t, scene.half, 1.0f, {}), name + ": half blink frame draws");
    const double half = rise();
    std::printf("  %-22s half blink %.2f of the full prompt\n", t.label, full > 0.0 ? half / full : 0.0);
    check(full > 0.0 && half / full >= 0.35 && half / full <= 0.65, name + ": a half strength blink shows at half");
}

// The sum of the green channel over a window rectangle (x, y, width, height from the top left), clipped to the target.
double region_sum(const Target& t, const N64c::TitleSprite& r)
{
    const int x0 = std::max(0, (int)std::floor(r.x)), y0 = std::max(0, (int)std::floor(r.y));
    const int x1 = std::min((int)t.width, (int)std::ceil(r.x + r.w)), y1 = std::min((int)t.height, (int)std::ceil(r.y + r.h));
    double sum = 0.0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            sum += t.at((uint32_t)x, (uint32_t)y)[1];
    return sum;
}

// The Title's fade in as the 8-bit surface holds it, one frame per step of the fade. The lift divides the surface by the
// fade's multiplier, so a dark frame decides the logo's and the prompt's coverage from a few steps of the splash and
// the sprites shimmered from frame to frame on the first frames of the fade in (the intro flicker of the report). The
// sprites are now hidden below kTitleLiftFloor, whole from kTitleLiftFull and rise smoothly between, so over the sweep:
//   - below the floor only the rock shows, in proportion to the fade (nothing is decided from a few steps);
//   - from the full level the sprites are whole and proportional to the fade;
//   - no frame differs from the one before it by more than a step of the ramp, and the picture never dims as it fades in.
void check_fade_in_sweep(const Compose& c, Target& t, const std::vector<Rgb>& splash)
{
    const std::string name = t.label;
    const N64c::TitleLayout layout = N64c::PlanTitleLayout(t.width, t.height);
    const N64c::TitleSprite regions[2] = {layout.logo, layout.prompt};
    const char* labels[2] = {"logo", "prompt"};
    const std::vector<Rgb> black(splash.size(), {0.0f, 0.0f, 0.0f});
    const GLuint dark = make_texture(kSurfaceW, kSurfaceH, black);
    check(draw(c, t, dark, 1.0f, {}), name + ": rock only frame draws");
    double rock[2], whole[2];
    for (int i = 0; i < 2; ++i)
        rock[i] = region_sum(t, regions[i]);
    glDeleteTextures(1, &dark);
    const GLuint full = make_texture(kSurfaceW, kSurfaceH, splash);
    check(draw(c, t, full, 1.0f, {}), name + ": whole frame draws");
    for (int i = 0; i < 2; ++i) {
        whole[i] = region_sum(t, regions[i]);
        // The logo's matte grade and its shadow can leave its box darker than the bare rock: it differs either way.
        check(std::fabs(whole[i] - rock[i]) > rock[i] * 0.02,
              name + ": the " + labels[i] + " shows over the rock at full light");
    }
    glDeleteTextures(1, &full);
    double previous[2] = {0.0, 0.0};
    double worst_step = 0.0, worst_dip = 0.0, worst_floor = 0.0, worst_prop = 0.0;
    for (int step = 1; step <= 50; ++step) {
        const float level = step / 50.0f;
        const GLuint tex = make_texture(kSurfaceW, kSurfaceH, splash, level);
        N64c::CoverFade fade;
        fade.ApplyBlend(0.0f, 0.0f, 0.0f, 1.0f - level);
        check(draw(c, t, tex, 1.0f, fade), name + ": fade in frame draws");
        glDeleteTextures(1, &tex);
        for (int i = 0; i < 2; ++i) {
            const double sum = region_sum(t, regions[i]);
            const double span = std::max(whole[i], 1.0);
            if (level <= N64c::kTitleLiftFloor)
                worst_floor = std::max(worst_floor, std::fabs(sum - rock[i] * level) / span);
            if (level >= N64c::kTitleLiftFull)
                worst_prop = std::max(worst_prop, std::fabs(sum - whole[i] * level) / span);
            if (step > 1) {
                worst_step = std::max(worst_step, std::fabs(sum - previous[i]) / span);
                worst_dip = std::max(worst_dip, (previous[i] - sum) / span);
            }
            previous[i] = sum;
        }
    }
    std::printf("  %-22s fade in: floor %.4f proportional %.4f step %.4f dip %.4f of the whole region\n", t.label,
                worst_floor, worst_prop, worst_step, worst_dip);
    check(worst_floor <= 0.012, name + ": below the lift floor only the rock shows, in proportion to the fade");
    check(worst_prop <= 0.06, name + ": from the full level the sprites are whole and proportional to the fade");
    check(worst_step <= 0.06, name + ": no fade in frame differs from the one before by more than a step of the ramp");
    check(worst_dip <= 0.012, name + ": the picture never dims as it fades in");
}

// A live Display Aspect Ratio swap on a triple buffered swapchain (the phone's 20:9 window). Three game surfaces rotate
// through the VI, and the game redraws each under the live mode two presents after the swap, so for a few presents the
// picture on screen is a surface drawn under the old mode while the live mode is the new one. Every presented image
// must hold exactly one correct shape: the Title composed whole inside the rectangle of the mode its surface was drawn
// under (PresentAspectMode), and pure black over the rest of the window, with nothing left from the swapchain image's
// earlier shape (the images start as garbage and rotate through full width and pillarboxed shapes).
void check_aspect_swap_chain(const Compose& c, const std::vector<Rgb>& splash)
{
    constexpr uint32_t kW = 2400, kH = 1080;
    const GLuint tex = make_texture(kSurfaceW, kSurfaceH, splash);
    Target images[3] = {{"swap image 0", kW, kH}, {"swap image 1", kW, kH}, {"swap image 2", kW, kH}};
    for (Target& image : images) {
        make_target(image);
        glBindFramebuffer(GL_FRAMEBUFFER, image.fbo);
        glClearColor(0.9f, 0.2f, 0.7f, 1.0f); // what an earlier shape left behind
        glClear(GL_COLOR_BUFFER_BIT);
    }
    // The shape of each mode's reference picture, drawn alone on a clean target.
    struct Reference {
        int mode;
        N64c::PresentRect rect;
        Target target;
    };
    std::vector<Reference> references;
    const auto reference_for = [&](int mode) -> Reference& {
        for (Reference& r : references)
            if (r.mode == mode)
                return r;
        const N64c::PresentRect rect = N64c::FitAspectRect(kW, kH, mode);
        references.push_back({mode, rect, {"reference", rect.width, rect.height}});
        make_target(references.back().target);
        check(draw(c, references.back().target, tex, 1.0f, {}), "reference shape draws");
        return references.back();
    };
    struct View {
        int mode;
    } views[3] = {{N64c::kAspect4x3}, {N64c::kAspect4x3}, {N64c::kAspect4x3}};
    int live = N64c::kAspect4x3;
    int swapped_at = -100;
    int clears = 0;
    const struct {
        int present, mode;
    } swaps[] = {{4, N64c::kAspectAuto}, {10, N64c::kAspect4x3}, {16, N64c::kAspectAuto}};
    int worst_outside = 0, worst_inside = 0, mismatched = 0, stale = 0;
    for (int present = 0; present < 22; ++present) {
        for (const auto& swap : swaps)
            if (present == swap.present) {
                live = swap.mode;
                swapped_at = present;
                clears = N64c::kAspectSwapClearPresents;
            }
        const int s = present % 3;
        if (present >= swapped_at + 2)
            views[s].mode = live; // the game drew this surface under the live mode
        const int shape = N64c::PresentAspectMode(views[s].mode, live);
        if (shape != views[s].mode)
            ++mismatched;
        if (views[s].mode != live)
            ++stale;
        const N64c::PresentRect dest = N64c::FitAspectRect(kW, kH, shape);
        Target& image = images[present % 3];
        glBindFramebuffer(GL_FRAMEBUFFER, image.fbo);
        if (clears > 0 || dest.width != kW || dest.height != kH) {
            glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
        }
        if (clears > 0)
            --clears;
        const N64c::TitleComposeSource source{tex, kSurfaceW, kSurfaceH, c.surface.art, c.rock_tex};
        check(c.compose.Draw(source, dest.width, dest.height, 1.0f, {}, (int32_t)dest.x, (int32_t)dest.y),
              "swap chain frame draws");
        read_target(image);
        const Reference& ref = reference_for(shape);
        for (uint32_t y = 0; y < kH; ++y)
            for (uint32_t x = 0; x < kW; ++x) {
                const uint32_t top = kH - (dest.y + dest.height);
                const bool inside = x >= dest.x && x < dest.x + dest.width && y >= top && y < top + dest.height;
                const uint8_t* p = image.at(x, y);
                if (!inside) {
                    worst_outside = std::max({worst_outside, (int)p[0], (int)p[1], (int)p[2]});
                    continue;
                }
                const uint8_t* q = ref.target.at(x - dest.x, y - top);
                for (int ch = 0; ch < 3; ++ch)
                    worst_inside = std::max(worst_inside, std::abs((int)p[ch] - (int)q[ch]));
            }
    }
    std::printf("  swap chain: outside worst %d, inside worst %d, %d presents of a surface older than the live mode\n",
                worst_outside, worst_inside, stale);
    check(stale > 0, "the swap sequence presents surfaces drawn under the old mode");
    check(mismatched == 0, "a surface drawn under one mode is never shown under another");
    check(worst_outside == 0, "every swapchain image is exact black outside the picture across the live swaps");
    check(worst_inside <= 2, "every swapchain image holds the picture whole in the shape of its surface's mode");
    for (Target& image : images) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDeleteFramebuffers(1, &image.fbo);
        glDeleteTextures(1, &image.tex);
    }
    for (Reference& r : references) {
        glDeleteFramebuffers(1, &r.target.fbo);
        glDeleteTextures(1, &r.target.tex);
    }
    glDeleteTextures(1, &tex);
}

// The flat grey of the flat scene's rock after the rock grade.
Rgb flat_stone()
{
    constexpr float kGrey = 180.0f / 255.0f;
    return graded({kGrey, kGrey, kGrey}, N64c::kTitleRockGrade);
}

float vignette_at(const Target& t, uint32_t x, uint32_t y)
{
    return N64c::TitleVignetteShade((x + 0.5f) / t.width, (y + 0.5f) / t.height, t.width, t.height);
}

// Scene: a flat grey splash (with its ring) over flat grey rock. Profiles the vignette and every fade step.
void check_flat(const Compose& c, Target& t, const std::vector<Rgb>& flat_splash)
{
    const std::string name = t.label;
    const float stone = flat_stone().r;
    const auto expect = [&](uint32_t x, uint32_t y, float level) { return stone * level * vignette_at(t, x, y); };
    const float levels[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f, 0.75f, 0.5f, 0.25f, 0.0f};
    for (const float level : levels) {
        const GLuint tex = make_texture(kSurfaceW, kSurfaceH, flat_splash, level);
        N64c::CoverFade fade;
        fade.ApplyBlend(0.0f, 0.0f, 0.0f, 1.0f - level);
        check(draw(c, t, tex, 1.0f, fade), name + ": fade frame draws");
        glDeleteTextures(1, &tex);
        int worst = 0;
        for (uint32_t y = 0; y < t.height; y += 3)
            for (uint32_t x = 0; x < t.width; x += 3)
                worst = std::max(worst, std::abs(t.at(x, y)[0] - (int)to_u8(expect(x, y, level))));
        char what[96];
        std::snprintf(what, sizeof what, ": fade %.2f is proportional over the whole window (worst %d)", level, worst);
        check(worst <= 2, name + what);
        if (level == 0.0f) {
            bool lit = false;
            for (size_t i = 0; i < t.px.size(); i += 4)
                lit = lit || t.px[i] || t.px[i + 1] || t.px[i + 2];
            check(!lit, name + ": a black frame is exact black everywhere");
        }
        if (level != 1.0f)
            continue;
        const uint32_t w = t.width, h = t.height;
        check(std::abs(t.at(w / 2, h / 2)[0] - (int)to_u8(stone)) <= 1,
              name + ": the clear middle is the graded stone at full light");
        int asym = 0;
        for (uint32_t y = 0; y < h; y += 7)
            for (uint32_t x = 0; x < w; x += 7)
                asym = std::max(asym, std::abs(t.at(x, y)[0] - t.at(w - 1 - x, y)[0]));
        check(asym <= 2, name + ": the vignette is even across the full width");
        bool dim = true;
        for (uint32_t x = 0; x < w; x += w / 16)
            dim = dim && t.at(x, h - 1)[0] > 0 && t.at(x, 0)[0] > 0 && t.at(x, h - 1)[0] < 40 && t.at(x, 0)[0] < 40;
        check(dim, name + ": the top and bottom edges are dim stone, never solid black slabs");
    }
    // A dark fade frame: 8x8 block means follow the smooth vignette within a third of a step, so no steps show.
    {
        constexpr float level = 0.05f;
        const GLuint tex = make_texture(kSurfaceW, kSurfaceH, flat_splash, level);
        N64c::CoverFade fade;
        fade.ApplyBlend(0.0f, 0.0f, 0.0f, 1.0f - level);
        check(draw(c, t, tex, 1.0f, fade), name + ": dark fade frame draws");
        glDeleteTextures(1, &tex);
        const float texel = stone * level;
        double worst = 0.0;
        for (uint32_t by = 0; by + 8 <= t.height; by += 8)
            for (uint32_t bx = 0; bx + 8 <= t.width; bx += 8) {
                double got = 0.0, want = 0.0;
                for (uint32_t y = by; y < by + 8; ++y)
                    for (uint32_t x = bx; x < bx + 8; ++x) {
                        got += t.at(x, y)[0];
                        want += 255.0 * texel * vignette_at(t, x, y);
                    }
                worst = std::max(worst, std::fabs(got - want) / 64.0);
            }
        std::printf("  %-22s dark fade block error %.3f of a step\n", t.label, worst);
        check(worst <= 0.34, name + ": dark fade frames are dithered with no visible bands");
    }
}

// Scene: a red flash half over the flat splash with brightness gamma, then full black under gamma.
void check_flash_gamma(const Compose& c, Target& t, const std::vector<Rgb>& flat_splash)
{
    const std::string name = t.label;
    constexpr float kGamma = 1.25f;
    const Rgb stone = flat_stone();
    N64c::CoverFade flash;
    flash.ApplyBlend(1.0f, 0.0f, 0.0f, 0.5f);
    const GLuint tex = make_texture(kSurfaceW, kSurfaceH, flat_splash, 0.5f, {0.5f, 0.0f, 0.0f});
    check(draw(c, t, tex, kGamma, flash), name + ": flash frame draws");
    glDeleteTextures(1, &tex);
    const auto gamma = [&](float v) { return v > 0.0f ? std::pow(std::clamp(v, 0.0f, 1.0f), kGamma) : 0.0f; };
    int worst = 0;
    for (uint32_t y = 0; y < t.height; y += 9)
        for (uint32_t x = 0; x < t.width; x += 9) {
            const float k = 0.5f * vignette_at(t, x, y);
            const uint8_t* p = t.at(x, y);
            worst = std::max({worst, std::abs(p[0] - (int)to_u8(gamma(stone.r * k + 0.5f))),
                              std::abs(p[1] - (int)to_u8(gamma(stone.g * k))),
                              std::abs(p[2] - (int)to_u8(gamma(stone.b * k)))});
        }
    check(worst <= 3, name + ": colour flash keeps its colour uniform and the vignette under it, with gamma");

    N64c::CoverFade black;
    black.ApplyOpaque(0.0f, 0.0f, 0.0f);
    const GLuint zero = make_texture(kSurfaceW, kSurfaceH, flat_splash, 0.0f);
    check(draw(c, t, zero, 0.7f, black), name + ": black frame under gamma draws");
    glDeleteTextures(1, &zero);
    bool lit = false;
    for (size_t i = 0; i < t.px.size(); i += 4)
        lit = lit || t.px[i] || t.px[i + 1] || t.px[i + 2];
    check(!lit, name + ": a black frame stays exact black under a bright gamma");
}

// ---- Contact sheet -------------------------------------------------------------------------------------------------

uint32_t crc32(const uint8_t* data, size_t n, uint32_t crc)
{
    static uint32_t table[256];
    if (!table[1])
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k)
                c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
    for (size_t i = 0; i < n; ++i)
        crc = table[(crc ^ data[i]) & 0xffu] ^ (crc >> 8);
    return crc;
}

void put_be32(std::vector<uint8_t>& out, uint32_t v)
{
    for (int s = 24; s >= 0; s -= 8)
        out.push_back((uint8_t)(v >> s));
}

void put_chunk(std::vector<uint8_t>& out, const char* type, const std::vector<uint8_t>& data)
{
    put_be32(out, (uint32_t)data.size());
    const size_t start = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), data.begin(), data.end());
    put_be32(out, crc32(&out[start], out.size() - start, 0xffffffffu) ^ 0xffffffffu);
}

// An 8-bit RGB PNG with stored (uncompressed) deflate blocks.
bool write_png(const char* path, uint32_t w, uint32_t h, const std::vector<uint8_t>& rgb)
{
    std::vector<uint8_t> raw;
    raw.reserve((size_t)(w * 3 + 1) * h);
    for (uint32_t y = 0; y < h; ++y) {
        raw.push_back(0);
        raw.insert(raw.end(), &rgb[(size_t)y * w * 3], &rgb[(size_t)(y + 1) * w * 3]);
    }
    std::vector<uint8_t> z = {0x78, 0x01};
    uint32_t a = 1, b = 0;
    for (const uint8_t v : raw) {
        a = (a + v) % 65521u;
        b = (b + a) % 65521u;
    }
    for (size_t at = 0; at < raw.size() || at == 0;) {
        const size_t n = std::min<size_t>(65535, raw.size() - at);
        z.push_back(at + n == raw.size() ? 1 : 0);
        z.push_back((uint8_t)n);
        z.push_back((uint8_t)(n >> 8));
        z.push_back((uint8_t)~n);
        z.push_back((uint8_t)(~n >> 8));
        z.insert(z.end(), raw.begin() + (long)at, raw.begin() + (long)(at + n));
        at += n;
        if (n == 0)
            break;
    }
    put_be32(z, (b << 16) | a);
    std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    std::vector<uint8_t> ihdr;
    put_be32(ihdr, w);
    put_be32(ihdr, h);
    ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0});
    put_chunk(png, "IHDR", ihdr);
    put_chunk(png, "IDAT", z);
    put_chunk(png, "IEND", {});
    FILE* f = std::fopen(path, "wb");
    if (!f)
        return false;
    const bool ok = std::fwrite(png.data(), 1, png.size(), f) == png.size();
    return std::fclose(f) == 0 && ok;
}

struct Sheet {
    static constexpr uint32_t kCellW = 640, kCellH = 480, kLabel = 28, kGap = 16, kColumns = 3;
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> rgb;
    explicit Sheet(uint32_t cells)
    {
        const uint32_t rows = (cells + kColumns - 1) / kColumns;
        width = kColumns * kCellW + (kColumns + 1) * kGap;
        height = rows * (kCellH + kLabel) + (rows + 1) * kGap;
        rgb.assign((size_t)width * height * 3, 40);
    }
    // Places a box-filtered copy of the target, fitted into its cell, under its label.
    void place(uint32_t index, const Target& t)
    {
        const uint32_t col = index % kColumns, row = index / kColumns;
        const uint32_t cell_x = kGap + col * (kCellW + kGap), cell_y = kGap + row * (kCellH + kLabel + kGap);
        const float scale = std::min((float)kCellW / t.width, (float)kCellH / t.height);
        const uint32_t tw = std::max(1u, (uint32_t)(t.width * scale)), th = std::max(1u, (uint32_t)(t.height * scale));
        const uint32_t ox = cell_x + (kCellW - tw) / 2, oy = cell_y + kLabel + (kCellH - th) / 2;
        for (uint32_t y = 0; y < th; ++y)
            for (uint32_t x = 0; x < tw; ++x) {
                const uint32_t sx0 = x * t.width / tw, sx1 = std::max(sx0 + 1, (x + 1) * t.width / tw);
                const uint32_t sy0 = y * t.height / th, sy1 = std::max(sy0 + 1, (y + 1) * t.height / th);
                uint32_t sum[3] = {0, 0, 0}, n = 0;
                for (uint32_t sy = sy0; sy < sy1; ++sy)
                    for (uint32_t sx = sx0; sx < sx1; ++sx, ++n)
                        for (int ch = 0; ch < 3; ++ch)
                            sum[ch] += t.at(sx, sy)[ch];
                uint8_t* d = &rgb[((size_t)(oy + y) * width + ox + x) * 3];
                for (int ch = 0; ch < 3; ++ch)
                    d[ch] = (uint8_t)(sum[ch] / n);
            }
        std::vector<Rgb> label((size_t)kCellW * kLabel, {40 / 255.0f, 40 / 255.0f, 40 / 255.0f});
        draw_text(label, kCellW, kLabel, 4, 4, 3, t.label, {0.9f, 0.9f, 0.9f});
        for (uint32_t y = 0; y < kLabel; ++y)
            for (uint32_t x = 0; x < kCellW; ++x) {
                uint8_t* d = &rgb[((size_t)(cell_y + y) * width + cell_x + x) * 3];
                const Rgb& p = label[(size_t)y * kCellW + x];
                d[0] = to_u8(p.r);
                d[1] = to_u8(p.g);
                d[2] = to_u8(p.b);
            }
    }
};

void run(const char* sheet_path)
{
    N64c::F3dTitleCompose compose;
    check(compose.Warmup(), "compose programs build");
    check_vignette();
    check_grade();
    check_sheet();
    check_upscale();
    const TitleSurface surface = make_title_surface();
    // The stone the compose copies: the clean rock one texel per menu pixel, as the GPU holds it.
    const std::vector<Rgb> stone_q = quantized(surface.rock_art);
    const GLuint rock_tex = make_texture(surface.art.width, surface.art.height, surface.rock);
    const Scene scene{make_texture(kSurfaceW, kSurfaceH, make_splash(surface, 1.0f)),
                      make_texture(kSurfaceW, kSurfaceH, make_splash(surface, 0.5f))};

    // Flat scene: the splash's art region and the clean rock are one grey, the ring still dark in the splash.
    std::vector<Rgb> flat_splash((size_t)kSurfaceW * kSurfaceH, {0.0f, 0.0f, 0.0f});
    for (uint32_t y = 0; y < surface.art.height; ++y)
        for (uint32_t x = 0; x < surface.art.width; ++x) {
            const float k = ring((y + 0.5f) / surface.art.height);
            const float grey = 180 / 255.0f * k;
            flat_splash[(size_t)(surface.art.y + y) * kSurfaceW + surface.art.x + x] = {grey, grey, grey};
        }
    const GLuint flat_rock = make_texture(surface.art.width, surface.art.height,
                                          std::vector<Rgb>(surface.rock.size(), {180 / 255.0f, 180 / 255.0f, 180 / 255.0f}));

    Target targets[] = {
        {"4:3 640x480", 640, 480},       {"4:3 1280x960", 1280, 960},     {"16:10 1280x800", 1280, 800},
        {"16:9 1920x1080", 1920, 1080},  {"20:9 2400x1080", 2400, 1080},  {"21:9 2560x1080", 2560, 1080},
        {"32:9 3840x1080", 3840, 1080},  {"1:1 1080x1080", 1080, 1080},   {"9:20 1080x2400", 1080, 2400},
    };
    Sheet sheet(sizeof targets / sizeof targets[0]);
    uint32_t index = 0;
    for (Target& t : targets) {
        check_layout(t.width, t.height, t.label);
        make_target(t);
        check_scene({compose, surface, rock_tex}, t, scene, stone_q);
        check(draw({compose, surface, rock_tex}, t, scene.splash, 1.0f, {}), std::string(t.label) + ": sheet frame");
        sheet.place(index++, t);
        check_flat({compose, surface, flat_rock}, t, flat_splash);
        check_flash_gamma({compose, surface, flat_rock}, t, flat_splash);
        // The sweep draws a frame per step of the fade: the phone's 20:9 window, a 16:9 window and the small 4:3 one.
        if (t.width == 2400 || t.width == 1920 || t.width == 640)
            check_fade_in_sweep({compose, surface, rock_tex}, t, make_splash(surface, 1.0f));
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDeleteFramebuffers(1, &t.fbo);
        glDeleteTextures(1, &t.tex);
    }
    if (sheet_path) {
        const bool written = write_png(sheet_path, sheet.width, sheet.height, sheet.rgb);
        check(written, std::string("contact sheet written to ") + sheet_path);
        if (written)
            std::printf("contact sheet: %s (%ux%u)\n", sheet_path, sheet.width, sheet.height);
    }
    check_aspect_swap_chain({compose, surface, rock_tex}, make_splash(surface, 1.0f));
    glDeleteTextures(1, &rock_tex);
    glDeleteTextures(1, &flat_rock);
    glDeleteTextures(1, &scene.splash);
    glDeleteTextures(1, &scene.half);
    check(glGetError() == GL_NO_ERROR, "no GL errors across every title render");
    compose.Destroy();
}
} // namespace

int main(int argc, char** argv)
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
    SDL_Window* window = SDL_CreateWindow("title compose", 64, 64, SDL_WINDOW_OPENGL);
    SDL_GLContext ctx = window ? SDL_GL_CreateContext(window) : nullptr;
    if (!ctx) {
        std::fprintf(stderr, "%s context: %s\n", api_name, SDL_GetError());
        if (window)
            SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    run(argc > 1 ? argv[1] : nullptr);
    std::printf("title_compose (%s): %d checks, %d failures\n", api_name, checks, failures);
    SDL_GL_DestroyContext(ctx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return failures != 0 ? 1 : 0;
}
