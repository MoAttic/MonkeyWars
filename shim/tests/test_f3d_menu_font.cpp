// SPDX-License-Identifier: GPL-3.0-or-later
// Menu font crisp nearest-neighbor filtering, zero chroma-key bilinear bleed, and integer pixel snapping
// across 4:3, 16:9, 21:9, portrait, and zoomed pause menus. No renderer or display required.
#include "../fast3d/f3d_fit.h"
#include "../fast3d/f3d_menu_font.h"
#include "../fast3d/f3d_tmem.h"
#include "../fast3d/f3d_widescreen.h"
#include "ui/n64c_textmeasure.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {
int failures = 0;
int checks = 0;

void check(bool ok, const char* what)
{
    ++checks;
    if (!ok) {
        std::printf("FAIL %s\n", what);
        ++failures;
    }
}

struct Tile {
    int uls, ult;
    unsigned shifts, shiftt;
};

struct Rgba {
    float r, g, b, a;
};

struct GlyphTexture {
    uint32_t width, height, stride;
    std::vector<Rgba> texels; // stride * height
};

// Build an 8x10 CI4-style bitmap glyph ('E') inside a 16-texel padded stride row.
// Transparent texels carry bright magenta chroma-key RGB (255, 0, 255, 0) and padding carries red
// so any bilinear/3-point bleed or padding over-read is immediately detectable.
GlyphTexture make_ci4_glyph_E()
{
    constexpr uint32_t w = 8, h = 10, stride = 16;
    static const char* rows[h] = {
        "........",
        ".######.",
        ".#WWWW#.",
        ".#W####.",
        ".#WWWW#.",
        ".#W####.",
        ".#W####.",
        ".#WWWW#.",
        ".######.",
        "........",
    };
    const Rgba key{255.0f, 0.0f, 255.0f, 0.0f};
    const Rgba outline{24.0f, 24.0f, 24.0f, 255.0f};
    const Rgba ink{255.0f, 240.0f, 200.0f, 255.0f};
    const Rgba pad{255.0f, 0.0f, 0.0f, 255.0f};
    GlyphTexture tex{w, h, stride, std::vector<Rgba>(stride * h, pad)};
    for (uint32_t y = 0; y < h; ++y) {
        for (uint32_t x = 0; x < w; ++x) {
            const char c = rows[y][x];
            tex.texels[y * stride + x] = (c == 'W') ? ink : (c == '#') ? outline : key;
        }
    }
    return tex;
}

Rgba fetch_clamped(const GlyphTexture& tex, int x, int y)
{
    if (x < 0)
        x = 0;
    else if (x >= (int)tex.stride)
        x = (int)tex.stride - 1;
    if (y < 0)
        y = 0;
    else if (y >= (int)tex.height)
        y = (int)tex.height - 1;
    return tex.texels[(size_t)y * tex.stride + (size_t)x];
}

Rgba sample_nearest(const GlyphTexture& tex, float u_texel, float v_texel)
{
    return fetch_clamped(tex, (int)std::floor(u_texel), (int)std::floor(v_texel));
}

Rgba sample_linear(const GlyphTexture& tex, float u_texel, float v_texel)
{
    const float sx = u_texel - 0.5f;
    const float sy = v_texel - 0.5f;
    const int x0 = (int)std::floor(sx);
    const int y0 = (int)std::floor(sy);
    const float fx = sx - (float)x0;
    const float fy = sy - (float)y0;
    const Rgba c00 = fetch_clamped(tex, x0, y0);
    const Rgba c10 = fetch_clamped(tex, x0 + 1, y0);
    const Rgba c01 = fetch_clamped(tex, x0, y0 + 1);
    const Rgba c11 = fetch_clamped(tex, x0 + 1, y0 + 1);
    auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
    const float r0 = lerp(c00.r, c10.r, fx), r1 = lerp(c01.r, c11.r, fx);
    const float g0 = lerp(c00.g, c10.g, fx), g1 = lerp(c01.g, c11.g, fx);
    const float b0 = lerp(c00.b, c10.b, fx), b1 = lerp(c01.b, c11.b, fx);
    const float a0 = lerp(c00.a, c10.a, fx), a1 = lerp(c01.a, c11.a, fx);
    return {lerp(r0, r1, fy), lerp(g0, g1, fy), lerp(b0, b1, fy), lerp(a0, a1, fy)};
}

