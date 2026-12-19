// SPDX-License-Identifier: GPL-3.0-or-later
// End-to-end 64-bit host-arena test for engine-level frame-unlock interpolation across:
// - 1P camera + held view weapon + actor transform
// - Multi-viewport split screen (2P, 3P, 4P, and 32P) with zero hardcoded viewport limits
// - Independent per-viewport camera cut/respawn snapping without stalling other viewports
#include "../gfx/n64c_dl.h"
#include "n64c_f3d.h"
#include "renderer/r_interp.h"
#include "ui/n64c_hud.h"
#include "f3d_marker_calls.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

static void check(bool ok, const char* what)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(EXIT_FAILURE);
    }
}

static void write_cmd(uint8_t* base, uint32_t phys, uint32_t w0, uint32_t w1)
{
    uint32_t pair[2] = {w0, w1};
    std::memcpy(base + phys, pair, sizeof pair);
}

static void encode_mtx(uint8_t* base, uint32_t phys, const float mf[16])
{
    int32_t words[16] = {};
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; j += 2) {
            const int32_t a = static_cast<int32_t>(std::lround(mf[i * 4 + j] * 65536.0f));
            const int32_t b = static_cast<int32_t>(std::lround(mf[i * 4 + j + 1] * 65536.0f));
            words[i * 2 + j / 2] = static_cast<int32_t>((static_cast<uint32_t>(a) & 0xffff0000u) |
                                                        ((static_cast<uint32_t>(b) >> 16) & 0x0000ffffu));
            words[8 + i * 2 + j / 2] = static_cast<int32_t>(((static_cast<uint32_t>(a) & 0x0000ffffu) << 16) |
                                                            (static_cast<uint32_t>(b) & 0x0000ffffu));
        }
    }
    std::memcpy(base + phys, words, sizeof words);
}

static void yaw_projection(float degrees, float out[16])
{
    const float rad = degrees * 0.01745329252f;
    const float c = std::cos(rad), s = std::sin(rad);
    std::memset(out, 0, sizeof(float) * 16);
    out[0] = c;
    out[2] = -s;
    out[5] = 1.0f;
    out[8] = s;
    out[10] = c;
    out[15] = 1.0f;
}

static void translation_mtx(float x, float y, float z, float out[16])
{
    std::memset(out, 0, sizeof(float) * 16);
    out[0] = out[5] = out[10] = out[15] = 1.0f;
    out[12] = x;
    out[13] = y;
    out[14] = z;
}

