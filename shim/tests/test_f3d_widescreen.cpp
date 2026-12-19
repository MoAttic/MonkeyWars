// SPDX-License-Identifier: GPL-3.0-or-later
// The widescreen mapping (f3d_widescreen.h) for a 16:9 target, driven the way the patched Fast3D interpreter drives it:
// Fast3D stretches an area by ratio = target / native and compresses clip x by 1/k (AdjXForAspectRatio); the mapping
// must put every viewport, scissor and fill where the cartridge's 4:3 picture lands in the centred frame.
#include "../fast3d/f3d_menu_theme.h"
#include "../fast3d/f3d_fit.h"
#include "../fast3d/f3d_pak_wide.h"
#include "../fast3d/f3d_widescreen.h"
#include "../render/native_widescreen.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <vector>

namespace {
struct Area {
    int16_t x, y;
    uint32_t width, height;
};
int failures = 0;
void check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAIL %s\n", what);
        failures++;
    }
}
bool near(float a, float b, float tolerance = 0.5f) { return std::fabs(a - b) <= tolerance; }

// A 320x240 colour image on a 1280x720 target: ratio 4, k = (16 / 9) / (4 / 3) = 4 / 3, frame 160..1120.
constexpr float kNative = 320.0f, kRatio = 4.0f, kTarget = kNative * kRatio, kK = (1280.0f / 720.0f) / (4.0f / 3.0f);
constexpr float kNativePx = kRatio / kK; // 3 target pixels per native pixel in the frame
// The cartridge's scissor on a w x h image in whole native pixels, and its full scissor (0, 0, W-1, H-1).
N64c::NativeScissor native_box(uint32_t w, uint32_t h, int ulx, int uly, int lrx, int lry)
{
    return {ulx * 4, uly * 4, lrx * 4, lry * 4, w, h};
}
N64c::NativeScissor full_scissor(uint32_t w, uint32_t h) { return native_box(w, h, 0, 0, (int)w - 1, (int)h - 1); }
// Fast3D's own stretch of a native span (AdjustVIewportOrScissor).
Area stretched(float x, float w) { return { (int16_t)(x * kRatio), 0, (uint32_t)(w * kRatio), 240 }; }
// Where the cartridge's picture puts native pixel x: the frame, 3 target pixels per native pixel from x = 160.
float frame_px(float native_x) { return kTarget * (1.0f - 1.0f / kK) / 2.0f + native_x * kNativePx; }
// Where Fast3D draws a vertex at clip-space ndc in a viewport: x compressed by 1/k, then the viewport transform.
float drawn_px(const Area& vp, float ndc) { return vp.x + (ndc / kK + 1.0f) / 2.0f * vp.width; }

void aspect_spectrum()
{
    using namespace N64c;
    for (const auto& [w, h] : {std::pair{720u, 1280u}, {540u, 960u}, {1080u, 1920u}, {1080u, 2400u},
                               {720u, 1080u}, {853u, 1537u}, {1000u, 1000u}, {900u, 900u},
                               {1280u, 1024u}, {640u, 480u}, {1280u, 960u}, {1440u, 1080u}, {1440u, 960u},
                               {1280u, 800u}, {1920u, 1200u},
                               {1920u, 1080u}, {2300u, 1080u}, {2400u, 1080u}, {2520u, 1080u},
                               {2560u, 1080u}, {3100u, 1440u}, {3200u, 1440u}, {3240u, 1080u},
                               {3840u, 1080u}, {4320u, 1080u}, {5760u, 1080u}, {2400u, 866u}}) {
        const auto render = FitRenderSize(w, h);
        check(render.width == w && render.height == h, "full viewport render size with zero black bars");

        const float kx = WideScaleX(w, h);
        const float ky = WideScaleY(w, h);
        const float signed_k = (1.0f / ky) / (1.0f / kx); // >1 wide, ==1 4:3, <1 portrait
        const float raw_k = ((float)w / (float)h) / (4.0f / 3.0f);
        if (raw_k > 1.0f) {
            check(near(kx, std::min(raw_k, kMaxAspectScale), 1e-5f) && ky == 1.0f,
                  "wider than 4:3 expands horizontally (Hor+)");
        } else if (raw_k < 1.0f) {
            check(kx == 1.0f && near(ky, std::min(1.0f / raw_k, kMaxAspectScale), 1e-5f),
                  "narrower than 4:3 expands vertically (Vert+)");
        } else {
            check(kx == 1.0f && ky == 1.0f, "4:3 keeps identity scale on both axes");
        }

        // Full-viewport presentation with zero letterbox or pillarbox margins.
        for (bool mobile : {false, true}) {
            const auto dest = FitPresentation(w, h, true, true, mobile);
            check(dest.x == 0 && dest.y == 0 && dest.width == w && dest.height == h,
                  "full viewport presentation has zero black bars");
        }

        // Centered 4:3 UI bounds fit cleanly inside the viewport on both axes with zero clipping or stretching.
        const auto frame = WideFrameSpan(0.0f, (float)w, (float)w, kx);
        const auto vframe = WideFrameSpan(0.0f, (float)h, (float)h, ky);
        check(frame.x >= -0.01f && frame.x + frame.w <= (float)w + 0.01f &&
              near(frame.x + frame.w * 0.5f, (float)w * 0.5f, 0.5f),
              "horizontal 2D UI bounds stay centered and unclipped");
        check(vframe.x >= -0.01f && vframe.x + vframe.w <= (float)h + 0.01f &&
              near(vframe.x + vframe.w * 0.5f, (float)h * 0.5f, 0.5f),
              "vertical 2D UI bounds stay centered and unclipped");
        check(near(frame.w / vframe.w, 4.0f / 3.0f, 0.01f),
              "centered 2D UI keeps clean 4:3 aspect without stretching");

        // Enhanced menu presentation and rock cover always fill (0, 0, w, h).
        const auto menu = FrameMenu(w, h, w, h, frame, true);
        check(menu.destination.x == 0 && menu.destination.y == 0 &&
              menu.destination.width == w && menu.destination.height == h,
              "enhanced menu fills 100 percent of viewport with zero black bars");
        const auto cover = MenuCoverTarget(true, w, h, w, h);
        check(cover.width == w && cover.height == h, "menu cover target fills the full viewport");

        MenuBackdrop rock;
        rock.first = 1;
        rock.end = 2;
        rock.top = kMenuWallpaperTop;
        rock.bottom = kMenuWallpaperBottom;
        const auto rock_area = MenuRockArea(rock, w, h, signed_k);
        check(rock_area.width > 0 && rock_area.height > 0 &&
              rock_area.x + rock_area.width <= w && rock_area.y + rock_area.height <= h,
              "rock area stays inside the surface on every aspect");
        const auto covered = CoverSource({rock_area.x, rock_area.y, rock_area.width, rock_area.height},
                                         w, h, kMenuWallpaperBias);
        check(covered.width > 0 && covered.height > 0 &&
              (covered.width == rock_area.width || covered.height == rock_area.height),
              "backdrop scale-to-cover fills edge to edge without distortion");

        // The Title lays its logo and prompt out whole over the cover zoomed rock, the prompt below the logo.
        const auto title = PlanTitleLayout(w, h);
        const auto whole = [&](const TitleSprite& s) {
            return s.w > 0.0f && s.h > 0.0f && s.x >= 0.0f && s.y >= 0.0f && s.x + s.w <= (float)w &&
                   s.y + s.h <= (float)h;
        };
        check(whole(title.logo) && whole(title.prompt), "title logo and prompt lie whole inside the viewport");
        check(title.prompt.y >= title.logo.y + title.logo.h * 0.9f, "title prompt stands below the logo");
        const auto menu_shadow = [&](float x, float y) { return BackdropShadow(x, y, w, h, kMenuBackdropShadow); };
        check(near(menu_shadow(0.5f, 0.5f), 1.0f, 1e-6f) &&
                  near(menu_shadow(0.0f, 0.0f), 1.0f - kMenuBackdropShadow.strength, 1e-5f) &&
                  near(menu_shadow(0.2f, 0.1f), menu_shadow(0.8f, 0.9f), 1e-5f),
              "menu shadow is bright at center, bounded at corners, and symmetric on both axes");

        // Pause root zoom remains uniform, centered, and inside full viewport bounds.
        const auto zoom = PauseRootZoom(MenuConfig(N64C_MENU_PAUSE, 1), true);
        Area pause{(int16_t)(w / 2 - 40), (int16_t)(h / 2 - 20), 80, 40};
        MenuZoomScissor(pause, zoom, (float)w, (float)h);
        check(near((float)pause.width, 80.0f * zoom) && near((float)pause.height, 40.0f * zoom) &&
              near((float)pause.x + pause.width * 0.5f, w * 0.5f, 1.0f) &&
              near((float)pause.y + pause.height * 0.5f, h * 0.5f, 1.0f),
              "pause zoom remains uniform and centered");

        if (kx > 1.0f) {
            const auto sides = MenuFrameSidesFor({0, 284}, w, h, kx, 7);
            check(sides.left && sides.right && sides.left.w == sides.right.w &&
                  sides.left.fill_w == (unsigned)std::max(0, sides.left.x) &&
                  sides.right.fill_x + sides.right.fill_w == w,
                  "metal sides meet the outer fill");
            if (PakExtend(kx) > 0.f) {
                const auto scan = PakPlaceRect({1, 90, 282, 98}, N64C_PAK_SCAN_FULL, PakExtend(kx));
                check(near(scan.box.x1 - scan.box.x0, kPakWidth * kx), "Pak scanlines reach both edges");
            }
        } else {
            check(!MenuFrameSidesFor({0, 284}, w, h, signed_k, 7),
                  "non-wide aspects composite no side pillars");
            check(PakExtend(signed_k) == 0.f, "non-wide aspects keep Pak extend at zero");
        }

        // Clip projection preserves exact square pixels (Hor+ on wide, Vert+ on portrait).
        const float cx = WideClipX(1.0f, w, h);
        const float cy = WideClipY(1.0f, w, h);
        check(near((cx * w) / (cy * h), 4.0f / 3.0f, 1e-4f), "projection keeps exact square pixels");
        check(near(kx * cx, 1.0f, 1e-5f) && near(ky * cy, 1.0f, 1e-5f),
              "clip scales match horizontal and vertical expansion");

        // Full-screen 3D viewport and scissor cover (0, 0, w, h) with zero bars.
        Area viewport{0, 0, w, h};
        WideViewport(viewport, (float)w, kx);
        WideViewportY(viewport, (float)h, ky);
        check(viewport.x == 0 && viewport.y == 0 && viewport.width == w && viewport.height == h,
              "full 3D viewport covers (0, 0, w, h)");

        Area scissor{0, 0, w, h};
        WideScissor(scissor, (float)w, kx);
        WideScissorY(scissor, (float)h, ky);
        const auto full_native = full_scissor(320, 240);
        scissor = WideDrawScissor(scissor, WideWhole, (float)w, full_native);
        scissor = WideDrawScissorY(scissor, WideWhole, (float)h, full_native, ky);
        check(scissor.x == 0 && scissor.y == 0 && scissor.width == w && scissor.height == h,
              "full 3D scissor covers (0, 0, w, h)");

        // Sub-frame 3D panel stays cleanly inside its centered 4:3 panel box.
        const float ratio_x = (float)w / 284.0f, ratio_y = (float)h / 222.0f;
        Area panel_sc{(int16_t)std::lround(18.0f * ratio_x), (int16_t)std::lround(128.0f * ratio_y),
                      (uint32_t)std::lround(67.0f * ratio_x), (uint32_t)std::lround(79.0f * ratio_y)};
        WideScissor(panel_sc, (float)w, kx);
        WideScissorY(panel_sc, (float)h, ky);
        const auto panel_native = native_box(284, 222, 18, 128, 85, 207);
        const Area panel_drawn = WideDrawScissorY(WideDrawScissor(panel_sc, WideWhole, (float)w, panel_native),
                                                  WideWhole, (float)h, panel_native, ky);
        check(panel_drawn.x == panel_sc.x && panel_drawn.y == panel_sc.y &&
              panel_drawn.width == panel_sc.width && panel_drawn.height == panel_sc.height,
              "sub-frame 3D panel scissor never spills outside its box");

        // Full-screen fill reaches [-1, +1] NDC on both X and Y.
        int32_t fulx = 0, fuly = 0, flrx = 319 * 4, flry = 239 * 4;
        const unsigned fwide = WideFill(fulx, flrx, 320, kx);
        const unsigned fwide_y =
            WideFillY(fuly, flry, 240, ky, WideFillReachesBottom(0, 0, 319 * 4, 239 * 4, 320, 240));
        check(fwide == WideWhole && fwide_y == WideVertical, "full-screen fill returns WideWhole and WideVertical");
        check(((float)fulx / 640.0f - 1.0f) / kx <= -1.0f && ((float)flrx / 640.0f - 1.0f) / kx >= 1.0f,
              "full-screen fill covers left and right edges");
        check((-(float)fuly / 480.0f + 1.0f) / ky >= 1.0f && (-(float)flry / 480.0f + 1.0f) / ky <= -1.0f,
              "full-screen fill covers top and bottom edges");

        // Portrait viewport top/bottom borders move to target edges and never stripe the 4:3 band.
        if (ky > 1.0f) {
            int32_t top_y0 = 0, top_y1 = 4, bot_y0 = 239 * 4, bot_y1 = 239 * 4;
            const unsigned top_m = WideFillY(top_y0, top_y1, 240, ky, false, WideTop, false);
            const unsigned bot_m = WideFillY(bot_y0, bot_y1, 240, ky, false, WideBottom, false);
            check(top_m == WideTop && bot_m == WideBottom, "vertical viewport borders anchor to top and bottom");
            check((-(float)top_y0 / 480.0f + 1.0f) / ky >= 0.99f, "top border moves to top edge of portrait");
            check((-(float)bot_y1 / 480.0f + 1.0f) / ky <= -0.99f, "bottom border moves to bottom edge of portrait");

            // Split-screen middle divider stays in place (does not reach outer vertical edge).
            int32_t mid_y0 = 120 * 4, mid_y1 = 120 * 4;
            check(WideFillY(mid_y0, mid_y1, 240, ky, false, WideBottom, false) == WideNone && mid_y0 == 120 * 4,
                  "split-screen middle divider stays centered");

            // Full-height side border stretches vertically to both portrait edges.
            int32_t side_y0 = 0, side_y1 = 239 * 4;
            check(WideFillY(side_y0, side_y1, 240, ky, false, WideLeft, false) == WideVertical &&
                      (-(float)side_y0 / 480.0f + 1.0f) / ky >= 1.0f &&
                      (-(float)side_y1 / 480.0f + 1.0f) / ky <= -1.0f,
                  "full-height side border stretches to portrait top and bottom");

            // Menu page never moves partial vertical borders.
            int32_t menu_y0 = 0, menu_y1 = 4;
            check(WideFillY(menu_y0, menu_y1, 240, ky, false, WideTop, true) == WideNone && menu_y0 == 0,
                  "menu page keeps partial vertical fills inside frame");

            // Scissor opens only the requested vertical edge for invert_y=true and invert_y=false.
            Area base_sc{0, 0, w, h};
            WideScissorY(base_sc, (float)h, ky);
            const Area top_sc_inv = WideDrawScissorY(base_sc, WideTop, (float)h, full_native, ky, true);
            const Area bot_sc_inv = WideDrawScissorY(base_sc, WideBottom, (float)h, full_native, ky, true);
            check(top_sc_inv.y == 0 && top_sc_inv.y + top_sc_inv.height == base_sc.y + base_sc.height,
                  "top border scissor opens top margin on inverted FBO");
            check(bot_sc_inv.y == base_sc.y && bot_sc_inv.y + bot_sc_inv.height == h,
                  "bottom border scissor opens bottom margin on inverted FBO");
            const Area top_sc_gl = WideDrawScissorY(base_sc, WideTop, (float)h, full_native, ky, false);
            const Area bot_sc_gl = WideDrawScissorY(base_sc, WideBottom, (float)h, full_native, ky, false);
            check(top_sc_gl.y == base_sc.y && top_sc_gl.y + top_sc_gl.height == h,
                  "top border scissor opens top margin on non-inverted target");
            check(bot_sc_gl.y == 0 && bot_sc_gl.y + bot_sc_gl.height == base_sc.y + base_sc.height,
                  "bottom border scissor opens bottom margin on non-inverted target");
        }

        // HUD anchors stay cleanly inside [0, w].
        const float pillar = WidePillar((float)w, kx);
        check(near(frame.x + WideHudShift(WideLeft, pillar), 0.0f) &&
              near(frame.x + frame.w + WideHudShift(WideRight, pillar), (float)w),
              "HUD follows both viewport edges without clipping or drift");
    }

    // Extreme slits clamp projection scale safely while still filling 100 percent of the viewport.
    for (const auto& [w, h] : {std::pair{100u, 2000u}, {10000u, 100u}}) {
        const auto dest = FitPresentation(w, h, true, true, true);
        check(dest.x == 0 && dest.y == 0 && dest.width == w && dest.height == h,
              "extreme aspect fills full viewport");
        check(WideScaleX(w, h) <= kMaxAspectScale && WideScaleY(w, h) <= kMaxAspectScale &&
              std::isfinite(WideClipX(1.0f, w, h)) && std::isfinite(WideClipY(1.0f, w, h)),
              "extreme aspect clamps projection safely");
    }
}

