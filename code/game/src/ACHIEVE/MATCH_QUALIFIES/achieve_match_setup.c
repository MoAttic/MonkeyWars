#include "PORT/STORAGE_VIEW.H"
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
#include "TYPES.H"
#include "ACHIEVE/achieve_match_setup.H"

void Achieve_ApplyPlayerOptionOverrides(Shared_ActorView *player) {
    const struct PlayerLoadoutInfo *info = player->controls;
    if (info->locked == 1 || !info->present) return;
    for (int i = 0; i < 22; i++) {
        if (info->enabled[i] == 1) {
            player->actions[i].kind = 1;
            player->actions[i].category = info->values[i];
        }
    }
}

extern void *Scene_GetBlLevelData(void *, s32);

void Achieve_EnableLevelWeapons(Shared_ActorView *player) {
    WeaponStatus *status = ((WeaponStatus *)(player->controls));
#line 39
    s32 i;
    u16 *entries;
    s32 id;
    s32 active;

    if (status->out != 1 && status->active != 0) {
        void *table = Scene_GetBlLevelData(&g_world, g_selectedLevelId);
        i = 0;
        active = 1;
        entries = table;
        do {
            id = entries[3];
            if (id >= 1219) {
                id -= 1219;
                player->actions[id].kind = active;
                player->actions[id].category = i;
            }
            i++;
            entries++;
        } while (i < 8);
    }
}

#include "COMMON/CHARACTERSELECTIONROOT.H"
extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, MatchMenuApplySlotValueGfx)

s32 Achieve_MatchQualifies(void) {
    MatchMenuApplySlotValueGfx *match;
    s32 i;
    s32 count;
    s32 result;
    RosterSlot *slot;

    match = &g_gameSettings;
    if (match->matchQualifierFirst <= 0 && match->matchQualifierSecond <= 0) {
        return 0;
    }
    result = 1;
    count = 0;
    for (i = 0; i < 8; i++) {
        slot = &g_gameSettings.slots[i];
        if (slot->active == 1 && slot->m_IsBot != slot->active && g_playerCountedShots[i] >= 76) {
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
