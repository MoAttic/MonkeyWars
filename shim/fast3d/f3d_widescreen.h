// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "f3d_fit.h"
#include "f3d_markers.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <unordered_set>

// The game's picture on a target wider than 4:3. Fast3D (interpreter.cpp AdjXForAspectRatio) compresses every vertex's
// clip x and every rectangle's x by 1/k, k = (target width / height) / (4 / 3), so the cartridge's 4:3 picture lands in
// a centred 4:3 frame and a perspective view shows more world left and right with the cartridge's vertical field of view
// kept (hor+). Fast3D stretches viewports and scissors across the whole target instead; that only agrees with the
// compression for a viewport and scissor spanning the whole screen: a smaller viewport (a character portrait) lands off
// its panel and its scissor cuts it, and a full-screen scissor lets through the 2D the cartridge places beyond the
// screen edge (the N64 shows only its framebuffer). The rules here, applied to an area Fast3D has already stretched
// (target pixels = native pixels * ratio, the target target_w = native_w * ratio pixels wide):
// - a viewport takes its place in the 4:3 frame, then widens about its centre by k: inside its own rectangle it shows
//   exactly the cartridge's picture, outside it the hor+ extension;
// - a scissor takes its place in the 4:3 frame; a scissor across the whole frame width also reaches the target's edges
//   for the perspective (3D) draws, the intended hor+ extension. A split-screen panel the game declares (WidePanel)
//   spreads over its own share of the target instead, hor+ inside the panel; a panel scissor the game did not
//   declare stays in the frame, never a half-widened view;
// - a fill across the whole native width (a clear, a fade) reaches both target edges; an edge mask (the left and right
//   rectangles of a view's border, which the game declares, drawn over a native side edge after the scene) moves to
//   that target edge instead of striping the widened scene at the frame's edges; any other fill on a side edge (a
//   split-screen panel's clear, a menu's depth clear drawn as colour and covered by its art) is 2D content and stays
//   in the frame;
// - the pillars beside the frame hold only the current frame: a game surface's pillars are cleared to black when the
//   cartridge starts drawing into it again after it was presented (g_wide_surface_begun), so whatever no panel covers
//   (the empty quadrant of a three player split screen, the gutters) shows black, never an older frame's view;
// - 2D (texture rectangles, other fills, orthographic triangles) clips to the 4:3 frame. A HUD element the game
//   declares anchored to the left or right view edge moves into that pillar and opens its scissor on that side.
namespace N64c {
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

// Map clip x from the cartridge's 4:3 projection to the current drawable's aspect (Hor+ when wider than 4:3).
inline float WideClipX(float x, uint32_t width, uint32_t height)
{
    return x / WideScaleX(width, height);
}

// Map clip y from the cartridge's 4:3 projection to the current drawable's aspect (Vert+ when narrower than 4:3).
inline float WideClipY(float y, uint32_t width, uint32_t height)
{
    return y / WideScaleY(width, height);
}

struct WideSpan {
    float x, w; // target pixels, x from the target's left edge
};

struct PresentRect {
    uint32_t x, y, width, height; // GL bottom-left coordinates
};

inline constexpr int kAspectAuto = 0;
inline constexpr int kAspect4x3 = 1;
inline constexpr int kAspect16x9 = 2;
inline constexpr int kAspect16x10 = 3;
inline constexpr int kAspect21x9 = 4;

// The extent a native fill's edges are laid out against: the guest colour image's own size (its original width or
// height), or the fallback when the image reports none.
inline int32_t NativeFillReference(uint32_t original, int32_t fallback)
{
    return original > 0 && original <= 4096u ? (int32_t)original : fallback;
}

// The aspect mode a game surface is shown under. A surface was drawn under one mode (its aspect scale, its pillars, its
// menu frame all follow it) and the VI ring holds several such surfaces, so the mode swapped live reaches each of them
// only when the game next draws into it. Showing a surface under the live mode before then pairs its old picture with
// the new destination: a stretched frame between correct ones on every retrace that lands on a stale surface, the
// flicker of a live Display Aspect Ratio swap. A surface drawn under a mode is shown under that mode (a negative latch
// is a surface no draw has latched yet and follows the live mode).
inline int PresentAspectMode(int latched_mode, int live_mode)
{
    return latched_mode >= kAspectAuto && latched_mode <= kAspect21x9 ? latched_mode : live_mode;
}

// Presents after an aspect swap whose whole window is cleared: every image of the swapchain (triple buffered on the
// Galaxy S21 Ultra, with one more for the picture on screen) shows no sliver of what an earlier shape left outside the
// new one.
inline constexpr int kAspectSwapClearPresents = 4;

inline PresentRect FitAspectRect(uint32_t width, uint32_t height, int aspect_mode)
{
    if (!width || !height || aspect_mode == kAspectAuto)
        return {0, 0, width, height};
    uint32_t num = 0, den = 0;
    switch (aspect_mode) {
    case kAspect4x3:   num = 4;  den = 3;  break;
    case kAspect16x9:  num = 16; den = 9;  break;
    case kAspect16x10: num = 16; den = 10; break;
    case kAspect21x9:  num = 21; den = 9;  break;
    default: return {0, 0, width, height};
    }
    const uint64_t lhs = (uint64_t)width * den;
    const uint64_t rhs = (uint64_t)height * num;
    if (lhs > rhs) {
        const uint32_t fitted_w = std::max<uint32_t>(1, (uint32_t)((rhs + den / 2) / den));
        return {(width - fitted_w) / 2, 0, fitted_w, height};
    }
    if (lhs < rhs) {
        const uint32_t fitted_h = std::max<uint32_t>(1, (uint32_t)((lhs + num / 2) / num));
        return {0, (height - fitted_h) / 2, width, fitted_h};
    }
    return {0, 0, width, height};
}

inline PresentRect FitPresentation(uint32_t width, uint32_t height, bool widescreen, bool fill, bool mobile)
{
    if (fill)
        return {0, 0, width, height};
    const bool wider = (uint64_t)width * 3 > (uint64_t)height * 4;
    if (wider && (mobile || !widescreen)) {
        const uint32_t fitted = height * 4 / 3;
        return {(width - fitted) / 2, 0, fitted, height};
    }
    return {0, 0, width, height};
}

// The Quake 3 style refresh: every frame the whole drawable is cleared before anything is composed into it, whatever
// scissor, viewport or colour mask the last draw left set. The box is the drawable itself, so a letterbox, a pillar
// or an overscan margin the presentation leaves unpainted is always the clear colour (black), never an older frame.
inline PresentRect FullWindowClear(uint32_t width, uint32_t height)
{
    return {0, 0, width, height};
}

inline uint32_t ScaleExtent(uint32_t extent, uint32_t active, uint32_t total)
{
    return (uint32_t)(((uint64_t)extent * active + total / 2) / total);
}

inline void FitViPresentation(PresentRect& dest, uint32_t left, uint32_t right,
                              uint32_t horizontal, uint32_t top, uint32_t bottom)
{
    const uint32_t start = ScaleExtent(dest.width, left, horizontal);
    dest.width = ScaleExtent(dest.width, right, horizontal) - start;
    dest.x += start;
    dest.y += dest.height - bottom;
    dest.height = bottom - top;
}

inline WideSpan PresentSpan(WideSpan span, uint32_t source_x, uint32_t source_width, const PresentRect& dest)
{
    const float scale = (float)dest.width / source_width;
    return {dest.x + (span.x - source_x) * scale, span.w * scale};
}

struct MenuPresentation {
    PresentRect source, destination;
};

// The whole menu raster contains labels outside the VI's active window.
// Keep every row. In 4:3 mode sample only the centered native art so the
// output's existing black clear supplies the bars on either axis.
inline MenuPresentation FrameMenu(uint32_t width, uint32_t height, uint32_t source_width, uint32_t source_height,
                                  WideSpan art, bool full)
{
    if (full)
        return {{0, 0, source_width, source_height}, {0, 0, width, height}};
    const auto x = (uint32_t)std::clamp(std::lround(art.x), 0L, (long)source_width);
    const auto end = (uint32_t)std::clamp(std::lround(art.x + art.w), (long)x, (long)source_width);
    return {{x, 0, end - x, source_height}, FitPresentation(width, height, false, false, true)};
}

// Frame a menu inside a target aspect viewport (FitAspectRect) so pillarboxed/letterboxed aspect ratios
// constrain both menus and 3D gameplay cleanly inside the chosen box.
inline MenuPresentation FrameMenuInRect(const PresentRect& viewport, uint32_t source_width, uint32_t source_height,
                                        WideSpan art, bool full)
{
    if (full)
        return {{0, 0, source_width, source_height}, viewport};
    const auto x = (uint32_t)std::clamp(std::lround(art.x), 0L, (long)source_width);
    const auto end = (uint32_t)std::clamp(std::lround(art.x + art.w), (long)x, (long)source_width);
    PresentRect dest = FitPresentation(viewport.width, viewport.height, false, false, true);
    dest.x += viewport.x;
    dest.y += viewport.y;
    return {{x, 0, end - x, source_height}, dest};
}

// The game draws a one-row black viewport outline into its color buffer.
// If the active VI source includes it, sample inside that outline.
inline void ExcludeViewportOutline(uint32_t height, uint32_t native_height, uint32_t& top, uint32_t& rows)
{
    if (native_height <= 2 || !rows)
        return;
    const uint32_t first = std::max(top, ScaleExtent(height, 1, native_height));
    const uint32_t end = std::min(top + rows, ScaleExtent(height, native_height - 1, native_height));
    if (first < end) {
        top = first;
        rows = end - first;
    }
}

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
// surface edge is a fact of these integers, the same test a fill uses (WideFillSides, WideFillReachesBottom). Fast3D's
// own area is these values scaled and truncated to whole target pixels, which is why nothing here compares that area
// against the frame edge.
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

// The integer areas Fast3D keeps (XYWidthHeight: int16_t x, uint32_t width), rounded to whole target pixels.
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

// A projection matrix (as the interpreter holds it) is orthographic when it leaves w alone: its last column is
// (0, 0, 0, 1). The game draws its 2D under such a projection. This reads the matrix, never the w a vertex came out with.
inline bool ProjectionIsOrthographic(const float (&p)[4][4])
{
    return p[0][3] == 0.0f && p[1][3] == 0.0f && p[2][3] == 0.0f && p[3][3] == 1.0f;
}

// A triangle of the screen layer (2D): all three vertices were loaded under an orthographic projection.
inline bool WideScreenLayer(bool ortho1, bool ortho2, bool ortho3)
{
    return ortho1 && ortho2 && ortho3;
}

// The cartridge's full scissor stops one native row short (gDPSetScissor 0,0,W-1,H-1), and Fast3D keeps that row out of
// the scissor, so a draw reaching the bottom edge leaves the surface's last native row unpainted. A scissor the
// cartridge set down to its bottom edge (NativeScissor::ReachesBottom) is taken down to the target's bottom: area.y
// counts up from the bottom, or down from the top when invert_y (the game framebuffer).
template <class Area>
void WideBottomRow(Area& area, const NativeScissor& native, bool invert_y, float target_h, float ky = 1.0f)
{
    if (!native.ReachesBottom())
        return;
    const WideSpan vframe = WideFrameSpan(0.0f, target_h, target_h, ky);
    const float frame_top = std::round(vframe.x);
    const float frame_bottom = std::round(vframe.x + vframe.w);
    if (invert_y) {
        if ((float)area.y + (float)area.height < frame_bottom)
            area.height = (decltype(area.height))(frame_bottom - (float)area.y);
    } else if ((float)area.y > frame_top) {
        const float delta = (float)area.y - frame_top;
        area.height = (decltype(area.height))((float)area.height + delta);
        area.y = (decltype(area.y))frame_top;
    }
}

// A fill across the whole native width and down to the native bottom edge (U10.2): a clear or a fade of the screen.
inline bool WideFillReachesBottom(int32_t ulx, int32_t uly, int32_t lrx, int32_t lry, uint32_t native_w, uint32_t native_h)
{
    return WideFillSides(ulx, lrx, native_w) == WideBoth && uly <= 0 && lry >= ((int32_t)native_h - 1) * 4;
}

// A fill's x span (U10.2) moved or widened, before Fast3D compresses it by 1/k about the native centre c, so it reaches
// the target's edge where it belongs to the screen's edge: a fill across the whole native width widens to both target
// edges plus one native pixel; an edge mask moves out by c (k - 1), keeping its width. An edge mask is a fill the game
// declared as the left or right border of a view (`border`, n64c_hud.h) that lies on that native side edge: its width
// says nothing. Any other fill stays. Returns the sides it reaches, for its scissor (WideDrawScissor): a full-width
// fill reaches both through a whole-frame scissor or neither (WideWhole), never one pillar alone.
//
// On a menu page (menu_page) an edge mask stays where the cartridge drew it: the page is one picture inside the
// frame, so a mask moved out to the pillar would leave the frame's own edge column unpainted (a stale column, and the
// last slice of the right bar cut off by the moved scissor).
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

// Expand a full-screen 2D texture rectangle (whoosh transitions, full-screen wipes) around the native centre
// by k so Fast3D's 1/k aspect compression maps it edge to edge across the widescreen surface, scaling dsdx by 1/k
// so adjacent tiles stitch cleanly without seams.
inline unsigned WideFullTexRect(int32_t& ulx, int32_t& lrx, int16_t& dsdx, uint32_t native_w, float k)
{
    if (k <= 1.0f || native_w == 0)
        return WideNone;
    const float c = 2.0f * (float)native_w;
    ulx = (int32_t)std::lround(c + ((float)ulx - c) * k);
    lrx = (int32_t)std::lround(c + ((float)lrx - c) * k);
    dsdx = (int16_t)std::lround((float)dsdx / k);
    return WideWhole;
}

// Snap a full-screen 2D screen-layer quad vertex (such as the pause dim backdrop) to the full NDC target edges
// [-1, +1] so it extends edge to edge across both 4:3 and widescreen displays without 4:3 box edges or clip gaps.
inline void WideFullScreenVertex(float& x, float& y)
{
    x = x < 0.0f ? -1.0f : 1.0f;
    y = y < 0.0f ? -1.0f : 1.0f;
}

// The width of each pillar beside the centred 4:3 frame of a target_w wide surface (0 when it is no wider than 4:3).
inline float WidePillar(float target_w, float k)
{
    return k > 1.0f ? WideFrameSpan(0.0f, target_w, target_w, k).x : 0.0f;
}

// The height of each margin above and below the centred 4:3 frame of a narrow/portrait surface (0 when k >= 1).
inline float WideVerticalMargin(float target_h, float k)
{
    return k > 0.0f && k < 1.0f ? WideFrameSpan(0.0f, target_h, target_h, 1.0f / k).x : 0.0f;
}

// How far the draws of a HUD element move: the game declares the view edge it places the element from (n64c_hud.h,
// WideLeft or WideRight), and the element moves out into the pillar beside that edge. An element with no declared
// anchor (WideNone) stays where the cartridge put it, in the 4:3 frame.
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

// A split screen panel: one player's view, which the game declares around the draws it writes for that view (its world,
// overlays, HUD and border, n64c_f3d_panel_begin). left and right are the view's x span in native pixels. On a target
// wider than 4:3 a panel spreads over its own share of the target (its native span times the stretch ratio) instead of
// its place in the centred 4:3 frame, so the split screen fills the target and each panel's 3D is hor+ inside it:
// - every draw of the panel moves by the panel shift, from where the 4:3 frame put it to the panel's own 4:3 inset,
//   which is centred on the panel (the viewport moves; a rectangle, drawn under a whole-surface viewport, moves too);
// - the panel's 3D, a fill across the panel's width (its clear, a tint over the view, a top or bottom border) and a
//   HUD element moved to the panel edge open their scissor out to the panel's edges, never past them;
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

// A fill drawn inside a panel (x span in U10.2, before Fast3D compresses it by 1/k about the native centre). A fill in
// a HUD element moves with its element and stays (WideNone). A view border the game declared on the left or right side
// that lies on that side of the panel moves out to that panel edge (WideLeft or WideRight, by the panel pillar). A fill
// across the panel's whole width (its clear, a tint over the view, a top or bottom border) widens about the panel's
// centre by k plus a native pixel, so it reaches both panel edges (WideWhole). Any other fill stays in the inset.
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

// The viewport a draw of the panel is drawn through: the frame viewport moved by the panel shift. Every draw of the
// panel goes through it (Fast3D's rectangles take a whole-surface viewport of their own), so the 3D, the 2D the game
// draws as triangles and its rectangles all move together.
template <class Area> Area WidePanelViewport(const Area& viewport, const WidePanelPlace& place)
{
    Area area = viewport;
    if (place.spread)
        area.x = (decltype(area.x))std::lround((float)viewport.x + place.shift);
    return area;
}

// The target rectangle the perspective draws of one frame were clipped to when that clip is a panel inside the 4:3
// frame (a menu's 3D preview box), in the surface's own pixels (x from left, y the framebuffer row). A draw whose
// scissor was widened to the target edges belongs to a whole-frame view and is no panel. Empty until a panel draws.
struct PanelArea {
    int32_t x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool Empty() const { return x1 <= x0 || y1 <= y0; }
};

// A perspective draw of a whole-frame view: its scissor was widened toward the target edges, or the cartridge set it
// across both native edges.
template <class Area> bool WholeViewDraw(const Area& frame, const Area& drawn, const NativeScissor& native)
{
    return drawn.x != frame.x || drawn.width != frame.width || drawn.y != frame.y || drawn.height != frame.height ||
           native.Sides() == WideBoth;
}

// Grow `panel` by the area a perspective draw was clipped to when it is a sub-frame panel (not a full-frame view).
// `frame` is the scissor in the 4:3 frame and `drawn` the scissor the draw took (WideDrawScissor): they differ in x or
// width when a wide target widened the draw to the target edges, and a scissor the cartridge set across both native
// edges is a whole-frame view whatever the target's aspect (at 4:3 nothing widens it).
template <class Area>
void NotePanelDraw(PanelArea& panel, const Area& frame, const Area& drawn, const NativeScissor& native)
{
    if (WholeViewDraw(frame, drawn, native) || !frame.width || !frame.height)
        return;
    const int32_t x0 = frame.x, y0 = frame.y, x1 = x0 + (int32_t)frame.width, y1 = y0 + (int32_t)frame.height;
    if (panel.Empty()) {
        panel = {x0, y0, x1, y1};
        return;
    }
    panel = {std::min(panel.x0, x0), std::min(panel.y0, y0), std::max(panel.x1, x1), std::max(panel.y1, y1)};
}

// Affine RGB transform applied to a pre-captured backdrop (such as the Title rock) to match
// every full-screen fill or fade overlay drawn onto the framebuffer after the backdrop was captured:
//   out_rgb = clamp(rock_rgb * mul + add, 0.0, 1.0)
// Starts at identity (mul = 1, add = 0). Each full-screen G_FILLRECT updates it with the exact
// same blend equation the GPU applies to the framebuffer.
struct CoverFade {
    float mul = 1.0f;
    float add_r = 0.0f, add_g = 0.0f, add_b = 0.0f;

