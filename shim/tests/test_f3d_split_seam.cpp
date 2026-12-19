// SPDX-License-Identifier: GPL-3.0-or-later
// End-to-end regression test through n64c_f3d_run for split screen wall seams: 2-view (stacked and side by side),
// 3-view (centre and classic), and 4-view split screen frames where every view clears to fog red and draws two
// depth-tested wall quads with a sub-pixel gap between them. Without world ranges the raw picture shows fog red pixels
// along every view's seam; with n64c_f3d_world_range registered for every view, every view seals cleanly over its own
// clip: in place at scale 100, and through the world target at the render scale (as a single view does) at any other.
// The cost of a split screen frame is checked at the GL seam (the test links with --wrap for the calls it counts).
#define GL_GLEXT_PROTOTYPES
#include <SDL3/SDL_opengl.h>

#include "n64c_f3d.h"
#include "split_layouts.h"
#include "ui/n64c_hud.h"
#include "f3d_marker_calls.h"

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
// What a frame asks of the GL while recording is on: its colour copies, its state readbacks and its image allocations.
struct GlSeam {
    struct Blit {
        std::array<int, 4> source, destination;
        GLbitfield mask;
    };
    bool recording = false;
    std::vector<Blit> blits;
    int readbacks = 0, allocations = 0;
};
GlSeam gl_seam;
} // namespace

extern "C" {
void APIENTRY __real_glBlitFramebuffer(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);
void APIENTRY __wrap_glBlitFramebuffer(GLint sx0, GLint sy0, GLint sx1, GLint sy1, GLint dx0, GLint dy0, GLint dx1,
                                       GLint dy1, GLbitfield mask, GLenum filter)
{
    if (gl_seam.recording) gl_seam.blits.push_back({{sx0, sy0, sx1, sy1}, {dx0, dy0, dx1, dy1}, mask});
    __real_glBlitFramebuffer(sx0, sy0, sx1, sy1, dx0, dy0, dx1, dy1, mask, filter);
}
void APIENTRY __real_glGetIntegerv(GLenum, GLint*);
void APIENTRY __wrap_glGetIntegerv(GLenum pname, GLint* data)
{
    if (gl_seam.recording) ++gl_seam.readbacks;
    __real_glGetIntegerv(pname, data);
}
GLboolean APIENTRY __real_glIsEnabled(GLenum);
GLboolean APIENTRY __wrap_glIsEnabled(GLenum cap)
{
    if (gl_seam.recording) ++gl_seam.readbacks;
    return __real_glIsEnabled(cap);
}
void APIENTRY __real_glTexImage2D(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*);
void APIENTRY __wrap_glTexImage2D(GLenum target, GLint level, GLint format, GLsizei width, GLsizei height, GLint border,
                                  GLenum layout, GLenum type, const void* pixels)
{
    if (gl_seam.recording) ++gl_seam.allocations;
    __real_glTexImage2D(target, level, format, width, height, border, layout, type, pixels);
}
}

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
constexpr uint32_t kWallLeftMoved = 0x206890u;
constexpr uint32_t kWallRightMoved = 0x408850u;
constexpr uint32_t kHudMark = 0xFFFFFFu;
constexpr uint32_t kBorderColor = 0x101010u;

bool rgb_near(Rgb c, uint32_t rgb, int tol = 18)
{
    const int r = (int)((rgb >> 16) & 0xffu);
    const int g = (int)((rgb >> 8) & 0xffu);
    const int b = (int)(rgb & 0xffu);
    return std::abs(c[0] - r) <= tol && std::abs(c[1] - g) <= tol && std::abs(c[2] - b) <= tol;
}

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

struct ViewStyle {
    uint32_t wall_left = kWallLeft;
    uint32_t wall_right = kWallRight;
    bool held_weapon_depth_clear = false;
    bool full_camera_panels = false;
    // The weapon's depth clear takes the whole view (the cartridge clears the depth of a full view before it draws the
    // weapon), not the lower right sub-rect: the world must be sealed before it, or no depth is left to seal from.
    bool full_view_weapon_clear = false;
};