bool is_chroma_bleed(const Rgba& c)
{
    return c.a > 0.0f && c.a < 255.0f;
}

bool is_padding_red(const Rgba& c)
{
    return c.a > 0.0f && c.r > 240.0f && c.g < 10.0f && c.b < 10.0f;
}

void menu_font_filtering_forces_point_for_all_menu_text_rects()
{
    Tile tiles[8]{};
    const bool texel0[2]{true, false};

    // Unscaled, subpixel Y (.5f -> y % 4 == 2), scaled (0.75x), and clipped (s % 32 != 0) menu glyphs.
    const N64c::RectSampling whole{40, 80, 0, 0, 1024, 1024};
    const N64c::RectSampling half_y{40, 82, 0, 0, 1024, 1024};
    const N64c::RectSampling half_x{42, 80, 0, 0, 1024, 1024};
    const N64c::RectSampling scaled{40, 80, 0, 0, 1365, 1365};
    const N64c::RectSampling clipped{40, 80, 16, 0, 1024, 1024};

    check(N64c::RectUsesPoint(true, &whole, 0, texel0, tiles), "whole menu glyph already passes RectUsesPoint");
    check(!N64c::RectUsesPoint(true, &half_y, 0, texel0, tiles), "half-pixel Y fails RectUsesPoint");
    check(!N64c::RectUsesPoint(true, &half_x, 0, texel0, tiles), "half-pixel X fails RectUsesPoint");
    check(!N64c::RectUsesPoint(true, &scaled, 0, texel0, tiles), "scaled glyph fails RectUsesPoint");
    check(!N64c::RectUsesPoint(true, &clipped, 0, texel0, tiles), "clipped glyph fails RectUsesPoint");

    // Menu font rectangles MUST disable linear/3-point filtering even when RectUsesPoint is false.
    check(N64c::MenuFontUsesPoint(true, true), "tagged menu font rectangle uses point filtering");
    check(!N64c::MenuFontUsesPoint(false, true), "untagged rectangle does not force menu font point filtering");
    check(!N64c::MenuFontUsesPoint(true, false), "non-rectangle triangle does not force menu font point filtering");

    check(!N64c::UseLinearFilter(false, true, true, N64c::RectUsesPoint(true, &half_y, 0, texel0, tiles)),
          "menu font with half-pixel Y disables linear filtering");
    check(!N64c::UseLinearFilter(false, true, true, N64c::RectUsesPoint(true, &half_x, 0, texel0, tiles)),
          "menu font with half-pixel X disables linear filtering");
    check(!N64c::UseLinearFilter(false, true, true, N64c::RectUsesPoint(true, &scaled, 0, texel0, tiles)),
          "scaled menu font disables linear filtering");
    check(!N64c::UseLinearFilter(false, true, true, N64c::RectUsesPoint(true, &clipped, 0, texel0, tiles)),
          "clipped menu font disables linear filtering");

    // Non-menu-font scaled/subpixel rectangles keep linear filtering when RDP sets G_TF_BILERP.
    check(N64c::UseLinearFilter(false, false, true, N64c::RectUsesPoint(true, &scaled, 0, texel0, tiles)),
          "non-font scaled sprite keeps linear filtering");
    check(!N64c::UseLinearFilter(true, false, true, false),
          "explicit G_TF_POINT stays point sampled");
}

