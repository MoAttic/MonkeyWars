// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// The rules that place a 2D draw of the game's 4:3 picture on a target wider or narrower than 4:3: pure integer and
// float arithmetic over the facts of one draw, with no renderer, no GL and no global state. native_place.h composes
// them and native_ui_place.h applies them to the native list, so a native rectangle lands where the guest's own
// rectangle lands.
//
// The picture is compressed by 1/k in x (k = (target width / height) / (4 / 3)) so the cartridge's 4:3 picture lands in
// a centred 4:3 frame and a perspective view shows more world left and right with the cartridge's vertical field of
// view kept (hor+). The rules here, applied to an area already stretched across the target:
// - a viewport takes its place in the 4:3 frame, then widens about its centre by k;
// - a scissor takes its place in the 4:3 frame; a scissor across the whole frame width also reaches the target's edges
//   for the perspective (3D) draws. A split screen panel the game declares (WidePanel) spreads over its own share of
//   the target instead, hor+ inside the panel;
// - a fill across the whole native width (a clear, a fade) reaches both target edges; an edge mask (the left and right
//   rectangles of a view's border, which the game declares) moves to that target edge; any other fill on a side edge
//   is 2D content and stays in the frame;
// - 2D clips to the 4:3 frame. A HUD element the game declares anchored to the left or right view edge moves into that
//   pillar and opens its scissor on that side.
//
// Everything is in N64c::Native, apart from the interpreter's own copy in N64c, so one translation unit may include
// both. The two hold equal rules (shim/tests/test_native_widescreen.cpp).
namespace N64c::Native {
inline constexpr float kMaxAspectScale = 4.0f;

// Horizontal expansion factor relative to 4:3 (Hor+ for targets wider than 4:3, 1 for 4:3 and narrow/portrait).
inline float WideScaleX(uint32_t width, uint32_t height)
{
    if (!width || !height)
        return 1.0f;
    const float k = ((float)width / (float)height) / (4.0f / 3.0f);
    return std::clamp(k, 1.0f, kMaxAspectScale);
}

// Vertical expansion factor relative to 4:3 (Vert+ for targets narrower than 4:3, 1 for 4:3 and wide).
inline float WideScaleY(uint32_t width, uint32_t height)
{
    if (!width || !height)
        return 1.0f;
    const float inv_k = (4.0f / 3.0f) / ((float)width / (float)height);
    return std::clamp(inv_k, 1.0f, kMaxAspectScale);
}

struct WideSpan {
    float x, w; // target pixels, x from the target's left edge
};

// The area's span in the centred 4:3 frame, from its span stretched across the target.
inline WideSpan WideFrameSpan(float x, float w, float target_w, float k)
{
    const float s = std::max(k, 1.0f);
    const float ox = target_w * (1.0f - 1.0f / s) / 2.0f;
    return { ox + x / s, w / s };
}

// A viewport: its frame span widened about its centre by k (the clip-space compression by 1/k then keeps the picture).
inline WideSpan WideViewportSpan(float x, float w, float target_w, float k)
{
    const WideSpan frame = WideFrameSpan(x, w, target_w, k);
    return { frame.x + frame.w / 2.0f - w / 2.0f, w };
}

// The target edges a draw may reach: a fill names the sides it lies on (WideFillSides / WideFillVertical); a perspective
// triangle reaches both, but only through a scissor across the whole frame width (WideWhole).
enum : unsigned {
    WideNone = 0,
    WideLeft = 1,
    WideRight = 2,
    WideBoth = 3,
    WideWhole = 4,
    WideTop = 8,
    WideBottom = 16,
    WideVertical = 24
};

// The native side edges a fill's x span (U10.2, in a native_w pixel wide image) lies on.
inline unsigned WideFillSides(int32_t ulx, int32_t lrx, uint32_t native_w)
{
    return (ulx <= 0 ? WideLeft : WideNone) | (lrx >= ((int32_t)native_w - 1) * 4 ? WideRight : WideNone);
}

// The native vertical edges a fill's y span (U10.2, in a native_h pixel tall image) lies on.
inline unsigned WideFillVertical(int32_t uly, int32_t lry, uint32_t native_h)
{
    return (uly <= 0 ? WideTop : WideNone) | (lry >= ((int32_t)native_h - 1) * 4 ? WideBottom : WideNone);
}

// The cartridge's scissor as gDPSetScissor gave it (U10.2) against the native surface it was set on. The cartridge's
// full scissor is (0, 0, W-1, H-1), one native column and row short of the surface, so whether a draw reaches a
// surface edge is a fact of these integers, the same test a fill uses (WideFillSides, WideFillReachesBottom).
struct NativeScissor {
    int32_t ulx = 0, uly = 0, lrx = 0, lry = 0;
    uint32_t width = 0, height = 0; // the native surface in pixels
    unsigned Sides() const { return WideFillSides(ulx, lrx, width); }
    bool ReachesTop() const { return uly <= 0; }
    bool ReachesBottom() const { return lry >= ((int32_t)height - 1) * 4; }
    bool ReachesVertical() const { return ReachesTop() && ReachesBottom(); }
};

// A frame scissor widened to the target's edge on each side of `sides` the cartridge's own scissor reaches (native);
// WideWhole widens both sides only when it reaches both.
inline WideSpan WideExtendedScissor(WideSpan frame, unsigned sides, float target_w, const NativeScissor& native)
{
    const unsigned reached = native.Sides();
    if (sides & WideWhole)
        sides = reached == WideBoth ? WideBoth : WideNone;
    float left = frame.x, right = frame.x + frame.w;
    if ((sides & WideLeft) && (reached & WideLeft))
        left = 0.0f;
    if ((sides & WideRight) && (reached & WideRight))
        right = target_w;
    return { left, right - left };
}

// The integer areas a renderer keeps (x, y, width, height), rounded to whole target pixels.
template <class Area> void WideStore(Area& area, WideSpan span)
{
    const float left = std::round(span.x), right = std::round(span.x + span.w);
    area.x = (decltype(area.x))left;
    area.width = (decltype(area.width))(right > left ? right - left : 0.0f);
}
template <class Area> void WideStoreY(Area& area, WideSpan span)
{
    const float top = std::round(span.x), bottom = std::round(span.x + span.w);
    area.y = (decltype(area.y))top;
    area.height = (decltype(area.height))(bottom > top ? bottom - top : 0.0f);
}
template <class Area> void WideViewport(Area& area, float target_w, float k)
{
    WideStore(area, WideViewportSpan(area.x, (float)area.width, target_w, k));
}
template <class Area> void WideViewportY(Area& area, float target_h, float ky)
{
    if (ky > 1.0f)
        WideStoreY(area, WideViewportSpan(area.y, (float)area.height, target_h, ky));
}
template <class Area> void WideScissor(Area& area, float target_w, float k)
{
    WideStore(area, WideFrameSpan(area.x, (float)area.width, target_w, k));
}
template <class Area> void WideScissorY(Area& area, float target_h, float ky)
{
    if (ky > 1.0f)
        WideStoreY(area, WideFrameSpan(area.y, (float)area.height, target_h, ky));
}
// The scissor a draw takes: its frame scissor widened toward the target edges `sides` names (WideExtendedScissor).
template <class Area> Area WideDrawScissor(const Area& frame, unsigned sides, float target_w, const NativeScissor& native)
{
    Area area = frame;
    if (sides != WideNone)
        WideStore(area, WideExtendedScissor({ (float)frame.x, (float)frame.width }, sides, target_w, native));
    return area;
}
// Vertical counterpart for narrow/portrait targets (ky > 1): full-frame 3D draws and full-screen fills open to [0, target_h],
// and vertical viewport borders open only the edge(s) they reach.
template <class Area>
Area WideDrawScissorY(const Area& frame, unsigned sides, float target_h, const NativeScissor& native, float ky,
                      bool invert_y = true)
{
    Area area = frame;
    if (ky <= 1.0f)
        return area;
    if ((sides & WideWhole) && native.Sides() == WideBoth && native.ReachesVertical()) {
        WideStoreY(area, { 0.0f, target_h });
        return area;
    }
    const unsigned v_sides = sides & WideVertical;
    if (v_sides == WideNone)
        return area;
    float y0 = (float)area.y, y1 = (float)area.y + (float)area.height;
    if (invert_y) {
        if ((v_sides & WideTop) && native.ReachesTop())
            y0 = 0.0f;
        if ((v_sides & WideBottom) && native.ReachesBottom())
            y1 = target_h;
    } else {
        if ((v_sides & WideTop) && native.ReachesTop())
            y1 = target_h;
        if ((v_sides & WideBottom) && native.ReachesBottom())
            y0 = 0.0f;
    }
    WideStoreY(area, { y0, y1 - y0 });
    return area;
}

// A menu zoom scales the draws of one menu section about the centre of the target. A scissor takes the same zoom,
// so a widget's clip keeps its place on the widget. The result stays inside the target.
template <class Area> void MenuZoomScissor(Area& area, float zoom, float target_w, float target_h)
{
    const auto scaled = [zoom](float edge, float centre) { return centre + (edge - centre) * zoom; };
    const auto bounded = [](float edge, float extent) { return std::fmin(std::fmax(edge, 0.0f), extent); };
    const float cx = target_w * 0.5f, cy = target_h * 0.5f;
    const float left = bounded(std::round(scaled((float)area.x, cx)), target_w);
    const float right = bounded(std::round(scaled((float)area.x + (float)area.width, cx)), target_w);
    const float top = bounded(std::round(scaled((float)area.y, cy)), target_h);
    const float bottom = bounded(std::round(scaled((float)area.y + (float)area.height, cy)), target_h);
    area.x = (decltype(area.x))left;
    area.y = (decltype(area.y))top;
    area.width = (decltype(area.width))(right > left ? right - left : 0.0f);
    area.height = (decltype(area.height))(bottom > top ? bottom - top : 0.0f);
}

// A fill across the whole native width and down to the native bottom edge (U10.2): a clear or a fade of the screen.
inline bool WideFillReachesBottom(int32_t ulx, int32_t uly, int32_t lrx, int32_t lry, uint32_t native_w, uint32_t native_h)
{
    return WideFillSides(ulx, lrx, native_w) == WideBoth && uly <= 0 && lry >= ((int32_t)native_h - 1) * 4;
}

// A fill's x span (U10.2) moved or widened, before the renderer compresses it by 1/k about the native centre c, so it
// reaches the target's edge where it belongs to the screen's edge: a fill across the whole native width widens to both
// target edges plus one native pixel; an edge mask moves out by c (k - 1), keeping its width. An edge mask is a fill the
// game declared as the left or right border of a view (`border`) that lies on that native side edge: its width says
// nothing. Any other fill stays. Returns the sides it reaches, for its scissor (WideDrawScissor): a full-width fill
// reaches both through a whole-frame scissor or neither (WideWhole), never one pillar alone.
//
// On a menu page (menu_page) an edge mask stays where the cartridge drew it: the page is one picture inside the
// frame, so a mask moved out to the pillar would leave the frame's own edge column unpainted.
inline unsigned WideFill(int32_t& ulx, int32_t& lrx, uint32_t native_w, float k, unsigned border = WideNone,
                         bool menu_page = false)
{
    const unsigned sides = WideFillSides(ulx, lrx, native_w);
    if (menu_page && sides != WideBoth)
        return WideNone;
    const float c = 2.0f * (float)native_w; // the native centre, U10.2
    if (sides == WideBoth) {
        ulx = (int32_t)std::floor(c - c * k - 4.0f);
        lrx = (int32_t)std::ceil(c + c * k + 4.0f);
        return WideWhole;
    }
    const unsigned mask = border & sides;
    if (mask == WideNone)
        return WideNone;
    const int32_t shift = (int32_t)std::lround(c * (k - 1.0f));
    ulx += mask == WideLeft ? -shift : shift;
    lrx += mask == WideLeft ? -shift : shift;
    return mask;
}

// Expand a full-screen fill vertically so clears and fades cover [0, target_h], and move top/bottom viewport border
// edge masks to the target edges on narrow/portrait targets (ky > 1) instead of striping the Vert+ 3D scene.
// Returns vertical scissor flags (WideVertical, WideTop, WideBottom, or WideNone).
inline unsigned WideFillY(int32_t& uly, int32_t& lry, uint32_t native_h, float ky, bool full_screen,
                          unsigned border = WideNone, bool menu_page = false)
{
    if (native_h == 0)
        return WideNone;
    const float cy = 2.0f * (float)native_h; // the native vertical centre, U10.2
    const float sy = std::max(ky, 1.0f);
    if (full_screen) {
        uly = (int32_t)std::floor(cy - cy * sy - 4.0f);
        lry = (int32_t)std::ceil(cy + cy * sy + 4.0f);
        return WideVertical;
    }
    if (menu_page || sy <= 1.0f)
        return WideNone;
    const unsigned v_sides = WideFillVertical(uly, lry, native_h);
    if ((border & WideBoth) && v_sides == WideVertical) {
        uly = (int32_t)std::floor(cy - cy * sy - 4.0f);
        lry = (int32_t)std::ceil(cy + cy * sy + 4.0f);
        return WideVertical;
    }
    const unsigned mask = border & v_sides;
    if (mask != WideTop && mask != WideBottom)
        return WideNone;
    const int32_t shift = (int32_t)std::lround(cy * (sy - 1.0f));
    uly += mask == WideTop ? -shift : shift;
    lry += mask == WideTop ? -shift : shift;
    return mask;
}

// The width of each pillar beside the centred 4:3 frame of a target_w wide surface (0 when it is no wider than 4:3).
inline float WidePillar(float target_w, float k)
{
    return k > 1.0f ? WideFrameSpan(0.0f, target_w, target_w, k).x : 0.0f;
}

// How far the draws of a HUD element move: the game declares the view edge it places the element from (WideLeft or
// WideRight), and the element moves out into the pillar beside that edge. An element with no declared anchor
// (WideNone) stays where the cartridge put it, in the 4:3 frame.
inline float WideHudShift(unsigned anchor, float pillar)
{
    return anchor == WideLeft ? -pillar : anchor == WideRight ? pillar : 0.0f;
}

// A draw-local scissor that opens toward the shifted primitive, including scissors inset from the frame edges.
template <class Area> Area WideHudScissor(const Area& frame, float shift, float target_w)
{
    Area area = frame;
    const float left = std::fmax(0.0f, frame.x + std::fmin(shift, 0.0f));
    const float right = std::fmin(target_w, frame.x + (float)frame.width + std::fmax(shift, 0.0f));
    WideStore(area, { left, right - left });
    return area;
}

// A split screen panel: one player's view, which the game declares around the draws it writes for that view. left and
// right are the view's x span in native pixels. On a target wider than 4:3 a panel spreads over its own share of the
// target (its native span times the stretch ratio) instead of its place in the centred 4:3 frame, so the split screen
// fills the target and each panel's 3D is hor+ inside it:
// - every draw of the panel moves by the panel shift, from where the 4:3 frame put it to the panel's own 4:3 inset,
//   which is centred on the panel;
// - the panel's 3D, a fill across the panel's width and a HUD element moved to the panel edge open their scissor out
//   to the panel's edges, never past them;
// - a HUD element the game declares anchored to the view's left or right edge moves out by the panel pillar (the width
//   between the inset and the panel edge) on the corner layout; on the centre layout it stays in the inset;
// - a left or right border of the view moves out to that panel edge by the panel pillar.
// The panel shift is (panel centre - native centre) * ratio * (1 - 1/k) and the panel pillar half the panel's stretched
// width times (1 - 1/k): for the one whole-screen view they are 0 and the screen pillar (WidePillar).
struct WidePanel {
    float left = 0.0f, right = 0.0f;
    bool active = false;
};

struct WidePanelPlace {
    float shift = 0.0f;  // how far every draw of the panel moves
    float pillar = 0.0f; // between the panel's 4:3 inset and each panel edge
    float x0 = 0.0f, x1 = 0.0f; // the panel's span on the target
    float ratio = 1.0f, k = 1.0f, centre = 0.0f; // target pixels per native pixel, the aspect factor, native centre
    bool spread = false; // the target is wider than 4:3 and the panel has a width
};

inline WidePanelPlace WidePanelPlaceOf(const WidePanel& panel, float native_w, float target_w, float k)
{
    WidePanelPlace place;
    if (!panel.active || !(panel.right > panel.left) || !(native_w > 0.0f) || !(k > 1.0f))
        return place;
    place.ratio = target_w / native_w;
    place.k = k;
    place.centre = (panel.left + panel.right) / 2.0f;
    place.shift = (place.centre - native_w / 2.0f) * place.ratio * (1.0f - 1.0f / k);
    place.pillar = (panel.right - panel.left) * place.ratio * (1.0f - 1.0f / k) / 2.0f;
    place.x0 = panel.left * place.ratio;
    place.x1 = panel.right * place.ratio;
    place.spread = true;
    return place;
}

// Where a native x lands inside the panel: the panel's 4:3 inset, centred on the panel's share of the target.
inline float WidePanelInsetX(const WidePanelPlace& place, float native_x)
{
    return place.centre * place.ratio + (native_x - place.centre) * place.ratio / place.k;
}

// How far a draw of the panel moves: the panel shift, plus the panel pillar out toward the side a HUD element is
// anchored to (or a border lies on). `anchor` is WideNone, WideLeft or WideRight.
inline float WidePanelDrawShift(const WidePanelPlace& place, unsigned anchor)
{
    return place.shift + WideHudShift(anchor, place.pillar);
}

// The native side of the panel a fill's x span (U10.2) lies on, within two native pixels.
inline unsigned WidePanelFillSides(int32_t ulx, int32_t lrx, const WidePanel& panel)
{
    constexpr float reach = 2.0f * 4.0f;
    return ((float)ulx <= panel.left * 4.0f + reach ? WideLeft : WideNone) |
           ((float)lrx >= panel.right * 4.0f - reach ? WideRight : WideNone);
}

// A fill drawn inside a panel (x span in U10.2, before the renderer compresses it by 1/k about the native centre). A
// fill in a HUD element moves with its element and stays (WideNone). A view border the game declared on the left or
// right side that lies on that side of the panel moves out to that panel edge (WideLeft or WideRight, by the panel
// pillar). A fill across the panel's whole width (its clear, a tint over the view, a top or bottom border) widens about
// the panel's centre by k plus a native pixel, so it reaches both panel edges (WideWhole). Any other fill stays in the
// inset.
inline unsigned WidePanelFill(int32_t& ulx, int32_t& lrx, const WidePanel& panel, float k, unsigned border, bool hud)
{
    if (!panel.active || hud || !(k > 1.0f))
        return WideNone;
    const unsigned sides = WidePanelFillSides(ulx, lrx, panel);
    if (border == WideLeft || border == WideRight)
        return (sides & border) ? border : WideNone;
    if (sides != WideBoth)
        return WideNone;
    const float centre = (panel.left + panel.right) * 2.0f; // in U10.2
    ulx = (int32_t)std::floor(centre + ((float)ulx - centre) * k) - 4;
    lrx = (int32_t)std::ceil(centre + ((float)lrx - centre) * k) + 4;
    return WideWhole;
}

// The scissor of a draw inside a panel, x only: the cartridge's scissor placed in the panel's inset, opened out to the
// panel edge on each side `open` names where the cartridge's scissor reaches that side of the panel (WideWhole: both
// sides it reaches), and never past the panel's edges, so no panel draws into another or into a pillar.
template <class Area>
Area WidePanelScissor(const Area& frame, const WidePanelPlace& place, const NativeScissor& native,
                      const WidePanel& panel, unsigned open)
{
    Area area = frame;
    if (!place.spread)
        return area;
    float left = WidePanelInsetX(place, (float)native.ulx / 4.0f);
    float right = WidePanelInsetX(place, (float)native.lrx / 4.0f);
    const unsigned reached = WidePanelFillSides(native.ulx, native.lrx, panel);
    if (open & WideWhole)
        open = WideBoth;
    if ((open & WideLeft) && (reached & WideLeft))
        left = place.x0;
    if ((open & WideRight) && (reached & WideRight))
        right = place.x1;
    left = std::fmax(left, place.x0);
    right = std::fmin(right, place.x1);
    WideStore(area, { left, right > left ? right - left : 0.0f });
    return area;
}

// The viewport a draw of the panel is drawn through: the frame viewport moved by the panel shift.
template <class Area> Area WidePanelViewport(const Area& viewport, const WidePanelPlace& place)
{
    Area area = viewport;
    if (place.spread)
        area.x = (decltype(area.x))std::lround((float)viewport.x + place.shift);
    return area;
}
} // namespace N64c::Native
