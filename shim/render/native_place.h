// SPDX-License-Identifier: GPL-3.0-or-later
// Where the widescreen picture puts a 2D rectangle: the one function both the interpreter (its fill and rectangle draws)
// and the native draw of the list (a native fill or textured rectangle) call, so a native rectangle lands where the
// guest's own rectangle lands. The rules are in native_widescreen.h. This file only composes them in the order the draw
// takes them, from the facts of the draw named in PlaceContext:
//   1. the fill widens or moves toward the target edges (PlaceFill: WideFill, WidePanelFill, WideFillY),
//   2. a HUD element or a view edge moves out by the pillar of the screen or of its panel (PlaceHud),
//   3. the scissor follows the draw (PlaceScissor), the menu zoom scales it last.
// A Controller Pak part and a full screen quad keep their own placement in the interpreter. Interpreter::N64cPlaceNative2D
// returns false for them and the native fill keeps the whole picture as its reference space.
#ifndef N64C_NATIVE_PLACE_H
#define N64C_NATIVE_PLACE_H

#include <cmath>
#include <cstdint>

#include "native_widescreen.h"

namespace N64c::Native {

struct PlaceContext {
    uint32_t native_w = 320, native_h = 240; // the native surface the cartridge draws on, in pixels
    float target_w = 320.0f, target_h = 240.0f; // the surface it is stretched to
    float k = 1.0f, ky = 1.0f;                  // the horizontal and vertical expansion over 4:3
    WidePanelPlace panel{};                     // the split screen panel the draw lies in
    WidePanel wide_panel{};                     // the panel the game declared
    unsigned hud_anchor = WideNone;             // the view edge a HUD element is anchored to
    unsigned border = WideNone;                 // the side a view border lies on
    bool hud_panel = false;                     // a HUD element declared inside a panel
    bool menu_page = false;                     // a menu page, whose edge masks stay in the frame
    float menu_zoom = 1.0f;                     // the pause menu zoom of this section
    bool invert_y = false;                      // the game framebuffer counts rows from the top
};

// What PlaceFill decided for a fill.
struct FillPlace {
    unsigned x = WideNone, y = WideNone; // the target edges the fill reaches, in x and in y
    bool bottom = false;                 // the fill spans the whole screen (WideFillReachesBottom)
    unsigned flags() const { return x | y; }
};

// Widens or moves the fill's span (U10.2 native, in place) as the interpreter does for a G_FILLRECT, and says which
// target edges it reaches.
inline FillPlace PlaceFill(int32_t& ulx, int32_t& uly, int32_t& lrx, int32_t& lry, const PlaceContext& c)
{
    FillPlace f;
    f.bottom = WideFillReachesBottom(ulx, uly, lrx, lry, c.native_w, c.native_h);
    f.x = c.panel.spread
              ? WidePanelFill(ulx, lrx, c.wide_panel, c.k, c.border, c.hud_anchor != WideNone)
          : c.hud_anchor != WideNone && WidePillar(c.target_w, c.k) > 0.0f
              ? (unsigned)WideNone
              : WideFill(ulx, lrx, c.native_w, c.k, c.border, c.menu_page);
    f.y = WideFillY(uly, lry, c.native_h, c.ky, f.bottom, c.border, c.menu_page);
    return f;
}

// How far a 2D draw moves toward a pillar, and the side it moves toward. A rectangle's own fill edges (`fill_x`) name
// its side when no HUD element is declared.
struct HudPlace {
    float shift = 0.0f;
    unsigned panel_side = WideNone;
};

inline HudPlace PlaceHud(const PlaceContext& c, bool screen_layer, bool is_rect, unsigned fill_x)
{
    HudPlace h;
    const unsigned fill_sides = fill_x & (WideBoth | WideWhole);
    h.panel_side = !c.panel.spread || !screen_layer ? (unsigned)WideNone
                   : c.hud_anchor != WideNone       ? c.hud_anchor
                   : is_rect && (fill_sides == WideLeft || fill_sides == WideRight) ? fill_sides
                                                                                     : (unsigned)WideNone;
    if (c.panel.spread) {
        if (h.panel_side != WideNone)
            h.shift = WideHudShift(h.panel_side, c.panel.pillar);
    } else if (c.hud_anchor != WideNone && !c.hud_panel && screen_layer) {
        const float pillar = WidePillar(c.target_w, c.k);
        if (pillar > 0.0f)
            h.shift = WideHudShift(c.hud_anchor, pillar);
    }
    return h;
}

// The scissor of a 2D rectangle draw: `frame` is the scissor as the renderer holds it, `native` the cartridge's
// own. `wide` is the target edges the draw reaches, `zoom_target_h` the target height the menu zoom scales about.
template <class Area>
inline Area PlaceScissor(const PlaceContext& c, const Area& frame, const NativeScissor& native, unsigned wide,
                         const HudPlace& hud, float zoom_target_h)
{
    Area scissor =
        c.panel.spread
            ? WidePanelScissor(WideDrawScissorY(frame, wide, c.target_h, native, c.ky, c.invert_y), c.panel, native,
                               c.wide_panel, hud.panel_side != WideNone ? hud.panel_side : wide)
        : hud.shift != 0.0f
            ? WideHudScissor(frame, hud.shift, c.target_w)
            : WideDrawScissorY(WideDrawScissor(frame, wide, c.target_w, native), wide, c.target_h, native, c.ky,
                               c.invert_y);
    if (c.menu_zoom != 1.0f)
        MenuZoomScissor(scissor, c.menu_zoom, c.target_w, zoom_target_h);
    return scissor;
}

// A rectangle's native edges (U10.2) on the target, in target pixels from the left and the top, as the interpreter's
// vertices land after the widening of PlaceFill, the aspect compression, the HUD shift and the zoom.
struct PlacedRect {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};

// `viewport_dx` is how far the split screen panel moved the frame viewport (WidePanelViewport) in target pixels.
inline PlacedRect PlaceRect(int32_t ulx, int32_t uly, int32_t lrx, int32_t lry, const PlaceContext& c, float hud_shift,
                            float viewport_dx)
{
    const float half_w = c.native_w * 0.5f, half_h = c.native_h * 0.5f;
    // The clip space of the interpreter: x and y in -1..1 over the native surface, x compressed by 1/k and y by 1/ky.
    float cx0 = (ulx / 4.0f / half_w - 1.0f) / c.k, cx1 = (lrx / 4.0f / half_w - 1.0f) / c.k;
    float cy0 = (1.0f - uly / 4.0f / half_h) / c.ky, cy1 = (1.0f - lry / 4.0f / half_h) / c.ky;
    const float clip_dx = hud_shift != 0.0f ? 2.0f * hud_shift / c.target_w : 0.0f;
    cx0 += clip_dx;
    cx1 += clip_dx;
    if (c.menu_zoom != 1.0f) {
        cx0 *= c.menu_zoom;
        cx1 *= c.menu_zoom;
        cy0 *= c.menu_zoom;
        cy1 *= c.menu_zoom;
    }
    PlacedRect r;
    r.x0 = (cx0 + 1.0f) * 0.5f * c.target_w + viewport_dx;
    r.x1 = (cx1 + 1.0f) * 0.5f * c.target_w + viewport_dx;
    r.y0 = (1.0f - cy0) * 0.5f * c.target_h;
    r.y1 = (1.0f - cy1) * 0.5f * c.target_h;
    return r;
}

// The edges of a rectangle as the renderer's overlay builder will turn them into clip space again: it computes
// x0 = 2 * x / W - 1 and x1 = 2 * (x + (right - left)) / W - 1 (and 1 - 2 * y / H for rows, with the same sum). The
// interpreter's own rectangle has clip edges it computed in its own order. An edge that lies on a pixel centre falls on one
// side or the other by the last bit, so the pixel edges here are searched, a few last bits either way, until the builder's
// formula gives the interpreter's clip value bit for bit. `flip` is the row formula.
inline float BuilderEdge(float first, float second, float extent, bool flip)
{
    const float span = second - first;
    return flip ? 1.0f - 2.0f * (first + span) / extent : 2.0f * (first + span) / extent - 1.0f;
}

inline float BuilderFirst(float first, float extent, bool flip)
{
    return flip ? 1.0f - 2.0f * first / extent : 2.0f * first / extent - 1.0f;
}

// The pixel value nearest to `guess` (up to 24 last bits either way, the nearest first) for which value(pixel) is `want`.
// The guess itself when none is.
template <class Value>
inline float NearestGivingValue(float guess, float want, Value value)
{
    if (value(guess) == want)
        return guess;
    float down = guess, up = guess;
    for (int step = 0; step < 24; ++step) {
        down = std::nextafter(down, -INFINITY);
        up = std::nextafter(up, INFINITY);
        if (value(down) == want)
            return down;
        if (value(up) == want)
            return up;
    }
    return guess;
}

inline void SolveBuilderEdges(float clip_first, float clip_second, float extent, bool flip, float& first, float& second)
{
    const auto to_pixels = [&](float clip) {
        return flip ? (float)((1.0 - (double)clip) * (double)extent * 0.5)
                    : (float)(((double)clip + 1.0) * (double)extent * 0.5);
    };
    first = NearestGivingValue(to_pixels(clip_first), clip_first, [&](float v) { return BuilderFirst(v, extent, flip); });
    const float origin = first;
    second = NearestGivingValue(to_pixels(clip_second), clip_second,
                                [&](float v) { return BuilderEdge(origin, v, extent, flip); });
}

// PlaceRect, with the clip edges taken in the interpreter's own float order (AdjX and AdjY are its aspect functions) and
// the pixel edges solved so the builder reproduces them. `native_w` is twice HALF_SCREEN_WIDTH, `viewport_w` the width of
// the viewport the rectangle is drawn under.
template <class AdjX, class AdjY>
inline PlacedRect PlaceRectExact(int32_t ulx, int32_t uly, int32_t lrx, int32_t lry, const PlaceContext& c, float hud_shift,
                                 float viewport_dx, AdjX adj_x, AdjY adj_y)
{
    const float half_w = (float)(c.native_w / 2u), half_h = (float)(c.native_h / 2u);
    float ulxf = (float)ulx, ulyf = (float)uly, lrxf = (float)lrx, lryf = (float)lry;
    ulxf = ulxf / (4.0f * half_w) - 1.0f;
    ulyf = -(ulyf / (4.0f * half_h)) + 1.0f;
    lrxf = lrxf / (4.0f * half_w) - 1.0f;
    lryf = -(lryf / (4.0f * half_h)) + 1.0f;
    ulxf = adj_x(ulxf);
    lrxf = adj_x(lrxf);
    ulyf = adj_y(ulyf);
    lryf = adj_y(lryf);
    if (hud_shift != 0.0f) {
        const float clip_dx = 2.0f * hud_shift / (float)(uint32_t)c.target_w;
        ulxf += clip_dx;
        lrxf += clip_dx;
    }
    if (c.menu_zoom != 1.0f) {
        ulxf *= c.menu_zoom;
        lrxf *= c.menu_zoom;
        ulyf *= c.menu_zoom;
        lryf *= c.menu_zoom;
    }
    PlacedRect r;
    SolveBuilderEdges(ulxf, lrxf, c.target_w, false, r.x0, r.x1);
    SolveBuilderEdges(ulyf, lryf, c.target_h, true, r.y0, r.y1);
    r.x0 += viewport_dx;
    r.x1 += viewport_dx;
    return r;
}

} // namespace N64c::Native

#endif
