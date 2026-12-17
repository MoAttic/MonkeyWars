// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "ui/n64c_pak_part.h"
#include "ui/n64c_screens.h"
#include "f3d_widescreen.h"

namespace N64c {
// The Controller Pak part markers fill the payload range f3d_markers.h reserves for them and stay below the panels.
static_assert(kPakPartFirst == N64C_PAK_PART_MARKER, "the Pak part markers start where f3d_markers.h reserves them");
static_assert(N64C_PAK_PART_MARKER + N64C_PAK_PART_BIASED_FLAG + N64C_PAK_COUNT <= kPanelBeginBase,
              "every Pak part marker sits below the panel begin markers");
// The Controller Pak pages (the screens that declare N64C_NEEDS_PAK_QUARTERS) drawn for a window wider than 4:3, full
// screen.
//
// The cartridge draws the page in the 284x222 frame: the rock strips, a gradient panel in two halves that darkens the
// rock into the wood, scanline strips over the wood, a grey bar with the centre well in the middle, and the four
// quarters' words and rings. On a wider window the wood (panel and scanlines) and the bar run out to every screen edge
// and every quarter's words move to the middle of their wider quarter, both ways (the measures are n64c_pak_part.h's).
// Each draw is placed by the part of the page the game tagged it with (n64c_pak_part.h): the placement never reads a
// draw's size, place or colour to learn what it is.
// The task is a Controller Pak page when its DrawContext says so (f3d_draw_context.h). g_pak_draw is set around each draw
// the page moved, inside the interpreter only.
extern thread_local bool g_pak_draw;
// The part the draws between the game's tag markers belong to (N64C_PAK_NONE outside them), and whether their x
// coordinates carry +N64C_PAK_SLIDE_BIAS for negative off-frame left-quarter slides.
extern thread_local N64cPakPart g_pak_part;
extern thread_local bool g_pak_biased;

// A Controller Pak page is a screen the registry declares with N64C_NEEDS_PAK_QUARTERS (ui/n64c_screens.h).
inline bool IsControllerPakOwner(int owner)
{
    const N64cScreen* screen = n64c_screen_find(owner);
    return screen && (screen->needs & N64C_NEEDS_PAK_QUARTERS);
}

// Only the enhanced edition on a wide window, on a menu page whose rock the cover is zoomed behind.
// A Controller Pak dialog drawn on black with no rock (such as the boot "ACCESSING CONTROLLER PAK" screen)
// has no four-quarter layout and must not be split into quarters.
inline bool PakWideActive(bool enhanced, bool widescreen, bool menu_page, bool rock_drawn, int owner)
{
    return enhanced && widescreen && menu_page && rock_drawn && IsControllerPakOwner(owner);
}

inline constexpr float kPakWidth = N64C_PAK_FRAME_W, kPakHeight = N64C_PAK_FRAME_H;
inline constexpr float kPakRowPx = N64C_PAK_ROW_PX;
// The wood runs this many surface rows past the frame's bottom so no row of rock shows under it.
inline constexpr float kPakBottomBleed = 2.0f;
inline constexpr float kPakWoodBottom = kPakHeight + kPakBottomBleed;
inline constexpr float kPakDrop = N64C_PAK_DROP;
inline constexpr float kPakMessageUp = N64C_PAK_MESSAGE_UP, kPakRingUp = N64C_PAK_RING_UP, kPakLowerDown = N64C_PAK_LOWER_DOWN;

// How far the wood grows past each side of the 4:3 frame, in surface pixels, on a window k times wider than 4:3.
inline float PakExtend(float k) { return n64c_pak_extend(k); }

struct PakBox {
    float x0, y0, x1, y1;
    float Width() const { return x1 - x0; }
    float Height() const { return y1 - y0; }
};

// A piece of a draw that is cut across: the part of the source (x from src0 to src1) drawn from dst0 to dst1.
struct PakPiece {
    float dst0, dst1, src0, src1;
};

// Where one draw goes: its box, and how many copies of it (each one box height further) fill the rows beyond it. A
// bar half comes in three pieces instead (its dark outer end, a plain run that grows, its inner end by the well).
struct PakPlace {
    PakBox box;
    int copies_up = 0, copies_down = 0;
    int pieces = 0;
    PakPiece piece[3]{};
    bool Moved(const PakBox& before) const
    {
        return pieces || copies_up || copies_down || box.x0 != before.x0 || box.x1 != before.x1 ||
               box.y0 != before.y0 || box.y1 != before.y1;
    }
};

// The bar's dark outer end and its plain run, in surface pixels from the half's outer edge (measured on the side art).
inline constexpr float kPakBarEnd = 50.0f, kPakBarRun = 24.0f;

// The gradient panel as owner 19 draws it in the frame (read from a real frame): its halves start on row 18 under the top
// rock strip and end on row 201 over the bottom one, and their sides lie within kPakPanelSideSlack of the frame's sides (a
// half ends a hair short of the right edge, at 281.9). A panel point within kPakPanelRowSlack of its top or bottom row, or
// within the side slack of a side, is on that edge of the panel; every other point is the seam between the halves.
inline constexpr float kPakPanelTop = 18.0f, kPakPanelBottom = 201.0f;
inline constexpr float kPakPanelSideSlack = 4.0f, kPakPanelRowSlack = 1.0f;

// One point of a panel triangle (the gradient halves): its sides and rows at the panel's edges go to the screen's.
inline void PakPanelPoint(float& x, float& y, float extend)
{
    if (x <= kPakPanelSideSlack) x = -extend;
    else if (x >= kPakWidth - kPakPanelSideSlack) x = kPakWidth + extend;
    if (y <= kPakPanelTop + kPakPanelRowSlack) y = 0.0f;
    else if (y >= kPakPanelBottom - kPakPanelRowSlack) y = kPakWoodBottom;
}

// One point of a triangle of a part, in surface pixels. A panel point goes to the screen's edges (PakPanelPoint). A
// point of the centre well or of a quarter moves by n64c_pak_part_shift, the move PakPlaceRect gives a rectangle of the
// same part, so a quarter's flat colour boxes (drawn as triangles) stay on its words (drawn as texture rectangles).
// Returns whether the part is placed: a point of any other part stays as drawn.
inline bool PakPlacePoint(float& x, float& y, N64cPakPart part, float extend)
{
    if (extend <= 0.0f) return false;
    if (part == N64C_PAK_PANEL) {
        PakPanelPoint(x, y, extend);
        return true;
    }
    float dx, dy;
    if (!n64c_pak_part_shift(part, extend, &dx, &dy)) return false;
    x += dx;
    y += dy;
    return true;
}

// One rectangle of a part: the strips grow to the screen's edges (the first and last also fill the rows beyond the
// frame), a bar half comes in up to three pieces (shrinking cleanly during the 4-frame open/close slide), and the
// centre well and quarters move by n64c_pak_part_shift.
inline PakPlace PakPlaceRect(PakBox b, N64cPakPart part, float extend)
{
    PakPlace out{b};
    if (extend <= 0.0f) return out;
    const float h = b.Height();
    switch (part) {
    case N64C_PAK_SCAN_FULL:
    case N64C_PAK_SCAN_TOP:
    case N64C_PAK_SCAN_BOTTOM:
        out.box.x0 = -extend;
        out.box.x1 = kPakWidth + extend;
        if (h > 0.0f && part == N64C_PAK_SCAN_TOP && b.y0 > 0.0f) out.copies_up = (int)std::ceil(b.y0 / h);
        if (h > 0.0f && part == N64C_PAK_SCAN_BOTTOM && kPakWoodBottom > b.y1)
            out.copies_down = (int)std::ceil((kPakWoodBottom - b.y1) / h);
        return out;
    case N64C_PAK_SCAN_LEFT:
        out.box.x0 = -extend;
        return out;
    case N64C_PAK_SCAN_RIGHT:
        out.box.x1 = kPakWidth + extend;
        return out;
    case N64C_PAK_BAR_LEFT: {
        out.box.y0 += kPakDrop;
        out.box.y1 += kPakDrop;
        if (b.Width() <= 0.0f) return out;
        const float end = b.x0 + kPakBarEnd + 1.0f, run = end + kPakBarRun;
        if (b.x1 <= end) {
            out.box.x0 -= extend;
            out.box.x1 -= extend;
            return out;
        }
        out.piece[0] = {b.x0 - extend, end - extend, b.x0, end};
        if (b.x1 <= run) {
            out.pieces = 2;
            out.piece[1] = {end - extend, b.x1, end, b.x1};
            return out;
        }
        out.pieces = 3;
        out.piece[1] = {end - extend, run, end, run};
        out.piece[2] = {run, b.x1, run, b.x1};
        return out;
    }
    case N64C_PAK_BAR_RIGHT: {
        out.box.y0 += kPakDrop;
        out.box.y1 += kPakDrop;
        if (b.Width() <= 0.0f) return out;
        const float end = b.x1 - kPakBarEnd, run = end - kPakBarRun;
        if (b.x0 >= end) {
            out.box.x0 += extend;
            out.box.x1 += extend;
            return out;
        }
        out.piece[0] = {end + extend, b.x1 + extend, end, b.x1};
        if (b.x0 >= run) {
            out.pieces = 2;
            out.piece[1] = {b.x0, end + extend, b.x0, end};
            return out;
        }
        out.pieces = 3;
        out.piece[1] = {run, end + extend, run, end};
        out.piece[2] = {b.x0, run, b.x0, run};
        return out;
    }
    default: {
        float dx, dy;
        if (n64c_pak_part_shift(part, extend, &dx, &dy)) out.box = {b.x0 + dx, b.y0 + dy, b.x1 + dx, b.y1 + dy};
        return out; // the rock, its inset and what is no part stay as drawn
    }
    }
}

// Adjust a Controller Pak draw's scissor for widescreen placement: shifted parts (quarters, centre well, well sides,
// well scanlines) translate sub-frame horizontal and vertical clips by the part's shift, open the outer screen edge of
// left quarters (QUARTER_0, QUARTER_2) to 0 when the native scissor reaches the frame's left edge and the outer screen
// edge of right quarters (QUARTER_1, QUARTER_3) to target_w when it reaches the frame's right edge, and open full-axis
// clips to the target edges; stretched parts (panel, scanlines, bar halves) open the edges they reach, with bar halves
// also shifting sub-frame vertical clips down by kPakDrop.
template <class Area>
inline void PakScissor(Area& area, N64cPakPart part, float extend, float k, float target_w, float target_h,
                       const NativeScissor& native, bool invert_y)
{
    if (extend <= 0.0f || part == N64C_PAK_NONE || k <= 0.0f || target_w <= 0.0f || target_h <= 0.0f) return;
    const auto bounded = [](float edge, float limit) { return std::fmin(std::fmax(edge, 0.0f), limit); };
    const auto shift_y = [&](float dy) {
        if (!native.height) return;
        const float py = (invert_y ? dy : -dy) * (target_h / (float)native.height);
        const float top = bounded(std::round((float)area.y + py), target_h);
        const float bottom = bounded(std::round((float)area.y + (float)area.height + py), target_h);
        area.y = (decltype(area.y))top;
        area.height = (decltype(area.height))(bottom > top ? bottom - top : 0.0f);
    };
    const unsigned sides = native.Sides();
    const bool full_x = sides == WideBoth;
    const bool full_y = native.uly <= 0 && native.ReachesBottom();
    float dx = 0.0f, dy = 0.0f;
    if (n64c_pak_part_shift(part, extend, &dx, &dy)) {
        if (full_x) {
            area.x = 0;
            area.width = (decltype(area.width))std::lround(target_w);
        } else if (native.width) {
            const float px = dx * (target_w / k) / (float)native.width;
            const bool open_left = n64c_pak_part_is_left_quarter(part) && (sides & WideLeft) != 0;
            const bool open_right = n64c_pak_part_is_right_quarter(part) && (sides & WideRight) != 0;
            const float left = open_left ? 0.0f : bounded(std::round((float)area.x + px), target_w);
            const float right = open_right ? target_w : bounded(std::round((float)area.x + (float)area.width + px), target_w);
            area.x = (decltype(area.x))left;
            area.width = (decltype(area.width))(right > left ? right - left : 0.0f);
        }
        if (full_y) {
            area.y = 0;
            area.height = (decltype(area.height))std::lround(target_h);
        } else {
            shift_y(dy);
        }
        return;
    }
    switch (part) {
    case N64C_PAK_PANEL:
    case N64C_PAK_SCAN_TOP:
    case N64C_PAK_SCAN_BOTTOM:
        area.x = 0;
        area.width = (decltype(area.width))std::lround(target_w);
        area.y = 0;
        area.height = (decltype(area.height))std::lround(target_h);
        break;
    case N64C_PAK_SCAN_FULL:
        area.x = 0;
        area.width = (decltype(area.width))std::lround(target_w);
        break;
    case N64C_PAK_SCAN_LEFT:
    case N64C_PAK_BAR_LEFT: {
        const float right = full_x ? target_w : bounded((float)area.x + (float)area.width, target_w);
        area.x = 0;
        area.width = (decltype(area.width))std::lround(right);
        if (part == N64C_PAK_BAR_LEFT) {
            if (full_y) {
                area.y = 0;
                area.height = (decltype(area.height))std::lround(target_h);
            } else {
                shift_y(kPakDrop);
            }
        }
        break;
    }
    case N64C_PAK_SCAN_RIGHT:
    case N64C_PAK_BAR_RIGHT: {
        const float left = full_x ? 0.0f : bounded((float)area.x, target_w);
        area.x = (decltype(area.x))std::lround(left);
        area.width = (decltype(area.width))std::lround(target_w > left ? target_w - left : 0.0f);
        if (part == N64C_PAK_BAR_RIGHT) {
            if (full_y) {
                area.y = 0;
                area.height = (decltype(area.height))std::lround(target_h);
            } else {
                shift_y(kPakDrop);
            }
        }
        break;
    }
    default:
        break;
    }
}
} // namespace N64c
