/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The ammunition counters and the weapon sway of a view over every render size and tick rate. */
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/HUD_FIT.H"
#include "fixture.h"

extern void Playerai_DrawAmmoCounters(SharedPlayer *player, GameplayCamera *view);
extern void Player_UpdateWeaponSwayAndBob(SharedPlayer *player, LevelActor *camera, f32 frameStep);
extern s32 g_hudReferenceViewportWidth;
extern s32 g_hudReferenceViewportHeight;

enum { REFERENCE_W = 480, REFERENCE_H = 360, VIEWS = 2 };

static void draw_view(Det *det, const DetConfig *config, const GameplayCamera *view) {
    SharedPlayer *player = &g_fixPlayers[0];
    LevelActor eye;

    memset(&eye, 0, sizeof eye);
    eye.yaw = 0.75f;
    player->bobStrength = 0.1f;
    player->bobSpeed = 21.0f;
    player->selectedWeapon = 3;
    for (u32 tick = 0; tick < config->hz / 4u; tick++) {
        if (tick % 16u == 0u && player->ammo[0] > 0) {
            player->ammo[0]--;
        }
        player->stateTime += FIX_UNITS_PER_SECOND / (f32)config->hz;
        Player_UpdateWeaponSwayAndBob(player, &eye, g_frameElapsedTime);
        for (int slot = 0; slot < 3; slot++) {
            player->hudMovers[slot].active = 1;
            player->hudMovers[slot].state = 1;
            player->hudMovers[slot].x = 24.0f + (48.0f * (f32)slot) + player->weaponOffset.x;
            player->hudMovers[slot].y = -40.0f;
        }
        Playerai_DrawAmmoCounters(player, (GameplayCamera *)view);
        Det_Float(det, player->weaponOffset.x);
        Det_Float(det, player->weaponOffset.y);
        Det_Float(det, player->weaponOffset.z);
    }
}

static uint64_t run(const DetConfig *config, uint8_t fill) {
    static GameplayCamera views[VIEWS];
    Det det = Det_Begin();

    Fixture_Begin(fill, config->hz);
    g_hudReferenceViewportWidth = REFERENCE_W;
    g_hudReferenceViewportHeight = REFERENCE_H;
    const float square = Hud_FitSquareWidth((float)config->width / (float)REFERENCE_W,
                                            (float)config->height / (float)REFERENCE_H);
    Stub_SetAspect(square);
    Test_Check((config->width == 640u) == (square == 1.0f),
               "only the 4 by 3 target has square reference pixels");

    memset(views, fill, sizeof views);
    for (int i = 0; i < VIEWS; i++) {
        /* A full view, then the bottom right quarter of a split screen. */
        views[i].viewLeft = i == 0 ? 0.0f : (float)REFERENCE_W / 2.0f;
        views[i].viewTop = i == 0 ? 0.0f : (float)REFERENCE_H / 2.0f;
        views[i].viewWidth = i == 0 ? (float)REFERENCE_W : (float)REFERENCE_W / 2.0f;
        views[i].viewHeight = i == 0 ? (float)REFERENCE_H : (float)REFERENCE_H / 2.0f;
        const int drawn = Stub_Count(STUB_DRAW);
        draw_view(&det, config, &views[i]);
        Test_Check(Stub_Count(STUB_DRAW) > drawn, "a view draws its counters");
    }
    Det_Int(&det, config->width);
    Det_Int(&det, config->height);
    Fixture_Digest(&det, &g_fixPlayers[0]);
    Det_Int(&det, (int64_t)Stub_Digest());
    return det.hash;
}

/**
 * Runs the view checks over the whole matrix.
 *
 * @return 0 when every check holds.
 */
int main(void) {
    DetConfig configs[DET_MAX_CONFIGS];
    for (int size = 0; size < DET_SIZES; size++) {
        for (int rate = 0; rate < DET_RATES; rate++) {
            configs[(size * DET_RATES) + rate] =
                (DetConfig){k_det_sizes[size][0], k_det_sizes[size][1], k_det_rates[rate]};
        }
    }
    Det_CheckMatrix(run, configs, DET_MAX_CONFIGS);
    puts("hud weapon view determinism: ok");
    return 0;
}
