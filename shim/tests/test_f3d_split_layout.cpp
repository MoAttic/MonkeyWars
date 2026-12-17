// SPDX-License-Identifier: GPL-3.0-or-later
// Split screen panels on wide targets (f3d_widescreen.h, WidePanel), for every layout the camera makes (1P, 2P stacked,
// 2P side by side, 3P with the third view centred, 3P classic, 4P), both HUD LAYOUT choices (CENTRE, CORNERS) and the
// 16:9, 20:9 and 21:9 targets. Driven the way the patched Fast3D interpreter drives the rules: Fast3D stretches an area
// by ratio = target / native and compresses clip x by 1/k about the target centre; a panel's draws go through the
// viewport moved by the panel shift, and a HUD element or a border on the panel's side moves on by the panel pillar.
// Every panel must fill its own share of the target, hor+, and every HUD element must sit inside its own panel: in the
// panel's centred 4:3 inset on CENTRE, at the panel's edges on CORNERS, never clipped, never over another panel.
#include "../fast3d/f3d_widescreen.h"
#include "split_layouts.h"
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace {
struct Area {
    int16_t x, y;
    uint32_t width, height;
};
int failures = 0, checks = 0;
char what[256];
void check(bool ok, const char* message)
{
    ++checks;
    if (!ok) {
        std::printf("FAIL %s\n", message);
        ++failures;
    }
}
bool near(float a, float b, float tolerance = 1.0f) { return std::fabs(a - b) <= tolerance; }

using SplitTest::Layout;
using SplitTest::Rect;
using SplitTest::Target;
using SplitTest::kNativeW;

struct Case {
    const Layout* layout;
    const Target* target;
    bool corners;
    float target_w, ratio, k, pillar;
};

// Where the 4:3 frame puts a native x (Fast3D's stretch, then the compression about the target centre).
float frame_x(const Case& c, float native_x)
{
    return N64c::WideFrameSpan(native_x * c.ratio, 0.0f, c.target_w, c.k).x;
}

N64c::WidePanel panel_of(const Rect& view) { return {view.left, view.Right(), true}; }

// Where a draw of a view lands on the target: inside a split screen panel by the panel shift (and the panel pillar
// toward an anchored side), for the one whole-screen view by the screen pillar on the corner layout.
float drawn_x(const Case& c, const Rect& view, float native_x, unsigned anchor)
{
    if (c.layout->views <= 1)
        return frame_x(c, native_x) + (c.corners ? N64c::WideHudShift(anchor, c.pillar) : 0.0f);
    const auto place = N64c::WidePanelPlaceOf(panel_of(view), kNativeW, c.target_w, c.k);
    return frame_x(c, native_x) + N64c::WidePanelDrawShift(place, c.corners ? anchor : N64c::WideNone);
}

// The target span a view's panel covers: its share of the target (the whole target for one view).
void view_span(const Case& c, const Rect& view, float& x0, float& x1)
{
    x0 = view.left * c.ratio;
    x1 = view.Right() * c.ratio;
}

void panels_fill_their_share(const Case& c)
{
    const Layout& layout = *c.layout;
    for (int i = 0; i < layout.views; ++i) {
        const Rect& v = layout.view[i];
        float x0, x1;
        view_span(c, v, x0, x1);
        std::snprintf(what, sizeof what, "%s %s P%d: panel inside the target", layout.name, c.target->name, i + 1);
        check(x0 >= 0.0f && x1 <= c.target_w + 0.5f && x1 > x0, what);
        for (int j = 0; j < layout.views; ++j) {
            if (j == i) continue;
            const Rect& o = layout.view[j];
            const bool rows = v.top < o.Bottom() && o.top < v.Bottom();
            float o0, o1;
            view_span(c, o, o0, o1);
            std::snprintf(what, sizeof what, "%s %s P%d and P%d never overlap", layout.name, c.target->name, i + 1,
                          j + 1);
            check(!rows || x1 <= o0 + 0.5f || o1 <= x0 + 0.5f, what);
        }
        if (layout.views <= 1)
            continue;
        const auto place = N64c::WidePanelPlaceOf(panel_of(v), kNativeW, c.target_w, c.k);
        // The panel's 3D: the frame viewport (Fast3D's stretch, WideViewport) moved by the panel shift covers the
        // panel's share exactly, and its scissor opens to the panel edges: hor+ to both panel edges.
        Area viewport{(int16_t)std::lround(v.left * c.ratio), 0, (uint32_t)std::lround(v.width * c.ratio), 100};
        N64c::WideViewport(viewport, c.target_w, c.k);
        const Area moved = N64c::WidePanelViewport(viewport, place);
        std::snprintf(what, sizeof what, "%s %s P%d: 3D viewport covers the panel", layout.name, c.target->name, i + 1);
        check(near((float)moved.x, x0, 1.5f) && near((float)(moved.x + (int)moved.width), x1, 1.5f), what);
        const N64c::NativeScissor native{(int32_t)(v.left * 4.0f), 0, (int32_t)(v.Right() * 4.0f), 100, 480, 360};
        Area frame_scissor{(int16_t)std::lround(v.left * c.ratio), 0, (uint32_t)std::lround(v.width * c.ratio), 100};
        N64c::WideScissor(frame_scissor, c.target_w, c.k);
        const Area scissor_3d = N64c::WidePanelScissor(frame_scissor, place, native, panel_of(v), N64c::WideWhole);
        std::snprintf(what, sizeof what, "%s %s P%d: 3D scissor opens to the panel edges", layout.name, c.target->name,
                      i + 1);
        check(near((float)scissor_3d.x, x0) && near((float)(scissor_3d.x + (int)scissor_3d.width), x1), what);
        // Plain 2D stays in the panel's inset: its scissor is the inset, inside the panel.
        const Area scissor_2d = N64c::WidePanelScissor(frame_scissor, place, native, panel_of(v), N64c::WideNone);
        std::snprintf(what, sizeof what, "%s %s P%d: 2D scissor is the panel's inset", layout.name, c.target->name,
                      i + 1);
        check(near((float)scissor_2d.x, x0 + place.pillar) &&
                  near((float)(scissor_2d.x + (int)scissor_2d.width), x1 - place.pillar),
              what);
        // A crosshair at the view's centre lands on the panel's centre.
        std::snprintf(what, sizeof what, "%s %s P%d: view centre on the panel centre", layout.name, c.target->name,
                      i + 1);
        check(near(drawn_x(c, v, v.left + v.width / 2.0f, N64c::WideNone), (x0 + x1) / 2.0f), what);
        // The panel's clear widens to both panel edges, and its scissor opens to them.
        int32_t ulx = (int32_t)(v.left * 4.0f), lrx = (int32_t)(v.Right() * 4.0f);
        const unsigned fill = N64c::WidePanelFill(ulx, lrx, panel_of(v), c.k, N64c::WideNone, false);
        std::snprintf(what, sizeof what, "%s %s P%d: panel clear reaches both panel edges", layout.name,
                      c.target->name, i + 1);
        check(fill == N64c::WideWhole && drawn_x(c, v, (float)ulx / 4.0f, N64c::WideNone) <= x0 &&
                  drawn_x(c, v, (float)lrx / 4.0f, N64c::WideNone) >= x1,
              what);
        // The view's left and right borders move to the panel edges; inside a HUD element a fill moves with it.
        int32_t bl = ulx = (int32_t)(v.left * 4.0f), br = (int32_t)((v.left + 2.0f) * 4.0f);
        const unsigned left_border = N64c::WidePanelFill(bl, br, panel_of(v), c.k, N64c::WideLeft, false);
        int32_t rl = (int32_t)((v.Right() - 2.0f) * 4.0f), rr = (int32_t)(v.Right() * 4.0f);
        const unsigned right_border = N64c::WidePanelFill(rl, rr, panel_of(v), c.k, N64c::WideRight, false);
        std::snprintf(what, sizeof what, "%s %s P%d: borders on the panel edges", layout.name, c.target->name, i + 1);
        check(left_border == N64c::WideLeft && right_border == N64c::WideRight &&
                  near(frame_x(c, v.left) + N64c::WidePanelDrawShift(place, N64c::WideLeft), x0) &&
                  near(frame_x(c, v.Right()) + N64c::WidePanelDrawShift(place, N64c::WideRight), x1),
              what);
        int32_t hl = ulx, hr = lrx;
        std::snprintf(what, sizeof what, "%s %s P%d: a fill in a HUD element stays", layout.name, c.target->name,
                      i + 1);
        check(N64c::WidePanelFill(hl, hr, panel_of(v), c.k, N64c::WideNone, true) == N64c::WideNone && hl == ulx, what);
    }
}

void hud_sits_in_its_panel(const Case& c)
{
    using SplitTest::kHudMargin;
    using SplitTest::kHudWidth;
    const Layout& layout = *c.layout;
    for (int i = 0; i < layout.views; ++i) {
        const Rect& v = layout.view[i];
        float x0, x1;
        view_span(c, v, x0, x1);
        const float l0 = drawn_x(c, v, v.left + kHudMargin, N64c::WideLeft);
        const float l1 = drawn_x(c, v, v.left + kHudMargin + kHudWidth, N64c::WideLeft);
        const float r0 = drawn_x(c, v, v.Right() - kHudMargin - kHudWidth, N64c::WideRight);
        const float r1 = drawn_x(c, v, v.Right() - kHudMargin, N64c::WideRight);
        const char* mode = c.corners ? "CORNERS" : "CENTRE";
        std::snprintf(what, sizeof what, "%s %s %s P%d: HUD inside its panel, not clipped, no overlap", layout.name,
                      c.target->name, mode, i + 1);
        check(l0 >= x0 - 0.5f && r1 <= x1 + 0.5f && l1 < r0, what);
        // The element keeps its own width (the cartridge's 4:3 scale): nothing stretches it.
        std::snprintf(what, sizeof what, "%s %s %s P%d: HUD keeps the 4:3 scale", layout.name, c.target->name, mode,
                      i + 1);
        check(near(l1 - l0, kHudWidth * c.ratio / c.k, 0.01f) && near(r1 - r0, kHudWidth * c.ratio / c.k, 0.01f), what);
        const float margin = kHudMargin * c.ratio / c.k;
        const float pillar = layout.views <= 1 ? c.pillar
                                               : N64c::WidePanelPlaceOf(panel_of(v), kNativeW, c.target_w, c.k).pillar;
        if (c.corners) {
            // CORNERS: the element is its margin in from the panel's own edge, symmetrically on both sides.
            std::snprintf(what, sizeof what, "%s %s CORNERS P%d: HUD anchored to the panel edges", layout.name,
                          c.target->name, i + 1);
            check(near(l0 - x0, margin) && near(x1 - r1, margin), what);
        } else {
            // CENTRE: the element sits in the panel's centred 4:3 inset, the panel pillar in from each edge.
            std::snprintf(what, sizeof what, "%s %s CENTRE P%d: HUD in the panel's centred 4:3 inset", layout.name,
                          c.target->name, i + 1);
            check(near(l0 - x0, pillar + margin) && near(x1 - r1, pillar + margin), what);
        }
        // The damage and hurt flash corners (sprite 520): measured from the view's centre by a signed x offset, each
        // corner anchored to the edge on its offset's side (HUD_ANCHOR_FLASH_FROM_CENTRE). They stay symmetric about the
        // panel's centre, inside the panel, in its 4:3 inset on CENTRE and the panel pillar further out on CORNERS.
        {
            using SplitTest::kFlashInset;
            using SplitTest::kFlashWidth;
            const float centre = v.left + v.width / 2.0f, offset = v.width / 2.0f - kFlashInset;
            const float fl0 = drawn_x(c, v, centre - offset, N64c::WideLeft);
            const float fr1 = drawn_x(c, v, centre + offset, N64c::WideRight);
            const float fr0 = drawn_x(c, v, centre + offset - kFlashWidth, N64c::WideRight);
            const float flash_in = kFlashInset * c.ratio / c.k + (c.corners ? 0.0f : pillar);
            std::snprintf(what, sizeof what, "%s %s %s P%d: damage corners %s", layout.name, c.target->name, mode,
                          i + 1, c.corners ? "at the panel corners" : "in the panel's 4:3 inset");
            check(near(fl0 - x0, flash_in) && near(x1 - fr1, flash_in) && fl0 >= x0 - 0.5f && fr1 <= x1 + 0.5f &&
                      fr0 > fl0,
                  what);
        }
        // The HUD scissor a moved element takes contains it (no clipping at the inset's edge).
        if (layout.views > 1 && c.corners) {
            const auto place = N64c::WidePanelPlaceOf(panel_of(v), kNativeW, c.target_w, c.k);
            const N64c::NativeScissor native{(int32_t)(v.left * 4.0f), 0, (int32_t)(v.Right() * 4.0f), 100, 480, 360};
            Area frame{0, 0, 0, 100};
            const Area left = N64c::WidePanelScissor(frame, place, native, panel_of(v), N64c::WideLeft);
            const Area right = N64c::WidePanelScissor(frame, place, native, panel_of(v), N64c::WideRight);
            std::snprintf(what, sizeof what, "%s %s CORNERS P%d: HUD scissors hold the moved elements", layout.name,
                          c.target->name, i + 1);
            check(left.x <= l0 + 0.5f && left.x + (float)left.width >= l1 - 0.5f && right.x <= r0 + 0.5f &&
                      right.x + (float)right.width >= r1 - 0.5f,
                  what);
        }
    }
}

// Three players: the centred third panel has the same width as the top ones and equal black margins on both sides;
// the classic third panel sits bottom left and leaves the bottom right quadrant empty.
void three_player_layouts(const Case& c)
{
    const Layout& layout = *c.layout;
    float t0, t1, p0, p1;
    view_span(c, layout.view[0], t0, t1);
    view_span(c, layout.view[2], p0, p1);
    if (layout.name[3] == 'c' && layout.name[4] == 'e') {
        std::snprintf(what, sizeof what, "3p-centre %s: P3 centred, P1's width, symmetric margins", c.target->name);
        check(near(p1 - p0, t1 - t0) && near(p0, c.target_w - p1) && p0 > 0.0f, what);
    } else {
        std::snprintf(what, sizeof what, "3p-classic %s: P3 bottom left under P1", c.target->name);
        check(near(p0, t0) && near(p1, t1), what);
    }
}

void panel_markers()
{
    check(N64c::IsPanelBegin(N64c::kPanelBeginBase) &&
              N64c::IsPanelBegin(N64c::kPanelBeginBase + N64c::kPanelSlots - 1),
          "every panel slot has a begin marker");
    check(!N64c::IsPanelBegin(N64c::kPanelBeginBase + N64c::kPanelSlots) && !N64c::IsPanelBegin(N64c::kPanelEnd) &&
              !N64c::IsPanelBegin(N64c::kHudPanelLeftBegin) && !N64c::IsPanelBegin(0x100 + 0x80),
          "a panel begin is no other marker (HUD, border, Controller Pak part)");
    // No panel, a 4:3 target or an empty span: nothing moves.
    const N64c::WidePanel none{};
    check(!N64c::WidePanelPlaceOf(none, 480.0f, 1920.0f, 4.0f / 3.0f).spread, "no panel open moves nothing");
    check(!N64c::WidePanelPlaceOf({6.0f, 240.0f, true}, 480.0f, 1440.0f, 1.0f).spread, "a 4:3 target moves nothing");
    int32_t ulx = 0, lrx = 480 * 4;
    check(N64c::WidePanelFill(ulx, lrx, none, 4.0f / 3.0f, N64c::WideNone, false) == N64c::WideNone && ulx == 0,
          "a fill outside a panel is left to the screen rules");
    // The one whole-screen view as a panel is the screen: no shift, the screen pillar.
    const auto whole = N64c::WidePanelPlaceOf({0.0f, 480.0f, true}, 480.0f, 1920.0f, 4.0f / 3.0f);
    check(near(whole.shift, 0.0f, 0.01f) && near(whole.pillar, N64c::WidePillar(1920.0f, 4.0f / 3.0f), 0.01f),
          "a panel over the whole screen is the screen's own frame and pillar");
}
} // namespace

int main()
{
    int layouts = 0, targets = 0;
    const Layout* layout = SplitTest::Layouts(&layouts);
    const Target* target = SplitTest::Targets(&targets);
    panel_markers();
    for (int l = 0; l < layouts; ++l)
        for (int t = 0; t < targets; ++t)
            for (const bool corners : {false, true}) {
                Case c{&layout[l], &target[t], corners, (float)target[t].width, 0.0f, SplitTest::AspectK(target[t]),
                       0.0f};
                c.ratio = c.target_w / kNativeW;
                c.pillar = N64c::WidePillar(c.target_w, c.k);
                panels_fill_their_share(c);
                hud_sits_in_its_panel(c);
                if (layout[l].views == 3)
                    three_player_layouts(c);
            }
    if (failures) {
        std::printf("split layout: %d of %d checks failed\n", failures, checks);
        return 1;
    }
    std::printf("split layout: %d checks ok\n", checks);
    return 0;
}
