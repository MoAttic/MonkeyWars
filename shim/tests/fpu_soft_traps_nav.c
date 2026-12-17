/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Harness invoking the real Nav_SelectPlayerState with zero ammo capacity under N64C_FPU_SOFT_TRAPS=1. */
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include <fenv.h>
#include <stddef.h>
#include <string.h>

extern s32 Nav_SelectPlayerState(AiController *controller);
extern u32 n64c_fpu_get_control(void);

CGameStatus g_matchRoundCounters;
#undef g_playerViewRenderContext
_Alignas(Shared_MenuData) unsigned char g_playerViewRenderContext[sizeof(Shared_MenuData)];
#define g_playerViewRenderContext STORAGE_VIEW(g_playerViewRenderContext, Shared_MenuData)
Shared_Game g_gameSettings;

static s32 stub_max_health = 100 << 8;
static s32 stub_ammo_count = 10;
static s32 stub_ammo_capacity = 0;
static s32 stub_last_behaviour_state = -1;
static s32 stub_set_behaviour_calls = 0;

s32 Player_GetMaxHealth(void *player) { (void)player; return stub_max_health; }
s32 Playerai_GetWeaponAmmo(void *player, s16 action) { (void)player; (void)action; return stub_ammo_count; }
s32 Playerai_GetWeaponClassId(void *player, s16 action) { (void)player; (void)action; return 0; }
s32 Player_GetAmmoCapacity(void *player, s32 ammo_type) { (void)player; (void)ammo_type; return stub_ammo_capacity; }
void *Playerai_FindPlayerWithMarker(char *ctx) { (void)ctx; return NULL; }
s32 Scaled_SetBehaviourState(void *controller, s32 next_state)
{
    (void)controller;
    stub_last_behaviour_state = next_state;
    stub_set_behaviour_calls++;
    return 0;
}
f32 Scaled_GetScaledAggression(void *controller) { (void)controller; return 0.5f; }
s32 Scaled_IsBehaviorStateEight(void *controller) { (void)controller; return 0; }
s32 Nav_GetWeaponPickupGoalClass(void *controller) { (void)controller; return 3; }
s32 Scaled_MatchesBehaviorStateFilter(void *controller) { (void)controller; return 0; }
s32 Nav_ShouldSeekUnclaimedTeamMarker(void *controller) { (void)controller; return 0; }

int n64c_test_nav_select_player_state_zero_capacity(unsigned char *ram)
{
    AiController *controller;
    Player *player;
    AiProfile *profile;

#if __SIZEOF_POINTER__ > 4
    if (!ram) return 1;
    memset(ram + 0x10000, 0, 0x10000);
    controller = (AiController *)(ram + 0x10000);
    player = (Player *)(ram + 0x12000);
    profile = (AiProfile *)(ram + 0x16000);
#else
    static AiController local_controller;
    static Player local_player;
    static AiProfile local_profile;
    (void)ram;
    memset(&local_controller, 0, sizeof local_controller);
    memset(&local_player, 0, sizeof local_player);
    memset(&local_profile, 0, sizeof local_profile);
    controller = &local_controller;
    player = &local_player;
    profile = &local_profile;
#endif

    memset(&g_matchRoundCounters, 0, sizeof g_matchRoundCounters);
    memset(&g_playerViewRenderContext, 0, sizeof g_playerViewRenderContext);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);

    GUEST_SET(controller->player, player);
    GUEST_SET(player->profile, profile);
    player->health = 100 << 8;
    player->ammo[0] = 20;
    player->ammo[1] = 20;
    player->ammo[2] = 20;
    controller->state = 1;

    /* Case 1: capacity == 0, non-zero ammoCount (hoisted cvtsi2ss/divss raises FE_DIVBYZERO when unmasked). */
    stub_ammo_count = 10;
    stub_ammo_capacity = 0;
    stub_last_behaviour_state = -1;
    stub_set_behaviour_calls = 0;
    (void)feclearexcept(FE_ALL_EXCEPT);
    if (Nav_SelectPlayerState(controller) != 1) return 2;
    if (stub_set_behaviour_calls != 0) return 3;
    if (n64c_fpu_get_control() != 0x01000c00u) return 4;

    /* Case 2: capacity == 0, ammoCount == 0 (hoisted 0.0f / 0.0f raises FE_INVALID when unmasked). */
    stub_ammo_count = 0;
    stub_ammo_capacity = 0;
    stub_last_behaviour_state = -1;
    stub_set_behaviour_calls = 0;
    (void)feclearexcept(FE_ALL_EXCEPT);
    if (Nav_SelectPlayerState(controller) != 1) return 5;
    if (stub_set_behaviour_calls != 0) return 6;
    if (n64c_fpu_get_control() != 0x01000c00u) return 7;

    /* Case 3: capacity == 0, ammoCount == -1. */
    stub_ammo_count = -1;
    stub_ammo_capacity = 0;
    stub_last_behaviour_state = -1;
    stub_set_behaviour_calls = 0;
    if (Nav_SelectPlayerState(controller) != 1) return 8;
    if (stub_set_behaviour_calls != 0) return 9;
    if (n64c_fpu_get_control() != 0x01000c00u) return 10;

    /* Case 4: low non-zero ammo (1 / 50 * 100 = 2.0f < 10.0f) selects pickup state 8. */
    stub_ammo_count = 1;
    stub_ammo_capacity = 50;
    stub_last_behaviour_state = -1;
    stub_set_behaviour_calls = 0;
    if (Nav_SelectPlayerState(controller) != 1) return 11;
    if (stub_set_behaviour_calls != 1 || stub_last_behaviour_state != 8 || controller->routeState != 3) return 12;
    if (n64c_fpu_get_control() != 0x01000c00u) return 13;

    return 0;
}