// Draws one view: panel, viewport, scissor, depth clear, fog red colour clear, two depth-tested wide wall quads
// spanning the full 16:9 widescreen panel (including side wings outside 4:3) and meeting across a slanted edge with
// a half-gap of `half_gap` model units, optional held-weapon partial depth clear (Player_DrawHeldWeapon ->
// SetN64_ClearDepthRect), world range registration, anchored HUD marks, and optional border panel span.
void write_view(List& list, int views, int player, const Rect& v, int16_t half_gap, bool register_world,
                const ViewStyle& style = {})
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

    // Opaque Z-buffered 1-cycle walls: left and right panels spanning x = -1600..1600 at z = 1000 (past 4:3 into
    // full 16:9 side wings) meeting on a slanted seam with a sub-pixel gap.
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
    vtx[0] = make_vtx(-1600, -600, 1000, style.wall_left);
    vtx[1] = make_vtx((int16_t)(seam_bot - half_gap), -600, 1000, style.wall_left);
    vtx[2] = make_vtx((int16_t)(seam_top - half_gap), 600, 1000, style.wall_left);
    vtx[3] = make_vtx(-1600, 600, 1000, style.wall_left);
    vtx[4] = make_vtx((int16_t)(seam_bot + half_gap), -600, 1000, style.wall_right);
    vtx[5] = make_vtx(1600, -600, 1000, style.wall_right);
    vtx[6] = make_vtx(1600, 600, 1000, style.wall_right);
    vtx[7] = make_vtx((int16_t)(seam_top + half_gap), 600, 1000, style.wall_right);

    list.emit(0x01008010u, kVertices + 128 * player); // G_VTX 8 vertices into 0..7
    list.emit(0x05000204u, 0);                        // left quad
    list.emit(0x05000406u, 0);
    list.emit(0x05080a0cu, 0);                        // right quad
    list.emit(0x05080c0eu, 0);

    // Held weapon partial depth clear (Player_DrawHeldWeapon -> SetN64_ClearDepthRect): clears depth in the lower
    // right weapon sub-rect and restores gDPSetColorImage(kColor) inside the world range before kWorldEnd.
    if (style.held_weapon_depth_clear) {
        const bool whole = style.full_view_weapon_clear;
        const float wl = whole ? v.left : v.left + v.width * 0.65f;
        const float wr = whole ? v.Right() - 1.0f : v.left + v.width * 0.90f;
        const float wt = whole ? v.top : v.top + v.height * 0.65f;
        const float wb = whole ? v.Bottom() - 1.0f : v.top + v.height * 0.90f;
        list.emit(0xe7000000u, 0);
        list.emit(0xff100000u | (kNativeW - 1u), kZBuf);
        list.emit(0xef300000u, 0x00000000u);
        list.emit(0xf7000000u, 0xfffcfffcu);
        list.emit(0xf6000000u | List::xy(wr, wb), List::xy(wl, wt));
        list.emit(0xff100000u | (kNativeW - 1u), kColor);
        list.emit(0xe7000000u, 0);
    }

    if (register_world) {
        n64c_f3d_world_range(list.root(), world_begin, list.cursor(), &dummy_cameras[player],
                             list.base() + kMatrices);
    }

    // Post-world HUD overlay marks inside the panel (anchored left and right, like Player_DrawHeadsUpDisplay).
    if (style.full_camera_panels) {
        n64c_f3d_hud_begin(N64C_HUD_LEFT, list.root(), list.cursor(), views);
        list.fill(kHudMark, v.left + 8.0f, v.top + 8.0f, v.left + 16.0f, v.top + 14.0f);
        n64c_f3d_hud_end(list.cursor());
        n64c_f3d_hud_begin(N64C_HUD_RIGHT, list.root(), list.cursor(), views);
        list.fill(kHudMark, v.Right() - 16.0f, v.top + 8.0f, v.Right() - 8.0f, v.top + 14.0f);
        n64c_f3d_hud_end(list.cursor());
    } else {
        list.fill(kHudMark, v.left + 8.0f, v.top + 8.0f, v.left + 16.0f, v.top + 14.0f);
    }
    n64c_f3d_panel_end(list.root(), list.cursor(), views);

    // Second panel span for viewport borders (Camera_DrawViewportBorder in CAMERA.c).
    if (style.full_camera_panels && views > 1) {
        n64c_f3d_panel_begin(list.root(), list.cursor(), views, v.left, v.Right());
        const struct {
            int side;
            float l, t, r, b;
        } edges[] = {
            {N64C_HUD_TOP, v.left, v.top, v.Right() - 1.0f, v.top + 1.0f},
            {N64C_HUD_BOTTOM, v.left, v.Bottom() - 2.0f, v.Right() - 1.0f, v.Bottom() - 1.0f},
            {N64C_HUD_LEFT, v.left, v.top, v.left + 1.0f, v.Bottom() - 1.0f},
            {N64C_HUD_RIGHT, v.Right() - 2.0f, v.top, v.Right() - 1.0f, v.Bottom() - 1.0f},
        };
        for (const auto& e : edges) {
            n64c_f3d_border_begin(e.side, list.root(), list.cursor());
            list.fill(kBorderColor, e.l, e.t, e.r, e.b);
            n64c_f3d_border_end(list.cursor());
        }
        n64c_f3d_panel_end(list.root(), list.cursor(), views);
    }
}

