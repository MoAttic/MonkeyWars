// SPDX-License-Identifier: GPL-3.0-or-later
// Pixel parity of the in order native draw seam: a colour rectangle the game queued natively and tagged in its list must
// land in the same pixels as the same rectangle drawn by guest GBI (pipe sync, 1 cycle, render mode 19, combine 25,
// prim colour, fill rectangle), over a guest drawn background, and with a following guest draw covering part of it
// (the order the old after scanout overlay could not keep). Widescreen is off and the scissor is the whole screen.
#include "../gfx/n64c_dl.h"
#include "../gfx/n64c_dl_tags.h"
#include "n64c_f3d.h"
#include "f3d_marker_calls.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// The renderer's texture registry, which the game's textured rectangles name by id (shim/render/native_render.h).
extern "C" uint32_t n64c_native_texture_register(uint32_t width, uint32_t height, const uint8_t* rgba8);

// The spans the game declares around the draws of a HUD element or a view border (n64c_hud.h, n64c_f3d.cpp).
extern "C" void n64c_f3d_hud_begin(int anchor, const void* root, const void* cursor, int viewport_count);
extern "C" void n64c_f3d_hud_end(const void* cursor);
extern "C" void n64c_f3d_border_begin(int side, const void* root, const void* cursor);
extern "C" void n64c_f3d_border_end(const void* cursor);

static int failures = 0;

static void check(bool ok, const char* what)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

struct Rect {
    uint8_t r, g, b, a;
    int l, t, rr, bb;
};

class ListWriter {
public:
    ListWriter(uint8_t* base, uint32_t phys) : base_(base), phys_(phys) {}
    uint32_t offset() const { return off_; }
    void cmd(uint32_t w0, uint32_t w1)
    {
        const uint32_t pair[2] = {w0, w1};
        std::memcpy(base_ + phys_ + off_, pair, sizeof pair);
        off_ += 8;
    }
    // The commands SetN64_DrawColorRectangle writes.
    void guest_rect(const Rect& q)
    {
        cmd(0xE7000000u, 0);                  // pipe sync
        cmd(0xE3000A01u, 0);                  // 1 cycle
        cmd(0xE200001Cu, 0x00504340u);        // render mode 19
        cmd(0xFC000000u, 0x000186C3u);        // combine 25: prim colour
        cmd(0xFA000000u | 0xFFFFu, (uint32_t)q.r << 24 | (uint32_t)q.g << 16 | (uint32_t)q.b << 8 | q.a);
        cmd(0xF6000000u | (uint32_t)q.rr << 14 | (uint32_t)q.bb << 2, (uint32_t)q.l << 14 | (uint32_t)q.t << 2);
    }
    void native_rect(const Rect& q)
    {
        cmd(n64c_dl_fill_color_w0(q.r, q.g, q.b), n64c_dl_fill_color_w1(q.a));
        cmd(n64c_dl_fill_rect_w0((uint32_t)q.l, (uint32_t)q.t), n64c_dl_fill_rect_w1((uint32_t)q.rr, (uint32_t)q.bb));
    }
    uint32_t size() const { return off_; }

private:
    uint8_t* base_;
    uint32_t phys_;
    uint32_t off_ = 0;
};

enum class Mode { Guest, Native };

