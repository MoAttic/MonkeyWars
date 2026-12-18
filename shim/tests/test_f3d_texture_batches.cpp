// SPDX-License-Identifier: GPL-3.0-or-later
// A texture rectangle whose texture the tile already holds joins the draw under way: the interpreter submits a draw
// when a texture import selects another GL texture, not when the game loads the same texture again (cmake patch of
// TextureCacheLookup). The pictures must not change. Six rectangles are drawn from one texture the game loads again
// before each of them, and again from two identical copies of the texture at other addresses that the game loads in
// turn, which makes every load select another texture and so every rectangle its own draw. The pictures must match,
// and the rectangles must be on them.
#include "../gfx/n64c_dl.h"
#include "n64c_f3d.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

static int failures = 0;

static void check(bool ok, const char* what)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

static void put32(uint8_t* base, uint32_t phys, uint32_t word) { std::memcpy(base + phys, &word, sizeof word); }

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

// A 4x4 RGBA16 texture, the first texel of each pair in the high half of its word.
static void put_texture(uint8_t* base, uint32_t phys)
{
    const uint16_t texels[16] = {0xF801, 0x07C1, 0x003F, 0xFFC1, 0x07C1, 0x003F, 0xFFC1, 0xF801,
                                 0x003F, 0xFFC1, 0xF801, 0x07C1, 0xFFC1, 0xF801, 0x07C1, 0x003F};
    for (int i = 0; i < 16; i += 2)
        put32(base, phys + (uint32_t)i * 2, (uint32_t)texels[i] << 16 | texels[i + 1]);
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::fprintf(stderr, "usage: test_f3d_texture_batches SETTINGS_JSON\n");
        return EXIT_FAILURE;
    }
    const N64cF3dConfig cfg = {nullptr, argv[1], 320, 240, 320, 240, 1, 1, 0};
    N64cF3d* f3d = n64c_f3d_open(&cfg);
    check(f3d != nullptr, "open software offscreen renderer");
    if (!f3d)
        return EXIT_FAILURE;
    n64c_f3d_unlock(f3d, 1);

    constexpr uint32_t kRamSize = 0x100000u;
    std::vector<uint8_t> ram(kRamSize, 0);
    uint8_t* const base = ram.data();
    const N64cGfxMem mem = {base, kRamSize - 1u, 0};
    constexpr uint32_t kDlPhys = 0x001000u, kDlGuest = 0x80000000u | kDlPhys;
    constexpr uint32_t kTexture[2] = {0x8000u, 0x9000u};
    constexpr uint32_t kFbPhys[2] = {0x040000u, 0x060000u};
    constexpr uint32_t kWidth = 320, kHeight = 240;
    put_texture(base, kTexture[0]);
    put_texture(base, kTexture[1]);

    std::vector<uint32_t> picture[2];
    for (int alternate = 0; alternate < 2; ++alternate) {
        ListWriter w(base, kDlPhys);
        w.cmd(0xFF10013Fu, 0x80000000u | kFbPhys[alternate]);  // colour image
        w.cmd(0xED000000u, 320u << 14 | 240u << 2);           // scissor
        w.cmd(0xE3000A01u, 0);                                 // 1 cycle
        w.cmd(0xE200001Cu, 0x00504340u);                       // render mode
        w.cmd(0xFC000000u, 0x00008241u);                       // combine: texel 0
        for (uint32_t r = 0; r < 6; ++r) {
            const uint32_t at = 0x80000000u | kTexture[alternate ? r & 1u : 0u];
            w.cmd(0xFD000000u | 0u << 21 | 2u << 19 | 3u, at);                   // texture image: RGBA 16 bit, 4 wide
            w.cmd(0xF5000000u | 0u << 21 | 2u << 19 | 0u << 9 | 0u, 7u << 24);   // load tile 7
            w.cmd(0xE6000000u, 0);                                                // load sync
            w.cmd(0xF3000000u, 7u << 24 | 15u << 12 | 0x800u);                    // load block: 16 texels
            w.cmd(0xF5000000u | 0u << 21 | 2u << 19 | 1u << 9 | 0u,
                  0u << 24 | 2u << 18 | 2u << 8);                                // tile 0: clamped
            w.cmd(0xF2000000u, 0u << 24 | 12u << 12 | 12u);                       // tile size 4x4
            const uint32_t x = 20 + r * 45, y = 60 + (r & 1u) * 70, size = 32;
            w.cmd(0xE4000000u | (x + size) * 4 << 12 | (y + size) * 4, 0u << 24 | x * 4 << 12 | y * 4);
            w.cmd(0xE1000000u, 0);
            w.cmd(0xF1000000u, 0x00800080u);                                      // 4 texels over 32 pixels
        }
        w.cmd(0xDF000000u, 0);
        N64cDlStats stats{};
        n64c_f3d_group_begin(f3d);
        check(n64c_f3d_run(f3d, &mem, kDlGuest, &stats) > 0 && !stats.bad && !stats.unknown, "list runs");
        n64c_f3d_group_end(f3d);
        picture[alternate].assign((size_t)kWidth * kHeight, 0);
        check(n64c_f3d_read(f3d, kFbPhys[alternate], picture[alternate].data(), kWidth, kHeight, kHeight) == 1,
              "read picture");
    }
    unsigned drawn = 0, differ = 0;
    for (size_t i = 0; i < picture[0].size(); ++i) {
        drawn += picture[0][i] != picture[0][0];
        differ += picture[0][i] != picture[1][i];
    }
    std::printf("texture_batches: %u pixels drawn, %u differ between one texture and alternating copies\n", drawn,
                differ);
    check(drawn > 4000, "the rectangles are on the picture");
    check(differ == 0, "batched and unbatched rectangles draw the same pixels");
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