void presentation_framing()
{
    struct Output {
        uint32_t height, top, bottom, pillar_x, pillar_width;
    };
    for (const auto& output : {Output{1080, 54, 1026, 328, 1276}, Output{936, 47, 889, 412, 1106}}) {
        const auto fill = N64c::FitPresentation(1920, output.height, true, true, false);
        check(fill.x == 0 && fill.y == 0 && fill.width == 1920 && fill.height == output.height,
              "Enhanced widescreen covers the drawable");
        auto original = N64c::FitPresentation(1920, output.height, true, false, false);
        N64c::FitViPresentation(original, 39, 606, 640, output.top, output.bottom);
        check(original.x == 117 && original.y == output.height - output.bottom &&
              original.width == 1701 && original.height == output.bottom - output.top,
              "1:1 presentation keeps the four VI margins");
        auto pillarbox = N64c::FitPresentation(1920, output.height, false, false, false);
        N64c::FitViPresentation(pillarbox, 39, 606, 640, output.top, output.bottom);
        check(pillarbox.x == output.pillar_x && pillarbox.y == original.y &&
              pillarbox.width == output.pillar_width && pillarbox.height == original.height,
              "pillarbox keeps the VI margins inside the 4:3 frame");

        const float k = (1920.0f / output.height) / (4.0f / 3.0f);
        const auto menu = N64c::WideFrameSpan(0, 1920, 1920, k);
        const auto pointer = N64c::PresentSpan(menu, 117, 1701, fill);
        const auto project = [&](float position) { return (position - 117) * 1920 / 1701; };
        check(near(pointer.x, project(menu.x)) && near(pointer.x + pointer.w, project(menu.x + menu.w)),
              "pointer endpoints use the same source and destination as the picture");
        check(near(pointer.x + pointer.w / 2, project(960)), "pointer center remains aligned with menu art");

    }
    uint32_t y = 0, rows = 1080;
    N64c::ExcludeViewportOutline(1080, 360, y, rows);
    check(y == 3 && rows == 1074, "the full VI source skips the one-row gameplay outline");
    y = 18;
    rows = 1032;
    N64c::ExcludeViewportOutline(1080, 360, y, rows);
    check(y == 18 && rows == 1032, "a VI source already inside the outline keeps its crop");
}

void menu_raster_framing()
{
    struct Output { uint32_t width, height, x, y, fit_width, fit_height; };
    for (const auto& output : {Output{1920, 1080, 240, 0, 1440, 1080}, Output{1920, 936, 336, 0, 1248, 936},
                               Output{1664, 1024, 149, 0, 1365, 1024}, Output{1280, 720, 160, 0, 960, 720},
                               Output{2560, 1080, 560, 0, 1440, 1080}, Output{3840, 1080, 1200, 0, 1440, 1080},
                               Output{720, 720, 0, 0, 720, 720}, Output{1000, 1000, 0, 0, 1000, 1000},
                               Output{720, 1280, 0, 0, 720, 1280}}) {
        const float width = (float)output.width;
        const float aspect_scale = std::max(1.f, width / output.height / (4.f / 3.f));
        const auto art = N64c::WideFrameSpan(0, width, width, aspect_scale);
        const auto full = N64c::FrameMenu(output.width, output.height, output.width, output.height, art, true);
        check(full.source.x == 0 && full.source.y == 0 && full.source.width == output.width &&
              full.source.height == output.height, "enhanced menu samples every raster row and column");
        check(full.destination.x == 0 && full.destination.y == 0 && full.destination.width == output.width &&
              full.destination.height == output.height, "enhanced menu fills the full viewport");
        const auto fit = N64c::FrameMenu(output.width, output.height, output.width, output.height, art, false);
        check(fit.source.y == 0 && fit.source.height == output.height && fit.source.width > 0 &&
              std::abs((float)fit.source.x - art.x) <= 0.5f &&
              std::abs((float)(fit.source.x + fit.source.width) - (art.x + art.w)) <= 0.5f,
              "original art uses one forward source rectangle spanning the native menu");
        check(fit.destination.x == output.x && fit.destination.y == output.y &&
              fit.destination.width == output.fit_width && fit.destination.height == output.fit_height,
              "original art uses centered 4:3 on wide and full viewport on portrait or square");
        const auto pointer = N64c::PresentSpan(art, fit.source.x, fit.source.width, fit.destination);
        check(near(pointer.x, (float)output.x) &&
              near(pointer.x + pointer.w, (float)(output.x + output.fit_width)),
              "the pointer uses the same centered frame as the original art");
    }
}

void two_dimensional_projection_uses_drawable_aspect()
{
    struct Output { uint32_t width, height; float left, right; };
    for (const auto& output : {Output{960, 720, 0, 960}, Output{1280, 720, 160, 1120},
                               Output{1920, 1080, 240, 1680}, Output{2520, 1080, 540, 1980}}) {
        const auto project = [&](float clip_x) {
            return (N64c::WideClipX(clip_x, output.width, output.height) + 1.0f) * output.width / 2.0f;
        };
        check(near(project(-1), output.left) && near(project(1), output.right),
              "2D frame edges follow the drawable aspect");
        check(near(project(0), output.width / 2.0f), "2D frame is centred");
        const float x_span = project(0.5f) - project(0.25f);
        check(near(x_span, output.height / 6.0f), "2D square scales equally in x and y");
    }
}

void full_screen_projection_is_hor_plus()
{
    Area vp = stretched(0, 320);
    N64c::WideViewport(vp, kTarget, kK);
    check(vp.x == 0 && vp.width == 1280, "full-screen viewport spans the target");
    // The cartridge's 4:3 frustum edges (ndc +-1) land on the frame edges; the target edges show ndc +-k (more world).
    check(near(drawn_px(vp, -1.0f), 160.0f) && near(drawn_px(vp, 1.0f), 1120.0f), "4:3 frustum edges on the frame");
    check(near(drawn_px(vp, -kK), 0.0f) && near(drawn_px(vp, kK), 1280.0f), "hor+: the target edges widen the view");
    // No stretch: a native unit is as wide as it is tall (720 / 240 = 3 target pixels), so the vertical field of view
    // is the cartridge's and the view weapon keeps its shape.
    const float px_per_unit_x = (drawn_px(vp, 0.5f) - drawn_px(vp, 0.0f)) / (0.5f * kNative / 2.0f);
    check(near(px_per_unit_x * 100.0f, 300.0f), "horizontal scale equals the vertical 720/240");
}

void portrait_viewport_inside_its_scissored_panel()
{
    // Character select panel 0: g_menuPlayerScissorRects 18,15-52,94 (x 18, 34 wide); a portrait viewport offset
    // inside and around it, native x 10..60.
    Area scissor = stretched(18, 34);
    N64c::WideScissor(scissor, kTarget, kK);
    check(scissor.x == 214 && scissor.width == 102, "panel scissor in the frame (160 + 18 * 3, 34 * 3)");
    const Area wide = N64c::WideDrawScissor(scissor, N64c::WideWhole, kTarget, native_box(320, 240, 18, 15, 52, 94));
    check(wide.x == scissor.x && wide.width == scissor.width, "a panel scissor never extends for 3D");
    Area vp = stretched(10, 50);
    N64c::WideViewport(vp, kTarget, kK);
    for (float ndc = -1.0f; ndc <= 1.0f; ndc += 0.25f) {
        const float native_x = 10.0f + (ndc + 1.0f) / 2.0f * 50.0f;
        check(near(drawn_px(vp, ndc), frame_px(native_x)), "portrait vertex lands where the 4:3 picture has it");
    }
    // Fast3D's own stretch put the model 4/3 too far right of zero and its scissor elsewhere: the reported fault.
    const Area old_vp = stretched(10, 50), old_scissor = stretched(18, 34);
    check(!near(drawn_px(old_vp, 0.0f), frame_px(35.0f)) && old_scissor.x != 214, "the stretch disagreed (regression)");
}

void full_screen_scissor_extends_only_for_3d_and_fills()
{
    for (float right : { 320.0f, 319.0f }) { // gDPSetScissor 0,0,SCREEN_WD-1,SCREEN_HT-1 is one pixel short
        Area scissor = stretched(0, right);
        N64c::WideScissor(scissor, kTarget, kK);
        check(scissor.x == 160 && near((float)scissor.width, right * kNativePx), "full scissor in the frame");
        const auto native = native_box(320, 240, 0, 0, (int)right, 239);
        const Area wide = N64c::WideDrawScissor(scissor, N64c::WideWhole, kTarget, native);
        check(wide.x == 0 && wide.width == 1280, "3D reaches the target edges");
        const Area fill = N64c::WideDrawScissor(scissor, N64c::WideBoth, kTarget, native);
        check(fill.x == 0 && fill.width == 1280, "a full-width fill reaches the target edges");
        const Area flat = N64c::WideDrawScissor(scissor, N64c::WideNone, kTarget, native);
        check(flat.x == 160 && flat.width == scissor.width, "2D stays clipped to the frame");
        // 2D the cartridge places past the screen edge (native x 330, a banner sliding in) lands right of the frame
        // and the frame scissor cuts it, as the N64's 320-wide framebuffer does.
        check(frame_px(330.0f) >= (float)(flat.x + (int)flat.width), "off-screen 2D is clipped");
    }
}

void full_width_fill_covers_the_target()
{
    int32_t ulx = 0, lrx = 319 * 4;
    check(N64c::WideFill(ulx, lrx, 320, kK) == N64c::WideWhole, "a full-width fill reaches both sides or neither");
    // Fast3D: ndc = u / (4 * 160) - 1, then compressed by 1/k; both edges must reach past the target's.
    const float left = ((float)ulx / 640.0f - 1.0f) / kK, right = ((float)lrx / 640.0f - 1.0f) / kK;
    check(left <= -1.0f && right >= 1.0f, "the fill reaches both target edges");
    int32_t pulx = 4 * 4, plrx = 315 * 4;
    check(N64c::WideFill(pulx, plrx, 320, kK) == N64c::WideNone && pulx == 16 && plrx == 1260,
          "a fill off both native edges stays as it is");
}

void four_by_three_target_is_identity()
{
    Area vp = { 40, 0, 200, 240 }, scissor = { 72, 0, 136, 240 };
    N64c::WideViewport(vp, 960.0f, 1.0f);
    N64c::WideScissor(scissor, 960.0f, 1.0f);
    check(vp.x == 40 && vp.width == 200 && scissor.x == 72 && scissor.width == 136, "k = 1 changes nothing");
}

// In play the cartridge draws a 480x360 image (draw trace of release-4p-match at polls 8000 and 10000): ratio 8 / 3,
// two target pixels per native pixel in the frame 160..1120, native centre 240.
constexpr float kPlayNative = 480.0f, kPlayRatio = 1280.0f / kPlayNative, kPlayPx = kPlayRatio / kK;
Area play_stretched(float x, float w) { return { (int16_t)(x * kPlayRatio), 0, (uint32_t)(w * kPlayRatio), 360 }; }
// Where Fast3D draws a fill's x (U10.2, FILL mode's extra pixel already added): ndc = u / (4 * 240) - 1, then 1/k.
float fill_px(int32_t u) { return ((float)u / 960.0f - 1.0f) / kK * 640.0f + 640.0f; }

// The hurt, toxic, and frozen flash corners (sprite 520) never stretch horizontally on any aspect ratio.
// On HUD LAYOUT CENTRE they stay inside the centred 4:3 inset; on HUD LAYOUT CORNERS they shift by -/+ pillar
// to the outer screen edges while keeping their exact unstretched 4:3 width.
void hurt_flash_anchors_without_squish()
{
    static const struct { const char* name; float w, h; } targets[] = {
        {"4:3 1440x1080", 1440.0f, 1080.0f}, {"16:9 1920x1080", 1920.0f, 1080.0f},
        {"21:9 2560x1080", 2560.0f, 1080.0f}, {"20:9 2400x1080", 2400.0f, 1080.0f},
        {"portrait 540x960", 540.0f, 960.0f}};
    constexpr float kInset = 18.0f, kWidth = 36.0f, kNative = 480.0f;
    for (const auto& t : targets) {
        char what[160];
        const float k = N64c::WideScaleX((uint32_t)t.w, (uint32_t)t.h);
        const float pillar = N64c::WidePillar(t.w, k);
        const auto frame = N64c::WideFrameSpan(0.0f, t.w, t.w, k);
        const float px = frame.w / kNative;
        const float left0 = frame.x + kInset * px, left1 = left0 + kWidth * px;
        const float right1 = frame.x + frame.w - kInset * px, right0 = right1 - kWidth * px;
        const float shift_l = N64c::WideHudShift(N64c::WideLeft, pillar);
        const float shift_r = N64c::WideHudShift(N64c::WideRight, pillar);
        std::snprintf(what, sizeof what, "%s: flash corners keep native width with zero horizontal stretch", t.name);
        check(near((left1 + shift_l) - (left0 + shift_l), kWidth * px, 1e-4f) &&
                  near((right1 + shift_r) - (right0 + shift_r), kWidth * px, 1e-4f),
              what);
        std::snprintf(what, sizeof what, "%s: CORNERS anchors flash corners to screen edges", t.name);
        check(near(left0 + shift_l, kInset * px, 0.5f) && near(t.w - (right1 + shift_r), kInset * px, 0.5f), what);
        std::snprintf(what, sizeof what, "%s: CENTRE keeps flash corners in the 4:3 inset", t.name);
        check(near(left0, pillar + kInset * px, 0.5f) && near(t.w - right1, pillar + kInset * px, 0.5f), what);
        Area scissor{(int16_t)std::lround(frame.x), 0, (uint32_t)std::lround(frame.w), (uint32_t)t.h};
        const Area open_l = N64c::WideHudScissor(scissor, shift_l, t.w);
        const Area open_r = N64c::WideHudScissor(scissor, shift_r, t.w);
        std::snprintf(what, sizeof what, "%s: HUD scissors hold shifted flash corners without clipping", t.name);
        check(open_l.x <= left0 + shift_l + 0.5f && open_r.x + (float)open_r.width >= right1 + shift_r - 0.5f, what);
    }
}

void edge_masks_move_to_the_target_edges()
{
    // After the scene the cartridge blacks the native edge columns (fills 0..2, 0..0, 478..479, 479..480 under the
    // full scissor); clipped to the frame they were the seams at x = 160 / 1120 (162 / 1118 in the owner's shot).
    int32_t ulx = 0, lrx = 2 * 4;
    check(N64c::WideFill(ulx, lrx, 480, kK, N64c::WideLeft) == N64c::WideLeft, "a left edge mask lies on the left side");
    check(near(fill_px(ulx), 0.0f) && near(fill_px(lrx + 4), 3.0f * kPlayPx), "left mask at the target's left edge");
    int32_t rulx = 478 * 4, rlrx = 479 * 4;
    check(N64c::WideFill(rulx, rlrx, 480, kK, N64c::WideRight) == N64c::WideRight,
          "a right edge mask lies on the right side");
    check(near(fill_px(rlrx + 4), 1280.0f) && near(fill_px(rulx), 1280.0f - 2.0f * kPlayPx),
          "right mask at the target's right edge");
    Area scissor = play_stretched(0, 479);
    N64c::WideScissor(scissor, kTarget, kK);
    const Area left = N64c::WideDrawScissor(scissor, N64c::WideLeft, kTarget, full_scissor(480, 360));
    check(left.x == 0 && left.x + (int)left.width == scissor.x + (int)scissor.width, "its scissor opens one side only");
    // Nothing is left at the frame edges: the masks no longer cover native x 0 or 479 in the frame.
    check(fill_px(lrx + 4) < 160.0f && fill_px(rulx) > 1120.0f, "no mask column at the frame edges (seams)");
}