int main(int argc, char** argv)
{
    check(argc == 2, "usage: test_f3d_interp64 SETTINGS_JSON");
    const N64cF3dConfig cfg = {nullptr, argv[1], 320, 240, 320, 240, 1, 1, 0};
    N64cF3d* f3d = n64c_f3d_open(&cfg);
    check(f3d != nullptr, "open software offscreen renderer");
    n64c_f3d_unlock(f3d, 1);

    constexpr uint32_t kRamSize = 0x100000u;
    constexpr uint32_t kOffset = 0x12340u;
    std::vector<uint8_t> backing(kRamSize + kOffset, 0);
    uint8_t* const base = backing.data() + kOffset;
    const N64cGfxMem mem = {base, kRamSize - 1u, 0};

    constexpr uint32_t kDlPhys = 0x001000u;
    constexpr uint32_t kMtxBasePhys = 0x004000u;
    constexpr uint32_t kFbPhys1 = 0x040000u;
    constexpr uint32_t kFbPhys2 = 0x060000u;
    constexpr uint32_t kDlGuest = 0x80000000u | kDlPhys;

    // -------------------------------------------------------------------------
    // 1. Single-player camera + held weapon + actor interpolation on 64-bit host arena
    // -------------------------------------------------------------------------
    R_InterpGlobalReset();
    int cam0 = 0;
    int weapon0 = 0;
    const auto run_1p = [&](uint32_t fb_phys, float yaw_deg, bool with_weapon, float weapon_x) {
        R_InterpGlobalBeginTick();
        float proj[16];
        yaw_projection(yaw_deg, proj);
        const uint32_t proj_phys = kMtxBasePhys;
        const uint32_t wpn_phys = kMtxBasePhys + 0x40u;
        encode_mtx(base, proj_phys, proj);
        R_InterpGlobalRecord((uint64_t)(uintptr_t)&cam0, R_INTERP_CAMERA_PROJ, 0, 1,
                             (uintptr_t)(base + proj_phys), proj, R_INTERP_FLAG_NONE);

        uint32_t off = 0;
        write_cmd(base, kDlPhys + off, 0xFF10013Fu, 0x80000000u | fb_phys); off += 8;
        write_cmd(base, kDlPhys + off, 0xDA380007u, 0x80000000u | proj_phys); off += 8;
        if (with_weapon) {
            float wpn[16];
            translation_mtx(weapon_x, 0.0f, 0.0f, wpn);
            encode_mtx(base, wpn_phys, wpn);
            R_InterpGlobalRecord((uint64_t)(uintptr_t)&weapon0, R_INTERP_ACTOR_BONE, 0, 7,
                                 (uintptr_t)(base + wpn_phys), wpn, R_INTERP_FLAG_NONE);
            write_cmd(base, kDlPhys + off, 0x00000000u, N64C_DL_TAG_WEAPON_BEGIN); off += 8;
            write_cmd(base, kDlPhys + off, 0xDA380003u, 0x80000000u | wpn_phys); off += 8;
            write_cmd(base, kDlPhys + off, 0x00000000u, N64C_DL_TAG_WEAPON_END); off += 8;
        }
        write_cmd(base, kDlPhys + off, 0xDF000000u, 0x00000000u); off += 8;
        n64c_f3d_world_range(base + kDlPhys, base + kDlPhys, base + kDlPhys + off, &cam0, base + proj_phys);

        n64c_f3d_group_begin(f3d);
        N64cDlStats stats = {};
        const int cmds = n64c_f3d_run(f3d, &mem, kDlGuest, &stats);
        check(cmds > 0 && !stats.bad && !stats.unknown, "run 1P frame display list");
        return n64c_f3d_group_end(f3d);
    };

    check(run_1p(kFbPhys1, 0.0f, false, 0.0f) == 1, "first 1P tick records baseline without prior transform");
    check(run_1p(kFbPhys2, 6.0f, false, 0.0f) == 3, "second 1P tick activates engine interpolation");
    check(n64c_f3d_interp_select(f3d, kFbPhys2, 0) != 0, "interp_select finds 1P retained frame");
    check(n64c_f3d_interp_draw(f3d, 0.5f) == 1, "interp_draw succeeds at alpha 0.5");
    check(n64c_f3d_interp_active_transforms(f3d) == 1, "1P camera alone interpolates 1 active transform");
    check(n64c_f3d_interp_draw(f3d, 1.0f) == 1, "interp_draw succeeds at alpha 1.0");

    // First tick introducing a held weapon: camera interpolates (1), weapon snaps cleanly on first appearance.
    check(run_1p(kFbPhys1, 8.0f, true, 1.0f) == 3, "first weapon tick keeps camera interpolating");
    check(n64c_f3d_interp_select(f3d, kFbPhys1, 0) != 0, "interp_select finds first weapon tick");
    check(n64c_f3d_interp_draw(f3d, 0.5f) == 1, "interp_draw succeeds on first weapon tick");
    check(n64c_f3d_interp_active_transforms(f3d) == 1, "newly appeared weapon snaps while camera moves");

    // Second weapon tick: both camera and weapon interpolate (2 active transforms).
    check(run_1p(kFbPhys2, 10.0f, true, 2.0f) == 3, "second weapon tick interpolates camera and weapon");
    check(n64c_f3d_interp_select(f3d, kFbPhys2, 0) != 0, "interp_select finds second weapon tick");
    check(n64c_f3d_interp_draw(f3d, 0.5f) == 1, "interp_draw succeeds on second weapon tick");
    check(n64c_f3d_interp_active_transforms(f3d) == 2, "camera + held weapon interpolate 2 transforms");

    // Static tick: identical transforms reuse game surface directly with 0 moved transforms.
    check(run_1p(kFbPhys1, 10.0f, true, 2.0f) == 3, "static tick stays retained");
    check(n64c_f3d_interp_select(f3d, kFbPhys1, 0) != 0, "interp_select finds static tick");
    check(n64c_f3d_interp_draw(f3d, 0.5f) == 1, "static tick reuses game surface");
    check(n64c_f3d_interp_active_transforms(f3d) == 0, "static tick reports 0 moving transforms");

    // -------------------------------------------------------------------------
    // 2. Multi-viewport split screen (2P, 3P, 4P, and 32P) + independent cut snapping
    // -------------------------------------------------------------------------
    const int view_counts[] = {2, 3, 4, 32};
    for (int views : view_counts) {
        R_InterpGlobalReset();
        std::vector<int> cams((size_t)views, 0);
        const auto run_split = [&](uint32_t fb_phys, float base_yaw, int cut_view) {
            R_InterpGlobalBeginTick();
            if (cut_view >= 0 && cut_view < views) {
                n64c_f3d_camera_cut(&cams[(size_t)cut_view]);
            }
            uint32_t off = 0;
            write_cmd(base, kDlPhys + off, 0xFF10013Fu, 0x80000000u | fb_phys); off += 8;
            for (int v = 0; v < views; ++v) {
                const uint32_t mtx_phys = kMtxBasePhys + (uint32_t)v * 0x40u;
                float proj[16];
                yaw_projection(base_yaw + (float)v * 3.0f, proj);
                encode_mtx(base, mtx_phys, proj);
                R_InterpGlobalRecord((uint64_t)(uintptr_t)&cams[(size_t)v], R_INTERP_CAMERA_PROJ, 0, 1,
                                     (uintptr_t)(base + mtx_phys), proj, R_INTERP_FLAG_NONE);
                const uint32_t view_start = off;
                write_cmd(base, kDlPhys + off, 0xDA380007u, 0x80000000u | mtx_phys); off += 8;
                n64c_f3d_world_range(base + kDlPhys, base + kDlPhys + view_start, base + kDlPhys + off,
                                     &cams[(size_t)v], base + mtx_phys);
            }
            write_cmd(base, kDlPhys + off, 0xDF000000u, 0x00000000u); off += 8;

            n64c_f3d_group_begin(f3d);
            N64cDlStats stats = {};
            const int cmds = n64c_f3d_run(f3d, &mem, kDlGuest, &stats);
            check(cmds > 0 && !stats.bad && !stats.unknown, "run multi-viewport split frame");
            return n64c_f3d_group_end(f3d);
        };

        check(run_split(kFbPhys1, 0.0f, -1) == 1, "split-screen tick 1 establishes baseline");
        check(run_split(kFbPhys2, 5.0f, -1) == 3, "split-screen tick 2 activates interpolation across all views");
        check(n64c_f3d_interp_select(f3d, kFbPhys2, 1) != 0, "split-screen sequence select accepts active cameras");
        check(n64c_f3d_interp_draw(f3d, 0.5f) == 1, "split-screen interp_draw renders at alpha 0.5");
        check(n64c_f3d_interp_active_transforms(f3d) == (unsigned)views,
              "every active split-screen viewport camera interpolates");

        // Cut viewport 0 (respawn/teleport) while viewports 1..views-1 continue moving smoothly.
        check(run_split(kFbPhys1, 10.0f, 0) == 3, "single-viewport cut keeps remaining viewports interpolating");
        check(n64c_f3d_interp_select(f3d, kFbPhys1, 0) != 0, "post-cut split frame selected");
        check(n64c_f3d_interp_draw(f3d, 0.5f) == 1, "post-cut split frame draws cleanly");
        check(n64c_f3d_interp_active_transforms(f3d) == (unsigned)(views - 1),
              "cut viewport snaps while all other viewports keep interpolating");
    }

    n64c_f3d_close(f3d);
    std::puts("PASS: 64-bit host-arena engine interpolation (1P, 2P, 3P, 4P, 32P)");
    return 0;
}