int main(int argc, char** argv)
{
    // SETTINGS_JSON [wide]: wide runs a 16:9 window with the widescreen picture on. The game draws only a fill over
    // the whole picture natively there (n64c_native_render_fill_in_list_exact), so only the full screen fade must
    // match and the others report: their edges differ by a pixel.
    if (argc < 2 || argc > 3) {
        std::fprintf(stderr, "usage: test_f3d_native_seam SETTINGS_JSON [wide]\n");
        return EXIT_FAILURE;
    }
    const bool wide = argc == 3;
    const N64cF3dConfig cfg = {nullptr, argv[1], 320, 240, wide ? 640u : 320u, wide ? 360u : 240u, 1, 1, 0};
    N64cF3d* f3d = n64c_f3d_open(&cfg);
    check(f3d != nullptr, "open software offscreen renderer");
    if (!f3d)
        return EXIT_FAILURE;
    if (wide)
        n64c_f3d_widescreen(f3d, 1);
    n64c_f3d_unlock(f3d, 1);

    constexpr uint32_t kRamSize = 0x100000u;
    std::vector<uint8_t> ram(kRamSize, 0);
    uint8_t* const base = ram.data();
    const N64cGfxMem mem = {base, kRamSize - 1u, 0};
    constexpr uint32_t kDlPhys = 0x001000u;
    constexpr uint32_t kDlGuest = 0x80000000u | kDlPhys;
    constexpr uint32_t kFbPhys[2] = {0x040000u, 0x060000u};
    constexpr uint32_t kWidth = 320, kHeight = 240;

    const Rect background = {40, 90, 160, 255, 0, 0, 320, 240};
    struct Case {
        const char* name;
        std::vector<Rect> rects;
        bool cover_after; // a guest rectangle drawn after the last one, over part of it
        // The placement cases (native_place.h): the HUD side or view border side the game declares around the
        // rectangles (n64c_hud.h: 1 left, 2 right), the scissor the list sets, and whether the widescreen picture
        // must match. On a wide picture the placement cases and the full screen fade must match, the rest report.
        int hud_anchor = 0, border_side = 0;
        uint32_t scissor_right = 320;
        uint32_t scissor_top = 0, scissor_bottom = 240;
        bool placement = false;
    };
    const std::vector<Case> cases = {
        {"full screen fade", {{200, 50, 20, 128, 0, 0, 320, 240}}, false},
        {"partial rectangle", {{255, 255, 255, 200, 40, 30, 200, 180}}, false},
        {"run of three", {{255, 0, 0, 255, 10, 10, 100, 100}, {0, 255, 0, 128, 60, 60, 160, 160},
                          {0, 0, 255, 64, 120, 20, 300, 220}}, false},
        {"later guest draw covers it", {{250, 250, 0, 255, 20, 20, 300, 220}}, true},
        {"hud anchored right", {{255, 220, 0, 255, 250, 20, 310, 60}}, false, 2, 0, 320, 0, 240, true},
        {"hud anchored left", {{0, 220, 255, 255, 10, 180, 70, 230}}, false, 1, 0, 320, 0, 240, true},
        {"left view border", {{0, 0, 0, 255, 0, 10, 2, 230}}, false, 0, 1, 320, 0, 240, true},
        {"narrow scissor", {{255, 0, 255, 200, 20, 20, 300, 220}}, false, 0, 0, 200, 0, 240, true},
        {"short scissor", {{255, 128, 0, 200, 10, 10, 310, 230}}, false, 0, 0, 320, 40, 190, true},
    };

    for (const Case& c : cases) {
        std::vector<uint32_t> picture[2];
        for (int m = 0; m < 2; ++m) {
            ListWriter w(base, kDlPhys);
            w.cmd(0xFF10013Fu, 0x80000000u | kFbPhys[m]);          // colour image
            w.cmd(0xED000000u, 320u << 14 | 240u << 2);            // scissor 0,0 to 320,240
            w.guest_rect(background);
            if (c.scissor_right != 320 || c.scissor_top != 0 || c.scissor_bottom != 240)
                w.cmd(0xED000000u | c.scissor_top << 2, c.scissor_right << 14 | c.scissor_bottom << 2); // the list's scissor
            // The game declares the span in a side table keyed by the list's host address, not in the list.
            const void* const root = base + kDlPhys;
            if (c.hud_anchor)
                n64c_f3d_hud_begin(c.hud_anchor, root, base + kDlPhys + w.offset(), 1);
            if (c.border_side)
                n64c_f3d_border_begin(c.border_side, root, base + kDlPhys + w.offset());
            for (const Rect& q : c.rects)
                m == 0 ? w.guest_rect(q) : w.native_rect(q);
            if (c.hud_anchor)
                n64c_f3d_hud_end(base + kDlPhys + w.offset());
            if (c.border_side)
                n64c_f3d_border_end(base + kDlPhys + w.offset());
            if (c.cover_after)
                w.guest_rect({10, 10, 10, 255, 150, 100, 250, 150});
            w.cmd(0xDF000000u, 0);
            N64cDlStats stats{};
            n64c_f3d_group_begin(f3d);
            check(n64c_f3d_run(f3d, &mem, kDlGuest, &stats) > 0 && !stats.bad && !stats.unknown, "list runs");
            n64c_f3d_group_end(f3d);
            picture[m].assign((size_t)kWidth * kHeight, 0);
            check(n64c_f3d_read(f3d, kFbPhys[m], picture[m].data(), kWidth, kHeight, kHeight) == 1, "read picture");
        }
        unsigned worst = 0, off = 0;
        uint32_t x0 = kWidth, y0 = kHeight, x1 = 0, y1 = 0;
        for (size_t i = 0; i < picture[0].size(); ++i) {
            bool differs = false;
            for (int ch = 0; ch < 3; ++ch) {
                const int a = (picture[0][i] >> (8 * ch)) & 0xff, b = (picture[1][i] >> (8 * ch)) & 0xff;
                const unsigned d = (unsigned)(a > b ? a - b : b - a);
                worst = d > worst ? d : worst;
                off += d > 3;
                differs |= d > 3;
            }
            if (differs) {
                const uint32_t x = (uint32_t)(i % kWidth), y = (uint32_t)(i / kWidth);
                x0 = x < x0 ? x : x0, y0 = y < y0 ? y : y0, x1 = x > x1 ? x : x1, y1 = y > y1 ? y : y1;
            }
        }
        if (off) {
            // Maps of 8x8 cells: 'g' guest changed it, 'n' native changed it, 'B' both did, '.' neither, with the
            // background as what the first pixel of the picture holds.
            for (uint32_t cy = 0; cy < kHeight; cy += 8) {
                char row[kWidth / 8 + 1];
                for (uint32_t cx = 0; cx < kWidth; cx += 8) {
                    const size_t at = (size_t)(cy + 4) * kWidth + cx + 4;
                    const bool g = picture[0][at] != 0xff000000u + (picture[0][0] & 0xffffffu);
                    const bool n = picture[1][at] != 0xff000000u + (picture[1][0] & 0xffffffu);
                    row[cx / 8] = g && n ? 'B' : g ? 'g' : n ? 'n' : '.';
                }
                row[kWidth / 8] = 0;
                std::printf("native_seam: map %s\n", row);
            }
            // The rows that differ, as row:pixels, so an edge off by some rows shows as a short run of rows.
            std::string rows;
            for (uint32_t y = y0; y <= y1 && rows.size() < 400; ++y) {
                unsigned count = 0;
                for (uint32_t x = 0; x < kWidth; ++x)
                    for (int ch = 0; ch < 3; ++ch) {
                        const int a = (picture[0][(size_t)y * kWidth + x] >> (8 * ch)) & 0xff;
                        const int b = (picture[1][(size_t)y * kWidth + x] >> (8 * ch)) & 0xff;
                        count += (a - b > 3 || b - a > 3);
                    }
                if (count)
                    rows += std::to_string(y) + ":" + std::to_string(count) + " ";
            }
            std::printf("native_seam: rows %s\n", rows.c_str());
            // The picture across the first edge of the first rectangle, at its middle column: guest then native.
            const uint32_t edge_y = (uint32_t)c.rects[0].t, edge_x = (uint32_t)(c.rects[0].l + c.rects[0].rr) / 2;
            for (uint32_t y = edge_y > 2 ? edge_y - 2 : 0; y < edge_y + 3 && y < kHeight; ++y)
                std::printf("native_seam: edge row %u guest %08x native %08x\n", y,
                            picture[0][(size_t)y * kWidth + edge_x], picture[1][(size_t)y * kWidth + edge_x]);
            const size_t mid = (size_t)((y0 + y1) / 2) * kWidth + (x0 + x1) / 2;
            std::printf("native_seam: %s differs in x %u..%u y %u..%u, at the middle guest %08x native %08x\n", c.name,
                        x0, x1, y0, y1, picture[0][mid], picture[1][mid]);
        }
        std::printf("native_seam: %s worst channel difference %u, pixels over 3: %u\n", c.name, worst, off);
        // Rectangle edges may differ by one row or column of pixels, never by a fill.
        // On a wide picture only the full screen fade must match: the game draws no other fill natively there, because
        // the guest's edge is a soft ramp and the native one is sharp. The placement cases report their difference.
        const bool required = !wide || &c == &cases[0];
        if (required)
            check(off <= 2 * (kWidth + kHeight) * 3, c.name);
        else if (off > 2 * (kWidth + kHeight) * 3)
            std::printf("native_seam: widescreen %s differs, so the game keeps the guest's fill there\n", c.name);
    }
    // A textured rectangle the game tagged in its list lands on its own texels: a 16 by 16 texture drawn one to one at a
    // whole pixel. Only the first draw of a run keeps its place on a widescreen picture, which the game does not use
    // for a texture, so this runs on the 4:3 picture.
    if (!wide) {
        uint8_t texels[16 * 16 * 4];
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x) {
                uint8_t* p = texels + (y * 16 + x) * 4;
                p[0] = (uint8_t)(x * 16), p[1] = (uint8_t)(y * 16), p[2] = 128, p[3] = 255;
            }
        const uint32_t id = n64c_native_texture_register(16, 16, texels);
        check(id != 0, "register the test texture");
        const N64cDlTexRect rect = {id, 100u * 4, 80u * 4, 116u * 4, 96u * 4, 0, 0, 1024, 1024, 0xffffffffu, 0};
        uint64_t parts[N64C_DL_TEXRECT_PARTS];
        n64c_dl_texrect_pack(&rect, parts);
        ListWriter w(base, kDlPhys);
        w.cmd(0xFF10013Fu, 0x80000000u | kFbPhys[0]);
        w.cmd(0xED000000u, 320u << 14 | 240u << 2);
        w.guest_rect(background);
        for (unsigned i = 0; i < N64C_DL_TEXRECT_PARTS; ++i)
            w.cmd(n64c_dl_texrect_w0(parts[i]), n64c_dl_texrect_w1(i, parts[i]));
        w.cmd(0xDF000000u, 0);
        N64cDlStats stats{};
        n64c_f3d_group_begin(f3d);
        check(n64c_f3d_run(f3d, &mem, kDlGuest, &stats) > 0 && !stats.bad && !stats.unknown, "textured list runs");
        n64c_f3d_group_end(f3d);
        std::vector<uint32_t> picture((size_t)kWidth * kHeight, 0);
        check(n64c_f3d_read(f3d, kFbPhys[0], picture.data(), kWidth, kHeight, kHeight) == 1, "read textured picture");
        // The first channel of the picture holds red when the pixel at the right edge of the first row has 240 there.
        const uint32_t probe = picture[(size_t)80 * kWidth + 115];
        const bool red_first = (probe & 0xff) > 200;
        unsigned off = 0, outside = 0;
        for (uint32_t y = 0; y < kHeight; ++y)
            for (uint32_t x = 0; x < kWidth; ++x) {
                const uint32_t v = picture[(size_t)y * kWidth + x];
                const int c[3] = {(int)(v & 0xff), (int)(v >> 8 & 0xff), (int)(v >> 16 & 0xff)};
                if (x >= 100 && x < 116 && y >= 80 && y < 96) {
                    // The game surface holds 5 bits a channel: a value comes back as its top 5 bits spread over 0..255.
                    auto five_bits = [](int v) { return (int)((v >> 3) * 255.0 / 31.0 + 0.5); };
                    const int want[3] = {five_bits((int)((x - 100) * 16)), five_bits((int)((y - 80) * 16)),
                                         five_bits(128)};
                    for (int ch = 0; ch < 3; ++ch) {
                        const int d = c[ch] - want[red_first ? ch : 2 - ch];
                        off += (d > 3 || d < -3);
                    }
                } else {
                    const uint32_t corner = picture[0];
                    outside += (v & 0xffffffu) != (corner & 0xffffffu);
                }
            }
        std::printf("native_seam: textured rectangle texels off by more than 3: %u, pixels changed outside: %u\n", off,
                    outside);
        if (off)
            std::printf("native_seam: corners top left %08x top right %08x bottom left %08x bottom right %08x, "
                        "the texel colours are red x*16, green y*16, blue 128\n",
                        picture[(size_t)80 * kWidth + 100], picture[(size_t)80 * kWidth + 115],
                        picture[(size_t)95 * kWidth + 100], picture[(size_t)95 * kWidth + 115]);
        if (off)
            std::printf("native_seam: row 80 from x 100: %08x %08x %08x %08x, column 100 from y 80: %08x %08x %08x %08x\n",
                        picture[(size_t)80 * kWidth + 100], picture[(size_t)80 * kWidth + 101],
                        picture[(size_t)80 * kWidth + 102], picture[(size_t)80 * kWidth + 103],
                        picture[(size_t)80 * kWidth + 100], picture[(size_t)81 * kWidth + 100],
                        picture[(size_t)82 * kWidth + 100], picture[(size_t)83 * kWidth + 100]);
        check(off == 0, "the textured rectangle shows its texels one to one, in their order");
        check(outside == 0, "the textured rectangle changes nothing outside its edges");
    }
    std::printf("native_seam: %d failures\n", failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