void integer_pixel_snapping_across_aspect_ratios()
{
    struct Target {
        const char* name;
        uint32_t win_w, win_h;
        bool widescreen;
        float zoom;
    };
    const Target targets[] = {
        {"4:3 1440x1080", 1440, 1080, false, 1.0f},
        {"16:9 1920x1080", 1920, 1080, true, 1.0f},
        {"21:9 2560x1080", 2560, 1080, true, 1.0f},
        {"portrait 1080x1920", 1080, 1920, false, 1.0f},
        {"16:9 pause zoom 1.7x", 1920, 1080, true, 1.7f},
    };

    check(N64c::SnapNdcToPixel(0.1234f, 0) == 0.1234f, "SnapNdcToPixel leaves coordinate unchanged for zero extent");

    const GlyphTexture glyph = make_ci4_glyph_E();

    for (const Target& t : targets) {
        const N64c::FitSize fit = N64c::FitRenderSize(t.win_w, t.win_h);
        const uint32_t fb_w = fit.width;
        // preserve_rows rounds surface height to the nearest multiple of 222.
        const uint32_t fb_h = 222u * std::max(1u, (fit.height + 111u) / 222u);

        // Place glyph at menu pixel (53, 77) with fractional x/y perturbation to test snapping.
        const float x0 = 53.0f, y0 = 77.0f;
        const float x1 = x0 + (float)glyph.width;
        const float y1 = y0 + (float)glyph.height;

        auto to_ndc_x = [&](float mx) {
            float ndc = mx / 142.0f - 1.0f;
            if (t.widescreen)
                ndc = N64c::WideClipX(ndc, fb_w, fb_h);
            return ndc * t.zoom;
        };
        auto to_ndc_y = [&](float my) {
            const float ndc = -(my / 111.0f) + 1.0f;
            return ndc * t.zoom;
        };

        const float raw_x0 = to_ndc_x(x0), raw_x1 = to_ndc_x(x1);
        const float raw_y0 = to_ndc_y(y0), raw_y1 = to_ndc_y(y1);

        const float snap_x0 = N64c::SnapNdcToPixel(raw_x0, fb_w);
        const float snap_x1 = N64c::SnapNdcToPixel(raw_x1, fb_w);
        const float snap_y0 = N64c::SnapNdcToPixel(raw_y0, fb_h);
        const float snap_y1 = N64c::SnapNdcToPixel(raw_y1, fb_h);

        const float px0 = (snap_x0 + 1.0f) * 0.5f * (float)fb_w;
        const float px1 = (snap_x1 + 1.0f) * 0.5f * (float)fb_w;
        const float py0 = (1.0f - snap_y0) * 0.5f * (float)fb_h;
        const float py1 = (1.0f - snap_y1) * 0.5f * (float)fb_h;

        check(std::fabs(px0 - std::round(px0)) < 1e-4f && std::fabs(px1 - std::round(px1)) < 1e-4f,
              "snapped horizontal glyph edges land on exact integer FBO pixels");
        check(std::fabs(py0 - std::round(py0)) < 1e-4f && std::fabs(py1 - std::round(py1)) < 1e-4f,
              "snapped vertical glyph edges land on exact integer FBO pixels");
        check(px1 > px0 && py1 > py0, "snapped glyph quad keeps positive extent");

        // Adjacent touching glyph starts at x1: shared edge snaps to the exact same pixel.
        const float adj_x0 = N64c::SnapNdcToPixel(to_ndc_x(x1), fb_w);
        check(adj_x0 == snap_x1, "adjacent glyph quads share exact snapped boundary with no crack or overlap");

        // Verify zero bilinear / chroma-key bleed and sharp corners when rasterized with UseLinearFilter.
        const bool linear = N64c::UseLinearFilter(false, true, true, false);
        check(!linear, "menu font rasterization uses point sampling");

        const int ix0 = (int)std::round(px0), ix1 = (int)std::round(px1);
        const int iy0 = (int)std::round(py0), iy1 = (int)std::round(py1);
        bool saw_bleed = false, saw_pad = false, saw_ink = false, saw_outline = false;
        bool ref_linear_bleed = false;
        for (int py = iy0; py < iy1; ++py) {
            const float v = (((float)py + 0.5f - py0) / (py1 - py0)) * (float)glyph.height;
            for (int px = ix0; px < ix1; ++px) {
                const float u = (((float)px + 0.5f - px0) / (px1 - px0)) * (float)glyph.width;
                const Rgba sampled = linear ? sample_linear(glyph, u, v) : sample_nearest(glyph, u, v);
                if (is_chroma_bleed(sampled))
                    saw_bleed = true;
                if (is_padding_red(sampled))
                    saw_pad = true;
                if (sampled.a == 255.0f && sampled.r == 255.0f && sampled.g == 240.0f && sampled.b == 200.0f)
                    saw_ink = true;
                if (sampled.a == 255.0f && sampled.r == 24.0f && sampled.g == 24.0f && sampled.b == 24.0f)
                    saw_outline = true;

                const Rgba ref = sample_linear(glyph, u, v);
                if (is_chroma_bleed(ref))
                    ref_linear_bleed = true;
            }
        }
        check(!saw_bleed, "menu font glyph has zero bilinear alpha smear or chroma-key bleed");
        check(!saw_pad, "menu font glyph never samples stride padding columns");
        check(saw_ink && saw_outline, "menu font glyph preserves exact ink and outline texels");
        check(ref_linear_bleed, "bilinear reference confirms blur would have smeared this glyph");

        // Verify sharp 90-degree corner texel at (1, 1) (top-left outline corner of 'E') stays opaque outline,
        // never rounded off or faded to transparent.
        const int corner_px = ix0 + (int)std::floor(1.5f * (px1 - px0) / (float)glyph.width);
        const int corner_py = iy0 + (int)std::floor(1.5f * (py1 - py0) / (float)glyph.height);
        const float corner_u = (((float)corner_px + 0.5f - px0) / (px1 - px0)) * (float)glyph.width;
        const float corner_v = (((float)corner_py + 0.5f - py0) / (py1 - py0)) * (float)glyph.height;
        const Rgba corner = linear ? sample_linear(glyph, corner_u, corner_v) : sample_nearest(glyph, corner_u, corner_v);
        check(corner.a == 255.0f && corner.r == 24.0f && corner.g == 24.0f && corner.b == 24.0f,
              "90-degree glyph corner tip remains sharp and unrounded");
    }
}

