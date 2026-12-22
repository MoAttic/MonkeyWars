#include "COMMON/RUNTIME_DECLARATIONS.H"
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


extern void Gsky_StartFade(GameplayCamera *, s32, s32, s32, s32, s32, s32, s32);

void Playerai_ApplyStun(SharedPlayer *player, f32 amount) {
    f32 stun;

    if (amount != 0.0f && !(75.0f <= player->jumpCooldown) && !(player->shield > 0.0f)
        && !(g_matchRoundCounters.enabled != 0
#if defined(VERSION_DE) || defined(VERSION_EU_X)
            && player->record->team != 0
#endif
            && ((struct Controls *)(player->record))->mode == 11 && g_matchRoundCounters.m_nBastilleShield > 0)
#line 32
        && !(player->fxFlags & 0x8000)) {
        stun = player->jumpCooldown + amount * 15.0f;
        if (75.0f < stun) {
            stun = 75.0f;
        }
        player->jumpCooldown = stun;
        Actor_RequestActorState(&player->weapon, &player->weapon.behavior, 2);
        if (player->marker != 0) {
            if (player->health != 0) {
                Player_SetPlayerState(player, player, 2);
            }
            player->marker = 0;
            player->markerState = 0;
        }
        player->actor.flags &= ~0x01000000;
        if (((uintptr_t)(player->view))!= 0) {
#line 48
            if ((((GameplayCamera *)(player->view)))->fadeEnabled == 0) {
#line 49
                Gsky_StartFade(((GameplayCamera *)(player->view)), 128, 0, 0, 250, (u8) (u32) Graphu64_RandomFloat(7.5f), 0,
                              (u8) (u32) ((player->jumpCooldown * 0.06666667f - 1.5f) * 15.0f));
#line 51
            } else {
                (((GameplayCamera *)(player->view)))->fadeEnabled = 3;
#line 53
                (((GameplayCamera *)(player->view)))->fadeBlue = (u32) player->jumpCooldown;
#line 54
            }
        }
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
