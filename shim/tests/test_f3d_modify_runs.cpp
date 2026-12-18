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
#include <functional>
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

    // The walker's side of it, on a list of its own. A menu quad stays one list for its twelve modifies, with the
    // texture coordinates (G_MWO_POINT_ST) of its loaded slots folded into it. A model's own G_MWO_POINT_ST, alone or in
    // a run that does not load its slot, stays in the list for the renderer: dropped, it skewed the first person
    // Minigun's texture mapping. Nothing is allocated for it beyond the list the run already has.
    constexpr uint32_t kWalkPhys = 0x8000u;
    const auto op = [](const uintptr_t* c) { return (uint32_t)(c[0] >> 24); };
    const auto walk = [&](const std::function<void(ListWriter&)>& build, N64cDlStats& stats, N64cDlArena& arena) {
        ListWriter w(base, kWalkPhys);
        w.cmd(0xDCu << 24 | (16 / 8 - 1) << 19 | 8, kViewport);
        w.cmd(0xDAu << 24 | 0x38u << 16 | 0x3, kMatrix);
        w.cmd(0xDAu << 24 | 0x38u << 16 | 0x7, kMatrix);
        build(w);
        w.cmd(0xDFu << 24, 0);
        std::memset(&stats, 0, sizeof stats);
        std::memset(&arena, 0, sizeof arena);
        return n64c_dl_translate(&mem, kWalkPhys, &arena, &stats, nullptr);
    };
    {
        N64cDlStats stats;
        N64cDlArena arena;
        const uintptr_t* root = walk(
            [&](ListWriter& w) {
                for (uint32_t s = 0; s < 4; ++s) {
                    w.cmd(0x02u << 24 | 0x18u << 16 | s * 2, (uint32_t)(corners[s].x * 4) << 16 | (uint32_t)(corners[s].y * 4));
                    w.cmd(0x02u << 24 | 0x10u << 16 | s * 2, corners[s].rgba);
                    w.cmd(0x02u << 24 | 0x14u << 16 | s * 2, 0);
                }
            },
            stats, arena);
        check(root && stats.modifies == 8 && stats.modifies_dropped == 0, "menu quad: eight modifies reload their slots");
        unsigned lists = 0, kept = 0;
        for (uint32_t i = 3; root && i < 3 + 12; ++i) {
            lists += op(root + 2 * i) == 0xDE;
            kept += op(root + 2 * i) == 0x02;
        }
        check(lists == 1 && kept == 0, "menu quad: one list for the twelve modifies, no texture coordinate left over");
        std::printf("modify_runs: menu quad walks into %u generated commands\n", stats.generated);
        check(stats.generated < 40, "menu quad: the batched list stays short");
        n64c_dl_arena_free(&arena);
    }
    {
        N64cDlStats stats;
        N64cDlArena arena;
        const uintptr_t* root = walk(
            [&](ListWriter& w) {
                w.cmd(0x02u << 24 | 0x14u << 16 | 5 * 2, 0x00300050u); // alone: no run, no slot reload
                w.cmd(0x02u << 24 | 0x18u << 16 | 7 * 2, (uint32_t)(100 * 4) << 16 | 50 * 4);
                w.cmd(0x02u << 24 | 0x14u << 16 | 9 * 2, 0x00110022u); // in the run, slot 9 not loaded by it
                w.cmd(0x02u << 24 | 0x10u << 16 | 7 * 2, 0xAABBCCDDu);
            },
            stats, arena);
        check(root != nullptr, "model ST: walks");
        if (root) {
            check(op(root + 6) == 0x02 && root[7] == 0x00300050u, "model ST: a standalone one is kept for the renderer");
            check(op(root + 8) == 0xDE, "model ST: the position and colour modify of slot 7 are one list");
            check(op(root + 10) == 0x02 && root[11] == 0x00110022u, "model ST: one on a slot the run does not load is kept");
            check(op(root + 12) == 0x00, "model ST: the run's other modifies are still folded into its list");
        }
        n64c_dl_arena_free(&arena);
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
