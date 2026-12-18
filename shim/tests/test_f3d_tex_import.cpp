// SPDX-License-Identifier: GPL-3.0-or-later
// End-to-end Fast3D texture importer tests on real offscreen OpenGL:
// 1. G_LOADTILE with G_IM_SIZ_4b sub-tiles (CI4 and I4) at non-zero (offset_x, offset_y) in a larger atlas.
// 2. CI4 and GfxSpTri1 CropTexture agreement on mip pyramids (> 1.625x ratio) and non-mip unclamped loads (1.25x).
// 3. IA4, IA8, IA16, I4 and I8 clamped horizontal crops preserving pre-crop row pitch (LoadBlock and LoadTile).
#include "../gfx/n64c_dl.h"
#include "n64c_f3d.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {
int failures = 0;

void check(bool ok, const char* what)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

void put32(uint8_t* base, uint32_t phys, uint32_t word) { std::memcpy(base + phys, &word, sizeof word); }

class ListWriter {
public:
    ListWriter(uint8_t* base, uint32_t phys) : base_(base), phys_(phys) {}
    void cmd(uint32_t w0, uint32_t w1)
    {
        put32(base_, phys_ + off_, w0);
        put32(base_, phys_ + off_ + 4, w1);
        off_ += 8;
    }

private:
    uint8_t* base_;
    uint32_t phys_;
    uint32_t off_ = 0;
};

constexpr uint32_t kWidth = 320, kHeight = 240;

uint32_t set_timg(uint32_t fmt, uint32_t siz, uint32_t width)
{
    return 0xFD000000u | (fmt << 21) | (siz << 19) | (width - 1u);
}

uint32_t set_tile_w0(uint32_t fmt, uint32_t siz, uint32_t line_qwords, uint32_t tmem)
{
    return 0xF5000000u | (fmt << 21) | (siz << 19) | (line_qwords << 9) | tmem;
}

uint32_t set_tile_w1(uint32_t tile, uint32_t palette, uint32_t cmt, uint32_t cms, uint32_t maskt = 0,
                     uint32_t masks = 0)
{
    return (tile << 24) | (palette << 20) | (cmt << 18) | (maskt << 14) | (cms << 8) | (masks << 4);
}

void emit_texrect(ListWriter& w, uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1, uint32_t tile, int32_t s,
                  int32_t t, uint32_t dsdx, uint32_t dtdy)
{
    w.cmd(0xE4000000u | ((x1 * 4u) << 12) | (y1 * 4u), (tile << 24) | ((x0 * 4u) << 12) | (y0 * 4u));
    w.cmd(0xE1000000u, (((uint32_t)s & 0xffffu) << 16) | ((uint32_t)t & 0xffffu));
    w.cmd(0xF1000000u, ((dsdx & 0xffffu) << 16) | (dtdy & 0xffffu));
}

void emit_lead_draw(ListWriter& w, uint32_t lead_tex_guest)
{
    // Draw one throwaway rectangle outside the test region so the minimal task stream is primed before test rects.
    w.cmd(set_timg(0, 2, 4), lead_tex_guest);
    w.cmd(set_tile_w0(0, 2, 0, 0), set_tile_w1(7, 0, 0, 0));
    w.cmd(0xE6000000u, 0);
    w.cmd(0xF3000000u, (7u << 24) | (15u << 12) | 0x800u);
    w.cmd(set_tile_w0(0, 2, 1, 0), set_tile_w1(0, 0, 2, 2));
    w.cmd(0xF2000000u, (12u << 12) | 12u);
    emit_texrect(w, 280, 8, 296, 24, 0, 0, 0, 0x0100u, 0x0100u);
}

void emit_frame_header(ListWriter& w, uint32_t fb_phys, uint32_t lead_tex_guest)
{
    w.cmd(0xFF100000u | (kWidth - 1u), 0x80000000u | fb_phys); // G_SETCIMG
    w.cmd(0xED000000u, ((kWidth * 4u) << 12) | (kHeight * 4u)); // G_SETSCISSOR
    // Clear framebuffer to dark gray (0x20, 0x20, 0x20).
    w.cmd(0xE7000000u, 0);
    w.cmd(0xEF000000u, 0x00000000u); // 1CYCLE, point filter, TT_NONE, opaque (no alpha blend)
    w.cmd(0xFCFFFFFFu, 0xFFFDF6FBu); // PRIMITIVE
    w.cmd(0xFA000000u, 0x202020FFu);
    w.cmd(0xF6000000u | ((kWidth * 4u) << 12) | (kHeight * 4u), 0);
    w.cmd(0xE7000000u, 0);
    // Point-sampled TEXEL0 combine (G_CC_DECALRGBA: (0 - 0) * 0 + TEXEL0).
    w.cmd(0xFC000000u, 0x00008241u);
    emit_lead_draw(w, lead_tex_guest);
}