void write_frame(std::vector<uint32_t>& ram, const Layout& layout, int16_t half_gap, bool register_world,
                 const ViewStyle& style = {}, bool clear_whole = true)
{
    std::fill(ram.begin(), ram.end(), 0u);
    // Perspective projection (w = z, z_ndc = 0.5 - 200/z): at z=1000..1100, window depth is ~0.65..0.66 (< 1.0).
    const float projection[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 0.5f, 1}, {0, 0, -200.0f, 0}};
    const float identity[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
    write_matrix(ram, kMatrices, projection);
    write_matrix(ram, kMatrices + 64, identity);

    List list{ram, kList};
    list.emit(0xfe000000u, kZBuf);
    if (clear_whole) {
        list.emit(0xff100000u | (kNativeW - 1u), kColor);
        list.scissor(0, 0, kNativeW - 1, kNativeH - 1);
        list.fill(0x000000u, 0, 0, kNativeW - 1, kNativeH - 1);
    }
    for (int i = 0; i < layout.views; ++i)
        write_view(list, layout.views, i, layout.view[i], half_gap, register_world, style);
    list.emit(0xe7000000u, 0);
    list.emit(0xdf000000u, 0);
}

std::vector<uint32_t> run_and_read(N64cF3d* f3d, const N64cGfxMem& mem, std::vector<uint32_t>& ram,
                                   const Layout& layout, int16_t half_gap, bool register_world,
                                   const std::string& label, const ViewStyle& style = {}, bool clear_whole = true)
{
    write_frame(ram, layout, half_gap, register_world, style, clear_whole);
    N64cDlStats stats{};
    const int cmds = n64c_f3d_run(f3d, &mem, kList, &stats);
    check(cmds > 0 && !stats.bad && !stats.unknown, label + ": display list runs cleanly");
    std::vector<uint32_t> rgba((size_t)kWinW * kWinH, 0);
    check(n64c_f3d_read(f3d, kColor, rgba.data(), kWinW, kWinH, 0) != 0, label + ": surface reads back");
    // The picture's hash: two builds that draw the same pictures print the same lines.
    uint64_t hash = 14695981039346656037ull;
    for (const uint32_t pixel : rgba)
        hash = (hash ^ pixel) * 1099511628211ull;
    std::printf("split_seam: %s: picture=%016llx\n", label.c_str(), (unsigned long long)hash);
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
        int bad[4] = {1 << 30, 1 << 30, -1, -1}; // the box of the pixels that are wrong in the sealed frame
        const auto note_bad = [&bad](int x, int y) {
            bad[0] = std::min(bad[0], x);
            bad[1] = std::min(bad[1], y);
            bad[2] = std::max(bad[2], x);
            bad[3] = std::max(bad[3], y);
        };
        for (int y = y0 + 2; y < y1 - 2; ++y) {
            for (int x = x0 + 2; x < x1 - 2; ++x) {
                const bool is_sky = is_seam_red(rgb_at(joined, kWinW, x, y));
                const bool is_raw_red = is_seam_red(rgb_at(raw, kWinW, x, y));
                const bool is_sealed_red = is_seam_red(rgb_at(sealed, kWinW, x, y));
                if (is_sky) {
                    ++sky_raw;
                    if (is_sealed_red)
                        ++sky_kept;
                    else
                        note_bad(x, y);
                } else {
                    if (is_raw_red) ++raw_seams;
                    if (is_sealed_red) {
                        ++sealed_seams;
                        note_bad(x, y);
                    }
                }
            }
        }
        if (bad[2] >= 0)
            std::printf("split_seam: %s view %d: wrong pixels in x %d..%d y %d..%d of view x %d..%d y %d..%d\n",
                        prefix.c_str(), i + 1, bad[0], bad[2], bad[1], bad[3], x0, x1, y0, y1);
        const std::string vp = prefix + " view " + std::to_string(i + 1);
        const int mid_y = (y0 + y1) / 2;
        const int left_wing_x = x0 + 8;
        const int right_wing_x = x1 - 9;
        const bool wings_filled =
            rgb_near(rgb_at(sealed, kWinW, left_wing_x, mid_y), kWallLeft) &&
            rgb_near(rgb_at(sealed, kWinW, right_wing_x, mid_y), kWallRight);
        std::printf("split_seam: %s: raw_seams=%d sealed_seams=%d sky=%d/%d wings=%s\n", vp.c_str(), raw_seams,
                    sealed_seams, sky_kept, sky_raw, wings_filled ? "ok" : "CLIPPED");
        check(raw_seams >= 10, vp + ": unsealed frame reproduces fog red wall seam pixels");
        check(sealed_seams == 0, vp + ": sealed frame has zero fog red wall seam pixels");
        check(sky_raw >= 100 && sky_kept == sky_raw, vp + ": fog red sky outside walls stays intact");
        check(wings_filled, vp + ": 3D walls reach both outer widescreen panel wings");
    }
}