void menu_page_edge_masks_stay_in_the_frame()
{
    // A frontend page is one picture inside the frame: its edge masks (the right bar's last 4 px slice, the edge column
    // blackers) must not move into the pillar, or the frame's own edge column stays stale and the slice is cut off.
    int32_t ulx = 316 * 4, lrx = 319 * 4;
    check(N64c::WideFill(ulx, lrx, 320, kK, N64c::WideRight, true) == N64c::WideNone && ulx == 316 * 4 &&
              lrx == 319 * 4,
          "a right edge slice stays on a menu page");
    int32_t lulx = 0, llrx = 2 * 4;
    check(N64c::WideFill(lulx, llrx, 320, kK, N64c::WideLeft, true) == N64c::WideNone && lulx == 0 && llrx == 8,
          "a left edge mask stays on a menu page");
    int32_t rulx = 316 * 4, rlrx = 319 * 4;
    check(N64c::WideFill(rulx, rlrx, 320, kK, N64c::WideRight, false) == N64c::WideRight && rulx > 316 * 4,
          "the same slice still moves out in play");
    int32_t fulx = 0, flrx = 319 * 4;
    check(N64c::WideFill(fulx, flrx, 320, kK, N64c::WideNone, true) == N64c::WideWhole && fulx < 0 && flrx > 319 * 4,
          "a full width fill on a menu page still widens");
}

void split_screen_keeps_its_panels_and_black_pillars()
{
    // Four players: panel scissors 0,0-240,178 (P1) and 240,0-479,178 (P2), each cleared by a fill of its own span.
    Area p1 = play_stretched(0, 240), p2 = play_stretched(240, 239);
    N64c::WideScissor(p1, kTarget, kK);
    N64c::WideScissor(p2, kTarget, kK);
    check(p1.x == 160 && p1.width == 480 && p2.x == 640, "the panels in the frame");
    // The panels' clears and the menus' side fills (the rumble pak screen's depth clear 0,0-283,221 drawn as colour,
    // covered by its art) are 2D content: they stay in the frame instead of painting a pillar.
    int32_t ulx = 0, lrx = 240 * 4, rulx = 240 * 4, rlrx = 479 * 4, mulx = 0, mlrx = 283 * 4;
    check(N64c::WideFill(ulx, lrx, 480, kK) == N64c::WideNone && ulx == 0 && lrx == 960, "P1's clear stays");
    check(N64c::WideFill(rulx, rlrx, 480, kK) == N64c::WideNone && rulx == 960 && rlrx == 1916, "P2's clear stays");
    check(N64c::WideFill(mulx, mlrx, 320, kK) == N64c::WideNone && mulx == 0 && mlrx == 1132, "a menu side fill stays");
    // The panels' 3D stays in its panel: no half-widened view in the pillars.
    const Area p1_3d = N64c::WideDrawScissor(p1, N64c::WideWhole, kTarget, native_box(480, 360, 0, 0, 240, 177));
    const Area p2_3d = N64c::WideDrawScissor(p2, N64c::WideWhole, kTarget, native_box(480, 360, 240, 0, 479, 177));
    check(p1_3d.x == p1.x && p1_3d.width == p1.width && p2_3d.x == p2.x && p2_3d.width == p2.width,
          "split-screen 3D stays in its panel");
    // The pillars a surface clears when the cartridge starts a new frame in it: exactly outside the frame, so an older
    // frame's hor+ view (the stale scene beside the split screen) never shows.
    check(near(N64c::WidePillar(kTarget, kK), 160.0f), "a 1280-wide surface's pillars are 160 wide");
    check(N64c::WidePillar(960.0f, 1.0f) == 0.0f, "a 4:3 surface has no pillars");
    // The level select draws a 284x222 image under scissor 0,0-283,221, one pixel short on the right: after Fast3D's
    // integer stretch the scissor meets the frame's left edge but not quite its right. Its full-width grey clear must
    // not paint one pillar alone (the grey left pillar at poll 6500).
    const float menu_ratio = 1280.0f / 284.0f;
    Area menu = { 0, 0, (uint32_t)(283.0f * menu_ratio), 222 };
    N64c::WideScissor(menu, kTarget, kK);
    int32_t gulx = 0, glrx = 283 * 4;
    const unsigned grey = N64c::WideFill(gulx, glrx, 284, kK);
    const Area menu_fill = N64c::WideDrawScissor(menu, grey, kTarget, full_scissor(284, 222));
    const bool both = menu_fill.x == 0 && menu_fill.width == 1280;
    const bool neither = menu_fill.x == menu.x && menu_fill.width == menu.width;
    check(grey == N64c::WideWhole && (both || neither), "a full-width fill never paints one pillar alone");
    // The one-player view under the full scissor still reaches both target edges (hor+).
    Area full = play_stretched(0, 479);
    N64c::WideScissor(full, kTarget, kK);
    const Area full_3d = N64c::WideDrawScissor(full, N64c::WideWhole, kTarget, full_scissor(480, 360));
    check(full_3d.x == 0 && full_3d.width == 1280, "the full-screen view is hor+");
}

void three_player_centred_panel_stays_in_the_frame()
{
    // Three players: the third panel sits centred on the bottom half (native x 120..359 of 480), touching neither edge.
    Area p3 = play_stretched(120, 240);
    N64c::WideScissor(p3, kTarget, kK);
    int32_t ulx = 120 * 4, lrx = 359 * 4;
    check(N64c::WideFill(ulx, lrx, 480, kK) == N64c::WideNone && ulx == 480 && lrx == 1436,
          "the centred panel's clear stays");
    const Area p3_3d = N64c::WideDrawScissor(p3, N64c::WideWhole, kTarget, native_box(480, 360, 120, 0, 359, 177));
    check(p3_3d.x == p3.x && p3_3d.width == p3.width, "the centred panel's 3D stays in its panel");
    check(p3.x + (int)p3.width < 1280 - 160 && p3.x > 160, "the centred panel keeps both black pillars beside it");
}

void screen_layer_is_orthographic()
{
    const float ortho[4][4] = { {0.01f, 0, 0, 0}, {0, 0.02f, 0, 0}, {0, 0, -0.5f, 0}, {-1, 1, 0, 1} };
    const float perspective[4][4] = { {1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, -1.02f, -1}, {0, 0, -2.0f, 0} };
    // Even a perspective projection whose result happens to be w == 1 is 3D: the matrix decides, not the number.
    const float perspective_w_one[4][4] = { {1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 1}, {0, 0, 0, 0} };
    check(N64c::ProjectionIsOrthographic(ortho), "an orthographic projection leaves w alone");
    check(!N64c::ProjectionIsOrthographic(perspective), "a perspective projection is not orthographic");
    check(!N64c::ProjectionIsOrthographic(perspective_w_one), "a projection that copies z into w is perspective");
    check(N64c::WideScreenLayer(true, true, true), "a triangle loaded under an orthographic projection is 2D");
    check(!N64c::WideScreenLayer(true, false, true), "a triangle with one perspective vertex is 3D");
}

void hud_elements_move_by_their_declared_anchor()
{
    // The shift is the anchor the game declared: where the draw lies, how wide it is and how many pixels sit in the
    // 3/8 and 5/8 bands decide nothing, so an element is never split between a corner and the middle.
    constexpr float pillar = 240.0f;
    check(N64c::WideHudShift(N64c::WideLeft, pillar) == -pillar, "a left anchored element moves into the left pillar");
    check(N64c::WideHudShift(N64c::WideRight, pillar) == pillar, "a right anchored element moves into the right pillar");
    check(N64c::WideHudShift(N64c::WideNone, pillar) == 0.0f, "an element with no declared anchor stays in the frame");
}

void hud_shift_follows_the_target()
{
    struct Target {
        float width, expected_pillar;
    };
    for (const auto target : { Target{ 1920, 240 }, Target{ 1440, 0 }, Target{ 2560, 560 } }) {
        const float pillar = N64c::WidePillar(target.width, target.width / 1440.0f);
        check(near(pillar, target.expected_pillar), "1080p pillar width at 1920, 1440 or 2560 pixels");
        check(near(N64c::WideHudShift(N64c::WideLeft, pillar), -target.expected_pillar),
              "left HUD shift equals the pillar");
        check(near(N64c::WideHudShift(N64c::WideRight, pillar), target.expected_pillar),
              "right HUD shift equals the pillar");
    }
}

void edge_masks_are_declared_not_guessed()
{
    constexpr uint32_t native = 480;
    // A fill on the native left edge the game did not declare as a view border is content, however narrow.
    int32_t ulx = 0, lrx = 2 * 4;
    check(N64c::WideFill(ulx, lrx, native, kK) == N64c::WideNone && ulx == 0 && lrx == 8,
          "an undeclared 2 px fill on the edge stays");
    // A declared border moves by what it is, not by how wide: a 6 px one moves like a 1 px one.
    int32_t wide_ulx = 0, wide_lrx = 6 * 4;
    check(N64c::WideFill(wide_ulx, wide_lrx, native, kK, N64c::WideLeft) == N64c::WideLeft && wide_ulx < 0 &&
              wide_lrx - wide_ulx == 6 * 4,
          "a declared border wider than the old 4 px bound still moves, keeping its width");
    // A declared border that does not lie on the edge it names (a panel's inner side) stays where the game drew it.
    int32_t inner_ulx = 240 * 4, inner_lrx = 242 * 4;
    check(N64c::WideFill(inner_ulx, inner_lrx, native, kK, N64c::WideLeft) == N64c::WideNone &&
              inner_ulx == 240 * 4 && inner_lrx == 242 * 4,
          "a view border away from the screen edge stays");
    // A border declared for the left side never moves a fill that lies on the right edge.
    int32_t right_ulx = 478 * 4, right_lrx = 479 * 4;
    check(N64c::WideFill(right_ulx, right_lrx, native, kK, N64c::WideLeft) == N64c::WideNone && right_ulx == 478 * 4,
          "a border declared left does not move a right edge fill");
}

void hud_scissors_open_toward_the_shift()
{
    const Area frame = { 240, 7, 1440, 1066 };
    const Area left = N64c::WideHudScissor(frame, -240, 1920);
    const Area right = N64c::WideHudScissor(frame, 240, 1920);
    check(left.x == 0 && left.width == 1680, "left HUD draw opens the left pillar");
    check(right.x == 240 && right.width == 1680, "right HUD draw opens the right pillar");
    check(left.y == 7 && left.height == 1066 && right.y == 7 && right.height == 1066, "HUD scissor keeps its y span");
    check(frame.x == 240 && frame.width == 1440, "draw-local HUD scissor leaves the frame scissor intact");
}

void menu_catalog_uses_owner_and_context()
{
    constexpr int native[] = {20001, 20002, 20003, 20004, 20005, 20007, 20013,
                              20017, 20018, 20020, 20021, 20022, 20023, 20028, 20031};
    constexpr int pause[] = {-1, 1, 4, 5, 6, 11, 12, 13, 14, 22, 23, 28, 29, 31, 32,
                             20001, 20002, 20003, 20004, 20005, 20007, 20013, 20017, 20020, 20022, 20023, 20028, 20031};
    for (int owner = 0; owner <= 33; ++owner) {
        const auto config = N64c::MenuConfig(N64C_MENU_MAIN, owner);
        check(config.registered && owner == config.owner && *config.name,
              "archive owner selects its own named configuration");
        const auto expected = owner <= 2 || owner == 24 ? N64c::Original : N64c::Rock;
        check(config.backdrop == expected, "the archive menu catalog distinguishes rock from title artwork");
    }
    for (int owner : native) {
        const auto config = N64c::MenuConfig(N64C_MENU_MAIN, owner);
        check(config.registered && config.owner == owner && *config.name && config.backdrop == N64c::Rock,
              "native page sits over the cartridge rock");
    }
    for (int owner : pause) {
        const auto config = N64c::MenuConfig(N64C_MENU_PAUSE, owner);
        check(config.registered && config.owner == owner && *config.name && config.backdrop == N64c::PauseRock,
              "pause page keeps the live scene unless its list draws the rock panel");
    }
    for (int owner : {0, 2, 3, 7, 8, 10, 20018, 20021})
        check(!N64c::MenuConfig(N64C_MENU_PAUSE, owner).registered, "a screen with no pause part is no pause page");
    check(!N64c::MenuConfig(N64C_MENU_MAIN, 20099).registered &&
              N64c::MenuConfig(N64C_MENU_MAIN, 20099).backdrop == N64c::Original,
          "unknown frontend keeps original art");
    check(!N64c::MenuConfig(N64C_MENU_MAIN, -1).registered, "the pause root before its page attaches is no frontend page");
    check(!N64c::MenuConfig(N64C_MENU_PAUSE, 20099).registered &&
              N64c::MenuConfig(N64C_MENU_PAUSE, 20099).backdrop == N64c::LiveWorld,
          "unknown pause keeps the world");
    check(N64c::MenuConfig(0, 20002).owner == -1 && N64c::MenuConfig(0, 20002).backdrop == N64c::LiveWorld,
          "gameplay ignores a stale owner");
    for (unsigned context : {0u, (unsigned)N64C_MENU_MAIN, (unsigned)N64C_MENU_PAUSE}) {
        for (int owner : {1, 3, 20002, 20005, 20017}) {
            for (int enhanced : {0, 1}) {
                for (int remastered : {0, 1}) {
                    for (int widescreen : {0, 1}) {
                        const bool cataloged = context == N64C_MENU_MAIN ? owner != 1
                                               : context == N64C_MENU_PAUSE && owner != 3;
                        const bool expected = cataloged && enhanced && (remastered || widescreen);
                        check(N64c::FillMenuBackdrop(N64c::MenuConfig(context, owner), enhanced, remastered,
                                                     widescreen) == expected,
                              "only a qualifying frontend page gets the rock fill, and a wide window always does");
                    }
                }
            }
        }
    }
}

void pause_rock_page_is_a_frontend_page()
{
    // A pause whose list drew the rock panel has no world behind it: it fills the pillars like a frontend page.
    check(N64c::MenuFrontendPage(N64C_MENU_MAIN, false), "a frontend context is a frontend page");
    check(N64c::MenuFrontendPage(N64C_MENU_PAUSE, true), "a pause with the rock panel is a frontend page");
    check(!N64c::MenuFrontendPage(N64C_MENU_PAUSE, false), "a pause over the live world is not");
    check(!N64c::MenuFrontendPage(0, true), "gameplay is not, whatever a stale surface drew");
    check(N64c::FillMenuBackdrop(N64c::MenuConfig(N64C_MENU_PAUSE, 1), true, false, true),
          "the pause root's rock is covered over a wide window");
    check(!N64c::FillMenuBackdrop(N64c::MenuConfig(N64C_MENU_PAUSE, 1), false, true, true),
          "a plain pause is left alone");
}

