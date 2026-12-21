// SPDX-License-Identifier: GPL-3.0-or-later
// Where a native textured rectangle lands on a target of any shape: the native aspect, widescreen placement and target
// coordinate model of the UI path. It composes the rules of r_place.h (HUD shift, panel viewport, menu zoom, the
// aspect compression and the 4:3 frame scissor) for a rectangle the game wrote as a native packet, so the interpreter
// is not asked where the rectangle goes.
//
// Everything here is plain float arithmetic over the target size it is handed. No resolution, frame rate or pixel count
// is assumed or capped: a target of any width and height gives the same layout scaled to it, and nothing reads time.
// The aspect factor has no cap either: a 64:9 and a 9:32 target place the way a 16:9 one does.
// Input rectangles and texel areas are in the cartridge's reference surface (source_w by source_h pixels) and the
// output is in target pixels from the top left.
#ifndef UI_PLACE_H
#define UI_PLACE_H

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "renderer/r_item_place.h"
#include "renderer/r_place.h"

namespace R {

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
    return std::max((target_w / target_h) / (4.0f / 3.0f), 1.0f);
}

inline float UiScaleY(float target_w, float target_h)
{
    if (!(target_w > 0.0f) || !(target_h > 0.0f))
        return 1.0f;
    return std::max((4.0f / 3.0f) / (target_w / target_h), 1.0f);
}

// The context of the placement for a target of target_w by target_h and a reference surface of source_w by source_h.
inline PlaceContext UiContext(float source_w, float source_h, float target_w, float target_h, const UiLive& live)
{
    PlaceContext c;
    c.source_w = (uint32_t)std::lround(source_w);
    c.source_h = (uint32_t)std::lround(source_h);
    c.target_w = target_w;
    c.target_h = target_h;
    c.k = UiScaleX(target_w, target_h);
    c.ky = UiScaleY(target_w, target_h);
    c.panel = WidePanelPlaceOf(live.panel, (float)c.source_w, target_w, c.k);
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
    GuestScissor native;
    native.ulx = 0;
    native.uly = 0;
    native.lrx = (int32_t)(c.source_w * 4u);
    native.lry = (int32_t)(c.source_h * 4u);
    native.width = c.source_w;
    native.height = c.source_h;
    UiArea area = PlaceScissor(c, frame, native, fill_flags, hud, 0.0f);
    if (zoom != 1.0f)
        MenuZoomScissor(area, zoom, c.target_w, c.target_h);
    return area;
}

