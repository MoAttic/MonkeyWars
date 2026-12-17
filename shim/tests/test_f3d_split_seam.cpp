// SPDX-License-Identifier: GPL-3.0-or-later
// End-to-end regression test through n64c_f3d_run for split screen wall seams: 2-view (stacked and side by side),
// 3-view (centre and classic), and 4-view split screen frames where every view clears to fog red and draws two
// depth-tested wall quads with a sub-pixel gap between them. Without world ranges the raw picture shows fog red pixels
// along every view's seam; with n64c_f3d_world_range registered for every view, every view seals cleanly in place over
// its own clip at both scale 100 and non-100 render scales while single views keep the dedicated world target.
#include "n64c_f3d.h"
#include "split_layouts.h"
#include "ui/n64c_hud.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using SplitTest::Layout;
using SplitTest::Rect;

namespace {
constexpr uint32_t kNativeW = 480, kNativeH = 360;
constexpr uint32_t kWinW = 640, kWinH = 360;
constexpr uint32_t kList = 0x1000, kVertices = 0x8000, kMatrices = 0x9000, kViewports = 0xa000;
constexpr uint32_t kZBuf = 0x20000, kColor = 0x40000;

int failures = 0, checks = 0;

void check(bool ok, const std::string& what)
{
    ++checks;
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what.c_str());
        ++failures;
    }
}

using Rgb = std::array<int, 3>;
constexpr uint32_t kFogRgb = 0xFF0000u;
constexpr uint32_t kWallLeft = 0x204070u;
constexpr uint32_t kWallRight = 0x386858u;
constexpr uint32_t kHudMark = 0xFFFFFFu;

uint16_t rgba5551(uint32_t rgb)
{
    return (uint16_t)((((rgb >> 19) & 31) << 11) | (((rgb >> 11) & 31) << 6) | (((rgb >> 3) & 31) << 1) | 1);
}

bool reddish(Rgb c)
{
    return c[0] > 120 && c[0] > c[1] + 60 && c[0] > c[2] + 60;
}

// Catches any pixel carrying fog red down to 1/4 sample coverage against kWallLeft (32,64,112) or kWallRight
// (56,104,88), while rejecting pure wall, black, white HUD marks, and any blend between them (where R <= G).
bool part_reddish(Rgb c)
{
    return c[0] > c[1] + 20;
}

Rgb rgb_at(const std::vector<uint32_t>& rgba, uint32_t w, int x, int y)
{
    const uint32_t c = rgba[(size_t)y * w + (size_t)x];
    return {(int)(c & 0xffu), (int)((c >> 8) & 0xffu), (int)((c >> 16) & 0xffu)};
}

struct List {
    std::vector<uint32_t>& ram;
    uint32_t at;
    const uint8_t* base() const { return reinterpret_cast<const uint8_t*>(ram.data()); }
    const void* root() const { return base() + kList; }
    const void* cursor() const { return base() + at; }
    void emit(uint32_t w0, uint32_t w1)
    {
        ram[at / 4] = w0;
        ram[at / 4 + 1] = w1;
        at += 8;
    }
    static uint32_t xy(float x, float y)
    {
        return ((uint32_t)std::lround(x * 4.0f) << 12) | (uint32_t)std::lround(y * 4.0f);
    }
    void scissor(float l, float t, float r, float b) { emit(0xed000000u | xy(l, t), xy(r, b)); }
    void fill(uint32_t rgb, float l, float t, float r, float b)
    {
        emit(0xef300000u, 0x00000000u); // G_RDPSETOTHERMODE: cycle type FILL, render mode 0 (no Z_CMP/Z_UPD)
        const uint32_t c = rgba5551(rgb);
        emit(0xf7000000u, (c << 16) | c);
        emit(0xf6000000u | xy(r, b), xy(l, t));
    }
};

void write_matrix(std::vector<uint32_t>& ram, uint32_t address, const float m[4][4])
{
    for (int index = 0; index < 16; index += 2) {
        const uint32_t even = (uint32_t)(int32_t)std::lround(m[index / 4][index % 4] * 65536.0f);
        const uint32_t odd = (uint32_t)(int32_t)std::lround(m[index / 4][index % 4 + 1] * 65536.0f);
        ram[address / 4 + index / 2] = (even & 0xffff0000u) | (odd >> 16);
        ram[address / 4 + index / 2 + 8] = (even << 16) | (odd & 0xffffu);
    }
}

struct Vtx {
    int16_t ob[3];
    uint16_t flag;
    int16_t tc[2];
    uint8_t cn[4];
};

int dummy_cameras[4] = {1, 2, 3, 4};