// Exercises the exact CAMERA.c split screen sequence (anchored HUD spans, second border panel span, held weapon
// mid-world SetN64_ClearDepthRect partial depth clear) across two movement frames without a full-screen clear
// between frames, verifying every view renders and updates both outer widescreen wings outside 4:3 and stays sealed.
void check_wide_movement_and_held_weapon(N64cF3d* f3d, const N64cGfxMem& mem, std::vector<uint32_t>& ram,
                                         const Layout& layout, int msaa, int scale = 100, bool full_clear = false)
{
    char err[128] = {};
    const char* kind = full_clear ? " wide+full weapon clear" : " wide+weapon";
    check(n64c_f3d_render_scale(f3d, scale, err, sizeof err) != 0,
          std::string(layout.name) + kind + ": set scale " + std::to_string(scale));
    const std::string prefix = std::string(layout.name) + kind + " scale=" + std::to_string(scale) +
                               (msaa > 1 ? " msaa=" + std::to_string(msaa) : " msaa=1");
    const ViewStyle frame1_style = {kWallLeft, kWallRight, true, true, full_clear};
    const ViewStyle frame2_style = {kWallLeftMoved, kWallRightMoved, true, true, full_clear};
    const auto joined = run_and_read(f3d, mem, ram, layout, 0, false, prefix + " joined", frame1_style, true);
    const auto raw = run_and_read(f3d, mem, ram, layout, 1, false, prefix + " raw", frame1_style, true);
    const auto frame1 = run_and_read(f3d, mem, ram, layout, 1, true, prefix + " frame1", frame1_style, true);
    // Movement frame: no whole-screen clear, updated wall colours in all views including side wings outside 4:3.
    const auto frame2 = run_and_read(f3d, mem, ram, layout, 1, true, prefix + " frame2", frame2_style, false);
    const auto is_seam_red = [msaa](Rgb c) { return msaa > 1 ? part_reddish(c) : reddish(c); };

    for (int i = 0; i < layout.views; ++i) {
        int x0 = 0, x1 = 0, y0 = 0, y1 = 0;
        view_pixel_bounds(layout, i, x0, x1, y0, y1);
        int raw_seams = 0, f1_seams = 0, f2_seams = 0;
        for (int y = y0 + 4; y < y1 - 4; ++y) {
            for (int x = x0 + 4; x < x1 - 4; ++x) {
                if (is_seam_red(rgb_at(joined, kWinW, x, y))) continue;
                if (is_seam_red(rgb_at(raw, kWinW, x, y))) ++raw_seams;
                if (is_seam_red(rgb_at(frame1, kWinW, x, y))) ++f1_seams;
                if (is_seam_red(rgb_at(frame2, kWinW, x, y))) ++f2_seams;
            }
        }
        const int mid_y = (y0 + y1) / 2;
        const int left_wing_x = x0 + 8;
        const int right_wing_x = x1 - 9;
        const bool f1_wings =
            rgb_near(rgb_at(frame1, kWinW, left_wing_x, mid_y), kWallLeft) &&
            rgb_near(rgb_at(frame1, kWinW, right_wing_x, mid_y), kWallRight);
        const bool f2_wings =
            rgb_near(rgb_at(frame2, kWinW, left_wing_x, mid_y), kWallLeftMoved) &&
            rgb_near(rgb_at(frame2, kWinW, right_wing_x, mid_y), kWallRightMoved);
        const std::string vp = prefix + " view " + std::to_string(i + 1);
        std::printf("split_seam: %s: raw_seams=%d f1_seams=%d f2_seams=%d f1_wings=%s f2_wings=%s\n", vp.c_str(),
                    raw_seams, f1_seams, f2_seams, f1_wings ? "ok" : "FAIL", f2_wings ? "ok" : "FAIL");
        check(raw_seams >= 10, vp + ": unsealed held-weapon frame reproduces fog red wall seams");
        check(f1_seams == 0, vp + ": frame 1 stays sealed after held-weapon SetN64_ClearDepthRect");
        check(f2_seams == 0, vp + ": frame 2 stays sealed after held-weapon SetN64_ClearDepthRect");
        check(f1_wings, vp + ": frame 1 renders full widescreen side wings outside 4:3");
        check(f2_wings, vp + ": frame 2 updates both widescreen side wings across movement");
    }
}