void rock_cover_fills_every_window()
{
    // The rock of the Main Menu trace: the full 284 columns, rows 18 to 201 of 222, in quarter pixels.
    N64c::MenuBackdrop rock;
    rock.first = 1;
    rock.end = 2;
    rock.top = 18 * 4;
    rock.bottom = 201 * 4;
    struct Window { uint32_t width, height; };
    for (const auto& window : {Window{1280, 720}, Window{1920, 1046}, Window{1920, 1080}, Window{960, 720},
                               Window{2560, 1080}, Window{3440, 1440}, Window{1024, 768}, Window{720, 720}}) {
        const float k = std::max(1.0f, (float)window.width / window.height / (4.0f / 3.0f));
        const auto area = N64c::MenuRockArea(rock, window.width, window.height, k);
        const auto frame = N64c::WideFrameSpan(0, (float)window.width, (float)window.width, k);
        const float painted = frame.w * 283.0f / 284.0f - 1.0f;
        check(near((float)area.x, frame.x, 0.5f) && near((float)area.width, painted, 1.0f) &&
              area.x + area.width < frame.x + frame.w - 0.5f,
              "the rock area is the centred 4:3 frame without its unpainted right column");
        check(area.y + area.height <= window.height && area.height > 0 &&
              near((float)area.height, window.height * (201 - 3 - 18) / 222.0f, 1.0f) &&
              near((float)area.y, window.height * 18 / 222.0f, 1.0f),
              "the rock area is the rock's own rows without the dark edge shading, counted from the top");
        const auto cover = N64c::MenuCoverFraction(area.width, area.height, window.width, window.height);
        // One scale on both axes: the shown part of the rock, grown by it, is exactly the window on one axis and
        // at least the window on the other. Never under, so no bar, and the same factor, so no stretch.
        const float scale_x = window.width / (cover.x * area.width), scale_y = window.height / (cover.y * area.height);
        check(near(scale_x, scale_y, 0.0005f * scale_x), "the cover zoom is uniform");
        check(cover.x <= 1.0f && cover.y <= 1.0f && (cover.x == 1.0f || cover.y == 1.0f),
              "the cover zoom never asks for more rock than there is");
        check(scale_x * area.width >= window.width - 0.01f && scale_y * area.height >= window.height - 0.01f,
              "the zoomed rock reaches every edge");
    }
    // Title, intro and legal art: the 4:3 frame and the VI rows, zoomed to cover.
    for (const auto& window : {Window{1280, 720}, Window{1920, 1046}, Window{960, 720}, Window{3440, 1440}}) {
        const bool wide = window.width > window.height * 4 / 3;
        const uint32_t frame_width = wide ? window.height * 4 / 3 : window.width;
        const N64c::PresentRect art{wide ? (window.width - frame_width) / 2 : 0, 36, frame_width, 600};
        const auto covered = N64c::CoverSource(art, window.width, window.height);
        check(covered.x >= art.x && covered.y >= art.y && covered.x + covered.width <= art.x + art.width &&
              covered.y + covered.height <= art.y + art.height, "the covered source lies inside the art");
        check(std::abs((long)covered.x * 2 + (long)covered.width - (long)art.x * 2 - (long)art.width) <= 1 &&
              std::abs((long)covered.y * 2 + (long)covered.height - (long)art.y * 2 - (long)art.height) <= 1,
              "the covered source is centred in the art");
        // Same shape as the window within one pixel of rounding, so nothing stretches and no bar is left.
        check(std::abs((double)covered.width * window.height - (double)covered.height * window.width) <=
                  (double)std::max(window.width, window.height) + 1.0,
              "the covered source has the window's shape");
        check(covered.width == art.width || covered.height == art.height, "the zoom fits one axis exactly");
    }
    const auto uncropped = N64c::CoverSource({10, 20, 400, 300}, 800, 600);
    check(uncropped.x == 10 && uncropped.y == 20 && uncropped.width == 400 && uncropped.height == 300,
          "an art with the window's shape is not cropped");
    const auto biased = N64c::CoverSource({263, 90, 1394, 915}, 1920, 1046, 0.80f);
    check(biased.y + biased.height >= 970 && biased.y <= 220,
          "vertical bias keeps the lower Press Any Button prompt clear of the bottom edge on wide windows");
    for (int owner : {0, 2})
        check(!N64c::FillOriginalPage(N64c::MenuConfig(N64C_MENU_MAIN, owner), true, true, true),
              "intro, legal text and studio logos stay whole on their own black");
    for (int owner : {1, 24})
        check(N64c::FillOriginalPage(N64c::MenuConfig(N64C_MENU_MAIN, owner), true, true, true) &&
              !N64c::FillOriginalPage(N64c::MenuConfig(N64C_MENU_MAIN, owner), false, true, true) &&
              !N64c::FillOriginalPage(N64c::MenuConfig(N64C_MENU_MAIN, owner), true, false, false),
              "title art is zoomed over the window");
    check(!N64c::FillOriginalPage(N64c::MenuConfig(N64C_MENU_MAIN, 3), true, true, true) &&
          !N64c::FillOriginalPage(N64c::MenuConfig(N64C_MENU_MAIN, 20099), true, true, true) &&
          !N64c::FillOriginalPage(N64c::MenuConfig(N64C_MENU_PAUSE, 1), true, true, true),
          "rock pages, unknown pages and pause pages take no art zoom");
    const auto same = N64c::MenuCoverFraction(400, 300, 800, 600);
    check(same.x == 1.0f && same.y == 1.0f, "a source with the window's own shape is not cropped");
    const auto wide = N64c::MenuCoverFraction(400, 300, 1600, 600);
    check(wide.x == 1.0f && near(wide.y, 0.5f, 0.0001f), "a wider window crops the rock's rows");
    const auto tall = N64c::MenuCoverFraction(400, 300, 300, 600);
    check(near(tall.x, 0.375f, 0.0001f) && tall.y == 1.0f, "a taller window crops the rock's columns");
    const auto empty = N64c::MenuCoverFraction(0, 300, 800, 600);
    check(empty.x == 1.0f && empty.y == 1.0f, "an empty source is left whole");
}

// Build 557 trace: a 284x222 surface at 1920x1080 is 1920x1110, presented to 1920x1080. The Main Menu zoom covered the
// surface's aspect (829 rows) while the Title covered the window's (807 rows), a 2.7 percent vertical scale gap.
void main_menu_zoom_covers_the_presented_window_aspect()
{
    N64c::MenuBackdrop rock;
    rock.top = N64c::kMenuWallpaperTop;
    rock.bottom = N64c::kMenuWallpaperBottom;
    const uint32_t surface_width = 1920, surface_height = 1110, window_width = 1920, window_height = 1080;
    const auto area = N64c::MenuRockArea(rock, surface_width, surface_height, 4.0f / 3.0f);
    const auto target = N64c::MenuCoverTarget(true, window_width, window_height, surface_width, surface_height);
    check(target.width == window_width && target.height == window_height, "a widescreen surface covers the window");
    const auto [visible, center] = N64c::WallpaperCoverWindow(area, target.width, target.height);
    const auto covered = N64c::CoverSource({area.x, area.y, area.width, area.height}, window_width, window_height,
                                           N64c::kMenuWallpaperBias);
    check(near(visible.y * (float)area.height, (float)covered.height, 0.01f) &&
              near(visible.x * (float)area.width, (float)covered.width, 0.01f),
          "the Main Menu shows the same rows and columns as the Title at 1920x1110 presented to 1920x1080");
    const float first = (float)area.y + (center.y - 0.5f * visible.y) * (float)area.height;
    check(near(first, (float)covered.y, 0.01f), "the Main Menu starts the wallpaper at the Title's surface row");
    const auto stale = N64c::WallpaperCoverWindow(area, surface_width, surface_height);
    check(!near(stale.visible.y * (float)area.height, (float)covered.height, 1.0f),
          "covering the surface's aspect shows more rows than the Title (the defect)");
    // Build 564 trace: at 1440x1080 (4:3, widescreen off) the 284x222 surface is 1440x1110, presented to 1440x1080.
    // Main Menu previously fell back to surface aspect 1440x1110 (1168 rock columns) while Title covered 1440x1080
    // (1200 rock columns), making Title rock narrower horizontally than Main Menu rock.
    const uint32_t surface_w43 = 1440, surface_h43 = 1110, window_w43 = 1440, window_h43 = 1080;
    const auto area43 = N64c::MenuRockArea(rock, surface_w43, surface_h43, 1.0f);
    for (bool enhanced : {true, false}) {
        const auto target43 = N64c::MenuCoverTarget(false, window_w43, window_h43, surface_w43, surface_h43, enhanced);
        check(target43.width == window_w43 && target43.height == window_h43,
              "a 4:3 menu surface covers the 1440x1080 presented window");
        const auto [vis43, ctr43] = N64c::WallpaperCoverWindow(area43, target43.width, target43.height);
        const auto cov43 = N64c::CoverSource({area43.x, area43.y, area43.width, area43.height}, window_w43, window_h43,
                                             N64c::kMenuWallpaperBias);
        check(near(vis43.x * (float)area43.width, (float)cov43.width, 0.01f) &&
                  near(vis43.y * (float)area43.height, (float)cov43.height, 0.01f),
              "Main Menu and Title show the exact same columns and rows at 1440x1110 presented to 1440x1080");
        const float left43 = (float)area43.x + (ctr43.x - 0.5f * vis43.x) * (float)area43.width;
        const float top43 = (float)area43.y + (ctr43.y - 0.5f * vis43.y) * (float)area43.height;
        check(near(left43, (float)cov43.x, 0.01f) && near(top43, (float)cov43.y, 0.01f),
              "Main Menu and Title start the wallpaper at the exact same column and row at 1440x1080");
        const float main_sx43 = (float)window_w43 / (vis43.x * (float)area43.width);
        const float title_sx43 = (float)window_w43 / (float)cov43.width;
        check(near(main_sx43, title_sx43, 1e-4f * title_sx43),
              "Main Menu and Title horizontal scale match at 1440x1080");
    }
    const auto stale43 = N64c::WallpaperCoverWindow(area43, surface_w43, surface_h43);
    const auto cov43_ref = N64c::CoverSource({area43.x, area43.y, area43.width, area43.height}, window_w43, window_h43,
                                             N64c::kMenuWallpaperBias);
    check(!near(stale43.visible.x * (float)area43.width, (float)cov43_ref.width, 1.0f),
          "covering the 1440x1110 surface aspect crops narrower than 1440x1080 Title (the 4:3 defect)");
    const auto pillar = N64c::MenuCoverTarget(false, window_width, window_height, surface_w43, surface_h43, false);
    check(pillar.width == 1440 && pillar.height == 1080,
          "non-widescreen non-enhanced on 16:9 covers the 4:3 presented frame");
    const auto fallback = N64c::MenuCoverTarget(false, 0, 0, surface_w43, surface_h43, true);
    check(fallback.width == surface_w43 && fallback.height == surface_h43,
          "missing window dimensions fall back to the surface");
}

// The Title (owners 1 and 24) and the Main Menu (owner 3) show one rock wallpaper. Going from one to the other must
// not move it: the same area, the same scale and the same vertical placement, at 16:9 and at 4:3.
void title_and_main_menu_wallpaper_stay_locked()
{
    struct Window { uint32_t width, height; };
    N64c::MenuBackdrop rock;
    rock.first = 1;
    rock.end = 2;
    rock.top = N64c::kMenuWallpaperTop;
    rock.bottom = N64c::kMenuWallpaperBottom;
    for (const auto& window : {Window{1280, 720}, Window{1920, 1080}, Window{3840, 2160}, Window{2560, 1440},
                               Window{2560, 1080}, Window{3840, 1080}, Window{1440, 1080}, Window{1024, 768},
                               Window{1600, 1200}, Window{800, 600}, Window{1000, 1000}, Window{720, 1280},
                               Window{540, 960}}) {
        const float k = ((float)window.width / window.height) / (4.0f / 3.0f);
        // The Main Menu: MenuRockArea on the rock, zoomed by the shader through WallpaperCoverWindow.
        const auto area = N64c::MenuRockArea(rock, window.width, window.height, k);
        const auto [visible, center] = N64c::WallpaperCoverWindow(area, window.width, window.height);
        const float w = (float)area.width, h = (float)area.height;
        const float main_scale_x = window.width / (visible.x * w), main_scale_y = window.height / (visible.y * h);
        // The shown part in whole texture pixels from the area's top left (v runs down from the top, as the game surface rows do).
        const float main_left = (center.x - 0.5f * visible.x) * w;
        const float main_top = (center.y - 0.5f * visible.y) * h;
        // The Title: the same area through CoverSource with the shared bias, as the presenter blits it.
        const auto covered = N64c::CoverSource({area.x, area.y, area.width, area.height}, window.width,
                                               window.height, N64c::kMenuWallpaperBias);
        const float title_scale_x = (float)window.width / covered.width;
        const float title_scale_y = (float)window.height / covered.height;
        const float title_left = (float)covered.x - (float)area.x, title_top = (float)covered.y - (float)area.y;
        check(near(main_scale_x, title_scale_x, 1e-4f * title_scale_x) &&
              near(main_scale_y, title_scale_y, 1e-4f * title_scale_y),
              "the Title and the Main Menu scale the wallpaper by exactly the same factor on both axes");
        check(near(visible.x * w, (float)covered.width, 0.01f) && near(visible.y * h, (float)covered.height, 0.01f),
              "the Title and the Main Menu show the same part of the wallpaper");
        check(near(main_top, title_top, 0.01f) && near(main_left, title_left, 0.01f),
              "the Title and the Main Menu start the wallpaper at exactly the same vertical and horizontal coordinate");
        check(near(title_top * title_scale_y, main_top * main_scale_y, 0.01f * title_scale_y),
              "the wallpaper's vertical offset on screen is identical between the Title and the Main Menu");
        // The cover still fills the window: one fitted axis, no stretch.
        check(covered.width == area.width || covered.height == area.height, "the shared zoom fits one axis exactly");
        // Horizontal placement is centred on both.
        check(std::abs((long)covered.x * 2 + (long)covered.width - (long)area.x * 2 - (long)area.width) <= 1,
              "the Title keeps the wallpaper centred like the Main Menu");
        // Press Any Button sits low: the bias gives the bottom only its small share of the slack.
        const float slack = (float)(area.height - covered.height);
        check(slack - title_top <= slack * (1.0f - N64c::kMenuWallpaperBias) + 0.5f &&
              covered.y + covered.height <= area.y + area.height,
              "the lower Press Any Button prompt stays inside the window on the Title");
    }
}

void rock_cover_follows_the_menu_art_tags()
{
    using Art = N64c::MenuArt;
    // The Main Menu's tags (US archive page 3): the rock is image 1 at rows 18 to 201, its inset is image 7 over it,
    // and the widgets drawn after are not tagged. The commands around the art are whatever the menu code wrote.
    const N64c::MenuArtTag rock_tag = {40, 130, Art::Rock, 18, 201};
    const N64c::MenuArtTag inset_tag = {130, 148, Art::Inset, 128, 201};
    const auto backdrop = N64c::MenuBackdropFromArt({rock_tag, inset_tag});
    check(backdrop && backdrop.first == 40 && backdrop.end == 130 && backdrop.top == 18 * 4 &&
          backdrop.bottom == 201 * 4, "the rock is the tagged draw, with the rows the widget covers");
    check(backdrop.inset && backdrop.layer_end == 148, "the rock copy ends with the tagged inset drawn over the rock");

    const auto bare = N64c::MenuBackdropFromArt({rock_tag});
    check(bare && !bare.inset && bare.layer_end == 130, "a rock with no inset ends the rock copy at the rock");

    check(!N64c::MenuBackdropFromArt({}), "a page with no tagged rock has no backdrop");
    check(!N64c::MenuBackdropFromArt({inset_tag}), "an inset with no rock is not a backdrop");

    // The rock is told by its tag alone: how it was drawn (any combiner, strip order or height) does not matter, so a
    // rock that covers only part of the height is still the backdrop, and the cover follows the rows the widget gave.
    const auto short_rock = N64c::MenuBackdropFromArt({{5, 9, Art::Rock, 30, 100}});
    check(short_rock && short_rock.top == 30 * 4 && short_rock.bottom == 100 * 4,
          "a rock of any height is the backdrop when the menu code tagged it");

    // An inset drawn before the rock (page 19) is under the rock: it is not the rock's inset.
    const auto under = N64c::MenuBackdropFromArt({{20, 30, Art::Inset, 128, 201}, {30, 120, Art::Rock, 18, 201}});
    check(under && !under.inset && under.layer_end == 120, "an inset drawn before the rock does not extend the copy");

    // An overlay Options page drawing its own rock over a parent page's rock: the page's own (last) rock and the inset
    // after it are the backdrop, and frame edges emitted before the layer ended are dropped.
    const auto top = N64c::MenuBackdropFromArt({{10, 100, Art::Rock, 18, 201}, {100, 118, Art::Inset, 128, 201},
                                                {160, 250, Art::Rock, 18, 201}, {250, 268, Art::Inset, 128, 201}});
    check(top && top.first == 160 && top.end == 250 && top.layer_end == 268,
          "an overlay rock drawn after a parent rock is chosen as the backdrop to cover");
    N64c::MenuFrameEdges covered;
    covered.Note(false, 2, 160);
    covered.Note(true, 282, 200);
    covered.DropBefore(top.layer_end * 8);
    check(!covered.Any(), "frame edges emitted before an opaque overlay rock are dropped");
    covered.Note(false, 2, top.layer_end * 8 + 16);
    covered.DropBefore(top.layer_end * 8);
    check(covered.left == 2 && covered.right < 0, "frame edges drawn after the rock stay active");
}
void full_wide_texrect_covers_widescreen_without_seams()
{
    int32_t ulx = 0, lrx = 284 * 4;
    int16_t dsdx = 1024;
    check(N64c::WideFullTexRect(ulx, lrx, dsdx, 284, 1.0f) == N64c::WideNone &&
          ulx == 0 && lrx == 284 * 4 && dsdx == 1024,
          "4:3 target leaves full-wide texrect unchanged");

    for (float k : { kK, (2560.0f / 1080.0f) / (4.0f / 3.0f), 5.f/3.f, 8.f/3.f, 3.f, 4.f }) {
        int32_t a_ulx = 0, a_lrx = 142 * 4;
        int16_t a_dsdx = 1024;
        int32_t b_ulx = 142 * 4, b_lrx = 284 * 4;
        int16_t b_dsdx = 1024;
        check(N64c::WideFullTexRect(a_ulx, a_lrx, a_dsdx, 284, k) == N64c::WideWhole,
              "left tile of full-wide texrect opens whole scissor");
        check(N64c::WideFullTexRect(b_ulx, b_lrx, b_dsdx, 284, k) == N64c::WideWhole,
              "right tile of full-wide texrect opens whole scissor");
        check(a_lrx == b_ulx, "adjacent full-wide tiles stitch with zero seam");
        const float left_ndc = ((float)a_ulx / (2.0f * 284.0f) - 1.0f) / k;
        const float right_ndc = ((float)b_lrx / (2.0f * 284.0f) - 1.0f) / k;
        check(near(left_ndc, -1.0f, 0.01f) && near(right_ndc, 1.0f, 0.01f),
              "full-wide tiles cover -1..+1 NDC after 1/k compression");
        check(a_dsdx == b_dsdx && near((float)a_dsdx * k, 1024.0f, 2.0f),
              "dsdx scales by 1/k so texel rate matches widened span");
    }
}

