// SPDX-License-Identifier: GPL-3.0-or-later
// A texture rectangle whose texture the tile already holds joins the draw under way: the interpreter submits a draw
// when a texture import selects another GL texture, not when the game loads the same texture again (cmake patch of
// TextureCacheLookup). The pictures must not change. Six rectangles are drawn from one texture the game loads again
// before each of them, and again from two identical copies of the texture at other addresses that the game loads in
// turn, which makes every load select another texture and so every rectangle its own draw. The pictures must match,
// and every rectangle must be on them.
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

constexpr uint32_t kWidth = 320, kHeight = 240, kRects = 6, kSize = 32, kLeadX = 280, kLeadY = 8;
constexpr uint32_t rect_x(uint32_t r) { return 20 + r * 45; }
constexpr uint32_t rect_y(uint32_t r) { return 60 + (r & 1u) * 70; }

// The texture copy (0 or 1) each rectangle of a run loads.
enum class Pattern { One, AlternateFromFirst, AlternateFromSecond, TwoThenTwo };
static uint32_t copy_of(Pattern pattern, uint32_t r)
{
    switch (pattern) {
    case Pattern::One:
        return 0;
    case Pattern::AlternateFromFirst:
        return r & 1u;
    case Pattern::AlternateFromSecond:
        return ~r & 1u;
    case Pattern::TwoThenTwo:
        return r / 2 & 1u;
    }
    return 0;
}

// The pixels of rectangle r that are not the background.
static unsigned rect_pixels(const std::vector<uint32_t>& picture, uint32_t r)
{
    unsigned count = 0;
    for (uint32_t y = rect_y(r); y < rect_y(r) + kSize; ++y)
        for (uint32_t x = rect_x(r); x < rect_x(r) + kSize; ++x)
            count += picture[(size_t)y * kWidth + x] != picture[0];
    return count;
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
    put_texture(base, kTexture[0]);
    put_texture(base, kTexture[1]);

    // Run 0 loads the one texture before every rectangle. Runs 1 and 3 alternate between the two copies, run 4 starts
    // with the second, and run 2 repeats run 0 to show the renderer draws the same list the same way twice.
    constexpr Pattern patterns[] = {Pattern::One, Pattern::AlternateFromFirst, Pattern::One,
                                    Pattern::AlternateFromFirst, Pattern::AlternateFromSecond, Pattern::TwoThenTwo};
    constexpr int kRuns = 6;
    std::vector<uint32_t> picture[kRuns];
    for (int run = 0; run < kRuns; ++run) {
        const uint32_t fb = 0x040000u + (uint32_t)run * 0x20000u;
        ListWriter w(base, kDlPhys);
        w.cmd(0xFF10013Fu, 0x80000000u | fb);                  // colour image
        w.cmd(0xED000000u, 320u << 14 | 240u << 2);           // scissor
        w.cmd(0xE3000A01u, 0);                                 // 1 cycle
        w.cmd(0xE200001Cu, 0x00504340u);                       // render mode
        w.cmd(0xFC000000u, 0x00008241u);                       // combine: texel 0
        // The first draw a task submits in the middle of its list was lost by the renderer in this minimal list, with
        // or without batching (the same pictures came out with every import submitting its draw). A rectangle of the
        // other texture copy goes first to take that loss, and is left out of the comparison.
        for (uint32_t k = 0; k <= kRects; ++k) {
            const bool lead = k == 0;
            const uint32_t r = lead ? 0 : k - 1;
            const uint32_t copy = lead ? 1u - copy_of(patterns[run], 0) : copy_of(patterns[run], r);
            const uint32_t at = 0x80000000u | kTexture[copy];
            w.cmd(0xFD000000u | 0u << 21 | 2u << 19 | 3u, at);                   // texture image: RGBA 16 bit, 4 wide
            w.cmd(0xF5000000u | 0u << 21 | 2u << 19 | 0u << 9 | 0u, 7u << 24);   // load tile 7
            w.cmd(0xE6000000u, 0);                                                // load sync
            w.cmd(0xF3000000u, 7u << 24 | 15u << 12 | 0x800u);                    // load block: 16 texels
            w.cmd(0xF5000000u | 0u << 21 | 2u << 19 | 1u << 9 | 0u,
                  0u << 24 | 2u << 18 | 2u << 8);                                // tile 0: clamped
            w.cmd(0xF2000000u, 0u << 24 | 12u << 12 | 12u);                       // tile size 4x4
            const uint32_t x = lead ? kLeadX : rect_x(r), y = lead ? kLeadY : rect_y(r);
            w.cmd(0xE4000000u | (x + kSize) * 4 << 12 | (y + kSize) * 4, 0u << 24 | x * 4 << 12 | y * 4);
            w.cmd(0xE1000000u, 0);
            w.cmd(0xF1000000u, 0x00800080u);                                      // 4 texels over 32 pixels
        }
        w.cmd(0xDF000000u, 0);
        N64cDlStats stats{};
        n64c_f3d_group_begin(f3d);
        check(n64c_f3d_run(f3d, &mem, kDlGuest, &stats) > 0 && !stats.bad && !stats.unknown, "list runs");
        n64c_f3d_group_end(f3d);
        picture[run].assign((size_t)kWidth * kHeight, 0);
        check(n64c_f3d_read(f3d, fb, picture[run].data(), kWidth, kHeight, kHeight) == 1, "read picture");
        std::printf("texture_batches: run %d pixels per rectangle", run);
        for (uint32_t r = 0; r < kRects; ++r)
            std::printf(" %u", rect_pixels(picture[run], r));
        std::printf("\n");
    }
    for (int run = 1; run < kRuns; ++run) {
        unsigned differ = 0;
        for (size_t i = 0; i < picture[0].size(); ++i) {
            const uint32_t x = (uint32_t)(i % kWidth), y = (uint32_t)(i / kWidth);
            const bool in_lead = x >= kLeadX && x < kLeadX + kSize && y >= kLeadY && y < kLeadY + kSize;
            differ += !in_lead && picture[0][i] != picture[run][i];
        }
        std::printf("texture_batches: run %d differs from run 0 in %u pixels\n", run, differ);
        check(differ == 0, "batched and unbatched rectangles draw the same pixels");
    }
    for (uint32_t r = 0; r < kRects; ++r)
        check(rect_pixels(picture[0], r) > 500, "every rectangle is on the picture");
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