// The GL cost of one steady split screen frame at the native scale, the S21 Ultra's 4 player case: every view seals in
// place with one copy of an image the size of its own view, so the views together copy one surface however many there
// are; no view reads GL state back (each view's depth clear restores the tracked scissor) and no image is allocated.
void check_split_frame_cost(N64cF3d* f3d, const N64cGfxMem& mem, std::vector<uint32_t>& ram, const Layout& layout)
{
    char err[128] = {};
    check(n64c_f3d_render_scale(f3d, 100, err, sizeof err) != 0, std::string(layout.name) + " cost: set scale 100");
    const std::string prefix = std::string(layout.name) + " cost";
    const ViewStyle style = {kWallLeft, kWallRight, true, true};
    (void)run_and_read(f3d, mem, ram, layout, 1, true, prefix + " warm", style, true);
    write_frame(ram, layout, 1, true, style, true);
    gl_seam = {};
    gl_seam.recording = true;
    N64cDlStats stats{};
    const int cmds = n64c_f3d_run(f3d, &mem, kList, &stats);
    gl_seam.recording = false;
    check(cmds > 0 && !stats.bad && !stats.unknown, prefix + ": the frame runs cleanly");
    long copied = 0;
    bool each_own_size = true;
    for (const auto& blit : gl_seam.blits) {
        const int w = blit.source[2] - blit.source[0], h = blit.source[3] - blit.source[1];
        each_own_size = each_own_size && blit.mask == GL_COLOR_BUFFER_BIT && blit.source[0] == 0 &&
                        blit.source[1] == 0 && blit.destination[2] - blit.destination[0] == w &&
                        blit.destination[3] - blit.destination[1] == h;
        copied += (long)w * h;
    }
    std::printf("split_seam: %s: copies=%zu copied=%ld of %u readbacks=%d allocations=%d\n", prefix.c_str(),
                gl_seam.blits.size(), copied, kWinW * kWinH, gl_seam.readbacks, gl_seam.allocations);
    if (layout.views == 1) {
        check(gl_seam.blits.empty(), prefix + ": full-surface single view swaps sealed color texture with zero copies");
    } else {
        check(gl_seam.blits.size() == (size_t)layout.views, prefix + ": one seal copy per view and no other copy");
    }
    check(each_own_size, prefix + ": every seal copies an image the size of its view, and only colour");
    check(copied <= (long)kWinW * kWinH, prefix + ": the views together copy at most one surface");
    check(gl_seam.readbacks == 0, prefix + ": a steady frame reads no GL state back");
    check(gl_seam.allocations == 0, prefix + ": a steady frame allocates no image");
}
} // namespace

