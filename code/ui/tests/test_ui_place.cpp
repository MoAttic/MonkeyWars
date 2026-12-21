// SPDX-License-Identifier: GPL-3.0-or-later
// The native UI placement (ui/ui_place.h) on 4:3, 16:9, 20:9 and 21:9 targets and at sizes from a postage
// stamp to 100 thousand pixels wide: the same layout scaled, with no size cap anywhere.
#include "ui/ui_place.h"
#include "ui/hud.h"

#include <cmath>
#include <initializer_list>
#include <cstdio>

namespace {
int failures = 0;
void check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAIL %s\n", what);
        failures++;
    }
}
// Edges land on whole target pixels at most (scissor rounding), so a pixel and a part in 100000 of the target.
bool near(float a, float b, float target) { return std::fabs(a - b) <= 1.01f + target * 1e-5f; }

struct Shape {
    const char* name;
    float aspect; // width over height
};
constexpr Shape kShapes[] = {{"4:3", 4.0f / 3.0f}, {"16:9", 16.0f / 9.0f}, {"20:9", 20.0f / 9.0f}, {"21:9", 21.0f / 9.0f}};
constexpr float kHeights[] = {240.0f, 1080.0f, 4320.0f, 76800.0f}; // up to 100 thousand wide at 4:3

R::UiRect rect(float l, float t, float r, float b) { return {l, t, r, b, 0.0f, 0.0f, 1.0f, 1.0f}; }

void test_shape(const Shape& s, float h)
{
    const float w = std::round(h * s.aspect);
    char what[160];
    const float k = R::UiScaleX(w, h);
    const float frame = w / k, pillar = (w - frame) * 0.5f;
    const R::UiLive plain;

    // The whole screen lands in the centred 4:3 frame.
    R::UiRect full = rect(0, 0, 320, 240);
    std::snprintf(what, sizeof what, "%s %.0fx%.0f whole screen places", s.name, w, h);
    check(R::PlaceUiRect(320, 240, w, h, plain, full), what);
    std::snprintf(what, sizeof what, "%s %.0f whole screen left edge is the pillar", s.name, h);
    check(near(full.left, pillar, w) && near(full.right, w - pillar, w), what);
    std::snprintf(what, sizeof what, "%s %.0f whole screen fills the height", s.name, h);
    check(near(full.top, 0, h) && near(full.bottom, h, h), what);
    std::snprintf(what, sizeof what, "%s %.0f whole screen keeps the whole texture area", s.name, h);
    // The scissor rounds to whole target pixels, so the texture area may lose up to a pixel of the frame at each end.
    const float cut = 1.01f / frame + 1e-4f;
    check(std::fabs(full.u0) < cut && std::fabs(full.u1 - 1.0f) < cut && std::fabs(full.v1 - 1.0f) < cut, what);

    // A rectangle in the middle keeps its place by proportion inside the frame.
    R::UiRect mid = rect(80, 60, 240, 180);
    check(R::PlaceUiRect(320, 240, w, h, plain, mid), "middle rectangle places");
    std::snprintf(what, sizeof what, "%s %.0f middle rectangle proportion", s.name, h);
    check(near(mid.left, pillar + frame * 0.25f, w) && near(mid.right, pillar + frame * 0.75f, w) &&
              near(mid.top, h * 0.25f, h) && near(mid.bottom, h * 0.75f, h),
          what);

    // A rectangle past the native edge is cut to the frame and the texture area is cut with it.
    R::UiRect over = rect(-32, 0, 32, 240);
    over.u0 = 0.0f;
    over.u1 = 1.0f;
    check(R::PlaceUiRect(320, 240, w, h, plain, over), "overhanging rectangle places");
    std::snprintf(what, sizeof what, "%s %.0f overhang is cut to the frame", s.name, h);
    check(near(over.left, pillar, w) && over.u0 > 0.49f && over.u0 < 0.51f && over.u1 > 0.99f, what);

    // A rectangle wholly outside the frame has nothing left to draw.
    R::UiRect off = rect(-80, 0, -20, 240);
    std::snprintf(what, sizeof what, "%s %.0f outside rectangle is culled", s.name, h);
    check(!R::PlaceUiRect(320, 240, w, h, plain, off), what);

    // A HUD element anchored to a view edge moves into its pillar and is not cut at the frame.
    if (pillar > 1.0f) {
        R::UiLive left = plain;
        left.hud_anchor = R::WideLeft;
        R::UiRect hud = rect(0, 200, 40, 240);
        check(R::PlaceUiRect(320, 240, w, h, left, hud), "left HUD places");
        std::snprintf(what, sizeof what, "%s %.0f left HUD reaches the target edge", s.name, h);
        check(near(hud.left, 0.0f, w) && near(hud.right, frame * 40.0f / 320.0f, w), what);

        R::UiLive right = plain;
        right.hud_anchor = R::WideRight;
        R::UiRect hud2 = rect(280, 200, 320, 240);
        check(R::PlaceUiRect(320, 240, w, h, right, hud2), "right HUD places");
        std::snprintf(what, sizeof what, "%s %.0f right HUD reaches the target edge", s.name, h);
        check(near(hud2.right, w, w) && near(hud2.left, w - frame * 40.0f / 320.0f, w), what);
    }

    // The menu zoom scales about the centre of the target.
    R::UiLive zoom = plain;
    zoom.menu_zoom = 0.5f;
    R::UiRect zoomed = rect(0, 0, 320, 240);
    check(R::PlaceUiRect(320, 240, w, h, zoom, zoomed), "zoomed rectangle places");
    std::snprintf(what, sizeof what, "%s %.0f zoom halves about the centre", s.name, h);
    check(near(zoomed.left, w * 0.5f - frame * 0.25f, w) && near(zoomed.right, w * 0.5f + frame * 0.25f, w) &&
              near(zoomed.top, h * 0.25f, h) && near(zoomed.bottom, h * 0.75f, h),
          what);
}

