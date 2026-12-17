#include "PORT/STORAGE_VIEW.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "include_asm.h"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/OBJRECV5.H"
#include "WEAPONS/PLAYERAI_APPLYSTUN.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"



/* Fuzzy draft: the other versions' body, not diffed against this version's asm. */
typedef struct {
    char pad0[0x98];
    s32 rule;
    char pad9C[0xA0 - 0x9C];
    s32 protect;
} StunProtectionRules;

extern struct CGameStatus_t g_matchRoundCounters;
#define g_matchRoundCounters STORAGE_VIEW(g_matchRoundCounters, StunProtectionRules [])

extern void Gsky_StartFade(PlayerFlashView *, s32, s32, s32, s32, s32, s32, s32);

void Playerai_ApplyStun(SharedPlayer *player, f32 amount) {
    f32 stun;

    if (amount != 0.0f && !(75.0f <= player->views5E8.view11D8_149.stun) && !(player->views5E8.view670_31.shield > 0.0f)
        && !(g_matchRoundCounters->rule != 0
#if defined(VERSION_DE) || defined(VERSION_EU_X)
            && player->views5D8.view5D8_2.controls->team != 0
#endif
#if __SIZEOF_POINTER__ > 4
            && GUEST_GET(player->views5D8.view5D8_2.controls, struct Controls *)->mode == 11 && g_matchRoundCounters->protect > 0)
#else
#line 31
            && player->views5D8.view5D8_2.controls->mode == 11 && g_matchRoundCounters->protect > 0)
#endif
#line 32
        && !(player->views122C.view122C_2.options & 0x8000)) {
        stun = player->views5E8.view11D8_149.stun + amount * 15.0f;
        if (75.0f < stun) {
            stun = 75.0f;
        }
        player->views5E8.view11D8_149.stun = stun;
        Actor_RequestActorState(player->views1C.view2E8_28.weapon, player->views1C.view458_30.ammo, 2);
        if (player->views5E8.view1210_153.marker != 0) {
            if (player->views5E4.view5E4_4.holding != 0) {
                Player_SetPlayerState(player, player, 2);
            }
            player->views5E8.view1210_153.marker = 0;
            player->views5E8.view1214_156.markerShown = 0;
        }
        player->views1C.view100_9.flags &= ~0x01000000;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(player->views5DC.view5DC_2.view)!= 0) {
#else
#line 47
        if (player->views5DC.view5DC_2.view != 0) {
#endif
#line 48
#if __SIZEOF_POINTER__ > 4
            if ((GUEST_GET(player->views5DC.view5DC_2.view, PlayerFlashView *))->flash == 0) {
#else
#line 48
            if (((PlayerFlashView *)player->views5DC.view5DC_2.view)->flash == 0) {
#endif
#line 49
#if __SIZEOF_POINTER__ > 4
                Gsky_StartFade(GUEST_GET(player->views5DC.view5DC_2.view, PlayerFlashView *), 128, 0, 0, 250, (u8) (u32) Graphu64_RandomFloat(7.5f), 0,
                              (u8) (u32) ((player->views5E8.view11D8_149.stun * 0.06666667f - 1.5f) * 15.0f));
#else
#line 49
                Gsky_StartFade((PlayerFlashView *)player->views5DC.view5DC_2.view, 128, 0, 0, 250, (u8) (u32) Graphu64_RandomFloat(7.5f), 0,
                              (u8) (u32) ((player->views5E8.view11D8_149.stun * 0.06666667f - 1.5f) * 15.0f));
#endif
#line 51
            } else {
#if __SIZEOF_POINTER__ > 4
                (GUEST_GET(player->views5DC.view5DC_2.view, PlayerFlashView *))->flash = 3;
#else
#line 52
                ((PlayerFlashView *)player->views5DC.view5DC_2.view)->flash = 3;
#endif
#line 53
#if __SIZEOF_POINTER__ > 4
                (GUEST_GET(player->views5DC.view5DC_2.view, PlayerFlashView *))->level = (u32) player->views5E8.view11D8_149.stun;
#else
#line 53
                ((PlayerFlashView *)player->views5DC.view5DC_2.view)->level = (u32) player->views5E8.view11D8_149.stun;
#endif
#line 54
            }
        }
    }
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_AI_PLAYER_PLAYERAI_APPLYSTUN_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_AI_PLAYER_PLAYERAI_APPLYSTUN_C.H"
#endif
#endif
/* end of guest layout checks */