// Places `rect` (reference pixels) on the target and cuts it to the scissor, cutting the texture area with it. False
// when nothing of the rectangle is left to draw.
inline bool PlaceUiRect(float source_w, float source_h, float target_w, float target_h, const UiLive& live,
                        UiRect& rect)
{
    if (!(source_w > 0.0f) || !(source_h > 0.0f) || !(target_w > 0.0f) || !(target_h > 0.0f))
        return false;
    PlaceContext c = UiContext(source_w, source_h, target_w, target_h, live);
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
inline bool PlaceUiFill(float source_w, float source_h, float target_w, float target_h, const UiLive& live,
                        unsigned border, UiRect& rect)
{
    if (!(source_w > 0.0f) || !(source_h > 0.0f) || !(target_w > 0.0f) || !(target_h > 0.0f))
        return false;
    PlaceContext c = UiContext(source_w, source_h, target_w, target_h, live);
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

// A rectangle that spans the whole menu surface or screen: its far corner is within one reference pixel of the 284 by 222
// menu surface (the smaller of the two the game lays a page out on) and its near corner within one of the origin.
// The rock of the main menu is drawn 284 wide and 183 tall (rows 18 to 201 of the menu surface), the other backdrops
// the whole surface, so a backdrop is a rectangle across the whole width that is at least 180 rows tall.
inline bool UiCoversScreen(const float rect[4])
{
    return rect[0] <= 1.0f && rect[2] >= 283.0f && rect[3] - rect[1] >= 180.0f && rect[1] <= 20.0f && rect[3] >= 199.0f;
}

// Covers the whole target with a backdrop at the aspect of the picture it shows: the rectangle becomes the target and
// the texture area is cut about its centre to the part that fits the target's shape, so the picture is never stretched.
// A wider target shows less of the picture's height, a taller one less of its width.
inline void UiCoverTarget(float target_w, float target_h, float rect[4], float uv[4])
{
    const float rw = rect[2] - rect[0], rh = rect[3] - rect[1];
    if (uv && rw > 0.0f && rh > 0.0f) {
        const float scale = std::max(target_w / rw, target_h / rh); // target pixels per reference pixel that covers
        const float keep_u = std::min(1.0f, target_w / scale / rw), keep_v = std::min(1.0f, target_h / scale / rh);
        const float cu = (uv[0] + uv[2]) * 0.5f, cv = (uv[1] + uv[3]) * 0.5f;
        const float hu = (uv[2] - uv[0]) * 0.5f * keep_u, hv = (uv[3] - uv[1]) * 0.5f * keep_v;
        uv[0] = cu - hu;
        uv[2] = cu + hu;
        uv[1] = cv - hv;
        uv[3] = cv + hv;
    }
    rect[0] = 0.0f;
    rect[1] = 0.0f;
    rect[2] = target_w;
    rect[3] = target_h;
}

// One piece of the menu's stone backdrop (the rock and the inset that plugs its lower left, which the game draws as
// separate rectangles). Every piece goes through the same aspect cover, so the pieces keep their places in the rock: the
// backdrop's menu rows top to bottom (of the 222 row menu surface, 284 wide) map to the reference's 240 rows and 320
// columns, one uniform scale covers the target about the backdrop's centre, and each piece is cut to the target with its
// texture area. Nothing stretches. False when nothing of the piece is left.
inline bool UiPlaceBackdropPiece(float top_menu, float bottom_menu, float target_w, float target_h, float rect[4],
                                 float uv[4])
{
    if (!(bottom_menu > top_menu)) {
        top_menu = 0.0f;
        bottom_menu = 222.0f;
    }
    const float top = top_menu * (240.0f / 222.0f), bottom = bottom_menu * (240.0f / 222.0f);
    const float scale = std::max(target_w / 320.0f, target_h / (bottom - top));
    const float cx = 160.0f, cy = (top + bottom) * 0.5f;
    const float x0 = target_w * 0.5f + (rect[0] - cx) * scale, x1 = target_w * 0.5f + (rect[2] - cx) * scale;
    const float y0 = target_h * 0.5f + (rect[1] - cy) * scale, y1 = target_h * 0.5f + (rect[3] - cy) * scale;
    const float l = std::max(x0, 0.0f), r = std::min(x1, target_w), t = std::max(y0, 0.0f), b = std::min(y1, target_h);
    if (!(x1 > x0) || !(y1 > y0) || !(r > l) || !(b > t))
        return false;
    if (uv) {
        const float du = uv[2] - uv[0], dv = uv[3] - uv[1];
        const float u0 = uv[0], v0 = uv[1];
        uv[0] = u0 + du * (l - x0) / (x1 - x0);
        uv[2] = u0 + du * (r - x0) / (x1 - x0);
        uv[1] = v0 + dv * (t - y0) / (y1 - y0);
        uv[3] = v0 + dv * (b - y0) / (y1 - y0);
    }
    rect[0] = l;
    rect[1] = t;
    rect[2] = r;
    rect[3] = b;
    return true;
}

// A HUD element anchored to the top or bottom view edge moves out into the margin that a narrow target leaves above and
// below the centred 4:3 band, by the margin's height (the vertical counterpart of the left and right pillar shift), and
// is cut to the target with its texture area. False when nothing is left.
inline bool UiShiftVertical(bool top, float target_h, float ky, UiRect& r)
{
    const float margin = (target_h - target_h / ky) * 0.5f;
    const float dy = top ? -margin : margin;
    const float t0 = r.top + dy, t1 = r.bottom + dy;
    const float y0 = std::max(t0, 0.0f), y1 = std::min(t1, target_h);
    if (!(y1 > y0) || !(t1 > t0))
        return false;
    const float dv = r.v1 - r.v0, h = t1 - t0;
    r.v1 = r.v0 + dv * (y1 - t0) / h;
    r.v0 = r.v0 + dv * (y0 - t0) / h;
    r.top = y0;
    r.bottom = y1;
    return true;
}

// Places an item of the native list on a target (r_item_place.h): the HUD span it was written in anchors it to a view
// edge, a border span to a side, and the picture's aspect widens or centers the rest, as the interpreter places the same
// item. A target of 4:3 with no menu zoom, and a full wide quad, keep the whole reference picture stretched to the
// target. A split screen panel's span and a menu zoom section's factor come from the game's own span tags
// (r_texrect.h), so an item inside them is placed within that panel and at that zoom. The panel's span is in the
// pixels of the colour image the game drew on (480 wide in a match) and the item is in the 320 by 240 reference, so the
// span is carried into the reference by the width of that image before the item is placed in it. A panel or zoom the
// list names no geometry for is placed as the whole view at zoom 1.
inline bool UiItemPlace(const R_ListPlace* place, bool fill, float target_w, float target_h, float rect[4],
                        float uv[4])
{
    if (!(target_w > 0.0f) || !(target_h > 0.0f))
        return false;
    if (fill && (!place || place->surface_width == 0 || place->surface_height == 0))
        return false;
    // The RDP's screen (320 by 240 authoring coordinates) for texrects, or the explicit framebuffer surface for fills.
    const float ref_w = fill ? (float)place->surface_width : 320.0f;
    const float ref_h = fill ? (float)place->surface_height : 240.0f;
    const float k = UiScaleX(target_w, target_h), ky = UiScaleY(target_w, target_h);
    const bool zoomed = place && place->menu_zoom && place->zoom > 0.0f && place->zoom != 1.0f;
    if (place && place->backdrop && !fill)
        return UiPlaceBackdropPiece(place->backdrop_top, place->backdrop_bottom, target_w, target_h, rect, uv);
    // A rectangle that covers the whole screen (the menu's stone wallpaper, a 284 by 222 menu surface or the 320 by 240
    // screen) and belongs to no HUD element, panel or zoom is a backdrop: it is one cover layer that bleeds to every
    // edge of the target at every aspect, the 4:3 one included, instead of sitting in a centred frame with bars.
    if (place && !place->full_wide && !fill && UiCoversScreen(rect) && place->hud_anchor == R_PLACE_NONE &&
        !place->hud_panel && !place->panel_known && !zoomed) {
        UiCoverTarget(target_w, target_h, rect, uv);
        return true;
    }
    if (!place || place->full_wide || (k == 1.0f && ky == 1.0f && !zoomed)) {
        const float sx = target_w / ref_w, sy = target_h / ref_h;
        rect[0] *= sx;
        rect[1] *= sy;
        rect[2] *= sx;
        rect[3] *= sy;
        return true;
    }
    // A HUD element on a narrow target (ky > 1) snaps to the top or the bottom edge by the half of the reference its
    // centre lies in: the game tags a corner element only left or right, so the half names the corner. A top or bottom
    // tag names its edge itself.
    unsigned vertical_anchor = place->hud_anchor == R_PLACE_TOP || place->hud_anchor == R_PLACE_BOTTOM
                                   ? place->hud_anchor
                                   : (unsigned)R_PLACE_NONE;
    if (vertical_anchor == R_PLACE_NONE && ky > 1.0f &&
        (place->hud_anchor == R_PLACE_LEFT || place->hud_anchor == R_PLACE_RIGHT))
        vertical_anchor = (rect[1] + rect[3]) * 0.5f < ref_h * 0.5f ? (unsigned)R_PLACE_TOP : (unsigned)R_PLACE_BOTTOM;
    UiLive live;
    live.hud_anchor = place->hud_anchor == R_PLACE_LEFT    ? (unsigned)WideLeft
                      : place->hud_anchor == R_PLACE_RIGHT ? (unsigned)WideRight
                                                              : (unsigned)WideNone;
    live.hud_panel = place->hud_panel;
    if (place->panel_known) { // the split screen view's own span, which the game's panel tag carried
        if (place->surface_width == 0)
            return false;
        const float into_ref = ref_w / (float)place->surface_width;
        live.panel.left = place->panel_left * into_ref;
        live.panel.right = place->panel_right * into_ref;
        live.panel.active = true;
    }
    if (zoomed)
        live.menu_zoom = place->zoom;
    UiRect r;
    r.left = rect[0];
    r.top = rect[1];
    r.right = rect[2];
    r.bottom = rect[3];
    if (uv) {
        r.u0 = uv[0];
        r.v0 = uv[1];
        r.u1 = uv[2];
        r.v1 = uv[3];
    }
    bool placed;
    if (fill) {
        const unsigned border = place->border == R_PLACE_LEFT     ? (unsigned)WideLeft
                                : place->border == R_PLACE_RIGHT  ? (unsigned)WideRight
                                : place->border == R_PLACE_TOP    ? (unsigned)WideTop
                                : place->border == R_PLACE_BOTTOM ? (unsigned)WideBottom
                                                                     : (unsigned)WideNone;
        placed = PlaceUiFill(ref_w, ref_h, target_w, target_h, live, border, r);
    } else {
        placed = PlaceUiRect(ref_w, ref_h, target_w, target_h, live, r);
    }
    if (!placed)
        return false;
    if (vertical_anchor != R_PLACE_NONE && ky > 1.0f && !UiShiftVertical(vertical_anchor == R_PLACE_TOP, target_h, ky, r))
        return false;
    rect[0] = r.left;
    rect[1] = r.top;
    rect[2] = r.right;
    rect[3] = r.bottom;
    if (uv) {
        uv[0] = r.u0;
        uv[1] = r.v0;
        uv[2] = r.u1;
        uv[3] = r.v1;
    }
    return true;
}

} // namespace R

#endif
