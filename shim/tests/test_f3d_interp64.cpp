// SPDX-License-Identifier: GPL-3.0-or-later
// On 64-bit host-arena builds, display-list roots and projection matrices live at 64-bit host addresses
// inside mem->base rather than at 32-bit KSEG0 addresses. Frame-unlock projection interpolation must match
// n64c_f3d_world_range registrations against 32-bit guest display-list addresses and resolve the projection
// matrix offset relative to mem->base so turning interpolates smoothly between game ticks.
#include "../gfx/n64c_dl.h"
#include "n64c_f3d.h"
#include "ui/n64c_hud.h"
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

static void encode_mtx(uint8_t* base, uint32_t phys, const float mf[4][4])
{
    int32_t words[16] = {};
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; j += 2) {
            const int32_t a = static_cast<int32_t>(std::lround(mf[i][j] * 65536.0f));
            const int32_t b = static_cast<int32_t>(std::lround(mf[i][j + 1] * 65536.0f));
            words[i * 2 + j / 2] = static_cast<int32_t>((static_cast<uint32_t>(a) & 0xffff0000u) |
                                                        ((static_cast<uint32_t>(b) >> 16) & 0x0000ffffu));
            words[8 + i * 2 + j / 2] = static_cast<int32_t>(((static_cast<uint32_t>(a) & 0x0000ffffu) << 16) |
                                                            (static_cast<uint32_t>(b) & 0x0000ffffu));
        }
    }
    std::memcpy(base + phys, words, sizeof words);
}

static void yaw_projection(float degrees, float out[4][4])
{
    const float rad = degrees * 0.01745329252f;
    const float c = std::cos(rad), s = std::sin(rad);
    std::memset(out, 0, sizeof(float) * 16);
    out[0][0] = c;
    out[0][2] = -s;
    out[1][1] = 1.0f;
    out[2][0] = s;
    out[2][2] = c;
    out[3][3] = 1.0f;
}