void test_scale_independence()
{
    // The layout in fractions of the target is the same at every size of one shape.
    const R::UiLive plain;
    float first_left = 0.0f, first_top = 0.0f;
    bool have = false;
    for (float h : kHeights) {
        const float w = std::round(h * 21.0f / 9.0f);
        R::UiRect r = rect(40, 30, 200, 150);
        check(R::PlaceUiRect(320, 240, w, h, plain, r), "scaled rectangle places");
        if (!have) {
            first_left = r.left / w;
            first_top = r.top / h;
            have = true;
        } else {
            check(std::fabs(r.left / w - first_left) < 2e-3f && std::fabs(r.top / h - first_top) < 2e-3f,
                  "layout fractions do not change with the target size");
        }
    }
}

void test_degenerate()
{
    const R::UiLive plain;
    R::UiRect r = rect(0, 0, 320, 240);
    check(R::UiScaleX(0, 0) == 1.0f && R::UiScaleY(0, 0) == 1.0f, "an empty target has no expansion");
    R::PlaceContext empty_ctx{};
    check(empty_ctx.source_w == 0 && empty_ctx.source_h == 0 && empty_ctx.target_w == 0.0f &&
              empty_ctx.target_h == 0.0f,
          "PlaceContext defaults to zero dimensions with no silent 320x240 fallback");
    check(!R::PlaceUiRect(0, 240, 1920, 1080, plain, r) && !R::PlaceUiFill(320, 0, 1920, 1080, plain, 0, r),
          "PlaceUiRect and PlaceUiFill fail fast on missing source dimensions");
    R_ListPlace unset_fill = {};
    unset_fill.panel_slot = -1;
    float frect[4] = {0, 0, 100, 100};
    check(!R::UiItemPlace(&unset_fill, true, 1280, 720, frect, nullptr),
          "fill placement fails fast when surface_width or surface_height is unset");
    unset_fill.surface_width = 480;
    check(!R::UiItemPlace(&unset_fill, true, 1280, 720, frect, nullptr),
          "fill placement fails fast when surface_height is unset");
    R_ListPlace unset_panel = {};
    unset_panel.panel_slot = 0;
    unset_panel.panel_known = true;
    unset_panel.panel_left = 0.0f;
    unset_panel.panel_right = 240.0f;
    float prect[4] = {10, 10, 20, 20};
    check(!R::UiItemPlace(&unset_panel, false, 1280, 720, prect, nullptr),
          "panel placement fails fast when surface_width is unset");
    check(R::PlaceUiRect(320, 240, 1920, 1080, plain, r) && r.right > r.left, "a normal target places");
    // A portrait target keeps the picture in a centred 4:3 band.
    R::UiRect p = rect(0, 0, 320, 240);
    check(R::PlaceUiRect(320, 240, 1080, 1920, plain, p), "portrait places");
    check(near(p.left, 0, 1080) && near(p.right, 1080, 1080) && p.top > 100.0f && p.bottom < 1820.0f,
          "portrait is a band between margins");
}
} // namespace

