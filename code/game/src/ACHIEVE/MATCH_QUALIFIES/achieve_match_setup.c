#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/EFFECTRENDER.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/MENULISTSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GFX.H"
#include "COMMON/WORLD.H"
#include "COMMON/STATERECAT91.H"
#include "TYPES.H"
#include "ACHIEVE/achieve_match_setup.H"

/* Copies a player's enabled options into its option list: unless the player's info (at 0x5D8) is
   locked (byte 0x91 is 1) or absent (byte 0x78 is 0), each of the 22 option flags at 0x4C that is 1
   is recorded as the pair (1, value from 0x62) at 0x602 plus twice its index. */




void Achieve_ApplyPlayerOptionOverrides(PlayerLoadoutSelectionView *p) {
    int i;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(p->info, struct PlayerLoadoutInfo *)->locked != 1 && GUEST_GET(p->info, struct PlayerLoadoutInfo *)->present != 0) {
#else
#line 25
    if (p->info->locked != 1 && p->info->present != 0) {
#endif
#line 26
        for (i = 0; i < 22; i++) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(p->info, struct PlayerLoadoutInfo *)->enabled[i] == 1) {
#else
#line 27
            if (p->info->enabled[i] == 1) {
#endif
#line 28
#if __SIZEOF_POINTER__ > 4
                p->options[i].flag = GUEST_GET(p->info, struct PlayerLoadoutInfo *)->enabled[i];
#else
#line 28
                p->options[i].flag = p->info->enabled[i];
#endif
#line 29
#if __SIZEOF_POINTER__ > 4
                p->options[i].value = GUEST_GET(p->info, struct PlayerLoadoutInfo *)->values[i];
#else
#line 29
                p->options[i].value = p->info->values[i];
#endif
#line 30
            }
        }
    }
}

extern void *Scene_GetBlLevelData(void *, s32);

void Achieve_EnableLevelWeapons(WeaponPlayer *player) {
#if __SIZEOF_POINTER__ > 4
    WeaponStatus *status = GUEST_GET(player->status, WeaponStatus *);
#else
#line 38
    WeaponStatus *status = player->status;
#endif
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
                player->weapons[id][0] = active;
                player->weapons[id][1] = i;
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