int main(int argc, char** argv)
{
    check(argc == 2, "usage: test_f3d_interp64 SETTINGS_JSON");
    const N64cF3dConfig cfg = {nullptr, argv[1], 320, 240, 320, 240, 1, 1, 0};
    N64cF3d* f3d = n64c_f3d_open(&cfg);
    check(f3d != nullptr, "open software offscreen renderer");
    n64c_f3d_unlock(f3d, 1);

    // Offset base inside the heap allocation so (uintptr_t)base & 0x00ffffffu is guaranteed non-zero,
    // matching 4 KiB-aligned 64-bit host arenas.
    constexpr uint32_t kRamSize = 0x100000u;
    constexpr uint32_t kOffset = 0x12340u;
    std::vector<uint8_t> backing(kRamSize + kOffset, 0);
    uint8_t* const base = backing.data() + kOffset;
    const N64cGfxMem mem = {base, kRamSize - 1u, 0};

    constexpr uint32_t kDlPhys = 0x001000u;
    constexpr uint32_t kMtxPhys = 0x002000u;
    constexpr uint32_t kFbPhys1 = 0x040000u;
    constexpr uint32_t kFbPhys2 = 0x060000u;
    constexpr uint32_t kDlGuest = 0x80000000u | kDlPhys;
    constexpr uint32_t kMtxGuest = 0x80000000u | kMtxPhys;

    // F3DEX2: G_SETCIMG (320px RGBA16), G_MTX (projection | load | nopush -> params 0x06 ^ 0x01 = 0x07), G_ENDDL.
    int dummy_camera = 0;
    const auto run_frame = [&](uint32_t fb_phys, float yaw_deg) {
        float proj[4][4];
        yaw_projection(yaw_deg, proj);
        encode_mtx(base, kMtxPhys, proj);
        write_cmd(base, kDlPhys + 0x00, 0xFF10013Fu, 0x80000000u | fb_phys);
        write_cmd(base, kDlPhys + 0x08, 0xDA380007u, kMtxGuest);
        write_cmd(base, kDlPhys + 0x10, 0xDF000000u, 0x00000000u);
        n64c_f3d_world_range(base + kDlPhys, base + kDlPhys, base + kDlPhys + 0x18, &dummy_camera, base + kMtxPhys);

        n64c_f3d_group_begin(f3d);
        N64cDlStats stats = {};
        const int cmds = n64c_f3d_run(f3d, &mem, kDlGuest, &stats);
        check(cmds > 0 && !stats.bad && !stats.unknown, "run frame display list");
        return n64c_f3d_group_end(f3d);
    };

    const int g1 = run_frame(kFbPhys1, 0.0f);
    check(g1 == 1, "first frame records group without prior camera");

    const int g2 = run_frame(kFbPhys2, 6.0f);
    check(g2 == 3, "second frame with rotated projection activates interpolation on 64-bit host arena");

    const uint64_t serial = n64c_f3d_interp_select(f3d, kFbPhys2, 0);
    check(serial != 0, "interp_select finds replay for latched 64-bit surface");
    check(n64c_f3d_interp_draw(f3d, 0.5f) == 1, "interp_draw succeeds at alpha 0.5");
    check(n64c_f3d_interp_draw(f3d, 1.0f) == 1, "interp_draw succeeds at alpha 1.0");
    check(n64c_f3d_interp_weapon_blended(f3d) == 0, "a view with no held weapon blends no weapon matrix");

    // A held weapon: its modelview matrix is rebuilt every game tick (bob, sway, recoil) and the camera projection it
    // moves with is blended between ticks, so the weapon's matrix must be blended too or it swims against the world
    // and snaps back at the next tick. The world draw tags the weapon's commands in its own list.
    constexpr uint32_t kWeaponMtxPhys = 0x003000u;
    constexpr uint32_t kWeaponCmd = kDlPhys + 0x18u;
    const auto run_weapon_frame = [&](uint32_t fb_phys, float yaw_deg, float weapon_x) {
        float proj[4][4];
        yaw_projection(yaw_deg, proj);
        encode_mtx(base, kMtxPhys, proj);
        const float weapon[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {weapon_x, 0, 0, 1}};
        encode_mtx(base, kWeaponMtxPhys, weapon);
        write_cmd(base, kDlPhys + 0x00, 0xFF10013Fu, 0x80000000u | fb_phys);
        write_cmd(base, kDlPhys + 0x08, 0xDA380007u, kMtxGuest);
        write_cmd(base, kDlPhys + 0x10, 0x00000000u, N64C_DL_TAG_WEAPON_BEGIN);
        write_cmd(base, kWeaponCmd, 0xDA380003u, 0x80000000u | kWeaponMtxPhys);
        write_cmd(base, kDlPhys + 0x20, 0x00000000u, N64C_DL_TAG_WEAPON_END);
        write_cmd(base, kDlPhys + 0x28, 0xDF000000u, 0x00000000u);
        n64c_f3d_world_range(base + kDlPhys, base + kDlPhys, base + kDlPhys + 0x30, &dummy_camera, base + kMtxPhys);
        n64c_f3d_group_begin(f3d);
        N64cDlStats stats = {};
        const int cmds = n64c_f3d_run(f3d, &mem, kDlGuest, &stats);
        check(cmds > 0 && !stats.bad && !stats.unknown, "run weapon frame display list");
        return n64c_f3d_group_end(f3d);
    };
    // The frame before this one drew no weapon, so there is nothing to pair its matrix with.
    check(run_weapon_frame(kFbPhys1, 8.0f, 1.0f) == 3, "first weapon frame still blends the camera projection");
    check(n64c_f3d_interp_select(f3d, kFbPhys1, 0) != 0, "interp_select finds the first weapon frame");
    check(n64c_f3d_interp_draw(f3d, 0.5f) == 1, "interp_draw of the first weapon frame");
    check(n64c_f3d_interp_weapon_blended(f3d) == 0, "no weapon matrix pairs with a frame that drew none");
    check(run_weapon_frame(kFbPhys2, 10.0f, 2.0f) == 3, "second weapon frame blends the camera projection");
    check(n64c_f3d_interp_select(f3d, kFbPhys2, 0) != 0, "interp_select finds the second weapon frame");
    check(n64c_f3d_interp_draw(f3d, 0.5f) == 1, "interp_draw of the second weapon frame");
    check(n64c_f3d_interp_weapon_blended(f3d) == 1, "the held weapon's matrix blends with the camera projection");
    // Static frame (identical projection and weapon matrices): reuses the rendered game surface without snapshot replay.
    check(run_weapon_frame(kFbPhys1, 10.0f, 2.0f) == 3, "static weapon frame still reports interpolatable group");
    check(n64c_f3d_interp_select(f3d, kFbPhys1, 0) != 0, "interp_select finds static frame");
    check(n64c_f3d_interp_draw(f3d, 0.5f) == 1, "static frame reuses rendered game surface at intermediate alpha");
    check(n64c_f3d_interp_weapon_blended(f3d) == 1, "static frame preserves weapon blended count");

    n64c_f3d_close(f3d);
    std::puts("PASS: 64-bit host-arena projection interpolation");
    return 0;
}