void pause_root_zoom_reads_like_the_frontend_menus()
{
    // The in match pause root and its confirmation submenus are drawn larger. Options pages and frontend pages stay 1x.
    for (unsigned context : {0u, (unsigned)N64C_MENU_MAIN, (unsigned)N64C_MENU_PAUSE}) {
        for (int owner : {-1, 1, 3, 22, 31, 32, 20001, 20005, 20013, 20016}) {
            const bool zoomed = context == N64C_MENU_PAUSE && (owner == 1 || owner == -1 || owner == 31 || owner == 32);
            const auto config = N64c::MenuConfig(context, owner);
            check(N64c::PauseRootZoom(config, true) == (zoomed ? N64C_PAUSE_PANEL_ZOOM : 1.0f),
                  "pause root and pause confirmation submenus are zoomed");
            check(N64c::PauseRootZoom(config, false) == 1.0f, "enhanced menus off keeps the cartridge size");
        }
    }
    // The cartridge's pause rows sit 44 px apart at 1080 high, the main menu's 78 px.
    const float rows = 44.0f * N64C_PAUSE_PANEL_ZOOM;
    check(rows > 74.0f && rows < 82.0f, "the zoomed rows match the main menu row pitch");

    // A scissor keeps its place on its widget: a window about the centre of a 1920x1080 target.
    struct Area {
        int16_t x, y;
        uint32_t width, height;
    };
    Area box{860, 490, 200, 100};
    N64c::MenuZoomScissor(box, 2.0f, 1920.0f, 1080.0f);
    check(box.x == 760 && box.width == 400 && box.y == 440 && box.height == 200, "scissor grows about the centre");
    Area wide{0, 0, 1920, 1080};
    N64c::MenuZoomScissor(wide, 1.75f, 1920.0f, 1080.0f);
    check(wide.x == 0 && wide.width == 1920 && wide.y == 0 && wide.height == 1080,
          "a scissor over the whole target stays inside it");
    Area unit{500, 300, 40, 40};
    N64c::MenuZoomScissor(unit, 1.0f, 1920.0f, 1080.0f);
    check(unit.x == 500 && unit.y == 300 && unit.width == 40 && unit.height == 40, "zoom one changes nothing");

    // Full-screen pause backdrop vertices snap edge to edge across both 4:3 and widescreen NDC targets.
    struct Pt { float x, y, ex, ey; };
    const Pt pts[] = {
        {-0.75f, 1.0f, -1.0f, 1.0f},
        {0.743f, 0.991f, 1.0f, 1.0f},
        {-0.75f, -0.991f, -1.0f, -1.0f},
        {0.743f, -0.991f, 1.0f, -1.0f},
    };
    for (const auto& p : pts) {
        float x = p.x, y = p.y;
        N64c::WideFullScreenVertex(x, y);
        check(x == p.ex && y == p.ey, "full-screen pause backdrop vertex snaps to NDC edge");
    }
}

void arena_preview_viewport_lands_in_its_box()
{
    // The Trial map's arena preview: Cinema_SetViewport(67, 79, 18, 128), a perspective view in a 67x79 box at
    // native x 18, row 128 with its scissor on the same box. At 16:9 (k 4/3), 21:9 and 4:3 the viewport must put
    // clip x -1 and +1 on the box edges in the centred frame and the scissor must stay on the box, never reach the
    // target edges. The box sits left of the surface centre, which is where an unwanted zoom pushes it furthest.
    struct Output {
        float width, height;
    };
    for (const Output out : {Output{1920.0f, 1080.0f}, Output{2560.0f, 1080.0f}, Output{1440.0f, 1080.0f}}) {
        const float ratio = out.width / 320.0f, k = (out.width / out.height) / (4.0f / 3.0f);
        const float target = 320.0f * ratio, native_px = ratio / k;
        const float pillar = target * (1.0f - 1.0f / k) / 2.0f;
        Area vp = {(int16_t)(18.0f * ratio), 0, (uint32_t)(67.0f * ratio), 240};
        Area scissor = vp;
        N64c::WideViewport(vp, target, k);
        N64c::WideScissor(scissor, target, k);
        const auto drawn = [&](float ndc) { return vp.x + (ndc / k + 1.0f) / 2.0f * vp.width; };
        const float left = pillar + 18.0f * native_px, right = pillar + 85.0f * native_px;
        check(near(drawn(-1.0f), left, 1.0f) && near(drawn(1.0f), right, 1.0f), "arena view edges land on its box");
        check(near((float)scissor.x, left, 1.0f) && near((float)(scissor.x + scissor.width), right, 1.0f),
              "arena scissor is its box in the frame");
        const Area wide = N64c::WideDrawScissor(scissor, N64c::WideWhole, target, native_box(320, 240, 18, 128, 85, 207));
        check(wide.x == scissor.x && wide.width == scissor.width, "arena 3D is never widened to the target edges");
        check(near(drawn(0.0f), (left + right) / 2.0f, 1.0f), "arena view centre is its box centre");
        if (k == 1.0f)
            check(vp.x == (int16_t)(18.0f * ratio) && vp.width == (uint32_t)(67.0f * ratio), "4:3 viewport is unchanged");
    }
}

void panel_3d_is_excluded_from_rock_cover()
{
    // On Trial Map Node Select, the cartridge draws the 3D arena preview before the rock strips.
    // draw_menu_cover discards writes inside g_panel_3d (preserving the whole cutout, including rows below area.y)
    // and remaps any zoomed rock UV that would sample inside the panel hole so zero 3D pixels enter the pillars.
    const N64c::MenuArea copied{240, 88, 1434, 875};
    const Area frame = {321, 73, 302, 384}, extended = {0, 73, 1920, 384};
    N64c::PanelArea panel;
    check(panel.Empty() && N64c::MenuCoverHole(copied, panel).Empty(), "no panel draw has no hole");
    N64c::NotePanelDraw(panel, frame, extended, full_scissor(284, 222));
    check(panel.Empty(), "a whole-frame 3D view that reached the target edges is no panel");
    const Area full43 = {0, 0, 956, 720};
    N64c::NotePanelDraw(panel, full43, full43, full_scissor(284, 222));
    check(panel.Empty(), "a full-frame 3D view in 4:3 is no panel");
    N64c::NotePanelDraw(panel, frame, frame, native_box(284, 222, 18, 128, 85, 207));
    check(!panel.Empty() && panel.x0 == 321 && panel.x1 == 623 && panel.y0 == 73 && panel.y1 == 457,
          "a sub-frame panel draw is noted");
    const Area second = {400, 100, 100, 100};
    N64c::NotePanelDraw(panel, second, second, native_box(284, 222, 90, 140, 130, 190));
    check(panel.x0 == 321 && panel.x1 == 623 && panel.y0 == 73 && panel.y1 == 457, "panel draws are united");

    const auto hole = N64c::MenuCoverHole(copied, panel);
    check(!hole.Empty() && hole.u0 > 0.0f && hole.u0 < 0.06f && hole.u1 > 0.26f && hole.u1 < 0.28f &&
          hole.v0 == 0.0f && hole.v1 > 0.42f && hole.v1 < 0.43f,
          "the panel hole sits in the lower-left of the copied rock with filter padding");

    N64c::PanelArea pillar{10, 100, 200, 300};
    check(N64c::MenuCoverHole(copied, pillar).Empty(), "a panel outside the copied rock has no hole");

    // The hole is the panel padded by one texel, the reach of a bilinear sample, on every side that stays inside the copy.
    const N64c::PanelArea inner{300, 200, 500, 600};
    const auto padded = N64c::MenuCoverHole(copied, inner);
    const float w = (float)copied.width, h = (float)copied.height;
    check(near(padded.u0, (300.0f - 240.0f - N64c::kLinearFilterReach) / w, 1e-6f) &&
              near(padded.u1, (500.0f - 240.0f + N64c::kLinearFilterReach) / w, 1e-6f) &&
              near(padded.v0, (200.0f - 88.0f - N64c::kLinearFilterReach) / h, 1e-6f) &&
              near(padded.v1, (600.0f - 88.0f + N64c::kLinearFilterReach) / h, 1e-6f) && N64c::kLinearFilterReach == 1.0f,
          "the hole pads the panel by exactly the linear filter's one texel reach");
}

void rock_cover_cut_keeps_the_noted_panel()
{
    // The cover's cut (MenuCoverPanelCut) of a bare rock over a Trial page whose arena preview noted its box before
    // the cover: the box keeps its unzoomed pixels and the copied rock has the same box as its hole.
    using Art = N64c::MenuArt;
    const N64c::MenuArea copied{160, 54, 956, 540};
    const N64c::PanelArea box{221, 384, 447, 621};
    const auto rock = N64c::MenuBackdropFromArt({{255, 452, Art::Rock, 18, 201}});
    const N64c::PanelArea no_opening{};
    const auto cut = N64c::MenuCoverPanelCut(rock, copied, {box}, no_opening);
    const auto hole = N64c::MenuCoverHole(copied, box);
    check(cut.keep.x0 == box.x0 && cut.keep.y0 == box.y0 && cut.keep.x1 == box.x1 && cut.keep.y1 == box.y1,
          "the noted box keeps its unzoomed pixels");
    check(!cut.hole.Empty() && cut.hole.u0 == hole.u0 && cut.hole.v0 == hole.v0 && cut.hole.u1 == hole.u1 &&
              cut.hole.v1 == hole.v1,
          "the copied rock has the noted box as its hole");
    const auto none = N64c::MenuCoverPanelCut(rock, copied, {}, no_opening);
    check(none.keep.Empty() && none.hole.Empty(), "a task with no panel cuts nothing");
    const auto bare = N64c::MenuCoverPanelCut(N64c::MenuBackdrop{}, copied, {box}, no_opening);
    check(bare.keep.Empty() && bare.hole.Empty(), "no rock, no cover, nothing to cut");
}

void trial_preview_stays_in_its_opening_under_the_inset()
{
    // The Trial catalog and the Rumble Pak notice over it (owners 10 and 25, Enhanced 16:9) draw the arena preview
    // into its box (native x 18..85, rows 128..207), then the rock (cmds 255..452), then the inset in the same box
    // (cmds 459..484), then the cover. The preview shows through the inset, so the cover must keep the box in place.
    // Dropping it zoomed the preview 4/3 about the surface centre, down and left of its console opening.
    using Art = N64c::MenuArt;
    const N64c::MenuArea copied{160, 54, 956, 540};
    const N64c::PanelArea box{221, 384, 447, 621};
    const auto rock = N64c::MenuBackdropFromArt({{255, 452, Art::Rock, 18, 201}, {459, 484, Art::Inset, 128, 201}});
    check(rock && rock.inset, "the Trial page's rock carries its inset");
    const auto cut = N64c::MenuCoverPanelCut(rock, copied, {box}, N64c::MenuOpeningArea(rock, 1280, 666, 4.0f / 3.0f));
    check(cut.keep.x0 == box.x0 && cut.keep.y0 == box.y0 && cut.keep.x1 == box.x1 && cut.keep.y1 == box.y1,
          "the arena preview keeps its place under the inset");
    check(!cut.hole.Empty(), "no zoomed rock sample reads the arena preview");
}

// The Pause Options root (screen 22) over a live match at 16:9, 1280x666 menu surface, k 4/3. Its rock (rows 18..201)
// carries the inset over the console opening (menu x 18..85, rows 128..201). For the first frames after the page
// opens, the options camera has not narrowed the match's view to its box yet: the match is drawn as a whole-frame view
// (scissor across both native edges) before the rock and notes no panel. The opening's pixels must stay in place.
// Keeping nothing zoomed the match seen through the opening 4/3 about the centre, down and left of the console.
void pause_options_opening_keeps_a_whole_frame_view_in_place()
{
    using Art = N64c::MenuArt;
    const N64c::MenuArea copied{160, 54, 956, 540};
    const auto rock = N64c::MenuBackdropFromArt({{369, 566, Art::Rock, 18, 201, 0, 284},
                                                 {566, 598, Art::Inset, 128, 201, 18, 85}});
    check(rock && rock.inset && rock.opening_left == 18 && rock.opening_right == 85 && rock.opening_top == 128 &&
              rock.opening_bottom == 201,
          "the rock carries the console opening its inset glazes");
    const auto opening = N64c::MenuOpeningArea(rock, 1280, 666, 4.0f / 3.0f);
    check(opening.x0 == 221 && opening.x1 == 447 && opening.y0 == 384 && opening.y1 == 603,
          "the opening lands on the console's box in the centred 4:3 frame (the box the camera narrows to)");
    const auto cut = N64c::MenuCoverPanelCut(rock, copied, {N64c::PanelArea{}, true}, opening);
    check(cut.keep.x0 == opening.x0 && cut.keep.y0 == opening.y0 && cut.keep.x1 == opening.x1 &&
              cut.keep.y1 == opening.y1,
          "the whole-frame view keeps its pixels in the console opening");
    check(!cut.hole.Empty(), "no zoomed rock sample reads the view in the opening");
    const auto still = N64c::MenuCoverPanelCut(rock, copied, {N64c::PanelArea{}, false}, opening);
    check(still.keep.Empty() && still.hole.Empty(), "with no 3D view behind it the opening zooms with its rock");
    // On its way down to the box the camera's view (160,0 to 726,442 on one frame) covers only the top of the opening.
    const N64c::PanelArea easing{160, 0, 726, 442};
    const auto eased = N64c::MenuCoverPanelCut(rock, copied, {easing, false}, opening);
    check(eased.keep.x0 == 160 && eased.keep.y0 == 0 && eased.keep.x1 == 726 && eased.keep.y1 == opening.y1,
          "the easing view and the whole opening under it stay in place");
    const N64c::PanelArea box{221, 384, 447, 621};
    const auto narrowed = N64c::MenuCoverPanelCut(rock, copied, {box, true}, opening);
    check(narrowed.keep.x0 == box.x0 && narrowed.keep.y0 == box.y0 && narrowed.keep.x1 == box.x1 &&
              narrowed.keep.y1 == box.y1,
          "once the camera narrows, the noted box (which holds the opening) is what stays in place");
    const auto bare = N64c::MenuBackdropFromArt({{369, 566, Art::Rock, 18, 201, 0, 284}});
    check(N64c::MenuOpeningArea(bare, 1280, 666, 4.0f / 3.0f).Empty(), "a rock with no inset has no opening");
}