int main(int argc, char** argv)
{
    // This test prices the seal of a frame the same pictures were drawn before: the kept seal of a range that comes back
    // has its own tests, and would turn a seal copy into a restore.
#ifdef _WIN32
    _putenv_s("RAGE_SEAL_CACHE", "0");
#else
    setenv("RAGE_SEAL_CACHE", "0", 1);
#endif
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

    // Full CAMERA.c sequence with wide wings outside 4:3, movement frame updates, and held-weapon partial depth clear
    // under MSAA 1x (off): 1P (native and scaled world target), 2P horizontal (P1 and P2), 3P centre, and 4P.
    check_wide_movement_and_held_weapon(f3d.get(), mem, ram, find_layout("1p"), 0, 100);
    check_wide_movement_and_held_weapon(f3d.get(), mem, ram, find_layout("1p"), 0, 50);
    check_wide_movement_and_held_weapon(f3d.get(), mem, ram, find_layout("2p-horizontal"), 0, 100);
    check_wide_movement_and_held_weapon(f3d.get(), mem, ram, find_layout("3p-centre"), 0, 100);
    check_wide_movement_and_held_weapon(f3d.get(), mem, ram, find_layout("4p"), 0, 100);

    // The weapon's depth clear takes the whole view: the world is sealed before it in every layout, so no wall seam
    // stays fog red (the 4 player demo at 3200x1440 showed red lines down its walls with the seal reading no depth).
    for (const char* name : {"1p", "2p-horizontal", "2p-vertical", "3p-centre", "3p-classic", "4p"})
        check_wide_movement_and_held_weapon(f3d.get(), mem, ram, find_layout(name), 0, 100, true);
    check_wide_movement_and_held_weapon(f3d.get(), mem, ram, find_layout("4p"), 0, 50, true);
    // The same at the render scales that draw each view in its own world target: below and above 100, one view to four.
    for (const int scale : {50, 150, 200})
        for (const char* name : {"1p", "2p-horizontal", "3p-centre", "4p"})
            check_wide_movement_and_held_weapon(f3d.get(), mem, ram, find_layout(name), 0, scale, true);

    // The GL cost of a steady frame of every layout at the native scale.
    for (const char* name : {"1p", "2p-horizontal", "2p-vertical", "3p-centre", "3p-classic", "4p"})
        check_split_frame_cost(f3d.get(), mem, ram, find_layout(name));

    // End-to-end MSAA 4x and 2x through GfxRenderingAPIOGL multisample textures, F3dTargetSync, and per-sample
    // F3dWorldTarget::SealInPlace before resolve: single view (scale 100 and 50), 2-view (horizontal and vertical),
    // 3-view, and 4-view split screen, plus full wide movement + held-weapon depth clear coverage, followed by
    // returning cleanly to MSAA off.
    check(n64c_f3d_msaa_supported(f3d.get(), 4) != 0, "offscreen GL supports 4x MSAA");
    if (n64c_f3d_msaa_supported(f3d.get(), 4)) {
        n64c_f3d_advanced_video(f3d.get(), 0, 4, 0);
        check_layout(f3d.get(), mem, ram, find_layout("1p"), 100, 4);
        check_layout(f3d.get(), mem, ram, find_layout("1p"), 50, 4);
        check_layout(f3d.get(), mem, ram, find_layout("2p-horizontal"), 100, 4);
        check_layout(f3d.get(), mem, ram, find_layout("2p-vertical"), 100, 4);
        check_layout(f3d.get(), mem, ram, find_layout("3p-centre"), 100, 4);
        check_layout(f3d.get(), mem, ram, find_layout("4p"), 100, 4);
        check_wide_movement_and_held_weapon(f3d.get(), mem, ram, find_layout("2p-horizontal"), 4);
        check_wide_movement_and_held_weapon(f3d.get(), mem, ram, find_layout("4p"), 4);
    }
    if (n64c_f3d_msaa_supported(f3d.get(), 2)) {
        n64c_f3d_advanced_video(f3d.get(), 0, 2, 0);
        check_layout(f3d.get(), mem, ram, find_layout("1p"), 100, 2);
    }
    n64c_f3d_advanced_video(f3d.get(), 0, 0, 0);
    check_layout(f3d.get(), mem, ram, find_layout("1p"), 100, 0);

    std::printf("f3d_split_seam: %s (%d checks, %d failures)\n", failures ? "FAIL" : "ok", checks, failures);
    return failures ? 1 : 0;
}
