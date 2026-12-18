// SPDX-License-Identifier: GPL-3.0-or-later
// A run of adjacent G_MODIFYVTX commands reloads each slot once (n64c_dl.c modify_run_list). The picture must not
// change: a gradient quad the way the menus draw it (four vertices placed and coloured by G_MODIFYVTX, two triangles)
// is rendered with its modifies adjacent and again with a pipe sync between each of them, which keeps every modify a
// list of its own. The two pictures must be the same pixels, and the quad must be on the picture.
#include "../gfx/n64c_dl.h"
#include "n64c_f3d.h"
#include <cmath>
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

// The guest's big endian halfwords sit in 32 bit words, the first halfword in the high half.
static void put_halves(uint8_t* base, uint32_t phys, int16_t first, int16_t second)
{
    put32(base, phys, (uint32_t)(uint16_t)first << 16 | (uint16_t)second);
}

static void put_scale_matrix(uint8_t* base, uint32_t phys, float k)
{
    const float mf[16] = {k, 0, 0, 0, 0, k, 0, 0, 0, 0, k, 0, 0, 0, 0, 1};
    int32_t words[16] = {};
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; j += 2) {
            const int32_t a = (int32_t)std::lround(mf[i * 4 + j] * 65536.0f);
            const int32_t b = (int32_t)std::lround(mf[i * 4 + j + 1] * 65536.0f);
            words[i * 2 + j / 2] = (int32_t)(((uint32_t)a & 0xffff0000u) | (((uint32_t)b >> 16) & 0xffffu));
            words[8 + i * 2 + j / 2] = (int32_t)(((uint32_t)(a & 0xffff) << 16) | ((uint32_t)b & 0xffffu));
        }
    std::memcpy(base + phys, words, sizeof words);
}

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

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::fprintf(stderr, "usage: test_f3d_modify_runs SETTINGS_JSON\n");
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
    constexpr uint32_t kViewport = 0x2000, kMatrix = 0x3000, kVertices = 0x4000;
    constexpr uint32_t kFbPhys[2] = {0x040000u, 0x060000u};
    constexpr uint32_t kWidth = 320, kHeight = 240;

    // The viewport of a 320x240 screen in quarter pixels: scale (640, 480, 511), translate the same.
    put_halves(base, kViewport, 640, 480);
    put_halves(base, kViewport + 4, 511, 0);
    put_halves(base, kViewport + 8, 640, 480);
    put_halves(base, kViewport + 12, 511, 0);
    put_scale_matrix(base, kMatrix, 1.0f / 128.0f);
    for (uint32_t v = 0; v < 4; ++v) { // four vertices at the origin, white, as Combine_SetPrimitiveVertexMode loads them
        put_halves(base, kVertices + v * 16, 0, 0);
        put_halves(base, kVertices + v * 16 + 4, 0, 0);
        put_halves(base, kVertices + v * 16 + 8, 0, 0);
        put32(base, kVertices + v * 16 + 12, 0xffffffffu);
    }

    struct Corner {
        int x, y;
        uint32_t rgba;
    };
    const Corner corners[4] = {{40, 30, 0xff0000ffu}, {40, 200, 0x00ff00ffu}, {280, 200, 0x0000ffffu},
                               {280, 30, 0xffff00ffu}};
    std::vector<uint32_t> picture[2];
    for (int separate = 0; separate < 2; ++separate) {
        ListWriter w(base, kDlPhys);
        w.cmd(0xFF10013Fu, 0x80000000u | kFbPhys[separate]);       // colour image
        w.cmd(0xED000000u, 320u << 14 | 240u << 2);                // scissor
        w.cmd(0xE3000A01u, 0);                                     // 1 cycle
        w.cmd(0xE200001Cu, 0x00504340u);                           // render mode
        w.cmd(0xFC000000u, 0x00020904u);                           // combine: shade
        w.cmd(0xDCu << 24 | (16 / 8 - 1) << 19 | 8, kViewport);    // viewport
        w.cmd(0xDAu << 24 | 0x38u << 16 | 0x3, kMatrix);           // modelview
        w.cmd(0xDAu << 24 | 0x38u << 16 | 0x7, kMatrix);           // projection
        w.cmd(0xD9u << 24, 0x4);                                   // geometry mode: shade only
        w.cmd(0x01u << 24 | 4u << 12 | 4u << 1, 0x80000000u | kVertices); // slots 0 to 3
        const auto sync = [&] {
            if (separate)
                w.cmd(0xE7000000u, 0);
        };
        for (uint32_t s = 0; s < 4; ++s) { // the menus' put_vertex: position, colour, texture coordinates
            w.cmd(0x02u << 24 | 0x18u << 16 | s * 2, (uint32_t)(corners[s].x * 4) << 16 | (uint32_t)(corners[s].y * 4));
            sync();
            w.cmd(0x02u << 24 | 0x10u << 16 | s * 2, corners[s].rgba);
            sync();
            w.cmd(0x02u << 24 | 0x14u << 16 | s * 2, 0);
            sync();
        }
        w.cmd(0x06u << 24 | 0u << 16 | 2u << 8 | 4u, 4u << 16 | 6u << 8 | 0u); // triangles 0 1 2 and 2 3 0
        w.cmd(0xDF000000u, 0);
        N64cDlStats stats{};
        n64c_f3d_group_begin(f3d);
        check(n64c_f3d_run(f3d, &mem, kDlGuest, &stats) > 0 && !stats.bad && !stats.unknown, "list runs");
        n64c_f3d_group_end(f3d);
        check(stats.modifies == 8 && stats.modifies_dropped == 0, "every position and colour modify reloads its slot");
        std::printf("modify_runs: %s generated %u commands\n", separate ? "separate" : "adjacent", stats.generated);
        if (!separate)
            check(stats.generated < 40, "an adjacent run is one short list");
        picture[separate].assign((size_t)kWidth * kHeight, 0);
        check(n64c_f3d_read(f3d, kFbPhys[separate], picture[separate].data(), kWidth, kHeight, kHeight) == 1,
              "read picture");
    }
    unsigned drawn = 0, differ = 0;
    for (size_t i = 0; i < picture[0].size(); ++i) {
        drawn += picture[0][i] != picture[0][0];
        differ += picture[0][i] != picture[1][i];
    }
    std::printf("modify_runs: %u pixels drawn, %u differ between adjacent and separate modifies\n", drawn, differ);
    check(drawn > 10000, "the gradient quad is on the picture");
    check(differ == 0, "adjacent and separate modifies draw the same pixels");
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
