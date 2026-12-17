// SPDX-License-Identifier: GPL-3.0-or-later
// Offscreen pictures of every split screen layout (1P, 2P stacked, 2P side by side, 3P with the third view centred,
// 3P classic, 4P) on 16:9, 20:9 and 21:9 targets with both HUD LAYOUT choices, drawn by the real renderer
// (n64c_f3d_run) from display lists written the way the camera code writes a view: the view's panel, its viewport and
// scissor, its clear, a perspective ground plane that is wider than the 4:3 picture (hor+), a crosshair at its centre,
// a HUD element anchored to its left edge and one to its right edge, and its border. Every picture is checked by its
// pixels and all of them are stitched into one contact sheet (split-screens.png) in the directory the test is given.
#include "n64c_f3d.h"
#include "split_layouts.h"
#include "ui/n64c_hud.h"
#include "ui/n64c_menu.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <sys/stat.h>
#include <vector>

using SplitTest::Layout;
using SplitTest::Rect;
using SplitTest::Target;

// The options in force (ui/n64c_menu_edition.h): the test flips HUD LAYOUT between its pictures.
extern "C" N64cOptions n64c_menu_committed;

namespace {
constexpr uint32_t kNativeW = 480, kNativeH = 360;
constexpr uint32_t kList = 0x1000, kVertices = 0x8000, kMatrices = 0x9000, kViewports = 0xa000, kColor = 0x40000;
// Each target at half its 1080 line size keeps its aspect and keeps the software renderer quick.
constexpr uint32_t kScaleDown = 2;

int failures = 0, checks = 0;
void check(bool ok, const std::string& what)
{
    ++checks;
    if (!ok) {
        std::fprintf(stderr, "FAIL %s\n", what.c_str());
        ++failures;
    }
}

// The view colours (clear, ground) and the marks, as RGB.
constexpr uint32_t kClear[4] = {0x602020, 0x206020, 0x202070, 0x606020};
constexpr uint32_t kGround[4] = {0xe04040, 0x40d040, 0x4060ff, 0xe0e040};
constexpr uint32_t kHudLeft = 0xffffff, kHudRight = 0xff8000, kCross = 0xff00ff, kBorder = 0x808080;
constexpr uint32_t kFlash = 0x00ffff;

uint16_t rgba5551(uint32_t rgb)
{
    return (uint16_t)((((rgb >> 19) & 31) << 11) | (((rgb >> 11) & 31) << 6) | (((rgb >> 3) & 31) << 1) | 1);
}

struct List {
    std::vector<uint32_t>& ram;
    uint32_t at; // the next command's physical address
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
        emit(0xe3000a01u, 0x00300000u); // G_SETOTHERMODE_H cycle type FILL
        const uint32_t c = rgba5551(rgb);
        emit(0xf7000000u, (c << 16) | c);
        emit(0xf6000000u | xy(r, b), xy(l, t)); // FILL mode draws the lower right pixel too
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

// One view: panel, viewport, scissor, clear, ground plane, crosshair, HUD elements and border.
void write_view(List& list, int views, int player, const Rect& v)
{
    using SplitTest::kHudMargin;
    using SplitTest::kHudWidth;
    n64c_f3d_panel_begin(list.root(), list.cursor(), views, v.left, v.Right());
    // The viewport (gSPViewport, as Camera_SetupViewportAndFog fills it) and the scissor of the view.
    int16_t* vp = reinterpret_cast<int16_t*>(reinterpret_cast<uint8_t*>(list.ram.data()) + kViewports + 16 * player);
    vp[0] = (int16_t)(v.width * 2.0f), vp[1] = (int16_t)(v.height * 2.0f), vp[2] = 511, vp[3] = 0;
    vp[4] = (int16_t)((v.width / 2.0f + v.left) * 4.0f), vp[5] = (int16_t)((v.height / 2.0f + v.top) * 4.0f);
    vp[6] = 511, vp[7] = 0;
    list.emit(0xdc080008u, kViewports + 16 * player);
    list.scissor(v.left, v.top, std::fmin(v.Right(), (float)kNativeW - 1.0f),
                 std::fmin(v.Bottom(), (float)kNativeH - 1.0f));
    list.fill(kClear[player], v.left, v.top, v.Right() - 1.0f, v.Bottom() - 1.0f);
    // A ground plane over the lower half of the view, five times wider than the view's own picture, under a
    // perspective projection (w = z): it reaches whatever the panel shows of the world, hor+.
    list.emit(0xe3000a01u, 0); // 1-cycle
    list.emit(0xfcffffffu, 0xfffe793cu); // G_CC_SHADE
    list.emit(0xd9000000u, 0x00200004u); // shade, smooth; no z, no culling
    list.emit(0xda380007u, kMatrices);       // projection
    list.emit(0xda380003u, kMatrices + 64);  // modelview
    Vtx* vtx = reinterpret_cast<Vtx*>(reinterpret_cast<uint8_t*>(list.ram.data()) + kVertices + 64 * player);
    const uint32_t g = kGround[player];
    const int16_t xs[4] = {-500, 500, 500, -500}, ys[4] = {0, 0, -100, -100};
    for (int i = 0; i < 4; ++i)
        vtx[i] = {{xs[i], ys[i], 100}, 0, {0, 0}, {(uint8_t)(g >> 16), (uint8_t)(g >> 8), (uint8_t)g, 255}};
    list.emit(0x01004008u, kVertices + 64 * player); // G_VTX 4 vertices into 0..3
    list.emit(0x05000204u, 0);                      // G_TRI1 0 1 2
    list.emit(0x05000406u, 0);                      // G_TRI1 0 2 3
    // The crosshair at the view's centre: no anchor.
    const float cx = v.left + v.width / 2.0f, cy = v.top + v.height / 2.0f;
    list.fill(kCross, cx - 2.0f, cy - 6.0f, cx + 2.0f, cy - 2.0f);
    // A HUD element measured from the view's left edge and one from its right edge (Player_DrawHeadsUpDisplay).
    const float hy = v.top + 12.0f;
    n64c_f3d_hud_begin(N64C_HUD_LEFT, list.root(), list.cursor(), views);
    list.fill(kHudLeft, v.left + kHudMargin, hy, v.left + kHudMargin + kHudWidth - 1.0f, hy + 10.0f);
    n64c_f3d_hud_end(list.cursor());
    n64c_f3d_hud_begin(N64C_HUD_RIGHT, list.root(), list.cursor(), views);
    list.fill(kHudRight, v.Right() - kHudMargin - kHudWidth, hy, v.Right() - kHudMargin - 1.0f, hy + 10.0f);
    n64c_f3d_hud_end(list.cursor());
    // The damage flash corners (sprite 520, corners 0 to 3): the view's centre plus a signed x offset, each corner
    // declared a whole view overlay (HUD_ANCHOR_FLASH_FROM_CENTRE): a split screen panel anchors each corner to the
    // edge on its offset's side.
    for (int corner = 0; corner < 4; ++corner) {
        using SplitTest::kFlashHeight;
        using SplitTest::kFlashInset;
        using SplitTest::kFlashWidth;
        const float offset = (corner & 1 ? 1.0f : -1.0f) * (v.width / 2.0f - kFlashInset);
        const float left = offset < 0.0f ? cx + offset : cx + offset - kFlashWidth;
        const float top = corner & 2 ? v.Bottom() - 26.0f - kFlashHeight : v.top + 26.0f;
        n64c_f3d_hud_begin(offset < 0.0f ? N64C_HUD_STRETCH_LEFT : N64C_HUD_STRETCH_RIGHT, list.root(), list.cursor(),
                           views);
        list.fill(kFlash, left, top, left + kFlashWidth - 1.0f, top + kFlashHeight - 1.0f);
        n64c_f3d_hud_end(list.cursor());
    }
    n64c_f3d_panel_end(list.root(), list.cursor(), views);
    // The border (Camera_DrawViewportBorder), in its own panel span as the camera draws it.
    if (views > 1) {
        n64c_f3d_panel_begin(list.root(), list.cursor(), views, v.left, v.Right());
        const struct { int side; float l, t, r, b; } edges[] = {
            {N64C_HUD_TOP, v.left, v.top, v.Right() - 1.0f, v.top + 1.0f},
            {N64C_HUD_BOTTOM, v.left, v.Bottom() - 2.0f, v.Right() - 1.0f, v.Bottom() - 1.0f},
            {N64C_HUD_LEFT, v.left, v.top, v.left + 1.0f, v.Bottom() - 1.0f},
            {N64C_HUD_RIGHT, v.Right() - 2.0f, v.top, v.Right() - 1.0f, v.Bottom() - 1.0f},
        };
        for (const auto& e : edges) {
            n64c_f3d_border_begin(e.side, list.root(), list.cursor());
            list.fill(kBorder, e.l, e.t, e.r, e.b);
            n64c_f3d_border_end(list.cursor());
        }
        n64c_f3d_panel_end(list.root(), list.cursor(), views);
    }
}

void write_frame(std::vector<uint32_t>& ram, const Layout& layout)
{
    const float projection[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 0.5f, 1}, {0, 0, 0, 0}};
    const float identity[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
    write_matrix(ram, kMatrices, projection);
    write_matrix(ram, kMatrices + 64, identity);
    List list{ram, kList};
    list.emit(0xff100000u | (kNativeW - 1), kColor);
    list.scissor(0, 0, kNativeW - 1, kNativeH - 1);
    list.fill(0x000000, 0, 0, kNativeW - 1, kNativeH - 1);
    for (int i = 0; i < layout.views; ++i)
        write_view(list, layout.views, i, layout.view[i]);
    list.emit(0xdf000000u, 0);
}

uint32_t pixel(const std::vector<uint32_t>& rgba, uint32_t w, float x, float y)
{
    const uint32_t c = rgba[(size_t)y * w + (size_t)x];
    return ((c & 0xff) << 16) | (c & 0xff00) | ((c >> 16) & 0xff);
}
bool like(uint32_t got, uint32_t want)
{
    for (int shift = 0; shift <= 16; shift += 8)
        if (std::abs((int)((got >> shift) & 0xff) - (int)((want >> shift) & 0xff)) > 12) return false;
    return true;
}

// The picture's own checks: each panel's clear and ground reach both of its edges, the HUD elements sit where the
// layout puts them, the crosshair is on the panel's centre, and nothing of a panel spills past its edges.
void check_picture(const std::vector<uint32_t>& rgba, uint32_t w, uint32_t h, const Layout& layout,
                   const Target& target, bool corners)
{
    const float ratio = (float)w / kNativeW, ry = (float)h / kNativeH, k = SplitTest::AspectK(target);
    const std::string name = std::string(layout.name) + " " + target.name + (corners ? " CORNERS" : " CENTRE");
    for (int i = 0; i < layout.views; ++i) {
        const Rect& v = layout.view[i];
        const bool whole = layout.views == 1;
        const float x0 = whole ? 0.0f : v.left * ratio, x1 = whole ? (float)w : v.Right() * ratio;
        const float sky = (v.top + v.height * 0.3f) * ry, ground = (v.top + v.height * 0.65f) * ry;
        const std::string p = name + " P" + std::to_string(i + 1);
        if (!whole) {
            check(like(pixel(rgba, w, x0 + 4.0f, sky), kClear[i]) && like(pixel(rgba, w, x1 - 5.0f, sky), kClear[i]),
                  p + ": the clear reaches both panel edges");
        }
        check(like(pixel(rgba, w, x0 + 4.0f, ground), kGround[i]) &&
                  like(pixel(rgba, w, x1 - 5.0f, ground), kGround[i]),
              p + ": the 3D reaches both panel edges (hor+)");
        if (x0 > 6.0f)
            check(!like(pixel(rgba, w, x0 - 3.0f, ground), kGround[i]), p + ": the 3D stops at the panel's left edge");
        if (x1 < (float)w - 6.0f)
            check(!like(pixel(rgba, w, x1 + 2.0f, ground), kGround[i]), p + ": the 3D stops at the panel's right edge");
        const float centre = (x0 + x1) / 2.0f, cy = (v.top + v.height / 2.0f - 4.0f) * ry;
        check(like(pixel(rgba, w, centre, cy), kCross), p + ": the crosshair is on the panel's centre");
        const float pillar = (x1 - x0) * (1.0f - 1.0f / k) / 2.0f;
        const float in = (corners ? 0.0f : pillar) + SplitTest::kHudMargin * ratio / k;
        const float hud_w = SplitTest::kHudWidth * ratio / k, hy = (v.top + 17.0f) * ry;
        check(like(pixel(rgba, w, x0 + in + hud_w / 2.0f, hy), kHudLeft) &&
                  !like(pixel(rgba, w, x0 + in - 3.0f, hy), kHudLeft),
              p + ": the left HUD element " + (corners ? "at the panel edge" : "in the panel's 4:3 inset"));
        check(like(pixel(rgba, w, x1 - in - hud_w / 2.0f, hy), kHudRight) &&
                  !like(pixel(rgba, w, x1 - in + 2.0f, hy), kHudRight),
              p + ": the right HUD element " + (corners ? "at the panel edge" : "in the panel's 4:3 inset"));
        // The four damage flash corners, at the top and at the bottom of the view. The whole view (1P) stretches them
        // edge to edge on both HUD layouts: each sits kFlashInset native pixels in from the target edge at the full
        // target ratio. A split screen panel insets them by kFlashInset from the panel edge on CORNERS and from the
        // inset's edge on CENTRE.
        const float flash_in = whole ? SplitTest::kFlashInset * ratio
                                     : (corners ? 0.0f : pillar) + SplitTest::kFlashInset * ratio / k;
        const float flash_half = SplitTest::kFlashWidth * ratio / (whole ? 1.0f : k) / 2.0f;
        const std::string flash_where = whole     ? "stretched edge to edge"
                                        : corners ? "at the panel corners"
                                                  : "in the panel's 4:3 inset";
        for (const float fy : {v.top + 26.0f + SplitTest::kFlashHeight / 2.0f,
                               v.Bottom() - 26.0f - SplitTest::kFlashHeight / 2.0f}) {
            check(like(pixel(rgba, w, x0 + flash_in + flash_half, fy * ry), kFlash) &&
                      like(pixel(rgba, w, x1 - flash_in - flash_half, fy * ry), kFlash) &&
                      !like(pixel(rgba, w, x0 + flash_in - 3.0f, fy * ry), kFlash) &&
                      !like(pixel(rgba, w, x1 - flash_in + 2.0f, fy * ry), kFlash),
                  p + ": the damage flash corners " + flash_where);
        }
    }
    if (!std::strcmp(layout.name, "3p-centre")) {
        const Rect& v = layout.view[2];
        const float y = (v.top + v.height * 0.8f) * ry;
        check(pixel(rgba, w, 3.0f, y) == 0 && pixel(rgba, w, (float)w - 4.0f, y) == 0,
              name + ": black margins beside the centred P3");
    }
    if (!std::strcmp(layout.name, "3p-classic")) {
        const float y = (kNativeH * 0.75f) * ry;
        check(pixel(rgba, w, (float)w * 0.75f, y) == 0, name + ": the bottom right quadrant stays black");
    }
}

// PNG with stored (uncompressed) deflate blocks: enough for an evidence picture, no library.
uint32_t crc32(const uint8_t* data, size_t size, uint32_t crc = 0)
{
    crc = ~crc;
    for (size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}
void put32(std::vector<uint8_t>& out, uint32_t v)
{
    for (int shift = 24; shift >= 0; shift -= 8) out.push_back((uint8_t)(v >> shift));
}
void chunk(std::vector<uint8_t>& png, const char* type, const std::vector<uint8_t>& data)
{
    put32(png, (uint32_t)data.size());
    std::vector<uint8_t> body(type, type + 4);
    body.insert(body.end(), data.begin(), data.end());
    png.insert(png.end(), body.begin(), body.end());
    put32(png, crc32(body.data(), body.size()));
}
bool write_png(const std::string& path, const std::vector<uint32_t>& rgb, uint32_t w, uint32_t h)
{
    std::vector<uint8_t> raw;
    for (uint32_t y = 0; y < h; ++y) {
        raw.push_back(0);
        for (uint32_t x = 0; x < w; ++x) {
            const uint32_t c = rgb[(size_t)y * w + x];
            raw.push_back((uint8_t)(c >> 16)), raw.push_back((uint8_t)(c >> 8)), raw.push_back((uint8_t)c);
        }
    }
    std::vector<uint8_t> z = {0x78, 0x01};
    uint32_t a = 1, b = 0;
    for (uint8_t byte : raw) a = (a + byte) % 65521, b = (b + a) % 65521;
    for (size_t at = 0; at < raw.size(); at += 65535) {
        const size_t n = std::min<size_t>(65535, raw.size() - at);
        z.push_back(at + n == raw.size() ? 1 : 0);
        z.push_back((uint8_t)n), z.push_back((uint8_t)(n >> 8));
        z.push_back((uint8_t)~n), z.push_back((uint8_t)(~n >> 8));
        z.insert(z.end(), raw.begin() + (long)at, raw.begin() + (long)(at + n));
    }
    put32(z, (b << 16) | a);
    std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'}, header;
    put32(header, w), put32(header, h);
    header.insert(header.end(), {8, 2, 0, 0, 0});
    chunk(png, "IHDR", header);
    chunk(png, "IDAT", z);
    chunk(png, "IEND", {});
    FILE* file = std::fopen(path.c_str(), "wb");
    if (!file) return false;
    const bool ok = std::fwrite(png.data(), 1, png.size(), file) == png.size();
    return std::fclose(file) == 0 && ok;
}
} // namespace

int main(int argc, char** argv)
{
    const std::string out = argc > 1 ? argv[1] : "split-screens";
    mkdir(out.c_str(), 0775);
    int layouts = 0, targets = 0;
    const Layout* layout = SplitTest::Layouts(&layouts);
    const Target* target = SplitTest::Targets(&targets);
    // The sheet: one row per layout, one column per target and HUD layout (CENTRE, then CORNERS), each cell 180 tall.
    constexpr uint32_t cell_h = 180, cell_w = 430, gap = 6;
    const uint32_t columns = (uint32_t)targets * 2, sheet_w = columns * (cell_w + gap) + gap;
    const uint32_t sheet_h = (uint32_t)layouts * (cell_h + gap) + gap;
    std::vector<uint32_t> sheet((size_t)sheet_w * sheet_h, 0x303030);
    std::vector<uint32_t> ram(1u << 20);
    const N64cGfxMem mem{reinterpret_cast<const uint8_t*>(ram.data()), (uint32_t)(ram.size() * 4 - 1), 0};
    for (int t = 0; t < targets; ++t) {
        const uint32_t w = target[t].width / kScaleDown, h = target[t].height / kScaleDown;
        N64cF3dConfig config{};
        config.shaders = argc > 2 ? argv[2] : nullptr;
        config.window_w = w, config.window_h = h, config.fb_w = kNativeW, config.fb_h = kNativeH;
        config.software = 1, config.offscreen = 1;
        const std::unique_ptr<N64cF3d, decltype(&n64c_f3d_close)> f3d(n64c_f3d_open(&config), n64c_f3d_close);
        if (!f3d) {
            std::fprintf(stderr, "cannot open offscreen Fast3D at %ux%u\n", w, h);
            return 1;
        }
        n64c_f3d_widescreen(f3d.get(), 1);
        for (int corners = 0; corners < 2; ++corners) {
            n64c_menu_committed.hud_corners = corners;
            for (int l = 0; l < layouts; ++l) {
                std::fill(ram.begin(), ram.end(), 0u);
                write_frame(ram, layout[l]);
                N64cDlStats stats{};
                check(n64c_f3d_run(f3d.get(), &mem, kList, &stats) > 0 && !stats.bad,
                      std::string(layout[l].name) + ": the list runs");
                std::vector<uint32_t> rgba((size_t)w * h);
                check(n64c_f3d_read(f3d.get(), kColor, rgba.data(), w, h, 0) != 0,
                      std::string(layout[l].name) + ": the picture reads back");
                check_picture(rgba, w, h, layout[l], target[t], corners != 0);
                std::vector<uint32_t> rgb((size_t)w * h);
                for (size_t i = 0; i < rgb.size(); ++i) rgb[i] = pixel(rgba, w, (float)(i % w), (float)(i / w));
                const std::string base = out + "/" + layout[l].name + "-" + target[t].name +
                                         (corners ? "-corners" : "-centre") + ".png";
                check(write_png(base, rgb, w, h), base + ": written");
                // Into the sheet, scaled to the cell height and centred in the cell.
                const uint32_t dw = w * cell_h / h, ox = gap + (uint32_t)(t * 2 + corners) * (cell_w + gap) +
                                                         (cell_w - dw) / 2;
                const uint32_t oy = gap + (uint32_t)l * (cell_h + gap);
                for (uint32_t y = 0; y < cell_h; ++y)
                    for (uint32_t x = 0; x < dw; ++x)
                        sheet[(size_t)(oy + y) * sheet_w + ox + x] = rgb[(size_t)(y * h / cell_h) * w + x * w / dw];
            }
        }
    }
    check(write_png(out + "/split-screens.png", sheet, sheet_w, sheet_h), "contact sheet written");
    if (failures) {
        std::fprintf(stderr, "split screens: %d of %d checks failed\n", failures, checks);
        return 1;
    }
    std::printf("split screens: %d checks ok, %d pictures and the contact sheet in %s\n", checks,
                layouts * targets * 2, out.c_str());
    return 0;
}