// A Pause Options page (Video, owner 20002, a solid backdrop) over the live match: the TAB page under it is hidden, yet
// the options camera still draws the match into the box (221,384 to 447,621), and the page's rock carries its inset.
// Keeping the box left a stale tile of unzoomed rock and the black rows 201..207 of the box over the page.
void solid_pause_options_page_keeps_no_3d_box()
{
    using Art = N64c::MenuArt;
    const N64c::MenuArea copied{160, 54, 956, 540};
    const N64c::PanelArea box{221, 384, 447, 621};
    const auto rock = N64c::MenuBackdropFromArt({{811, 1008, Art::Rock, 18, 201, 0, 284},
                                                 {1008, 1040, Art::Inset, 128, 201, 18, 85}});
    const auto opening = N64c::MenuOpeningArea(rock, 1280, 666, 4.0f / 3.0f);
    const auto boxed = N64c::MenuCoverPanelCut(rock, copied, {box, false, true}, opening);
    check(boxed.keep.Empty() && !boxed.hole.Empty(), "a solid page covers the box without sampling its pixels");
    const auto whole = N64c::MenuCoverPanelCut(rock, copied, {N64c::PanelArea{}, true, true}, opening);
    check(whole.keep.Empty() && !whole.hole.Empty(), "a solid page excludes the inset from its wallpaper");
    const auto phone = N64c::MenuOpeningArea(rock, 2400, 1110, 5.f / 3.f);
    const auto options = N64c::MenuCoverPanelCut(rock, {480, 90, 1435, 900}, {{}, false, true}, phone);
    check(options.keep.Empty() && options.hole.u0 < 0.064f && options.hole.u1 > 0.299f,
          "Options hides the red inset even without a noted preview");
    check(n64c_screen_find(20002)->needs & N64C_NEEDS_SOLID_BACKDROP, "Video options is a solid backdrop");
    check(!(n64c_screen_find(25)->needs & N64C_NEEDS_SOLID_BACKDROP),
          "Screen 25 leaves underlying Multiplayer and Trials 3D setup previews uncovered");
    check(n64c_screen_find(22)->needs & N64C_NEEDS_SOLID_BACKDROP,
          "Screen 22 is registered with a solid rock backdrop, which a pause never draws");
    // In a pause no page covers the level, as on the cartridge: Tabbed options and the port's Video options show it
    // through their door windows. The same Video options in the frontend keeps its solid rock.
    check(!(N64c::MenuConfig(N64C_MENU_PAUSE, 22).needs & N64C_NEEDS_SOLID_BACKDROP) &&
              !(N64c::MenuConfig(N64C_MENU_PAUSE, 20002).needs & N64C_NEEDS_SOLID_BACKDROP) &&
              (N64c::MenuConfig(N64C_MENU_MAIN, 20002).needs & N64C_NEEDS_SOLID_BACKDROP) &&
              (N64c::MenuConfig(N64C_MENU_PAUSE, 22).needs & N64C_NEEDS_OVERLAY_CHILDREN),
          "a pause page leaves the level in view and a frontend page keeps its solid rock");
    check(!(n64c_screen_find(20)->needs & N64C_NEEDS_SOLID_BACKDROP) &&
              !(n64c_screen_find(13)->needs & N64C_NEEDS_SOLID_BACKDROP) &&
              !(n64c_screen_find(10)->needs & N64C_NEEDS_SOLID_BACKDROP),
          "Multiplayer setup, Sound overlay and Trial catalog still show their 3D preview box");
    // Quickmatch opens Screen 25 with no 3D view behind it, so MenuCoverPanelCut still covers cleanly without SOLID_BACKDROP.
    const auto qm_no_3d = N64c::MenuCoverPanelCut(rock, copied, {N64c::PanelArea{}, false, false}, opening);
    check(qm_no_3d.keep.Empty() && qm_no_3d.hole.Empty(),
          "Screen 25 with no 3D view behind it (Quickmatch) keeps full rock cover without N64C_NEEDS_SOLID_BACKDROP");
}

// The frame bars a page draws after its rock layer, as the renderer keeps them (DropBefore the layer's end).
N64c::MenuFrameEdges console_after(size_t layer_end_bytes, bool console)
{
    N64c::MenuFrameEdges edges;
    if (console) {
        edges.Note(false, 2, layer_end_bytes + 64);
        edges.Note(true, 282, layer_end_bytes + 96);
    }
    edges.DropBefore(layer_end_bytes);
    return edges;
}

// An Enhanced Menus solid page copies its rock with the inset that plugs the console opening, at the rock's own opacity
// (Widget_DrawImageWidget). The copy is whole rock, so the cover cuts no hole. 5e6319cdb copied the rock alone: its open
// console hole carried a parent page's pane and rows (two black boxes on main menu Options) and the paused match (the
// arena left of the Pause Options frame) into the zoomed wallpaper.
void solid_page_cover_copies_the_plugged_rock()
{
    using Art = N64c::MenuArt;
    const auto drawn = N64c::MenuBackdropFromArt({{811, 1008, Art::Rock, 18, 201, 0, 284},
                                                  {1008, 1040, Art::Inset, 128, 201, 18, 85}});
    const auto frameless = N64c::SolidBackdrop(drawn, console_after(drawn.layer_end * 8, false));
    check(frameless.layer_end == 1040 && frameless.inset && frameless.plugged,
          "a frameless solid page's cover copies the rock and the inset that plugs it");
    check(!frameless.console_pane, "a frameless solid page paints no console pane");
    check(N64c::MenuConsolePaneArea(frameless, 2400, 1080, 5.0f / 3.0f).Empty(),
          "the frameless page's lower left quadrant holds no pane");
    for (const bool whole_view : {false, true}) {
        const auto cut = N64c::MenuCoverPanelCut(frameless, {480, 90, 1435, 876}, {{}, whole_view, true},
                                                 N64c::MenuOpeningArea(frameless, 2400, 1080, 5.0f / 3.0f));
        check(cut.keep.Empty() && cut.hole.Empty(), "the plugged rock is zoomed whole: no kept box and no hole");
    }
    const auto framed = N64c::SolidBackdrop(drawn, console_after(drawn.layer_end * 8, true));
    check(framed.plugged && framed.console_pane, "a solid page framed by the console paints its lower left pane");
    N64c::MenuFrameEdges before;
    before.Note(false, 2, 100);
    before.DropBefore(drawn.layer_end * 8);
    check(!N64c::SolidBackdrop(drawn, before).console_pane,
          "an overlay page whose rock covers the parent's console paints no pane of it");
    const auto bare = N64c::MenuBackdropFromArt({{811, 1008, Art::Rock, 18, 201, 0, 284}});
    const auto bare_solid = N64c::SolidBackdrop(bare, console_after(bare.layer_end * 8, true));
    check(!bare_solid.plugged && !bare_solid.console_pane, "a rock with no inset is neither plugged nor paned");
    // Enhanced Menus off keeps the cartridge's inset opacity: the opening is cut out of the samples as before.
    const auto original = N64c::MenuCoverPanelCut(drawn, {480, 90, 1435, 876}, {{}, true, true},
                                                  N64c::MenuOpeningArea(drawn, 2400, 1080, 5.0f / 3.0f));
    check(original.keep.Empty() && !original.hole.Empty(), "an unplugged solid page still excludes its opening");
}

// The console pane spans the whole lower left opening of the metal console at every aspect: the inset's columns and
// top, down to the bottom rail, one menu pixel and more under the metal on each side. 5e6319cdb painted the inset's box
// alone, rows 128 to 201, so zoomed rock showed between it and the rail at row 209.5.
void console_pane_spans_the_whole_lower_left_opening()
{
    using Art = N64c::MenuArt;
    const auto drawn = N64c::MenuBackdropFromArt({{811, 1008, Art::Rock, 18, 201, 0, 284},
                                                  {1008, 1040, Art::Inset, 128, 201, 18, 85}});
    const auto rock = N64c::SolidBackdrop(drawn, console_after(drawn.layer_end * 8, true));
    struct Window {
        uint32_t w, h;
    };
    for (const Window& window : {Window{1440, 1080}, Window{1920, 1080}, Window{2400, 1080}, Window{2520, 1080},
                                 Window{2400, 1110}}) {
        const float k = N64c::WideScaleX(window.w, window.h);
        const auto pane = N64c::MenuConsolePaneArea(rock, window.w, window.h, k);
        const auto opening = N64c::MenuOpeningArea(rock, window.w, window.h, k);
        const auto rows = N64c::MenuRowsOf(window.h, k);
        const auto frame = N64c::WideFrameSpan(0.0f, (float)window.w, (float)window.w, std::max(k, 1.0f));
        const float column = frame.w / 284.0f;
        check(!pane.Empty(), "the framed solid page has a console pane");
        check(pane.x0 < opening.x0 && pane.x1 > opening.x1 && pane.y0 < opening.y0,
              "the pane reaches under the console's metal beside and above the opening");
        check((float)pane.y1 >= rows.origin + rows.pitch * 211.0f, "the pane reaches under the bottom rail at 209.5");
        check((float)pane.y1 <= rows.origin + rows.pitch * 213.0f, "the pane stays inside the bottom rail");
        check(near((float)pane.x0, frame.x + 17.0f * column, 1.0f) && near((float)pane.x1, frame.x + 86.0f * column, 1.0f),
              "the pane sits in the centred console at every aspect");
    }
    check(N64c::kConsolePaneLit[0] > N64c::kConsolePaneLit[1] && N64c::kConsolePaneLit[1] > N64c::kConsolePaneLit[2] &&
              N64c::kConsolePaneDark[0] < 0.02f,
          "the pane's scanlines are dark amber over near black, as the OPTIONS pane");
}

// The Pause Options tab page (owner 22) at every aspect: the cover zooms the plugged rock whole, so no 3D shows in the
// left wing and no mirrored fill is cut, the frame and its side bars sit centred, and the rock covers the whole
// presented window so no row of the frame is left for a black bar.
void pause_options_frames_cleanly_at_every_aspect()
{
    using Art = N64c::MenuArt;
    const auto drawn = N64c::MenuBackdropFromArt({{811, 1008, Art::Rock, 18, 201, 0, 284},
                                                  {1008, 1040, Art::Inset, 128, 201, 18, 85}});
    check(drawn.inset && drawn.layer_end == 1040, "the cartridge's page carries its inset after the rock");
    const auto rock = N64c::SolidBackdrop(drawn, console_after(drawn.layer_end * 8, true));
    check(rock && rock.inset && rock.plugged && rock.layer_end == 1040,
          "a solid page's cover copies the rock with the inset that plugs it");
    check(n64c_screen_find(22)->pause == N64C_PAUSE_PAGE && (n64c_screen_find(22)->needs & N64C_NEEDS_SOLID_BACKDROP),
          "the pause Tabbed options page is a solid pause page");
    struct Window {
        uint32_t w, h;
        const char* name;
    };
    for (const Window& window : {Window{1440, 1080, "4:3"}, Window{1920, 1080, "16:9"}, Window{2400, 1080, "20:9"},
                                 Window{2520, 1080, "21:9"}}) {
        const float k = N64c::WideScaleX(window.w, window.h);
        const auto cut = N64c::MenuCoverPanelCut(rock, {0, 0, window.w, window.h}, {{}, true, true},
                                                 N64c::MenuOpeningArea(drawn, window.w, window.h, k));
        check(cut.keep.Empty() && cut.hole.Empty(), "no kept panel and no mirrored hole in the pause options cover");
        const auto pass = N64c::PlanMenuCover(rock, window.w, window.h, k,
                                              N64c::MenuCoverTarget(true, window.w, window.h, window.w, window.h),
                                              {{}, true, true});
        check(pass && pass.cut.keep.Empty() && pass.cut.hole.Empty() && !pass.pane.Empty(),
              "the planned pause options cover zooms the whole plugged rock and paints the console pane");
        const auto frame = N64c::WideFrameSpan(0.0f, (float)window.w, (float)window.w, k);
        check(near(frame.x * 2.0f + frame.w, (float)window.w, 1.0f), "the 4:3 frame is centred in the window");
        const auto area = N64c::MenuRockArea(rock, window.w, window.h, k);
        check(near((float)area.x * 2.0f + (float)area.width, (float)window.w, 2.0f + (float)window.w / 284.0f),
              "the rock fills the frame about the window centre");
        const auto sides = N64c::MenuFrameSidesFor(
            [] {
                N64c::MenuFrameEdges edges;
                edges.Note(false, 2);
                edges.Note(true, 282);
                return edges;
            }(),
            window.w, window.h, k, 22);
        if (k > 1.0f) {
            check(sides.left && sides.right, "both metal side bars composite at a wide aspect");
            const float left_inside = (float)(sides.left.x + sides.left.w) - frame.x;
            const float right_inside = (frame.x + frame.w) - (float)sides.right.x;
            check(near(left_inside, right_inside, 1.0f) || sides.left.w == sides.right.w,
                  "the side bars overlap the frame by the same width on both sides");
        } else {
            check(!sides, "4:3 composites no side bars");
        }
        const auto target = N64c::MenuCoverTarget(true, window.w, window.h, window.w, window.h);
        check(target.width == window.w && target.height == window.h, "the cover target is the whole window");
        const auto kept = N64c::WallpaperCoverWindow(area, target.width, target.height);
        check(kept.visible.x > 0.0f && kept.visible.x <= 1.0f && kept.visible.y > 0.0f && kept.visible.y <= 1.0f,
              "the wallpaper zoom covers the window with no bar on either axis");
    }
}

} // namespace

void metallic_console_sides_composite_over_rock_outside()
{
    N64c::MenuFrameEdges edges;
    check(!edges.Any(), "empty frame edges report no metallic frame");
    edges.Note(false, 2);
    edges.Note(true, 282);
    check(edges.left == 2 && edges.right == 282, "settled metallic bars record native edges 2 and 282");

    // 4:3 target has no pillars: nothing is composited.
    check(!N64c::MenuFrameSidesFor(edges, 1440, 1080, 1.0f, 7), "4:3 target composites no side asset");
    check(!N64c::MenuFrameSidesFor(N64c::MenuFrameEdges{}, 1920, 1080, kK, 7), "no reported edge composites nothing");

    // 1920x1080 (16:9): the frame is [240..1680]. The left asset's column 320 lies on column 240, so it starts at
    // -80. The right asset's column 80 lies on column 1680, so it starts at 1600 and ends at 2000.
    const auto wide = N64c::MenuFrameSidesFor(edges, 1920, 1080, 4.0f / 3.0f, 7);
    check(bool(wide.left) && bool(wide.right), "16:9 composites both outer edges");
    check(wide.left.asset == N64c::MenuFrameAsset::Left && wide.left.x == -80 && wide.left.w == 400,
          "the left asset's column 320 lies on screen column 240");
    check(wide.right.x == 1600 && wide.right.w == 400, "the right asset's column 80 lies on screen column 1680");
    check(wide.left.fill_w == 0 && wide.right.fill_w == 0, "a 16:9 target needs no extra darkening beyond the assets");

    // The right bar is wide on Character Select and Equipment Select, narrow on every other framed menu.
    check(wide.right.asset == N64c::MenuFrameAsset::RightWide, "character select takes the wide right asset");
    check(N64c::MenuFrameSidesFor(edges, 1920, 1080, 4.0f / 3.0f, 8).right.asset == N64c::MenuFrameAsset::RightWide,
          "equipment select takes the wide right asset");
    for (int owner : {10, 15, 16, 20, 21, 22, 23}) {
        const auto narrow = N64c::MenuFrameSidesFor(edges, 1920, 1080, 4.0f / 3.0f, owner);
        check(narrow.right.asset == N64c::MenuFrameAsset::RightNarrow && narrow.left.asset == N64c::MenuFrameAsset::Left,
              "the asymmetric pages take the narrow right asset and the same left asset");
    }

    // Nothing is smeared: the rock outside is the cover's, and the assets reach no further than their own width.
    check(wide.left.x + wide.left.w == 320 && wide.right.x >= 1600, "the assets stay at the console's edges");

    // 21:9 ultrawide 2560x1080: the frame is [560..2000]. The assets end 240 columns in from each side, and the
    // columns beyond them take the same 0.38 black.
    const float kUltra = (2560.0f / 1080.0f) / (4.0f / 3.0f);
    const auto ultra = N64c::MenuFrameSidesFor(edges, 2560, 1080, kUltra, 7);
    check(ultra.left.x == 240 && ultra.left.fill_x == 0 && ultra.left.fill_w == 240,
          "ultrawide carries the darkening outward beyond the left asset");
    check(ultra.right.x == 1920 && ultra.right.fill_x == 2320 && ultra.right.fill_w == 240,
          "ultrawide carries the darkening outward beyond the right asset");
    check(N64c::kFrameFillAlpha == 0.38f, "the beyond fill is the assets' own 0.38 black");

    // Sizes scale with the 4:3 frame: at 2560x1440 the frame is [320..2240] and the assets are 1.333 times larger.
    const auto big = N64c::MenuFrameSidesFor(edges, 2560, 1440, 4.0f / 3.0f, 7);
    check(big.left.w == 533 && big.left.x == 320 - 427 && big.right.x == 2240 - 107,
          "a taller target scales the assets with the frame");

    // Single-side frame edge composites only the reported side.
    N64c::MenuFrameEdges left_only;
    left_only.Note(false, 2);
    const auto one = N64c::MenuFrameSidesFor(left_only, 1920, 1080, 4.0f / 3.0f, 7);
    check(bool(one.left) && !bool(one.right), "single-side frame edge composites only that side");
}