// A split screen panel's span is in the pixels of the 480 wide colour image and an item is in the 320 by 240 reference. An item
// of the right half panel lands in the right half of a wide target, and one of the left half panel in the left half, at
// every size: with the span taken as reference pixels the right panel's items fell outside it and were cut.
void test_panel_items()
{
    for (float h : {1080.0f, 4320.0f, 76800.0f}) {
        const float w = std::round(h * 16.0f / 9.0f);
        R_ListPlace right = {};
        right.panel_slot = 1;
        right.panel_known = true;
        right.panel_left = 240.0f;
        right.panel_right = 480.0f;
        right.surface_width = 480;
        right.surface_height = 360;
        right.hud_anchor = R_PLACE_LEFT;
        right.hud_panel = true;
        float rect[4] = {170.0f, 200.0f, 178.0f, 208.0f};
        char what[160];
        std::snprintf(what, sizeof what, "%.0f right panel item places", h);
        const bool placed_right = R::UiItemPlace(&right, false, w, h, rect, nullptr);
        check(placed_right, what);
        std::snprintf(what, sizeof what, "%.0f right panel item lands in the right half", h);
        check(placed_right && rect[0] >= w * 0.5f - 2.0f && rect[2] <= w + 2.0f && rect[2] > rect[0], what);

        R_ListPlace left = right;
        left.panel_slot = 0;
        left.panel_left = 0.0f;
        left.panel_right = 240.0f;
        float lrect[4] = {10.0f, 200.0f, 18.0f, 208.0f};
        const bool placed_left = R::UiItemPlace(&left, false, w, h, lrect, nullptr);
        std::snprintf(what, sizeof what, "%.0f left panel item lands in the left half", h);
        check(placed_left && lrect[0] >= -2.0f && lrect[2] <= w * 0.5f + 2.0f && lrect[2] > lrect[0], what);
    }
}

// Iteration 3 (1): the menu's stone wallpaper bleeds to every edge of the target with no bars, on 16:9, 64:9, 8K and at
// 100 thousand pixels, whether the page is laid out on the 320 by 240 screen or the 284 by 222 menu surface. (2): the
// 284 by 222 surface's own edge leaves no outline box behind. A HUD element is not a backdrop and keeps its frame.
void test_backdrop_full_bleed()
{
    const float sizes[][2] = {{1440, 1080}, {1920, 1080}, {2560, 1080}, {7680, 4320}, {3840, 540}, {1024, 1024},
                              {100000, 56250}, {100000, 100000}, {1080, 3840}};
    for (const auto& s : sizes) {
        // The 320 by 240 screen, the 284 by 222 menu surface and the main menu rock (284 wide, rows 18 to 201).
        const float refs[][4] = {{0, 0, 320, 240}, {0, 0, 284, 222}, {0, 18, 284, 201}};
        for (const auto& r : refs) {
            R_ListPlace place = {};
            place.panel_slot = -1;
            float rect[4] = {r[0], r[1], r[2], r[3]}, uv[4] = {0, 0, 1, 1};
            char what[160];
            std::snprintf(what, sizeof what, "%.0fx%.0f wallpaper %.0fx%.0f places", s[0], s[1], r[2], r[3]);
            check(R::UiItemPlace(&place, false, s[0], s[1], rect, uv), what);
            std::snprintf(what, sizeof what, "%.0fx%.0f wallpaper %.0fx%.0f fills the whole target", s[0], s[1], r[2], r[3]);
            check(rect[0] == 0.0f && rect[1] == 0.0f && rect[2] == s[0] && rect[3] == s[1], what);
            // Cover, never stretched: the part of the picture shown has the target's own shape, is centred and is part
            // of the picture.
            const float shown = ((uv[2] - uv[0]) * (r[2] - r[0])) / ((uv[3] - uv[1]) * (r[3] - r[1]));
            std::snprintf(what, sizeof what, "%.0fx%.0f wallpaper %.0fx%.0f keeps the picture's aspect", s[0], s[1], r[2], r[3]);
            check(std::fabs(shown - s[0] / s[1]) <= 1e-3f * s[0] / s[1], what);
            check(uv[0] >= 0.0f && uv[2] <= 1.0f && uv[1] >= 0.0f && uv[3] <= 1.0f &&
                      std::fabs((uv[0] + uv[2]) * 0.5f - 0.5f) < 1e-5f && std::fabs((uv[1] + uv[3]) * 0.5f - 0.5f) < 1e-5f,
                  "wallpaper is a centred part of the picture");
            check((uv[2] - uv[0] > 0.999f) || (uv[3] - uv[1] > 0.999f), "wallpaper covers: one axis shows all of the picture");
        }
        R_ListPlace hud = {};
        hud.panel_slot = -1;
        hud.hud_anchor = R_PLACE_LEFT;
        float rect[4] = {0, 0, 320, 240};
        R::UiItemPlace(&hud, false, s[0], s[1], rect, nullptr);
        check(!(rect[0] == 0.0f && rect[2] == s[0] && rect[3] == s[1]) || s[0] / s[1] <= 4.0f / 3.0f + 1e-3f,
              "a HUD element is not stretched to bleed");
    }
}