// Draws one view: panel, viewport, scissor, depth clear, fog red colour clear, two depth-tested wall quads meeting
// across a slanted edge with a half-gap of `half_gap` model units, world range registration, and an unsealed HUD mark.
void write_view(List& list, int views, int player, const Rect& v, int16_t half_gap, bool register_world)
{
    n64c_f3d_panel_begin(list.root(), list.cursor(), views, v.left, v.Right());
    const void* world_begin = list.cursor();

    int16_t* vp = reinterpret_cast<int16_t*>(reinterpret_cast<uint8_t*>(list.ram.data()) + kViewports + 16 * player);
    vp[0] = (int16_t)(v.width * 2.0f), vp[1] = (int16_t)(v.height * 2.0f), vp[2] = 511, vp[3] = 0;
    vp[4] = (int16_t)((v.width / 2.0f + v.left) * 4.0f), vp[5] = (int16_t)((v.height / 2.0f + v.top) * 4.0f);
    vp[6] = 511, vp[7] = 0;
    list.emit(0xdc080008u, kViewports + 16 * player);
    const float sc_r = std::fmin(v.Right(), (float)kNativeW - 1.0f);
    const float sc_b = std::fmin(v.Bottom(), (float)kNativeH - 1.0f);
    list.scissor(v.left, v.top, sc_r, sc_b);

    // Depth clear (SetN64_ClearDepthRect): switch CIMG to ZBUF, fill far depth, switch back to colour image.
    list.emit(0xe7000000u, 0);
    list.emit(0xff100000u | (kNativeW - 1u), kZBuf);
    list.emit(0xef300000u, 0x00000000u);
    list.emit(0xf7000000u, 0xfffcfffcu);
    list.emit(0xf6000000u | List::xy(v.Right() - 1.0f, v.Bottom() - 1.0f), List::xy(v.left, v.top));
    list.emit(0xff100000u | (kNativeW - 1u), kColor);
    list.emit(0xe7000000u, 0);

    // Fog red clear over the view rectangle (Camera_SetupViewportAndFog).
    list.fill(kFogRgb, v.left, v.top, v.Right() - 1.0f, v.Bottom() - 1.0f);

    // Opaque Z-buffered 1-cycle walls: left and right panels meeting on a slanted seam with a sub-pixel gap.
    // Sky remains above y = 600 and below y = -600 so the test verifies the seal leaves sky untouched.
    list.emit(0xe7000000u, 0);
    list.emit(0xef000000u, 0x00552230u); // 1-cycle, G_RM_ZB_OPA_SURF | G_RM_ZB_OPA_SURF2
    list.emit(0xfcffffffu, 0xfffe793cu); // G_CC_SHADE
    list.emit(0xd9000000u, 0x00200005u); // G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH
    list.emit(0xda380007u, kMatrices);
    list.emit(0xda380003u, kMatrices + 64);

    Vtx* vtx = reinterpret_cast<Vtx*>(reinterpret_cast<uint8_t*>(list.ram.data()) + kVertices + 128 * player);
    const auto make_vtx = [](int16_t x, int16_t y, int16_t z, uint32_t rgb) -> Vtx {
        return {{x, y, z}, 0, {0, 0}, {(uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb, 255}};
    };
    const int16_t seam_bot = -90;
    const int16_t seam_top = 90;
    vtx[0] = make_vtx(-750, -600, 1000, kWallLeft);
    vtx[1] = make_vtx((int16_t)(seam_bot - half_gap), -600, 1000, kWallLeft);
    vtx[2] = make_vtx((int16_t)(seam_top - half_gap), 600, 1000, kWallLeft);
    vtx[3] = make_vtx(-750, 600, 1000, kWallLeft);
    vtx[4] = make_vtx((int16_t)(seam_bot + half_gap), -600, 1000, kWallRight);
    vtx[5] = make_vtx(750, -600, 1000, kWallRight);
    vtx[6] = make_vtx(750, 600, 1000, kWallRight);
    vtx[7] = make_vtx((int16_t)(seam_top + half_gap), 600, 1000, kWallRight);

    list.emit(0x01008010u, kVertices + 128 * player); // G_VTX 8 vertices into 0..7
    list.emit(0x05000204u, 0);                        // left quad
    list.emit(0x05000406u, 0);
    list.emit(0x05080a0cu, 0);                        // right quad
    list.emit(0x05080c0eu, 0);

    if (register_world) {
        n64c_f3d_world_range(list.root(), world_begin, list.cursor(), &dummy_cameras[player],
                             list.base() + kMatrices);
    }

    // Small post-world overlay mark inside the panel (drawn after world_end, like HUD/overlays).
    list.fill(kHudMark, v.left + 8.0f, v.top + 8.0f, v.left + 16.0f, v.top + 14.0f);
    n64c_f3d_panel_end(list.root(), list.cursor(), views);
}

void write_frame(std::vector<uint32_t>& ram, const Layout& layout, int16_t half_gap, bool register_world)
{
    std::fill(ram.begin(), ram.end(), 0u);
    // Perspective projection (w = z, z_ndc = 0.5 - 200/z): at z=1000..1100, window depth is ~0.65..0.66 (< 1.0).
    const float projection[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 0.5f, 1}, {0, 0, -200.0f, 0}};
    const float identity[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
    write_matrix(ram, kMatrices, projection);
    write_matrix(ram, kMatrices + 64, identity);

    List list{ram, kList};
    list.emit(0xfe000000u, kZBuf);
    list.emit(0xff100000u | (kNativeW - 1u), kColor);
    list.scissor(0, 0, kNativeW - 1, kNativeH - 1);
    list.fill(0x000000u, 0, 0, kNativeW - 1, kNativeH - 1);
    for (int i = 0; i < layout.views; ++i)
        write_view(list, layout.views, i, layout.view[i], half_gap, register_world);
    list.emit(0xe7000000u, 0);
    list.emit(0xdf000000u, 0);
}

std::vector<uint32_t> run_and_read(N64cF3d* f3d, const N64cGfxMem& mem, std::vector<uint32_t>& ram,
                                   const Layout& layout, int16_t half_gap, bool register_world,
                                   const std::string& label)
{
    write_frame(ram, layout, half_gap, register_world);
    N64cDlStats stats{};
    const int cmds = n64c_f3d_run(f3d, &mem, kList, &stats);
    check(cmds > 0 && !stats.bad && !stats.unknown, label + ": display list runs cleanly");
    std::vector<uint32_t> rgba((size_t)kWinW * kWinH, 0);
    check(n64c_f3d_read(f3d, kColor, rgba.data(), kWinW, kWinH, 0) != 0, label + ": surface reads back");
    return rgba;
}

void view_pixel_bounds(const Layout& layout, int i, int& x0, int& x1, int& y0, int& y1)
{
    const Rect& v = layout.view[i];
    const float rx = (float)kWinW / (float)kNativeW;
    const float ry = (float)kWinH / (float)kNativeH;
    const bool whole = layout.views == 1;
    x0 = whole ? 0 : (int)std::lround(v.left * rx);
    x1 = whole ? (int)kWinW : (int)std::lround(v.Right() * rx);
    y0 = (int)std::lround(v.top * ry);
    y1 = (int)std::lround(v.Bottom() * ry);
    if (x0 < 0) x0 = 0;
    if (x1 > (int)kWinW) x1 = (int)kWinW;
    if (y0 < 0) y0 = 0;
    if (y1 > (int)kWinH) y1 = (int)kWinH;
}

void check_layout(N64cF3d* f3d, const N64cGfxMem& mem, std::vector<uint32_t>& ram, const Layout& layout, int scale,
                  int msaa = 0)
{
    char err[128] = {};
    check(n64c_f3d_render_scale(f3d, scale, err, sizeof err) != 0,
          std::string(layout.name) + " scale " + std::to_string(scale) + ": set render scale");

    const std::string prefix = std::string(layout.name) + " scale=" + std::to_string(scale) +
                               (msaa > 1 ? " msaa=" + std::to_string(msaa) : "");
    const auto joined = run_and_read(f3d, mem, ram, layout, 0, false, prefix + " joined");
    const auto raw = run_and_read(f3d, mem, ram, layout, 1, false, prefix + " raw");
    const auto sealed = run_and_read(f3d, mem, ram, layout, 1, true, prefix + " sealed");
    const auto is_seam_red = [msaa](Rgb c) { return msaa > 1 ? part_reddish(c) : reddish(c); };

    for (int i = 0; i < layout.views; ++i) {
        int x0 = 0, x1 = 0, y0 = 0, y1 = 0;
        view_pixel_bounds(layout, i, x0, x1, y0, y1);
        int raw_seams = 0, sealed_seams = 0, sky_raw = 0, sky_kept = 0;
        for (int y = y0 + 2; y < y1 - 2; ++y) {
            for (int x = x0 + 2; x < x1 - 2; ++x) {
                const bool is_sky = is_seam_red(rgb_at(joined, kWinW, x, y));
                const bool is_raw_red = is_seam_red(rgb_at(raw, kWinW, x, y));
                const bool is_sealed_red = is_seam_red(rgb_at(sealed, kWinW, x, y));
                if (is_sky) {
                    ++sky_raw;
                    if (is_sealed_red) ++sky_kept;
                } else {
                    if (is_raw_red) ++raw_seams;
                    if (is_sealed_red) ++sealed_seams;
                }
            }
        }
        const std::string vp = prefix + " view " + std::to_string(i + 1);
        std::printf("split_seam: %s: raw_seams=%d sealed_seams=%d sky=%d/%d\n", vp.c_str(), raw_seams, sealed_seams,
                    sky_kept, sky_raw);
        check(raw_seams >= 10, vp + ": unsealed frame reproduces fog red wall seam pixels");
        check(sealed_seams == 0, vp + ": sealed frame has zero fog red wall seam pixels");
        check(sky_raw >= 100 && sky_kept == sky_raw, vp + ": fog red sky outside walls stays intact");
    }
}
} // namespace