void rock_pages_paint_their_frame_with_enhanced_menus_off()
{
    // Every frontend Rock page (owners 3..33 and the native 20001..20021) zooms the rock over its whole surface in
    // every mode, so Game Options (20005) with Enhanced Menus off is no shrunken picture in a black border.
    size_t rock_pages = 0;
    for (int owner = 0; owner <= 20028; owner = owner == 33 ? 20001 : owner + 1) {
        const auto config = N64c::MenuConfig(N64C_MENU_MAIN, owner);
        if (!config.registered || config.backdrop != N64c::Rock)
            continue;
        ++rock_pages;
        for (int enhanced : {0, 1}) {
            check(N64c::FillMenuFrame(config, enhanced), "a rock page paints its frame, Enhanced Menus on or off");
        }
        check(N64c::MenuFrontendPage(N64C_MENU_MAIN, false), "a rock page is a frontend page with no rock found yet");
    }
    check(rock_pages > 40, "the catalog still holds every rock page");
    const auto& game_options = N64c::MenuConfig(N64C_MENU_MAIN, 20005);
    check(game_options.backdrop == N64c::Rock && N64c::FillMenuFrame(game_options, false) &&
              !N64c::FillMenuBackdrop(game_options, false, true, true),
          "Game Options with Enhanced Menus off gets the frame fill though not the window wide fill");
    check(N64c::FillMenuFrame(N64c::MenuConfig(N64C_MENU_MAIN, 3), false), "the main menu paints its frame when off");
    check(N64c::FillMenuFrame(N64c::MenuConfig(N64C_MENU_PAUSE, 1), true) &&
              !N64c::FillMenuFrame(N64c::MenuConfig(N64C_MENU_PAUSE, 1), false),
          "a pause rock page paints its frame only when enhanced, plain pause is left alone");
    for (int owner : {1, 24}) {
        const auto& page = N64c::MenuConfig(N64C_MENU_MAIN, owner);
        check(N64c::CropOriginalPage(page) && !N64c::FillMenuFrame(page, false) && !N64c::FillMenuFrame(page, true),
              "title and press any button crop their art instead of zooming a rock");
    }
    check(!N64c::FillMenuFrame(N64c::MenuConfig(N64C_MENU_MAIN, 0), false) &&
              !N64c::FillMenuFrame(N64c::MenuConfig(N64C_MENU_MAIN, 20099), false) &&
              !N64c::FillMenuFrame(N64c::MenuConfig(0, 20005), false),
          "legal text, unknown pages and gameplay are left alone");
}

void full_window_clear_covers_the_drawable()
{
    for (const auto& size : {std::pair{1920u, 1080u}, std::pair{1280u, 720u}, std::pair{720u, 720u},
                             std::pair{3440u, 1440u}}) {
        const auto box = N64c::FullWindowClear(size.first, size.second);
        check(box.x == 0 && box.y == 0 && box.width == size.first && box.height == size.second,
              "the per frame clear covers the whole drawable, never a scissor or a pillar box");
        const auto fit = N64c::FitPresentation(size.first, size.second, false, false, true);
        check(fit.x + fit.width <= box.width && fit.y + fit.height <= box.height,
              "the presented frame lies inside the cleared drawable, its bars are the clear colour");
    }
}

void original_page_crops_the_vi_overscan_border_in_both_modes()
{
    const auto title = N64c::MenuConfig(N64C_MENU_MAIN, 1);
    const auto press = N64c::MenuConfig(N64C_MENU_MAIN, 24);
    const auto legal = N64c::MenuConfig(N64C_MENU_MAIN, 0);
    check(N64c::CropOriginalPage(title) && N64c::CropOriginalPage(press) && !N64c::CropOriginalPage(legal),
          "the title and press any button art are cropped, legal text is not");
    check(!N64c::FillOriginalPage(title, false, true, true) && N64c::FillOriginalPage(title, true, false, true),
          "Enhanced Menus off crops without filling the window, on fills it");
}

// The Escape fade and the Controller Pak page drew with the cartridge's scissor 0,0-(W-1),(H-1): Fast3D keeps one native
// row out of it, so the bottom rows (1075 to 1079 at 1080) showed the rock beneath. A full-screen fill and the Pak page
// reach the bottom; any other draw keeps its scissor.
void full_screen_fill_reaches_the_bottom_row()
{
    // 480x360 native on a 1080 high target: one native row is 3 target rows, the scissor stops at y 3 from the bottom.
    check(N64c::WideFillReachesBottom(0, 0, 480 * 4, 360 * 4, 480, 360), "the fade rectangle spans the whole screen");
    check(N64c::WideFillReachesBottom(-1024, -1024, 2048, 2048, 480, 360), "Fast3D's widened full-screen fill spans it too");
    check(!N64c::WideFillReachesBottom(0, 0, 480 * 4, 180 * 4, 480, 360), "a fill ending above the bottom does not");
    check(!N64c::WideFillReachesBottom(0, 8 * 4, 480 * 4, 360 * 4, 480, 360), "a fill starting below the top does not");
    check(!N64c::WideFillReachesBottom(0, 0, 100 * 4, 360 * 4, 480, 360), "a narrow fill does not");
    Area game = { 0, 3, 1920, 1077 };
    N64c::WideBottomRow(game, full_scissor(480, 360), false, 1080.0f);
    check(game.y == 0 && game.height == 1080 && game.width == 1920, "the 360 row scissor reaches rows 1075 to 1079");
    // 320x240 native: a native row is 4.5 target rows.
    Area small = { 0, 5, 1440, 1075 };
    N64c::WideBottomRow(small, full_scissor(320, 240), false, 1080.0f);
    check(small.y == 0 && small.height == 1080, "the 240 row scissor reaches the bottom too");
    Area inner = { 0, 300, 1920, 780 };
    N64c::WideBottomRow(inner, native_box(480, 360, 0, 100, 479, 200), false, 1080.0f);
    check(inner.y == 300 && inner.height == 780, "a scissor well above the bottom stays");
    Area whole = { 0, 0, 1920, 1080 };
    N64c::WideBottomRow(whole, full_scissor(480, 360), false, 1080.0f);
    check(whole.y == 0 && whole.height == 1080, "a scissor already at the bottom stays");
    // The game framebuffer counts y down from the top: the scissor starts at 0 and ends 3 rows short of 1080.
    Area top_down = { 0, 0, 1920, 1077 };
    N64c::WideBottomRow(top_down, full_scissor(480, 360), true, 1080.0f);
    check(top_down.y == 0 && top_down.height == 1080, "a top down scissor reaches rows 1075 to 1079");
    Area top_small = { 0, 0, 1440, 1075 };
    N64c::WideBottomRow(top_small, full_scissor(320, 240), true, 1080.0f);
    check(top_small.height == 1080, "a top down 240 row scissor reaches the bottom");
    Area top_panel = { 0, 0, 1920, 900 };
    N64c::WideBottomRow(top_panel, native_box(480, 360, 0, 0, 479, 300), true, 1080.0f);
    check(top_panel.height == 900, "a top down scissor well short of the bottom stays");
    Area top_full = { 0, 0, 1920, 1080 };
    N64c::WideBottomRow(top_full, full_scissor(480, 360), true, 1080.0f);
    check(top_full.height == 1080, "a top down scissor at the bottom stays");
}

// At 1440x1080 (4:3, k = 1) the 284x222 menu scissor 0,0 to 283,221 truncates to width 1434 (6 px short of 1440).
// Full-screen fills must extend both scissor x and y to cover x 1434 to 1439 and the bottom row at 4:3 and 16:9.
void full_screen_fill_covers_right_edge_at_four_by_three_and_widescreen()
{
    struct Target {
        float width, height;
    };
    for (const Target out : { Target{ 1440.0f, 1080.0f }, Target{ 1920.0f, 1080.0f },
                              Target{ 960.0f, 720.0f }, Target{ 1280.0f, 720.0f } }) {
        const float ratio_x = out.width / 284.0f, ratio_y = out.height / 222.0f;
        const float k = (out.width / out.height) / (4.0f / 3.0f);
        Area scissor = { 0, 0, (uint32_t)(283.0f * ratio_x), (uint32_t)(221.0f * ratio_y) };
        N64c::WideScissor(scissor, out.width, k);
        int32_t ulx = 0, lrx = 283 * 4;
        const unsigned wide = N64c::WideFill(ulx, lrx, 284, k, N64c::WideNone, true);
        check(wide == N64c::WideWhole, "full-screen menu fill returns WideWhole at 4:3 and 16:9");
        const float left_ndc = ((float)ulx / (2.0f * 284.0f) - 1.0f) / k;
        const float right_ndc = ((float)lrx / (2.0f * 284.0f) - 1.0f) / k;
        check(left_ndc <= -1.0f && right_ndc >= 1.0f, "full-screen menu fill quad covers left to right edge");
        Area drawn = N64c::WideDrawScissor(scissor, wide, out.width, full_scissor(284, 222));
        N64c::WideBottomRow(drawn, full_scissor(284, 222), true, out.height);
        check(drawn.x == 0 && drawn.width == (uint32_t)out.width,
              "full-screen menu scissor covers the rightmost native column");
        check(drawn.y == 0 && drawn.height == (uint32_t)out.height,
              "full-screen menu scissor covers the bottom native row");
    }
    // A narrower panel scissor at 1440x1080 must stay clipped to its own width.
    const Area panel = { 0, 0, 720, 1080 };
    const Area kept = N64c::WideDrawScissor(panel, N64c::WideWhole, 1440.0f, native_box(284, 222, 0, 0, 142, 221));
    check(kept.x == 0 && kept.width == 720, "sub-frame scissor at 1440x1080 does not widen");
}

// Whether a draw reaches the frame edges is decided by the cartridge's own scissor, never by how close Fast3D's
// truncated area comes to the edge, so it holds at every render scale step (n64c_world_scale percents).
void edge_reach_does_not_depend_on_the_render_scale()
{
    for (float percent : {25.0f, 33.0f, 50.0f, 67.0f, 75.0f, 100.0f, 133.0f, 150.0f, 200.0f}) {
        const float width = std::floor(1920.0f * percent / 100.0f), height = std::floor(1080.0f * percent / 100.0f);
        const float k = (width / height) / (4.0f / 3.0f), ratio = width / 284.0f;
        Area full = {0, 0, (uint32_t)(283.0f * ratio), 1};
        N64c::WideScissor(full, width, k);
        const Area wide = N64c::WideDrawScissor(full, N64c::WideWhole, width, full_scissor(284, 222));
        check(wide.x == 0 && wide.width == (uint32_t)width, "the cartridge's full scissor reaches both edges at every scale");
        // One native column in from either edge, the truncated area can lie within a pixel of the frame edge. It is
        // still a scissor the cartridge did not set to the edge, so it is never widened.
        Area inset = {(int16_t)ratio, 0, (uint32_t)(282.0f * ratio), 1};
        N64c::WideScissor(inset, width, k);
        const Area kept = N64c::WideDrawScissor(inset, N64c::WideWhole, width, native_box(284, 222, 1, 0, 283, 221));
        check(kept.x == inset.x && kept.width == inset.width, "a scissor one column off the left edge is not widened");
    }
}

// The Options menu frame on a 284x222 menu page must reach both top (y = 0) and bottom (y = target_h) edges
// with zero pixel gap at both 4:3 and 16:9 under the menu-page scissor.
void menu_page_frame_covers_top_and_bottom_edges_at_4_3_and_16_9()
{
    struct Target {
        float width, height;
    };
    for (const Target out : { Target{ 1440.0f, 1080.0f }, Target{ 1920.0f, 1080.0f },
                              Target{ 960.0f, 720.0f }, Target{ 1280.0f, 720.0f } }) {
        const float ratio_x = out.width / 284.0f, ratio_y = out.height / 222.0f;
        const float k = (out.width / out.height) / (4.0f / 3.0f);
        const uint32_t truncated_h = (uint32_t)(221.0f * ratio_y);
        check(truncated_h < (uint32_t)out.height, "cartridge 221-row scissor stops short before WideBottomRow");
        Area top_down = { 0, 0, (uint32_t)(283.0f * ratio_x), truncated_h };
        N64c::WideScissor(top_down, out.width, k);
        N64c::WideBottomRow(top_down, full_scissor(284, 222), true, out.height);
        check(top_down.y == 0 && top_down.height == (uint32_t)out.height,
              "top-down menu-page scissor covers y=0..height with zero gap at 4:3 and 16:9");
        Area bottom_up = { 0, (int16_t)(out.height - (float)truncated_h), (uint32_t)(283.0f * ratio_x), truncated_h };
        N64c::WideScissor(bottom_up, out.width, k);
        N64c::WideBottomRow(bottom_up, full_scissor(284, 222), false, out.height);
        check(bottom_up.y == 0 && bottom_up.height == (uint32_t)out.height,
              "bottom-up menu-page scissor covers y=0..height with zero gap at 4:3 and 16:9");
    }
    check(N64c::MenuFrontendPage(N64C_MENU_PAUSE, true), "pause Options rock page enables wide_menu_page");
    check(N64c::MenuFrontendPage(N64C_MENU_MAIN, true), "frontend Options rock page enables wide_menu_page");
    const N64cScreen* sound_screen = n64c_screen_find(6);
    check(sound_screen && (sound_screen->needs & N64C_NEEDS_SOLID_BACKDROP) &&
              sound_screen->backdrop == N64C_BACKDROP_ROCK && sound_screen->pause == N64C_PAUSE_PAGE,
          "Sound Options (Screen 6) uses the solid rock backdrop consistently when opened from Pause");
}