// The main menu rock and its lower left inset are two rectangles of one backdrop span. Both go through one aspect
// cover, so the inset keeps its place in the rock with no seam and no black cutout beside it.
void test_backdrop_span_pieces()
{
    const float sx = 320.0f / 284.0f, sy = 240.0f / 222.0f;
    const float sizes[][2] = {{1920, 1080}, {7680, 4320}, {3840, 540}, {100000, 56250}};
    for (const auto& s : sizes) {
        R_ListPlace place = {};
        place.panel_slot = -1;
        place.backdrop = true;
        place.backdrop_top = 18.0f;
        place.backdrop_bottom = 201.0f;
        float rock[4] = {0.0f, 18.0f * sy, 284.0f * sx, 201.0f * sy}, rock_uv[4] = {0, 0, 1, 1};
        check(R::UiItemPlace(&place, false, s[0], s[1], rock, rock_uv), "backdrop rock places");
        check(near(rock[0], 0.0f, s[0]) && rock[1] == 0.0f && near(rock[2], s[0], s[0]) && near(rock[3], s[1], s[1]),
              "the rock covers the whole target");
        check(rock_uv[0] >= -1e-4f && rock_uv[2] <= 1.0001f && rock_uv[1] >= -1e-4f && rock_uv[3] <= 1.0001f &&
                  rock_uv[2] > rock_uv[0] && rock_uv[3] > rock_uv[1],
              "the rock shows a part of its picture");
    }
    // An empty row span falls back to the whole 222 row surface.
    R_ListPlace open = {};
    open.panel_slot = -1;
    open.backdrop = true;
    float whole[4] = {0, 0, 320, 240}, whole_uv[4] = {0, 0, 1, 1};
    check(R::UiItemPlace(&open, false, 1920, 1080, whole, whole_uv), "a backdrop with no rows places");
    check(whole[2] == 1920.0f && whole[3] == 1080.0f, "a backdrop with no rows covers the target");
    // A piece that falls wholly outside the target is dropped.
    float off[4] = {-500, -500, -400, -400};
    check(!R::UiItemPlace(&open, false, 1920, 1080, off, nullptr), "a piece outside the target is dropped");
}

// Aspect factors have no cap: 64:9 is 5.33 over 4:3 and 9:32 is 5.93 vertically.
void test_no_aspect_cap()
{
    check(std::fabs(R::UiScaleX(3840, 540) - (64.0f / 9.0f) / (4.0f / 3.0f)) < 1e-4f, "64:9 horizontal factor");
    check(std::fabs(R::UiScaleY(1080, 3840) - (4.0f / 3.0f) / (9.0f / 32.0f)) < 1e-4f, "9:32 vertical factor");
    check(std::fabs(R::WideScaleX(3840, 540) - (64.0f / 9.0f) / (4.0f / 3.0f)) < 1e-4f, "WideScaleX has no cap");
    check(std::fabs(R::WideScaleY(1080, 3840) - (4.0f / 3.0f) / (9.0f / 32.0f)) < 1e-4f, "WideScaleY has no cap");
}

