#include "COMMON/ENTRYRECATE.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/VIEWFLAGS.H"
#include "TYPES.H"
#include "MENU/PICKUP_TOGGLEEFFECTANDFLASH.H"
#include "COMMON/CHANNEL.H"
#include "include_asm.h"
#include "COMMON/RESPONSE.H"
#include "MENU/PICKUP_HANDLEITEMUPDATE.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/MENU_ABBDC_VERSIONS.H"
#include "PORT/PICKUP_LOOK.H"
#include "WEAPONS/WEAPON_POOLS.H"
#include "qcommon/com_opaque.h"
#include "PICKUP/AMMO_IN_PLAY.H"

/* 802ABDBC_16.CPP */
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#endif

extern int Player_AddAmmo(void *, int, int);

/** Add the pack's ammunition counts of the stores a weapon of the match fires from, and announce it. */
s32 Pickup_ApplyAmmoBundle(SharedPlayer *player, const PickupBundleRow *row) {
    if (player == nullptr || row == nullptr) {
        return 0;
    }
    for (s32 i = 0; i < AMMO_STORES; i++) {
        if (!Ammo_InPlay(i)) {
            continue;
        }
        Player_AddAmmo(player, i, row->ammo[i]);
        if (row->ammo[i] > 0) {
            Weapon_PoolsRefill(player, i);
        }
    }
    Pickup_ShowFeedback(player, &row->head);
    return 1;
}

void Pickup_ShowFeedback(SharedPlayer *player, const PickupHeader *head) {
    if (player == nullptr || head == nullptr) {
        return;
    }
    if (player->view != 0) {
        Gsky_StartFade((void *)player->view, 128, 50, 50, 75, 0, 0, 2);
        if (head->label != 0) {
            Camera_PostScreenMessage(g_gameSession.players, (void *)player->view, Com_Opaque(head->label[MENU_LANGUAGE]));
        }
    }
    Pickup_SoundTaken(head->id, player->actor.position0);
}

s32 Pickup_ToggleEffectAndFlash(SharedPlayer *actorView) {
    f32 value;
    f32 input;
    u32 converted;

    if (actorView == nullptr) {
        return 0;
    }
    actorView->score =
        actorView->score == 0;
    if (((uintptr_t)(actorView->view))!= 0) {
#line 111
        input = k_pickupBonusSelectionConstants[0];
        (((GameplayCamera *)(actorView->view)))->kickStep = 0;
#line 113
        value = Graphu64_RandomFloat(input);
        {
            extern u32 Game_F32ToU32(f32);
            converted = (u32)(s32)Game_F32ToU32(value);
        }
        Gsky_StartFade(((void *)(actorView->view)), 0xFF, 0xFF, 0xFF,
#line 121
                      0xFF, (u8)converted, 1, 0);
    }
    return 1;
}

/* PickupHandleItemUpdateUnit.CPP */
/** Return the one status used by callers. */
int Pickup_HandleItemUpdate(void) {
    return 1;
}

#if defined(VERSION_US)
unsigned int k_PickupApplyammobundleEncodedWords[1] = {
    0x5F437572,
};
#endif

#if defined(VERSION_DE)
unsigned int func_802AD264_de_padding_ADE6C[1] = {
    0x00000000,
};
#endif
