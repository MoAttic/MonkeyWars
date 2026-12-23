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

void Achieve_ApplyPlayerOptionOverrides(SharedPlayer *player) {
    const Shared_PlayerSettingsRecord *info = player->record;
    if (info->locked == 1 || !info->enabled) return;
    for (int i = 0; i < 22; i++) {
        if (info->weapons[i] == 1) {
            player->slots[i].kind = 1;
            player->slots[i].category = info->loadout[i];
        }
    }
}

extern void *Scene_GetBlLevelData(void *, s32);

void Achieve_EnableLevelWeapons(SharedPlayer *player) {
    Shared_PlayerSettingsRecord *status = ((Shared_PlayerSettingsRecord *)(player->record));
#line 39
    s32 i;
    u16 *entries;
    s32 id;
    s32 active;

    if (status->locked != 1 && status->enabled != 0) {
        void *table = Scene_GetBlLevelData(&g_world, g_selectedLevelId);
        i = 0;
        active = 1;
        entries = table;
        do {
            id = entries[3];
            if (id >= 1219) {
                id -= 1219;
                player->slots[id].kind = active;
                player->slots[id].category = i;
            }
            i++;
            entries++;
        } while (i < 8);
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
    for (i = 0; i < 8; i++) {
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