// A HUD element anchored to the top or bottom edge moves into the margin of a portrait target, by the margin.
void test_vertical_anchor()
{
    for (const float w : {1080.0f, 100000.0f}) {
        const float h = w * 32.0f / 9.0f;
        const float ky = R::UiScaleY(w, h);
        const float margin = (h - h / ky) * 0.5f;
        R_ListPlace none = {};
        none.panel_slot = -1;
        float base[4] = {100, 8, 140, 24}, up[4] = {100, 8, 140, 24}, down[4] = {100, 216, 140, 232}, dbase[4] = {100, 216, 140, 232};
        check(R::UiItemPlace(&none, false, w, h, base, nullptr), "portrait item places");
        check(R::UiItemPlace(&none, false, w, h, dbase, nullptr), "portrait bottom item places");
        R_ListPlace top = none, bottom = none;
        top.hud_anchor = R_PLACE_TOP;
        bottom.hud_anchor = R_PLACE_BOTTOM;
        float uv[4] = {0, 0, 1, 1};
        check(R::UiItemPlace(&top, false, w, h, up, uv), "top anchored item places");
        check(near(base[1] - up[1], margin, h) && near(base[3] - up[3], margin, h), "top anchor moves up by the margin");
        check(uv[1] == 0.0f && uv[3] == 1.0f, "top anchored item keeps its whole texture");
        check(R::UiItemPlace(&bottom, false, w, h, down, nullptr), "bottom anchored item places");
        check(near(down[1] - dbase[1], margin, h) && near(down[3] - dbase[3], margin, h),
              "bottom anchor moves down by the margin");
        check(down[3] <= h + 1.0f && up[1] >= -1.0f, "anchored items stay on the target");

        // The game tags a corner element only left or right: on a narrow target the half of the reference its centre
        // lies in names the corner. A lower left health element goes to the bottom, an upper right skull to the top.
        R_ListPlace left = none, right = none;
        left.hud_anchor = R_PLACE_LEFT;
        right.hud_anchor = R_PLACE_RIGHT;
        float health[4] = {8, 216, 48, 232}, health_plain[4] = {8, 216, 48, 232};
        float skull[4] = {280, 8, 312, 24}, skull_plain[4] = {280, 8, 312, 24};
        check(R::UiItemPlace(&left, false, w, h, health, nullptr), "lower left element places");
        check(R::UiItemPlace(&bottom, false, w, h, health_plain, nullptr), "bottom tagged element places");
        check(near(health[1], health_plain[1], h) && near(health[3], health_plain[3], h),
              "a lower left element lands in the bottom corner");
        check(R::UiItemPlace(&right, false, w, h, skull, nullptr), "upper right element places");
        check(R::UiItemPlace(&top, false, w, h, skull_plain, nullptr), "top tagged element places");
        check(near(skull[1], skull_plain[1], h) && near(skull[3], skull_plain[3], h),
              "an upper right element lands in the top corner");
        // A landscape target has no margin, so nothing moves vertically.
        float wide[4] = {8, 216, 48, 232}, wide_plain[4] = {8, 216, 48, 232};
        check(R::UiItemPlace(&left, false, h * 2.0f, h, wide, nullptr) &&
                  R::UiItemPlace(&none, false, h * 2.0f, h, wide_plain, nullptr) &&
                  near(wide[1], wide_plain[1], h),
              "a landscape target moves nothing vertically");
    }
}

// Iteration 3 (3): a quad's far edge is its near edge plus its extent, exactly, so neighbours meet with no crack on
// 8K, 64:9 and 100 thousand wide targets. The builder reads the edge as first + extent.
void test_seam_seal()
{
    for (const float w : {7680.0f, 3840.0f, 1920.0f, 100000.0f}) {
        const float step = w / 320.0f;
        for (int i = 0; i < 320; ++i) {
            const float a = (float)i * step * 0.99999f, b = (float)(i + 1) * step * 1.00001f;
            const float extent = R_PlaceSpan(a, b);
            check(a + extent == b, "a quad's extent reaches its far edge exactly");
        }
        // Two neighbours: the first's far edge computed as the builder does is the second's own near edge.
        const float edge = (float)(w * 0.3333333f);
        check(0.1f + R_PlaceSpan(0.1f, edge) == edge, "neighbouring quads share their seam");
    }
}

