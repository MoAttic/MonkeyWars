// SPDX-License-Identifier: GPL-3.0-or-later
// Where the widescreen picture puts a 2D rectangle: the one function both the interpreter (its fill and rectangle draws)
// and the native draw of the list (a native fill or textured rectangle) call, so a native rectangle lands where the
// guest's own rectangle lands. The rules are in f3d_widescreen.h. This file only composes them in the order the draw
// takes them, from the facts of the draw named in PlaceContext:
//   1. the fill widens or moves toward the target edges (PlaceFill: WideFill, WidePanelFill, WideFillY),
//   2. a HUD element or a view edge moves out by the pillar of the screen or of its panel (PlaceHud),
//   3. the scissor follows the draw (PlaceScissor), the menu zoom scales it last.
// A Controller Pak part and a full screen quad keep their own placement in the interpreter. Interpreter::N64cPlaceNative2D
// returns false for them and the native fill keeps the whole picture as its reference space.
#ifndef N64C_NATIVE_PLACE_H
#define N64C_NATIVE_PLACE_H

#include "../fast3d/f3d_widescreen.h"

namespace N64c {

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

// The scissor of a 2D rectangle draw: `frame` is the scissor as Fast3D holds it (mRdp->scissor), `native` the cartridge's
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

} // namespace N64c

#endif