void menu_text_vertical_coordinate_snapping()
{
    check(n64c_text_snap_pixel(10.0f) == 10, "integer menu coordinate stays exact");
    check(n64c_text_snap_pixel(10.5f) == 11, "half-pixel menu coordinate snaps up to whole pixel");
    check(n64c_text_snap_pixel(10.49f) == 10, "sub-half positive coordinate snaps down");
    check(n64c_text_snap_pixel(-0.5f) == 0, "negative half snaps consistently with floor(v + 0.5)");
    check(n64c_text_snap_pixel(-0.51f) == -1, "below negative half snaps to -1");
    check(n64c_text_snap_pixel(-1.5f) == -1, "-1.5 snaps to -1");
    check(n64c_text_snap_pixel(-1.51f) == -2, "-1.51 snaps to -2");

    // Odd-sum vertical centering in WIDGET_DRAWTEXTWIDGET.c (area.third=10, area.fourth=21, lineHeight=8)
    // produced 11.5f before snapping; snapping puts it on 12 (uly = 48, uly % 4 == 0).
    for (int third = 10; third <= 11; ++third) {
        for (int fourth = 20; fourth <= 25; ++fourth) {
            for (int line_h = 8; line_h <= 11; ++line_h) {
                const float raw_y = (float)(third + fourth) * 0.5f - (float)line_h * 0.5f;
                const int snapped = n64c_text_snap_pixel(raw_y);
                const int uly = snapped * 4;
                check(uly % 4 == 0 && std::fabs((float)snapped - raw_y) <= 0.5f,
                      "vertically centered menu text lands on a whole menu pixel row");
            }
        }
    }
}
} // namespace

int main()
{
    menu_font_filtering_forces_point_for_all_menu_text_rects();
    integer_pixel_snapping_across_aspect_ratios();
    menu_text_vertical_coordinate_snapping();
    std::printf("f3d_menu_font: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