// Iteration 3 (4): an icon inside a 4P split screen panel keeps its top rows: the placement cuts nothing of an item
// that lies inside the target, at any size. The game's own rounding of a sprite edge to U10.2 keeps the sign, so an
// icon a little above its panel is cut by the scissor and is not slid down by a clamp to zero.
void test_panel_icon_top()
{
    check(R_PlaceRoundU10_2(-0.3f) == 0 && R_PlaceRoundU10_2(-1.4f) == -1 && R_PlaceRoundU10_2(-1.5f) == -2,
          "negative edges round half away from zero");
    check(R_PlaceRoundU10_2(0.0f) == 0 && R_PlaceRoundU10_2(2.5f) == 3 && R_PlaceRoundU10_2(2.4f) == 2,
          "positive edges round to the nearest unit");
    check(R_PlaceRoundU10_2(-4.0f) == -4, "an icon one pixel above its panel keeps that pixel");
    for (const float h : {1080.0f, 4320.0f, 540.0f, 100000.0f}) {
        for (const float w : {std::round(h * 16.0f / 9.0f), std::round(h * 64.0f / 9.0f)}) {
            R_ListPlace panel = {};
            panel.panel_slot = 2;
            panel.panel_known = true;
            panel.panel_left = 0.0f;
            panel.panel_right = 240.0f;
            panel.surface_width = 480;
            panel.surface_height = 360;
            panel.hud_anchor = R_PLACE_LEFT;
            panel.hud_panel = true;
            float rect[4] = {6, 2, 22, 18}, uv[4] = {0, 0, 1, 1};
            const bool placed = R::UiItemPlace(&panel, false, w, h, rect, uv);
            check(placed, "panel icon places");
            check(placed && uv[1] == 0.0f && uv[3] == 1.0f, "panel icon keeps its whole texture height");
            check(placed && near(rect[1], 2.0f * h / 240.0f, h) && near(rect[3], 18.0f * h / 240.0f, h),
                  "panel icon keeps its rows");
        }
    }
}

// The 4P split screen divider: the camera's view border (CAMERA.c) draws the right edge of player 1's view as a black
// fill from x + width - 1 to x + width inclusive, and the left edge of player 2's view from x to x inclusive, each inside
// its own panel of the 480 wide colour image. Player 1's fill reaches one native pixel into player 2's first column, as
// the cartridge draws it, and player 2's border covers that column too. On every target shape, portrait too, player 2's
// left border starts on the 50 percent divider and player 1's right border ends on it (a wide target cuts it at its panel
// edge) or one native pixel past it (4:3 and narrower, where no panel spreads), so the divider is centred on 50 percent
// and no line of either border sits inside a quadrant.
void test_4p_divider()
{
    struct Target {
        const char* name;
        float w, h;
    };
    const Target targets[] = {{"4:3", 1440, 1080},  {"16:9", 1920, 1080},  {"16:10 1728", 1728, 1080},
                              {"21:9", 2560, 1080}, {"32:9", 3840, 1080}, {"9:16 portrait", 1080, 1920},
                              {"16:9 8K", 7680, 4320}};
    for (const float image : {480.0f, 320.0f})
    for (const Target& t : targets) {
        char what[160];
        const float px_per_unit = t.w / image, half = image / 2.0f, rows = image * 0.75f / 2.0f;
        // player 1, the top left view: x 0, half the image wide, the top half of its rows
        R_ListPlace p1 = {};
        p1.panel_slot = 0;
        p1.panel_known = true;
        p1.panel_left = 0.0f;
        p1.panel_right = half;
        p1.surface_width = (uint16_t)image;
        p1.surface_height = (uint16_t)(image * 0.75f);
        p1.border = R_PLACE_RIGHT;
        float right[4] = {half - 1.0f, 0.0f, half + 1.0f, rows};
        const bool right_placed = R::UiItemPlace(&p1, true, t.w, t.h, right, nullptr);
        std::snprintf(what, sizeof what, "%s on %.0f: player 1's right border places", t.name, image);
        check(right_placed, what);
        const bool spread = t.w / t.h > 4.0f / 3.0f + 1e-3f;
        const float overhang = spread ? 0.0f : px_per_unit;
        std::snprintf(what, sizeof what, "%s: player 1's right border ends on the divider (%.2f of %.2f)", t.name, right[2],
                      t.w / 2.0f + overhang);
        check(right_placed && std::fabs(right[2] - (t.w / 2.0f + overhang)) <= 0.5f, what);
        std::snprintf(what, sizeof what, "%s: player 1's right border is a line against the divider (%.2f to %.2f)", t.name,
                      right[0], right[2]);
        check(right_placed && right[0] < right[2] && t.w / 2.0f - right[0] <= 2.0f * px_per_unit + 1.0f, what);
        // player 2, the top right view: x half, half the image wide
        R_ListPlace p2 = p1;
        p2.panel_slot = 1;
        p2.panel_left = half;
        p2.panel_right = image;
        p2.border = R_PLACE_LEFT;
        float left[4] = {half, 0.0f, half + 1.0f, rows};
        const bool left_placed = R::UiItemPlace(&p2, true, t.w, t.h, left, nullptr);
        std::snprintf(what, sizeof what, "%s: player 2's left border starts on the divider (%.2f of %.2f)", t.name, left[0],
                      t.w / 2.0f);
        check(left_placed && std::fabs(left[0] - t.w / 2.0f) <= 0.5f && left[2] - left[0] <= 2.0f * px_per_unit + 1.0f, what);
    }
}