void emit_load_tlut(ListWriter& w, uint32_t pal_guest, uint32_t entries)
{
    w.cmd(set_timg(0, 2, 1), pal_guest);
    w.cmd(set_tile_w0(0, 2, 0, 256), set_tile_w1(7, 0, 0, 0));
    w.cmd(0xE6000000u, 0);
    w.cmd(0xF0000000u, (7u << 24) | ((entries - 1u) << 14));
}

bool near_rgb(uint32_t pixel, int er, int eg, int eb, int tol = 8)
{
    const int r = (int)(pixel & 0xffu);
    const int g = (int)((pixel >> 8) & 0xffu);
    const int b = (int)((pixel >> 16) & 0xffu);
    const bool ok = std::abs(r - er) <= tol && std::abs(g - eg) <= tol && std::abs(b - eb) <= tol;
    if (!ok)
        std::fprintf(stderr, "  got rgb=(%d,%d,%d) expected=(%d,%d,%d)\n", r, g, b, er, eg, eb);
    return ok;
}

void set_4b_pixel(uint8_t* img, uint32_t stride_bytes, uint32_t x, uint32_t y, uint8_t nibble)
{
    uint8_t& byte = img[y * stride_bytes + (x >> 1)];
    if (x & 1u)
        byte = (uint8_t)((byte & 0xf0u) | (nibble & 0x0fu));
    else
        byte = (uint8_t)((byte & 0x0fu) | ((nibble & 0x0fu) << 4));
}
} // namespace

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::fprintf(stderr, "usage: test_f3d_tex_import SETTINGS_JSON\n");
        return EXIT_FAILURE;
    }
    const N64cF3dConfig cfg = {nullptr, argv[1], kWidth, kHeight, kWidth, kHeight, 1, 1, 0};
    N64cF3d* f3d = n64c_f3d_open(&cfg);
    check(f3d != nullptr, "open software offscreen renderer");
    if (!f3d)
        return EXIT_FAILURE;

    constexpr uint32_t kRamSize = 0x100000u;
    std::vector<uint8_t> ram(kRamSize, 0);
    uint8_t* const base = ram.data();
    const N64cGfxMem mem = {base, kRamSize - 1u, 0};

    constexpr uint32_t kDlPhys = 0x001000u, kDlGuest = 0x80000000u | kDlPhys;
    constexpr uint32_t kFbPhys = 0x040000u;
    constexpr uint32_t kLeadTex = 0x008000u;
    constexpr uint32_t kPalPhys = 0x009000u;
    constexpr uint32_t kCi4Atlas = 0x010000u;
    constexpr uint32_t kCi4Mip = 0x012000u;
    constexpr uint32_t kCi4Scroll = 0x013000u;
    constexpr uint32_t kIa4Tex = 0x014000u;
    constexpr uint32_t kIa8Tex = 0x015000u;
    constexpr uint32_t kIa16Tex = 0x016000u;
    constexpr uint32_t kI4Tex = 0x017000u;
    constexpr uint32_t kI8Tex = 0x018000u;
    constexpr uint32_t kI4Atlas = 0x019000u;
    constexpr uint32_t kIa4Atlas = 0x01A000u;
    constexpr uint32_t kIa8Atlas = 0x01B000u;

    // Lead texture: 4x4 opaque white RGBA16.
    for (uint32_t i = 0; i < 16; ++i) {
        base[kLeadTex + i * 2] = 0xFF;
        base[kLeadTex + i * 2 + 1] = 0xFF;
    }

    // CI4 RGBA16 palette: 0=black, 1=red, 2=green, 3=blue.
    const uint16_t pal[16] = {0x0001, 0xF801, 0x07C1, 0x003F};
    for (uint32_t i = 0; i < 16; ++i) {
        base[kPalPhys + i * 2] = (uint8_t)(pal[i] >> 8);
        base[kPalPhys + i * 2 + 1] = (uint8_t)(pal[i] & 0xffu);
    }

    // 1. 64x32 CI4 atlas (32 bytes/row): red everywhere except 16x16 sub-tile at (16, 8)
    //    whose left half is green (2) and right half is blue (3).
    for (uint32_t y = 0; y < 32; ++y) {
        for (uint32_t x = 0; x < 64; ++x) {
            uint8_t idx = 1;
            if (x >= 16 && x < 32 && y >= 8 && y < 24)
                idx = x < 24 ? 2 : 3;
            set_4b_pixel(base + kCi4Atlas, 32, x, y, idx);
        }
    }

    // 2. 16x7 CI4 mip pyramid (8 bytes/row): rows 0..3 green (2), mip rows 4..6 red (1).
    for (uint32_t y = 0; y < 7; ++y)
        for (uint32_t x = 0; x < 16; ++x)
            set_4b_pixel(base + kCi4Mip, 8, x, y, y < 4 ? 2 : 1);

    // 3. 16x20 CI4 unclamped non-mip load (ratio 1.25x): rows 0..15 green (2), rows 16..19 blue (3).
    for (uint32_t y = 0; y < 20; ++y)
        for (uint32_t x = 0; x < 16; ++x)
            set_4b_pixel(base + kCi4Scroll, 8, x, y, y < 16 ? 2 : 3);

    // 4. Padded clamped I/IA textures (loaded 16x4, clamped tile 8x4).
    //    For every row y: x in [0..7] is bright on row 0..1 (high intensity, opaque) and mid on row 2..3;
    //    padding columns x in [8..15] are 0 (black). If pitch is lost on crop, row 1/2 skews into black!
    // IA4: 8 bytes/row, 4 rows (32 bytes). part = (intensity << 1) | alpha.
    for (uint32_t y = 0; y < 4; ++y)
        for (uint32_t x = 0; x < 16; ++x)
            set_4b_pixel(base + kIa4Tex, 8, x, y, x < 8 ? (y < 2 ? 0x0Fu : 0x09u) : 0x01u);

    // IA8: 16 bytes/row, 4 rows (64 bytes).
    for (uint32_t y = 0; y < 4; ++y)
        for (uint32_t x = 0; x < 16; ++x)
            base[kIa8Tex + y * 16 + x] = x < 8 ? (y < 2 ? 0xFFu : 0x8Fu) : 0x0Fu;

    // IA16: 32 bytes/row, 4 rows (128 bytes).
    for (uint32_t y = 0; y < 4; ++y) {
        for (uint32_t x = 0; x < 16; ++x) {
            base[kIa16Tex + y * 32 + x * 2] = x < 8 ? (y < 2 ? 240u : 120u) : 0u;
            base[kIa16Tex + y * 32 + x * 2 + 1] = 255u;
        }
    }

    // I4: 8 bytes/row, 4 rows (32 bytes).
    for (uint32_t y = 0; y < 4; ++y)
        for (uint32_t x = 0; x < 16; ++x)
            set_4b_pixel(base + kI4Tex, 8, x, y, x < 8 ? (y < 2 ? 0x0Fu : 0x08u) : 0x00u);

    // I8: 16 bytes/row, 4 rows (64 bytes).
    for (uint32_t y = 0; y < 4; ++y)
        for (uint32_t x = 0; x < 16; ++x)
            base[kI8Tex + y * 16 + x] = x < 8 ? (y < 2 ? 240u : 120u) : 0u;

    // 5. 64x32 I4 atlas (32 bytes/row): 0 everywhere except 16x16 sub-tile at (16, 8) = 0xF (255).
    for (uint32_t y = 0; y < 32; ++y)
        for (uint32_t x = 0; x < 64; ++x)
            set_4b_pixel(base + kI4Atlas, 32, x, y, (x >= 16 && x < 32 && y >= 8 && y < 24) ? 0x0Fu : 0x00u);

    // 6. 64x32 IA4 atlas (32 bytes/row): 0x01 everywhere except 16x16 sub-tile at (16, 8) = 0x0F (252, opaque).
    for (uint32_t y = 0; y < 32; ++y)
        for (uint32_t x = 0; x < 64; ++x)
            set_4b_pixel(base + kIa4Atlas, 32, x, y, (x >= 16 && x < 32 && y >= 8 && y < 24) ? 0x0Fu : 0x01u);

    // 7. 32x16 IA8 atlas (32 bytes/row): 0x0F everywhere except 12x8 sub-tile at (8, 4), cropped to 8x8 -> 0xCF.
    for (uint32_t y = 0; y < 16; ++y)
        for (uint32_t x = 0; x < 32; ++x)
            base[kIa8Atlas + y * 32 + x] = (x >= 8 && x < 16 && y >= 4 && y < 12) ? 0xCFu : 0x0Fu;

    ListWriter w(base, kDlPhys);
    emit_frame_header(w, kFbPhys, 0x80000000u | kLeadTex);

    // Enable RGBA16 TLUT mode (G_TT_RGBA16 = 2 << 14 = 0x8000) and load CI4 palette.
    w.cmd(0xEF008000u, 0x00000000u);
    emit_load_tlut(w, 0x80000000u | kPalPhys, 16);

    // Draw 1: CI4 G_LOADTILE G_IM_SIZ_4b sub-tile (16,8)-(31,23) of 64x32 atlas -> screen (16, 16)-(48, 48).
    w.cmd(0xD7000002u, 0xFFFFFFFFu); // gSPTexture level=0
    w.cmd(set_timg(2, 0, 64), 0x80000000u | kCi4Atlas);
    w.cmd(set_tile_w0(2, 0, 1, 0), set_tile_w1(7, 0, 0, 0));
    w.cmd(0xE6000000u, 0);
    w.cmd(0xF4000000u | ((16u << 2) << 12) | (8u << 2), (7u << 24) | ((31u << 2) << 12) | (23u << 2));
    w.cmd(0xE7000000u, 0);
    w.cmd(set_tile_w0(2, 0, 1, 0), set_tile_w1(0, 0, 2, 2));
    w.cmd(0xF2000000u | ((16u << 2) << 12) | (8u << 2), ((31u << 2) << 12) | (23u << 2));
    emit_texrect(w, 16, 16, 48, 48, 0, 16 << 5, 8 << 5, 0x0200u, 0x0200u);

    // Draw 2: CI4 mip pyramid (16x7 loaded, tile 16x4, level=2, WRAP with non-zero masks) -> screen (64, 16)-(96, 48).
    w.cmd(0xD7001002u, 0xFFFFFFFFu); // gSPTexture level=2
    w.cmd(set_timg(2, 2, 1), 0x80000000u | kCi4Mip);
    w.cmd(set_tile_w0(2, 2, 0, 0), set_tile_w1(7, 0, 0, 0));
    w.cmd(0xE6000000u, 0);
    w.cmd(0xF3000000u, (7u << 24) | (27u << 12) | 0x800u); // 28 16-bit words = 56 bytes = 16x7 CI4
    w.cmd(0xE7000000u, 0);
    w.cmd(set_tile_w0(2, 0, 1, 0), set_tile_w1(0, 0, 0, 0, 2, 4)); // genuinely WRAP (maskt=2, masks=4)
    w.cmd(0xF2000000u, ((15u << 2) << 12) | (3u << 2)); // 16x4 base tile
    emit_texrect(w, 64, 16, 96, 48, 0, 0, 0, 0x0200u, 0x0100u);

    // Draw 3: CI4 non-mip unclamped 16x20 load over 16x16 tile (ratio 1.25x, level=0) -> screen (112, 16)-(144, 48)
    //         sampling t = 18 (row 18 -> must be blue, not falsely cropped to 16 rows).
    w.cmd(0xD7000002u, 0xFFFFFFFFu); // gSPTexture level=0
    w.cmd(set_timg(2, 2, 1), 0x80000000u | kCi4Scroll);
    w.cmd(set_tile_w0(2, 2, 0, 0), set_tile_w1(7, 0, 0, 0));
    w.cmd(0xE6000000u, 0);
    w.cmd(0xF3000000u, (7u << 24) | (79u << 12) | 0x800u); // 80 16-bit words = 160 bytes = 16x20 CI4
    w.cmd(0xE7000000u, 0);
    w.cmd(set_tile_w0(2, 0, 1, 0), set_tile_w1(0, 0, 0, 0, 4, 4)); // genuinely WRAP (maskt=4, masks=4)
    w.cmd(0xF2000000u, ((15u << 2) << 12) | (15u << 2)); // 16x16 tile
    emit_texrect(w, 112, 16, 144, 48, 0, 0, 18 << 5, 0x0000u, 0x0000u);

    // Disable TLUT for I/IA formats.
    w.cmd(0xEF000000u, 0x00000000u);

    // Helper for Draw 4..8: LoadBlock padded 16x4 texture, clamped tile 8x4, draw into 32x32 rect at (rx, 80).
    auto draw_clamped_block = [&](uint32_t fmt, uint32_t siz, uint32_t line_qwords, uint32_t load_16b_words,
                                  uint32_t tex_phys, uint32_t rx) {
        w.cmd(set_timg(fmt, 2, 1), 0x80000000u | tex_phys);
        w.cmd(set_tile_w0(fmt, 2, 0, 0), set_tile_w1(7, 0, 0, 0));
        w.cmd(0xE6000000u, 0);
        w.cmd(0xF3000000u, (7u << 24) | ((load_16b_words - 1u) << 12) | 0x800u);
        w.cmd(0xE7000000u, 0);
        w.cmd(set_tile_w0(fmt, siz, line_qwords, 0), set_tile_w1(0, 0, 2, 2)); // CLAMP S & T
        w.cmd(0xF2000000u, ((7u << 2) << 12) | (3u << 2)); // 8x4 cropped tile
        emit_texrect(w, rx, 80, rx + 32, 112, 0, 0, 0, 0x0100u, 0x0080u);
    };
    draw_clamped_block(3, 0, 1, 16, kIa4Tex, 16);   // IA4: 32 bytes = 16 16-bit words, line=1 qword (8 bytes)
    draw_clamped_block(3, 1, 2, 32, kIa8Tex, 64);   // IA8: 64 bytes = 32 16-bit words, line=2 qwords (16 bytes)
    draw_clamped_block(3, 2, 4, 64, kIa16Tex, 112); // IA16: 128 bytes = 64 16-bit words, line=4 qwords (32 bytes)
    draw_clamped_block(4, 0, 1, 16, kI4Tex, 160);   // I4: 32 bytes = 16 16-bit words, line=1 qword (8 bytes)
    draw_clamped_block(4, 1, 2, 32, kI8Tex, 208);   // I8: 64 bytes = 32 16-bit words, line=2 qwords (16 bytes)

    // Draw 9: I4 G_LOADTILE G_IM_SIZ_4b sub-tile (16,8)-(31,23) of 64x32 atlas -> screen (16, 144)-(48, 176).
    w.cmd(set_timg(4, 0, 64), 0x80000000u | kI4Atlas);
    w.cmd(set_tile_w0(4, 0, 1, 0), set_tile_w1(7, 0, 0, 0));
    w.cmd(0xE6000000u, 0);
    w.cmd(0xF4000000u | ((16u << 2) << 12) | (8u << 2), (7u << 24) | ((31u << 2) << 12) | (23u << 2));
    w.cmd(0xE7000000u, 0);
    w.cmd(set_tile_w0(4, 0, 1, 0), set_tile_w1(0, 0, 2, 2));
    w.cmd(0xF2000000u | ((16u << 2) << 12) | (8u << 2), ((31u << 2) << 12) | (23u << 2));
    emit_texrect(w, 16, 144, 48, 176, 0, 16 << 5, 8 << 5, 0x0200u, 0x0200u);

    // Draw 10: IA4 G_LOADTILE G_IM_SIZ_4b sub-tile (16,8)-(31,23) of 64x32 atlas -> screen (64, 144)-(96, 176).
    w.cmd(set_timg(3, 0, 64), 0x80000000u | kIa4Atlas);
    w.cmd(set_tile_w0(3, 0, 1, 0), set_tile_w1(7, 0, 0, 0));
    w.cmd(0xE6000000u, 0);
    w.cmd(0xF4000000u | ((16u << 2) << 12) | (8u << 2), (7u << 24) | ((31u << 2) << 12) | (23u << 2));
    w.cmd(0xE7000000u, 0);
    w.cmd(set_tile_w0(3, 0, 1, 0), set_tile_w1(0, 0, 2, 2));
    w.cmd(0xF2000000u | ((16u << 2) << 12) | (8u << 2), ((31u << 2) << 12) | (23u << 2));
    emit_texrect(w, 64, 144, 96, 176, 0, 16 << 5, 8 << 5, 0x0200u, 0x0200u);

    // Draw 11: IA8 G_LOADTILE sub-tile (8,4)-(19,11) clamped to (8,4)-(15,11) -> screen (112, 144)-(144, 176).
    w.cmd(set_timg(3, 1, 32), 0x80000000u | kIa8Atlas);
    w.cmd(set_tile_w0(3, 1, 2, 0), set_tile_w1(7, 0, 0, 0));
    w.cmd(0xE6000000u, 0);
    w.cmd(0xF4000000u | ((8u << 2) << 12) | (4u << 2), (7u << 24) | ((19u << 2) << 12) | (11u << 2));
    w.cmd(0xE7000000u, 0);
    w.cmd(set_tile_w0(3, 1, 2, 0), set_tile_w1(0, 0, 2, 2));
    w.cmd(0xF2000000u | ((8u << 2) << 12) | (4u << 2), ((15u << 2) << 12) | (11u << 2));
    emit_texrect(w, 112, 144, 144, 176, 0, 8 << 5, 4 << 5, 0x0100u, 0x0100u);

    w.cmd(0xDF000000u, 0); // G_ENDDL

    N64cDlStats stats{};
    n64c_f3d_group_begin(f3d);
    check(n64c_f3d_run(f3d, &mem, kDlGuest, &stats) > 0 && !stats.bad && !stats.unknown, "display list runs");
    n64c_f3d_group_end(f3d);

    std::vector<uint32_t> pic((size_t)kWidth * kHeight, 0);
    check(n64c_f3d_read(f3d, kFbPhys, pic.data(), kWidth, kHeight, kHeight) == 1, "read back rendered frame");
    auto at = [&](uint32_t x, uint32_t y) { return pic[(size_t)y * kWidth + x]; };

    // Verify Draw 1: CI4 LoadTile 4b sub-tile left=green, right=blue.
    check(near_rgb(at(24, 32), 0, 255, 0), "CI4 LoadTile 4b sub-tile left half is green");
    check(near_rgb(at(40, 32), 0, 0, 255), "CI4 LoadTile 4b sub-tile right half is blue");

    // Verify Draw 2: CI4 mip pyramid cropped to 16x4 -> bottom half (t in [4..8)) wraps back to green, never red.
    check(near_rgb(at(80, 24), 0, 255, 0), "CI4 mip pyramid top half is green");
    check(near_rgb(at(80, 40), 0, 255, 0), "CI4 mip pyramid bottom half wraps to base tile green");

    // Verify Draw 3: CI4 non-mip unclamped 1.25x load keeps rows 16..19 -> samples blue.
    check(near_rgb(at(128, 32), 0, 0, 255), "CI4 unclamped non-mip 1.25x load keeps rows past tile height");

    // Verify Draw 4..8: IA4, IA8, IA16, I4, I8 clamped horizontal crop preserves source pitch on all rows.
    check(near_rgb(at(32, 88), 252, 252, 252), "IA4 cropped top rows decode bright without pitch skew");
    check(near_rgb(at(32, 104), 144, 144, 144), "IA4 cropped bottom rows decode mid without pitch skew");

    check(near_rgb(at(80, 88), 255, 255, 255), "IA8 cropped top rows decode bright without pitch skew");
    check(near_rgb(at(80, 104), 136, 136, 136), "IA8 cropped bottom rows decode mid without pitch skew");

    check(near_rgb(at(128, 88), 240, 240, 240), "IA16 cropped top rows decode bright without pitch skew");
    check(near_rgb(at(128, 104), 120, 120, 120), "IA16 cropped bottom rows decode mid without pitch skew");

    check(near_rgb(at(176, 88), 255, 255, 255), "I4 cropped top rows decode bright without pitch skew");
    check(near_rgb(at(176, 104), 136, 136, 136), "I4 cropped bottom rows decode mid without pitch skew");

    check(near_rgb(at(224, 88), 240, 240, 240), "I8 cropped top rows decode bright without pitch skew");
    check(near_rgb(at(224, 104), 120, 120, 120), "I8 cropped bottom rows decode mid without pitch skew");

    // Verify Draw 9..11: I4/IA4 LoadTile 4b sub-tiles and IA8 LoadTile clamped sub-tile.
    check(near_rgb(at(32, 160), 255, 255, 255), "I4 LoadTile 4b sub-tile samples inside the offset tile");
    check(near_rgb(at(80, 160), 252, 252, 252), "IA4 LoadTile 4b sub-tile samples inside the offset tile");
    check(near_rgb(at(128, 160), 204, 204, 204), "IA8 LoadTile clamped sub-tile preserves full image stride");

    n64c_f3d_close(f3d);
    std::printf("f3d_tex_import: %s (%d failures)\n", failures ? "FAIL" : "ok", failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
