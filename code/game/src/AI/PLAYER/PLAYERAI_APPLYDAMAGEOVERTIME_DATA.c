#include "COMMON/FIXED_STEP.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/PLAYER_RECORD_AND_FRAGTAG_VIEWS.H"
#include "COMMON/WORLD.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "TYPES.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "PORT/QUICKMATCH.H"
#include "COMMON/VIEWFLAGS.H"
#include "TYPES.H"
#include "WEAPONS/WEAPON_RACK.H"
#include "AI/PLAYER/PLAYERAI_APPLYDAMAGEOVERTIME_DATA.H"

/* Drains a player's ammunition over time: unless Cinema_IsSequenceActive reports a pause, Playerai_IsRoundEndState blocks
   the player, g_worldFrozenFlag is set, bit 1 of g_gameSettings is set or the player's state is below 2, it
   advances the tick counter at 0x84C modulo the period (a fifth of it while 0x80C is set), counting
   only kind 0x20 while the value at 0x670 is positive, and on each wrap takes one from each of the
   three slot counts at 0x5F4 without going below zero. The counter and its period are authored frames.
   Written from its own assembly with early returns and a clamp-at-zero decrement. */


int Playerai_SelectedWeaponUsesAmmo(struct SharedPlayer *player) {
    SharedPlayer *actor = (SharedPlayer *)player;
    short index = actor->selectedWeapon;
    if (Weapon_Info(actor, index) == NULL) {
        return 0;
    }
    return Weapon_Info(actor, index)->fields.capacity > 0;
}

void Playerai_ApplyPeriodicDamage(void *player, s32 period, s32 kind) {
    s32 tick;
    if (!Game_AuthoredFrameDue()) {
        return;
    }
    if (Cinema_IsSequenceActive() != 0) {
        return;
    }
    if (Playerai_IsRoundEndState(player) != 0) {
        return;
    }
    if (g_world.frozen != 0) {
        return;
    }
    if ((u32)g_gameSettings.flags & 1u) {
        return;
    }
    if ((u16)(((SharedPlayer *)(player))->actionState) < 2) {
        return;
    }
    if (((uintptr_t)(((SharedPlayer *)player)->mount))!= 0) {
#line 49
        period /= 5;
    }
    if (period < 1) {
        period = 1;
    }
    if (((SharedPlayer *)(player))->shield > 0.0f && kind != 32) {
        return;
    }
    tick = (((SharedPlayer *)(player))->periodicTick + 1) % period;
    ((SharedPlayer *)(player))->periodicTick = tick;
    if (tick != 0) {
        return;
    }
    for (s32 slot = 0; slot < 3; slot++) {
        s16 *count = &((SharedPlayer *)player)->ammo[slot];
        *count = (s16)(*count - 1 < 0 ? 0 : *count - 1);
    }
}