int main(int argc, char** argv)
{
    N64cF3dConfig config{};
    config.shaders = argc > 1 ? argv[1] : nullptr;
    config.settings = argc > 2 ? argv[2] : nullptr;
    config.window_w = kWinW;
    config.window_h = kWinH;
    config.fb_w = kNativeW;
    config.fb_h = kNativeH;
    config.software = 1;
    config.offscreen = 1;

    const std::unique_ptr<N64cF3d, decltype(&n64c_f3d_close)> f3d(n64c_f3d_open(&config), n64c_f3d_close);
    if (!f3d) {
        std::fprintf(stderr, "cannot open offscreen Fast3D\n");
        return 1;
    }
    n64c_f3d_widescreen(f3d.get(), 1);

    std::vector<uint32_t> ram(1u << 20);
    const N64cGfxMem mem{reinterpret_cast<const uint8_t*>(ram.data()), (uint32_t)(ram.size() * 4 - 1), 0};

    int count = 0;
    const Layout* layouts = SplitTest::Layouts(&count);
    const auto find_layout = [&](const char* name) -> const Layout& {
        for (int i = 0; i < count; ++i)
            if (std::strcmp(layouts[i].name, name) == 0) return layouts[i];
        std::abort();
    };

    // Single view at native scale and scaled (dedicated world target path).
    check_layout(f3d.get(), mem, ram, find_layout("1p"), 100);
    check_layout(f3d.get(), mem, ram, find_layout("1p"), 50);

    // 2-view split screen (stacked and side by side) at native scale and non-100 scale (in-place per view clip).
    check_layout(f3d.get(), mem, ram, find_layout("2p-horizontal"), 100);
    check_layout(f3d.get(), mem, ram, find_layout("2p-vertical"), 100);
    check_layout(f3d.get(), mem, ram, find_layout("2p-vertical"), 50);

    // 3-view split screen (centre and classic) at native scale and non-100 scale (in-place per view clip).
    check_layout(f3d.get(), mem, ram, find_layout("3p-centre"), 100);
    check_layout(f3d.get(), mem, ram, find_layout("3p-centre"), 50);
    check_layout(f3d.get(), mem, ram, find_layout("3p-classic"), 100);

    // 4-view split screen at native scale and non-100 scale (in-place per view clip).
    check_layout(f3d.get(), mem, ram, find_layout("4p"), 100);
    check_layout(f3d.get(), mem, ram, find_layout("4p"), 50);

#if RAGE_NATIVE_SETTINGS
    // End-to-end MSAA 4x and 2x through GfxRenderingAPIOGL multisample textures, F3dTargetSync, and per-sample
    // F3dWorldTarget::SealInPlace before resolve: single view (scale 100 and 50), 2-view and 4-view split screen,
    // followed by returning cleanly to MSAA off.
    check(n64c_f3d_msaa_supported(f3d.get(), 4) != 0, "offscreen GL supports 4x MSAA");
    if (n64c_f3d_msaa_supported(f3d.get(), 4)) {
        n64c_f3d_advanced_video(f3d.get(), 0, 4, 0);
        check_layout(f3d.get(), mem, ram, find_layout("1p"), 100, 4);
        check_layout(f3d.get(), mem, ram, find_layout("1p"), 50, 4);
        check_layout(f3d.get(), mem, ram, find_layout("2p-vertical"), 100, 4);
        check_layout(f3d.get(), mem, ram, find_layout("4p"), 100, 4);
    }
    if (n64c_f3d_msaa_supported(f3d.get(), 2)) {
        n64c_f3d_advanced_video(f3d.get(), 0, 2, 0);
        check_layout(f3d.get(), mem, ram, find_layout("1p"), 100, 2);
    }
    n64c_f3d_advanced_video(f3d.get(), 0, 0, 0);
    check_layout(f3d.get(), mem, ram, find_layout("1p"), 100, 0);
#endif

    std::printf("f3d_split_seam: %s (%d checks, %d failures)\n", failures ? "FAIL" : "ok", checks, failures);
    return failures ? 1 : 0;
}