void title_cover_fade_tracks_full_screen_fills_and_blends()
{
    using namespace N64c;
    // Helper matching LUS interpreter.cpp color_comb/alpha_comb bit layout.
    const auto pack_combine = [](uint32_t rA, uint32_t rB, uint32_t rC, uint32_t rD,
                                 uint32_t aA, uint32_t aB, uint32_t aC, uint32_t aD,
                                 uint32_t rA2 = 0, uint32_t rB2 = 0, uint32_t rC2 = 0, uint32_t rD2 = 0,
                                 uint32_t aA2 = 0, uint32_t aB2 = 0, uint32_t aC2 = 0, uint32_t aD2 = 0) -> uint64_t {
        const uint32_t c1 = (rA & 0xfu) | ((rB & 0xfu) << 4) | ((rC & 0x1fu) << 8) | ((rD & 7u) << 13);
        const uint32_t al1 = (aA & 7u) | ((aB & 7u) << 3) | ((aC & 7u) << 6) | ((aD & 7u) << 9);
        const uint32_t c2 = (rA2 & 0xfu) | ((rB2 & 0xfu) << 4) | ((rC2 & 0x1fu) << 8) | ((rD2 & 7u) << 13);
        const uint32_t al2 = (aA2 & 7u) | ((aB2 & 7u) << 3) | ((aC2 & 7u) << 6) | ((aD2 & 7u) << 9);
        return (uint64_t)c1 | ((uint64_t)al1 << 16) | ((uint64_t)c2 << 28) | ((uint64_t)al2 << 44);
    };
    constexpr uint32_t kCyc1 = 0u << 20;
    constexpr uint32_t kCyc2 = 1u << 20;
    constexpr uint32_t kCycCopy = 2u << 20;
    constexpr uint32_t kCycFill = 3u << 20;
    // SetN64_DrawColorRectangle uses mode preset 19 (G_RM_XLU_SURF = 0x00504340) and combine mode 25 (PRIMITIVE).
    constexpr uint32_t kXluSurf = 0x00504340u;
    const uint64_t kPrimCombine = pack_combine(31, 31, 31, 3, 7, 7, 7, 3);

    CoverFade fade;
    check(near(fade.mul, 1.0f, 1e-6f) && fade.add_r == 0.0f && fade.add_g == 0.0f && fade.add_b == 0.0f,
          "CoverFade starts at identity");

    // Fade-in progression: 0.0 (alpha 255) -> 0.5 (alpha 128) -> 1.0 (alpha 0).
    for (const uint8_t alpha : {uint8_t(255), uint8_t(128), uint8_t(0)}) {
        CoverFade single;
        check(ApplyRdpFullFillFade(single, kCyc1, kPrimCombine, kXluSurf, {0, 0, 0, alpha}, {}, {}),
              "1-cycle primitive black fade applies");
        const float expected = 1.0f - (float)alpha / 255.0f;
        check(near(single.mul, expected, 1e-5f) && near(single.add_r, 0.0f, 1e-5f) &&
                  near(single.add_g, 0.0f, 1e-5f) && near(single.add_b, 0.0f, 1e-5f),
              "single-pass fade factor matches (1 - alpha/255)");
    }

    // Fade-out progression with double-pass session fade (SetN64_DrawSessionFade + SetN64_BuildAndSubmitSessionFrame).
    for (const uint8_t alpha : {uint8_t(0), uint8_t(128), uint8_t(255)}) {
        CoverFade dbl;
        check(ApplyRdpFullFillFade(dbl, kCyc1, kPrimCombine, kXluSurf, {0, 0, 0, alpha}, {}, {}),
              "first session fade pass applies");
        check(ApplyRdpFullFillFade(dbl, kCyc1, kPrimCombine, kXluSurf, {0, 0, 0, alpha}, {}, {}),
              "second session fade pass applies");
        const float keep = 1.0f - (float)alpha / 255.0f;
        check(near(dbl.mul, keep * keep, 1e-5f) && near(dbl.add_r, 0.0f, 1e-5f),
              "double-pass fade matches GPU blend (1 - alpha/255)^2");
        if (alpha == 255)
            check(dbl.mul == 0.0f && dbl.add_r == 0.0f && dbl.add_g == 0.0f && dbl.add_b == 0.0f,
                  "full-black hold frame forces rock multiplier to exact 0.0");
    }

    // Colored flash overlay (e.g. 50% red flash) blends both mul and add cleanly.
    CoverFade flash;
    check(ApplyRdpFullFillFade(flash, kCyc1, kPrimCombine, kXluSurf, {255, 0, 0, 128}, {}, {}),
          "colored flash blend applies");
    const float a = 128.0f / 255.0f;
    check(near(flash.mul, 1.0f - a, 1e-5f) && near(flash.add_r, a, 1e-5f) &&
              near(flash.add_g, 0.0f, 1e-5f) && near(flash.add_b, 0.0f, 1e-5f),
          "colored flash tracks exact affine mul and add");

    // G_CYC_FILL full-screen clear replaces pixels opaquely.
    CoverFade cleared;
    check(ApplyRdpFullFillFade(cleared, kCycFill, 0, 0, {}, {}, {0, 0, 0, 255}),
          "G_CYC_FILL black clear applies");
    check(cleared.mul == 0.0f && cleared.add_r == 0.0f && cleared.add_g == 0.0f && cleared.add_b == 0.0f,
          "G_CYC_FILL black clear zeroes rock");

    // 2-cycle combiner passing cycle 1 PRIMITIVE through COMBINED.
    const uint64_t kTwoCycPrim = pack_combine(31, 31, 31, 3, 7, 7, 7, 3, 31, 31, 31, 0, 7, 7, 7, 0);
    CoverFade two_cyc;
    check(ApplyRdpFullFillFade(two_cyc, kCyc2, kTwoCycPrim, kXluSurf, {0, 0, 0, 128}, {}, {}),
          "2-cycle COMBINED fade applies");
    check(near(two_cyc.mul, 1.0f - a, 1e-5f), "2-cycle COMBINED fade matches 1-cycle blend");

    // Invisible render mode, COPY mode, and textured combiners leave fade unchanged.
    CoverFade untouched;
    const uint32_t kInvisible = (3u << 24) | (1u << 20);
    check(!ApplyRdpFullFillFade(untouched, kCyc1, kPrimCombine, kInvisible, {0, 0, 0, 255}, {}, {}),
          "invisible render mode is ignored");
    check(!ApplyRdpFullFillFade(untouched, kCycCopy, kPrimCombine, kXluSurf, {0, 0, 0, 255}, {}, {}),
          "G_CYC_COPY is ignored");
    const uint64_t kTexCombine = pack_combine(31, 31, 31, 1, 7, 7, 7, 1);
    check(!ApplyRdpFullFillFade(untouched, kCyc1, kTexCombine, kXluSurf, {0, 0, 0, 255}, {}, {}),
          "textured combiner is ignored");
    check(untouched.mul == 1.0f && untouched.add_r == 0.0f, "ignored draws keep CoverFade at identity");

    untouched.ApplyOpaque(0.0f, 0.0f, 0.0f);
    untouched.Reset();
    check(untouched.mul == 1.0f && untouched.add_r == 0.0f, "CoverFade::Reset restores identity");
}

void menu_frame_side_alpha_propagates_with_widget_fade()
{
    using namespace N64c;
    MenuFrameEdges edges;
    edges.Note(false, 4, 16, 0.5f);
    edges.Note(true, 280, 24, 0.25f);
    const auto sides = MenuFrameSidesFor(edges, 2400, 1080, WideScaleX(2400, 1080), 7);
    check(bool(sides.left) && near(sides.left.alpha, 0.5f, 1e-5f), "left metallic side keeps widget alpha");
    check(bool(sides.right) && near(sides.right.alpha, 0.25f, 1e-5f), "right metallic side keeps widget alpha");

    MenuFrameEdges merged;
    merged.Merge(edges);
    check(near(merged.left_alpha, 0.5f, 1e-5f) && near(merged.right_alpha, 0.25f, 1e-5f),
          "MenuFrameEdges::Merge preserves side alphas");

    MenuFrameEdges invisible;
    invisible.Note(false, 4, 16, 0.0f);
    invisible.Note(true, 280, 24, 0.0f);
    const auto hidden = MenuFrameSidesFor(invisible, 2400, 1080, WideScaleX(2400, 1080), 7);
    check(!hidden, "zero-alpha metallic sides composite nothing");

    edges.DropBefore(20);
    check(edges.left == -1 && edges.left_alpha == 1.0f && edges.right == 280 && near(edges.right_alpha, 0.25f, 1e-5f),
          "DropBefore resets dropped side alpha and keeps later side alpha");

    const auto backdrop = MenuBackdropFromArt({{10, 20, MenuArt::Rock, 18, 201, 0, 284, 0.5f},
                                               {20, 25, MenuArt::Inset, 128, 201, 18, 85, 0.5f}});
    check(bool(backdrop) && near(backdrop.alpha, 0.5f, 1e-5f),
          "MenuBackdropFromArt propagates widget opacity for synchronized Title fade");
}

void aspect_ratio_fit_and_menu_frame_tests()
{
    using namespace N64c;
    // AUTO matches full window on any aspect.
    const auto a = FitAspectRect(1920, 1080, kAspectAuto);
    check(a.x == 0 && a.y == 0 && a.width == 1920 && a.height == 1080, "AUTO fills full 16:9 window");
    // 4:3 inside 16:9 -> pillarboxed 1440x1080 centered at x=240.
    const auto b = FitAspectRect(1920, 1080, kAspect4x3);
    check(b.x == 240 && b.y == 0 && b.width == 1440 && b.height == 1080, "4:3 pillarboxes cleanly inside 16:9");
    // 21:9 inside 16:9 -> letterboxed 1920x823 centered vertically.
    const auto c = FitAspectRect(1920, 1080, kAspect21x9);
    check(c.x == 0 && c.width == 1920 && c.height == 823 && c.y == (1080 - 823) / 2,
          "21:9 letterboxes cleanly inside 16:9");
    // 16:10 inside 16:9 -> pillarboxed 1728x1080 centered at x=96.
    const auto d = FitAspectRect(1920, 1080, kAspect16x10);
    check(d.x == 96 && d.y == 0 && d.width == 1728 && d.height == 1080, "16:10 pillarboxes cleanly inside 16:9");
    // 16:9 inside 4:3 -> letterboxed 1024x576 centered at y=96.
    const auto e = FitAspectRect(1024, 768, kAspect16x9);
    check(e.x == 0 && e.y == 96 && e.width == 1024 && e.height == 576, "16:9 letterboxes cleanly inside 4:3");
    // FrameMenuInRect constrains menu destination to the chosen aspect rect.
    const auto m = FrameMenuInRect(c, 1920, 888, WideFrameSpan(0.0f, 1920.0f, 1920.0f, WideScaleX(1920, 823)), true);
    check(m.destination.x == c.x && m.destination.y == c.y && m.destination.width == c.width &&
              m.destination.height == c.height,
          "FrameMenuInRect places menu inside chosen aspect rect");
}

// render/native_widescreen.h is the clean copy of the placement rules the native draw takes. Over a sweep of targets,
// fills, scissors and panels it gives bit for bit what the interpreter's own rules (f3d_widescreen.h) give.
void native_widescreen_equals_the_interpreters_rules()
{
    namespace Nat = N64c::Native;
    static_assert((unsigned)Nat::WideLeft == (unsigned)N64c::WideLeft && (unsigned)Nat::WideRight == (unsigned)N64c::WideRight &&
                      (unsigned)Nat::WideBoth == (unsigned)N64c::WideBoth &&
                      (unsigned)Nat::WideWhole == (unsigned)N64c::WideWhole &&
                      (unsigned)Nat::WideTop == (unsigned)N64c::WideTop &&
                      (unsigned)Nat::WideBottom == (unsigned)N64c::WideBottom &&
                      (unsigned)Nat::WideVertical == (unsigned)N64c::WideVertical &&
                      Nat::kMaxAspectScale == N64c::kMaxAspectScale,
                  "the native flags equal the interpreter's");
    const uint32_t sizes[][2] = {{320, 240}, {1280, 720}, {1920, 1080}, {2560, 1080}, {800, 1280}, {1365, 1024}};
    bool same = true;
    for (const auto& size : sizes) {
        const float tw = (float)size[0], th = (float)size[1];
        const float k = N64c::WideScaleX(size[0], size[1]), ky = N64c::WideScaleY(size[0], size[1]);
        same = same && k == Nat::WideScaleX(size[0], size[1]) && ky == Nat::WideScaleY(size[0], size[1]);
        same = same && N64c::WidePillar(tw, k) == Nat::WidePillar(tw, k);
        for (unsigned anchor : {0u, 1u, 2u})
            same = same && N64c::WideHudShift(anchor, N64c::WidePillar(tw, k)) == Nat::WideHudShift(anchor, Nat::WidePillar(tw, k));
        const int32_t spans[][2] = {{0, 1276}, {0, 40}, {1236, 1276}, {100, 900}, {-8, 1290}};
        for (const auto& span : spans) {
            for (unsigned border : {0u, 1u, 2u}) {
                for (bool menu_page : {false, true}) {
                    int32_t a0 = span[0], a1 = span[1], b0 = span[0], b1 = span[1];
                    const unsigned fa = N64c::WideFill(a0, a1, 320, k, border, menu_page);
                    const unsigned fb = Nat::WideFill(b0, b1, 320, k, border, menu_page);
                    same = same && fa == fb && a0 == b0 && a1 == b1;
                    int32_t ay0 = 0, ay1 = 956, by0 = 0, by1 = 956;
                    const unsigned ya = N64c::WideFillY(ay0, ay1, 240, ky, span[0] <= 0, border, menu_page);
                    const unsigned yb = Nat::WideFillY(by0, by1, 240, ky, span[0] <= 0, border, menu_page);
                    same = same && ya == yb && ay0 == by0 && ay1 == by1;
                }
            }
        }
        const N64c::WidePanel panel{0.0f, 160.0f, true};
        const Nat::WidePanel native_panel{0.0f, 160.0f, true};
        const auto place = N64c::WidePanelPlaceOf(panel, 320.0f, tw, k);
        const auto native_place = Nat::WidePanelPlaceOf(native_panel, 320.0f, tw, k);
        same = same && place.shift == native_place.shift && place.pillar == native_place.pillar &&
               place.x0 == native_place.x0 && place.x1 == native_place.x1 && place.spread == native_place.spread;
        const Area frame{0, 0, size[0], size[1]};
        const auto scissor = full_scissor(320, 240);
        const Nat::NativeScissor native_scissor{scissor.ulx, scissor.uly, scissor.lrx, scissor.lry, 320, 240};
        for (unsigned sides : {0u, 1u, 2u, 3u, 4u, 8u, 16u, 24u}) {
            const Area a = N64c::WideDrawScissor(frame, sides, tw, scissor);
            const Area b = Nat::WideDrawScissor(frame, sides, tw, native_scissor);
            same = same && a.x == b.x && a.width == b.width;
            const Area ay = N64c::WideDrawScissorY(frame, sides, th, scissor, ky);
            const Area by = Nat::WideDrawScissorY(frame, sides, th, native_scissor, ky);
            same = same && ay.y == by.y && ay.height == by.height;
            const Area pa = N64c::WidePanelScissor(frame, place, scissor, panel, sides);
            const Area pb = Nat::WidePanelScissor(frame, native_place, native_scissor, native_panel, sides);
            same = same && pa.x == pb.x && pa.width == pb.width;
        }
    }
    check(same, "the native widescreen rules equal the interpreter's");
}

int main()
{
    aspect_ratio_fit_and_menu_frame_tests();
    title_cover_fade_tracks_full_screen_fills_and_blends();
    menu_frame_side_alpha_propagates_with_widget_fade();
    menu_page_frame_covers_top_and_bottom_edges_at_4_3_and_16_9();
    edge_reach_does_not_depend_on_the_render_scale();
    full_screen_fill_covers_right_edge_at_four_by_three_and_widescreen();
    full_screen_fill_reaches_the_bottom_row();
    rock_pages_paint_their_frame_with_enhanced_menus_off();
    full_window_clear_covers_the_drawable();
    original_page_crops_the_vi_overscan_border_in_both_modes();
    metallic_console_sides_composite_over_rock_outside();
    arena_preview_viewport_lands_in_its_box();
    panel_3d_is_excluded_from_rock_cover();
    rock_cover_cut_keeps_the_noted_panel();
    trial_preview_stays_in_its_opening_under_the_inset();
    pause_options_opening_keeps_a_whole_frame_view_in_place();
    solid_pause_options_page_keeps_no_3d_box();
    solid_page_cover_copies_the_plugged_rock();
    console_pane_spans_the_whole_lower_left_opening();
    pause_options_frames_cleanly_at_every_aspect();
    presentation_framing();
    aspect_spectrum();
    two_dimensional_projection_uses_drawable_aspect();
    full_screen_projection_is_hor_plus();
    portrait_viewport_inside_its_scissored_panel();
    full_screen_scissor_extends_only_for_3d_and_fills();
    full_width_fill_covers_the_target();
    four_by_three_target_is_identity();
    edge_masks_move_to_the_target_edges();
    hurt_flash_anchors_without_squish();
    menu_page_edge_masks_stay_in_the_frame();
    split_screen_keeps_its_panels_and_black_pillars();
    three_player_centred_panel_stays_in_the_frame();
    screen_layer_is_orthographic();
    const auto odd = N64c::WideFrameSpan(0.0f, 1365.0f, 1365.0f, 1365.0f / 1024.0f);
    check(near(odd.x, 170.5f) && near(odd.x + odd.w / 2.0f, 682.5f),
          "odd wide target has equal 2D margins");
    check(N64c::WideHudShift(N64c::WideNone, odd.x) == 0.0f, "centred HUD keeps both sides inside the frame");
    hud_elements_move_by_their_declared_anchor();
    hud_shift_follows_the_target();
    edge_masks_are_declared_not_guessed();
    hud_scissors_open_toward_the_shift();
    menu_raster_framing();
    menu_catalog_uses_owner_and_context();
    pause_rock_page_is_a_frontend_page();
    rock_cover_follows_the_menu_art_tags();
    rock_cover_fills_every_window();
    title_and_main_menu_wallpaper_stay_locked();
    main_menu_zoom_covers_the_presented_window_aspect();
    full_wide_texrect_covers_widescreen_without_seams();
    pause_root_zoom_reads_like_the_frontend_menus();
    native_widescreen_equals_the_interpreters_rules();
    if (failures)
        return 1;
    std::puts("widescreen mapping contract: 16:9 projection, viewport, scissor, fill, edge mask and split-screen cases passed");
    return 0;
}
