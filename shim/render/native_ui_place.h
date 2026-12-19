// SPDX-License-Identifier: GPL-3.0-or-later
// Where a native textured rectangle lands on a target of any shape: the native aspect, widescreen placement and target
// coordinate model of the UI path. It composes the rules of native_place.h (HUD shift, panel viewport, menu zoom, the
// aspect compression and the 4:3 frame scissor) for a rectangle the game wrote as a native packet, so the interpreter
// is not asked where the rectangle goes.
//
// Everything here is plain float arithmetic over the target size it is handed. No resolution, frame rate or pixel count
// is assumed or capped: a target of any width and height gives the same layout scaled to it, and nothing reads time.
// The only limit is the aspect factor kMaxAspectScale of native_widescreen.h, which is a shape limit, not a size limit.
// Input rectangles and texel areas are in the cartridge's reference surface (native_w by native_h pixels) and the
// output is in target pixels from the top left.
#ifndef N64C_NATIVE_UI_PLACE_H
#define N64C_NATIVE_UI_PLACE_H

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "native_place.h"

namespace N64c::Native {

// The facts of the draw that are not geometry: what the list has declared when the rectangle is drawn.
struct UiLive {
    unsigned hud_anchor = WideNone; // the view edge the HUD element in force is anchored to
    bool hud_panel = false;         // the HUD element was declared inside a split screen panel
    WidePanel panel{};              // the split screen panel in force
    float menu_zoom = 1.0f;         // the menu zoom of this section
};

// A rectangle and the texture area it shows. Before placement the edges are in reference pixels, after placement in
// target pixels. The texture area is in the units the caller uses and is cut with the rectangle.
struct UiRect {
    float left = 0, top = 0, right = 0, bottom = 0;
    float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
};

// The integer area the scissor rules fill in (the interpreter keeps 16 bit areas, this one does not).
struct UiArea {
    int64_t x = 0, y = 0, width = 0, height = 0;
};

// The horizontal and vertical expansion over 4:3 of a target of any size, as WideScaleX and WideScaleY give.
inline float UiScaleX(float target_w, float target_h)
{
    if (!(target_w > 0.0f) || !(target_h > 0.0f))
        return 1.0f;
    return std::clamp((target_w / target_h) / (4.0f / 3.0f), 1.0f, kMaxAspectScale);
}

inline float UiScaleY(float target_w, float target_h)
{
    if (!(target_w > 0.0f) || !(target_h > 0.0f))
        return 1.0f;
    return std::clamp((4.0f / 3.0f) / (target_w / target_h), 1.0f, kMaxAspectScale);
}

// The context of the placement for a target of target_w by target_h and a reference surface of native_w by native_h.
inline PlaceContext UiContext(float native_w, float native_h, float target_w, float target_h, const UiLive& live)
{
    PlaceContext c;
    c.native_w = (uint32_t)std::lround(native_w);
    c.native_h = (uint32_t)std::lround(native_h);
    c.target_w = target_w;
    c.target_h = target_h;
    c.k = UiScaleX(target_w, target_h);
    c.ky = UiScaleY(target_w, target_h);
    c.panel = WidePanelPlaceOf(live.panel, (float)c.native_w, target_w, c.k);
    c.wide_panel = live.panel;
    c.hud_anchor = live.hud_anchor;
    c.hud_panel = live.hud_panel;
    c.invert_y = true; // the areas here count rows from the top
    return c;
}

// The scissor a native rectangle takes: the cartridge's own scissor is the whole reference surface, placed as the
// interpreter places a rectangle's scissor (frame, HUD shift, panel, zoom).
inline UiArea UiScissor(const PlaceContext& c, const HudPlace& hud, float zoom, unsigned fill_flags = WideNone)
{
    UiArea frame;
    frame.width = (int64_t)std::llround(c.target_w);
    frame.height = (int64_t)std::llround(c.target_h);
    WideScissor(frame, c.target_w, c.k);
    WideScissorY(frame, c.target_h, c.ky);
    NativeScissor native;
    native.ulx = 0;
    native.uly = 0;
    native.lrx = (int32_t)(c.native_w * 4u);
    native.lry = (int32_t)(c.native_h * 4u);
    native.width = c.native_w;
    native.height = c.native_h;
    UiArea area = PlaceScissor(c, frame, native, fill_flags, hud, 0.0f);
    if (zoom != 1.0f)
        MenuZoomScissor(area, zoom, c.target_w, c.target_h);
    return area;
}

// Places `rect` (reference pixels) on the target and cuts it to the scissor, cutting the texture area with it. False
// when nothing of the rectangle is left to draw.
inline bool PlaceUiRect(float native_w, float native_h, float target_w, float target_h, const UiLive& live,
                        UiRect& rect)
{
    PlaceContext c = UiContext(native_w, native_h, target_w, target_h, live);
    const HudPlace hud = PlaceHud(c, true, true, WideNone);
    const UiArea scissor = UiScissor(c, hud, live.menu_zoom);
    c.menu_zoom = live.menu_zoom;
    const float viewport_dx = c.panel.spread ? (float)std::lround(c.panel.shift) : 0.0f;
    const float k = c.k, ky = c.ky;
    const PlacedRect placed = PlaceRectExact(
        (int32_t)std::lround(rect.left * 4.0f), (int32_t)std::lround(rect.top * 4.0f),
        (int32_t)std::lround(rect.right * 4.0f), (int32_t)std::lround(rect.bottom * 4.0f), c, hud.shift, viewport_dx,
        [k](float v) { return v / k; }, [ky](float v) { return v / ky; });
    const float sx0 = (float)scissor.x, sy0 = (float)scissor.y;
    const float sx1 = sx0 + (float)scissor.width, sy1 = sy0 + (float)scissor.height;
    const float x0 = std::max(placed.x0, sx0), x1 = std::min(placed.x1, sx1);
    const float y0 = std::max(placed.y0, sy0), y1 = std::min(placed.y1, sy1);
    if (!(placed.x1 > placed.x0) || !(placed.y1 > placed.y0) || !(x1 > x0) || !(y1 > y0))
        return false;
    const float du = rect.u1 - rect.u0, dv = rect.v1 - rect.v0;
    const float wx = placed.x1 - placed.x0, wy = placed.y1 - placed.y0;
    UiRect out;
    out.left = x0;
    out.right = x1;
    out.top = y0;
    out.bottom = y1;
    out.u0 = rect.u0 + du * (x0 - placed.x0) / wx;
    out.u1 = rect.u0 + du * (x1 - placed.x0) / wx;
    out.v0 = rect.v0 + dv * (y0 - placed.y0) / wy;
    out.v1 = rect.v0 + dv * (y1 - placed.y0) / wy;
    rect = out;
    return true;
}

// Places a fill rectangle (reference pixels, whole numbers) the way the interpreter places a native fill: the edges
// widen toward the target edges (PlaceFill), the HUD shift moves it, the scissor follows. `border` is the view edge a
// border rectangle lies on. False when nothing of the fill is left.
inline bool PlaceUiFill(float native_w, float native_h, float target_w, float target_h, const UiLive& live,
                        unsigned border, UiRect& rect)
{
    PlaceContext c = UiContext(native_w, native_h, target_w, target_h, live);
    c.border = border;
    int32_t ulx = (int32_t)std::lround(rect.left * 4.0f), uly = (int32_t)std::lround(rect.top * 4.0f);
    int32_t lrx = (int32_t)std::lround(rect.right * 4.0f), lry = (int32_t)std::lround(rect.bottom * 4.0f);
    const FillPlace fill = PlaceFill(ulx, uly, lrx, lry, c);
    const HudPlace hud = PlaceHud(c, true, true, fill.flags());
    const UiArea scissor = UiScissor(c, hud, live.menu_zoom, fill.flags());
    c.menu_zoom = live.menu_zoom;
    const float viewport_dx = c.panel.spread ? (float)std::lround(c.panel.shift) : 0.0f;
    const float k = c.k, ky = c.ky;
    const PlacedRect placed = PlaceRectExact(
        ulx, uly, lrx, lry, c, hud.shift, viewport_dx, [k](float v) { return v / k; }, [ky](float v) { return v / ky; });
    const float sx0 = (float)scissor.x, sy0 = (float)scissor.y;
    const float sx1 = sx0 + (float)scissor.width, sy1 = sy0 + (float)scissor.height;
    const float x0 = std::max(placed.x0, sx0), x1 = std::min(placed.x1, sx1);
    const float y0 = std::max(placed.y0, sy0), y1 = std::min(placed.y1, sy1);
    if (!(x1 > x0) || !(y1 > y0))
        return false;
    rect.left = x0;
    rect.right = x1;
    rect.top = y0;
    rect.bottom = y1;
    return true;
}

} // namespace N64c::Native

#endif
