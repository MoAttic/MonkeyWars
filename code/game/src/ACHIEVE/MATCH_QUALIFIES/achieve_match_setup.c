#include "include_asm.h"
#include "COMMON/EFFECTRENDER.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/MENULISTSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "COMMON/STATERECAT91.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "TYPES.H"
#include "ACHIEVE/achieve_match_setup.H"
#include "PORT/TRIAL_PARTNER.H"

enum { LEVEL_WEAPON_COUNT = 8, LEVEL_WEAPON_FIRST = 3, LEVEL_WEAPON_BASE = 1219 };

enum { SETUP_PLAYER_WEAPONS = sizeof((SharedPlayer *)0)->slots / sizeof((SharedPlayer *)0)->slots[0] };

void Achieve_ApplyPlayerOptionOverrides(SharedPlayer *player) {
    if (player == nullptr || player->record == nullptr) {
        return;
    }
    const Shared_PlayerSettingsRecord *info = player->record;
    const bool opponent = info->locked == 1 && !Seat_IsTrialPartner(info);
    if (opponent || !info->enabled) {
        return;
    }
    for (int i = 0; i < SETUP_PLAYER_WEAPONS; i++) {
        if (info->weapons[i] == 1) {
            player->slots[i].kind = 1;
            player->slots[i].category = (s8)info->loadout[i];
        }
    }
}

extern void *Scene_GetBlLevelData(void *, s32);

/* The level record names its eight weapons by resource id from the fourth halfword. */
void Achieve_EnableLevelWeapons(SharedPlayer *player) {
    if (player == nullptr || player->record == nullptr) {
        return;
    }
    const Shared_PlayerSettingsRecord *status = player->record;
    if (status->locked == 1 || status->enabled == 0) {
        return;
    }
    const u16 *entries = Scene_GetBlLevelData(&g_world, g_selectedLevelId);
    if (entries == nullptr) {
        return;
    }
    for (s32 i = 0; i < LEVEL_WEAPON_COUNT; i++) {
        const s32 weapon = entries[LEVEL_WEAPON_FIRST + i] - LEVEL_WEAPON_BASE;
        if (weapon >= 0 && weapon < SETUP_PLAYER_WEAPONS) {
            player->slots[weapon].kind = 1;
            player->slots[weapon].category = (s8)i;
        }
    }
}

#include "COMMON/CHARACTERSELECTIONROOT.H"

s32 Achieve_MatchQualifies(void) {
    s32 i;
    s32 count;
    s32 result;
    Shared_PlayerSettingsRecord *slot;

    if (g_gameSettings.laps <= 0 && g_gameSettings.players <= 0) {
        return 0;
    }
    result = 1;
    count = 0;
    for (i = 0; i < COM_SEAT_MAX; i++) {
        slot = &g_gameSettings.playerSettings[i];
        if (slot->enabled == 1 && slot->locked != slot->enabled && g_playerCountedShots[i] >= 76) {
            count++;
        }
    }
    if (count < 2) {
        result = 0;
    }
    return result;
}

#if defined(VERSION_EU_X)
char func_80426F98_eu_x_padding_116F98[8] =
    "\002\000(!P@\000\"";
#endif

#if defined(VERSION_DE)
unsigned int func_80426304_de_padding_18C304[3] = {
    0x02202021, 0x00002821, 0x2406013C,
};
#endif