    void Reset()
    {
        mul = 1.0f;
        add_r = add_g = add_b = 0.0f;
    }

    void ApplyOpaque(float r, float g, float b)
    {
        mul = 0.0f;
        add_r = std::clamp(r, 0.0f, 1.0f);
        add_g = std::clamp(g, 0.0f, 1.0f);
        add_b = std::clamp(b, 0.0f, 1.0f);
    }

    void ApplyBlend(float r, float g, float b, float a)
    {
        const float alpha = std::clamp(a, 0.0f, 1.0f);
        const float keep = 1.0f - alpha;
        mul *= keep;
        add_r = add_r * keep + std::clamp(r, 0.0f, 1.0f) * alpha;
        add_g = add_g * keep + std::clamp(g, 0.0f, 1.0f) * alpha;
        add_b = add_b * keep + std::clamp(b, 0.0f, 1.0f) * alpha;
    }
};

struct RdpRgba8 {
    uint8_t r = 0, g = 0, b = 0, a = 0;
};

// Update `fade` for a full-screen G_FILLRECT with the current RDP cycle type, combiner mode,
// other_mode_l blender bits, and constant color registers (prim, env, fill). Matches Fast3D's
// interpreter.cpp combiner and blender rules (G_CYC_FILL opaque fill, 1-cycle and 2-cycle
// constant color/alpha fills, G_BL_CLR_MEM / G_BL_1MA alpha blending, and invisible skip).
inline bool ApplyRdpFullFillFade(CoverFade& fade, uint32_t cycle_type, uint64_t combine_mode,
                                 uint32_t other_mode_l, RdpRgba8 prim, RdpRgba8 env, RdpRgba8 fill)
{
    const uint32_t cyc = (cycle_type >> 20) & 3u;
    if (cyc == 3u) { // G_CYC_FILL
        fade.ApplyOpaque(fill.r / 255.0f, fill.g / 255.0f, fill.b / 255.0f);
        return true;
    }
    if (cyc == 2u) { // G_CYC_COPY
        return false;
    }
    if ((other_mode_l & (3u << 24)) == (3u << 24) && (other_mode_l & (3u << 20)) == (1u << 20))
        return false;

    const bool is_2cyc = (cyc == 1u);
    float comb_r = 0.0f, comb_g = 0.0f, comb_b = 0.0f, comb_a = 1.0f;
    const auto eval_rgb = [&](uint32_t mux, bool is_c, float& r, float& g, float& b) -> bool {
        if (mux == 31u) {
            r = g = b = 0.0f;
            return true;
        }
        switch (mux) {
        case 0u:
            r = comb_r;
            g = comb_g;
            b = comb_b;
            return true;
        case 3u:
            r = prim.r / 255.0f;
            g = prim.g / 255.0f;
            b = prim.b / 255.0f;
            return true;
        case 4u:
            r = fill.r / 255.0f;
            g = fill.g / 255.0f;
            b = fill.b / 255.0f;
            return true;
        case 5u:
            r = env.r / 255.0f;
            g = env.g / 255.0f;
            b = env.b / 255.0f;
            return true;
        case 6u:
            if (is_c)
                return false;
            r = g = b = 1.0f;
            return true;
        case 7u:
            if (!is_c)
                return false;
            r = g = b = comb_a;
            return true;
        case 10u:
            r = g = b = prim.a / 255.0f;
            return true;
        case 11u:
            r = g = b = fill.a / 255.0f;
            return true;
        case 12u:
            r = g = b = env.a / 255.0f;
            return true;
        default:
            return false;
        }
    };
    const auto eval_alpha = [&](uint32_t mux, bool is_c, float& a) -> bool {
        switch (mux) {
        case 0u:
            if (is_c)
                return false;
            a = comb_a;
            return true;
        case 3u:
            a = prim.a / 255.0f;
            return true;
        case 4u:
            a = fill.a / 255.0f;
            return true;
        case 5u:
            a = env.a / 255.0f;
            return true;
        case 6u:
            if (is_c)
                return false;
            a = 1.0f;
            return true;
        case 7u:
            a = 0.0f;
            return true;
        default:
            return false;
        }
    };

    for (uint32_t i = 0; i < (is_2cyc ? 2u : 1u); ++i) {
        uint32_t rgbA = (uint32_t)((combine_mode >> (i * 28)) & 0xfu);
        uint32_t rgbB = (uint32_t)((combine_mode >> (i * 28 + 4)) & 0xfu);
        uint32_t rgbC = (uint32_t)((combine_mode >> (i * 28 + 8)) & 0x1fu);
        uint32_t rgbD = (uint32_t)((combine_mode >> (i * 28 + 13)) & 7u);
        uint32_t alphaA = (uint32_t)((combine_mode >> (i * 28 + 16)) & 7u);
        uint32_t alphaB = (uint32_t)((combine_mode >> (i * 28 + 19)) & 7u);
        uint32_t alphaC = (uint32_t)((combine_mode >> (i * 28 + 22)) & 7u);
        uint32_t alphaD = (uint32_t)((combine_mode >> (i * 28 + 25)) & 7u);
        if (rgbA >= 8u)
            rgbA = 31u;
        if (rgbB >= 8u)
            rgbB = 31u;
        if (rgbC >= 16u)
            rgbC = 31u;
        if (rgbD == 7u)
            rgbD = 31u;
        if (rgbA == rgbB || rgbC == 31u)
            rgbA = rgbB = rgbC = 31u;
        if (alphaA == alphaB || alphaC == 7u)
            alphaA = alphaB = alphaC = 7u;

        float ar, ag, ab, br, bg, bb, cr, cg, cb, dr, dg, db;
        float aa, ba, ca, da;
        if (!eval_rgb(rgbA, false, ar, ag, ab) || !eval_rgb(rgbB, false, br, bg, bb) ||
            !eval_rgb(rgbC, true, cr, cg, cb) || !eval_rgb(rgbD, false, dr, dg, db) ||
            !eval_alpha(alphaA, false, aa) || !eval_alpha(alphaB, false, ba) ||
            !eval_alpha(alphaC, true, ca) || !eval_alpha(alphaD, false, da))
            return false;
        comb_r = (ar - br) * cr + dr;
        comb_g = (ag - bg) * cg + dg;
        comb_b = (ab - bb) * cb + db;
        comb_a = (aa - ba) * ca + da;
    }

    const bool use_alpha =
        ((other_mode_l & (3u << 20)) == (1u << 20) && (other_mode_l & (3u << 16)) == 0u) ||
        ((other_mode_l & (3u << 22)) == (1u << 22) && (other_mode_l & (3u << 18)) == 0u);
    if (use_alpha)
        fade.ApplyBlend(comb_r, comb_g, comb_b, comb_a);
    else
        fade.ApplyOpaque(comb_r, comb_g, comb_b);
    return true;
}

// The host-only display-list markers and their payloads are declared once in f3d_markers.h.
extern thread_local unsigned g_wide_hud_anchor; // WideNone, or the WideLeft or WideRight edge the draws are placed from
extern thread_local unsigned g_wide_border;     // WideNone, or the side of the view border the fills draw
extern thread_local void (*g_world_boundary)(bool begin);
inline thread_local void (*g_menu_boundary)(bool begin) = nullptr; // the menu cover's rock and frame sides
extern thread_local bool g_wide_full_rect;
// The renderer's handler for a native fill marker (n64c_dl_tags.h): takes the marker's payload, draws a fill at the
// marker's place in the list once both halves have come.
inline thread_local void (*g_native_fill)(uint64_t payload) = nullptr;
// The time the interpreter spends in each opcode of the commands it runs, in nanoseconds, and how many it ran. Only
// kept while g_opcode_timing is set (N64C_OPCODE_TIMING), as the clock read costs about as much as a small command.
// A slot is an opcode, or 256 plus the kind of a host marker (f3d_markers.h MarkerKind), whose commands all share
// opcode 0xFD. The flushes are the draws the interpreter submitted while the slot's command ran, and their triangles.
constexpr unsigned kOpcodeSlots = 512;
inline bool g_opcode_timing = false;
inline unsigned g_opcode_slot = 0;
inline uint64_t g_opcode_ns[kOpcodeSlots] = {};
inline uint64_t g_opcode_calls[kOpcodeSlots] = {};
inline uint64_t g_opcode_flushes[kOpcodeSlots] = {};
inline uint64_t g_opcode_flush_tris[kOpcodeSlots] = {};
// Why a draw was submitted: the state a command changed that the batch under way cannot carry. Zero is anything else
// (a depth clear, a pass boundary). g_flush_cause_count counts the draws of texture rectangles, the commands whose draws
// are the most frequent. g_flush_cause_all counts every draw, whatever command made it.
enum FlushCause : unsigned {
    FlushOther, FlushTextureImport, FlushSampler, FlushShader, FlushAlpha, FlushDepth, FlushDecal, FlushViewport,
    FlushScissor, FlushDynamicLight, FlushDraw2D, FlushMarker, FlushFramebufferTexture, FlushFill, FlushBufferFull,
    FlushCombiner, FlushFrameEnd, FlushCauses
};
inline unsigned g_flush_cause = FlushOther;
inline uint64_t g_flush_cause_count[FlushCauses] = {};
inline uint64_t g_flush_cause_all[FlushCauses] = {};
// The texture switches that cut a batch of slot 0 (only kept while g_opcode_timing is set): the switches, those to a
// picture whose bytes equal the one left (another name for the same content), those to a name already drawn in this
// task, and the names a task drew, added up over tasks. RunScope ends a task.
// Slots 4 and 5: the tasks that drew a menu cover, and the draws those tasks submitted before the cover's marker
// (the rock the cover then covers whole). g_task_draws counts a task's draws so far.
// A rock whose cover the last picture copied holds its draws back (kRockSkipBegin) until the cover's begin marker. Redo
// is set until the cover confirms its kept copy matches. Resume is the first command of the rock, Depth the call depth
// there, Record the textures drawn so far, kept to be put back when the rock plays again.
inline bool g_rock_suppress = false;
inline bool g_rock_redo = false;
inline void* g_rock_resume = nullptr;
inline size_t g_rock_depth = 0;
inline uint64_t g_rock_record = 0;
inline uint64_t g_rock_skips = 0, g_rock_redos = 0;
inline uint64_t g_texture_switch[6] = {};
inline uint64_t g_task_draws = 0;
inline std::unordered_set<uint32_t> g_texture_seen;
inline bool g_texture_prev_hashed = false;
inline uint64_t g_texture_prev_lo = 0, g_texture_prev_hi = 0;
inline void CountTextureSwitch(uint32_t name, bool hashed, uint64_t lo, uint64_t hi)
{
    ++g_texture_switch[0];
    if (hashed && g_texture_prev_hashed && lo == g_texture_prev_lo && hi == g_texture_prev_hi)
        ++g_texture_switch[1];
    if (!g_texture_seen.insert(name).second)
        ++g_texture_switch[2];
    else
        ++g_texture_switch[3];
    g_texture_prev_hashed = hashed;
    g_texture_prev_lo = lo;
    g_texture_prev_hi = hi;
}
// A panel span (n64c_f3d_panel_begin): the begin marker names the panel's slot in the run's panel table (g_wide_panels,
// filled from the task's panel spans before the run), the end marker closes it. A HUD span declared inside a split
// screen panel names its edge with the panel HUD markers: it moves by the panel's pillar, and only while a panel is
// open.
struct WidePanelTable {
    WidePanel panel[kPanelSlots];
    unsigned count = 0;
};
extern thread_local WidePanelTable g_wide_panels; // the panels of the task being drawn
extern thread_local WidePanel g_wide_panel;       // the panel open while its draws run (none outside a split screen)
extern thread_local bool g_wide_hud_panel;        // the HUD span in force was declared inside a split screen panel
// The menu zoom markers bracket one menu section. The DrawContext carries the zoom the task asks for, g_menu_zoom is the
// zoom in force between the markers (1 outside them and when none is asked).
extern thread_local float g_menu_zoom;

// Called by the patched Fast3D when it binds a game surface (G_SETFB), with the surface's pixel size and k; the shim
// clears the surface's pillars there when the surface was presented since the cartridge last drew into it, or is new
// or resized (undefined pixels). Defined in
// the patched interpreter (null until the shim sets it).
extern void (*g_wide_surface_begun)(int fb, uint32_t width, uint32_t height, float k);
} // namespace N64c