static void test_flash_panels()
{
    for (const Shape& shape : kShapes)
        for (float ref_h : {240.0f, 360.0f})
            for (int players = 1; players <= 4; ++players)
                for (int slot = 0; slot < players; ++slot) {
                    const float w = players > 2 ? 240 : 480, h = players > 1 ? ref_h / 2 : ref_h;
                    const float x = players > 2 ? (slot % 2) * w : 0;
                    const float y = players > 2 ? (slot / 2) * h : slot * h;
                    for (float dx : {-118.0f, 74.0f}) {
                        const HudCorner corner = hud_flash_corner(x, y, w, h, 480, ref_h, dx, 64);
                        R_ListPlace place{};
                        place.surface_width = 480;
                        place.surface_height = (uint16_t)ref_h;
                        place.panel_known = place.hud_panel = players > 1;
                        place.panel_left = x;
                        place.panel_right = x + w;
                        place.hud_anchor = dx < 0 ? R_PLACE_LEFT : R_PLACE_RIGHT;
                        float rect[4] = {corner.x * 320 / 480, corner.y * 240 / ref_h,
                                         (corner.x + 16 * corner.sx) * 320 / 480,
                                         (corner.y + 16 * corner.sy) * 240 / ref_h};
                        float uv[4] = {0, 0, 1, 1};
                        const float target = shape.aspect * 1080;
                        check(R::UiItemPlace(&place, false, target, 1080, rect, uv), "flash placed");
                        check(std::fabs((rect[2] - rect[0]) * 1.5f - (rect[3] - rect[1])) < 0.01f,
                              "flash aspect in output pixels");
                        check(rect[0] >= target * x / 480 - 0.01f && rect[2] <= target * (x + w) / 480 + 0.01f &&
                              rect[1] >= 1080 * y / ref_h - 0.01f && rect[3] <= 1080 * (y + h) / ref_h + 0.01f,
                              "flash stays inside player panel");
                    }
                }
}

int main()
{
    test_flash_panels();
    test_4p_divider();
    test_backdrop_span_pieces();
    test_backdrop_full_bleed();
    test_no_aspect_cap();
    test_vertical_anchor();
    test_seam_seal();
    test_panel_icon_top();
    test_panel_items();
    for (const Shape& s : kShapes)
        for (float h : kHeights)
            test_shape(s, h);
    test_scale_independence();
    test_degenerate();
    if (failures) {
        std::printf("%d failures\n", failures);
        return 1;
    }
    std::printf("native ui place ok\n");
    return 0;
}
