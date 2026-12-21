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

/* 802ABDBC_16.CPP */
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#endif

extern int Player_AddAmmo(void *, int, int);

/** Apply a three-channel effect descriptor and its optional payloads. */
s32 Pickup_ApplyAmmoBundle(ActorPickupCanCollect *player, MultiChannelItemEffect *ammoBundle) {
    void *resource;
    s32 sound;
    s32 callback;

    Player_AddAmmo(player, 0, ammoBundle->effect.index);
    Player_AddAmmo(player, 1, ammoBundle->effect.argument);
    Player_AddAmmo(player, 2, ammoBundle->third);

    resource = ((void *)(ammoBundle->effect.resource));
#line 34
    sound = ammoBundle->effect.sound;
    callback = ammoBundle->effect.callback;
    if (((uintptr_t)(player->owner))!= 0) {
#line 37
        Gsky_StartFade(((void *)(player->owner)),
#line 38
                      128, 50, 50, 75, 0, 0, 2);
        if (resource != 0) {
            Camera_PostScreenMessage(&g_frontendScreenStatus,
                          ((struct ScreenMessagePool *)(player->owner)),
#line 42
#if defined(VERSION_EU) || defined(VERSION_EU_X)
                          ((void **)resource)[g_languageIndex]);
#else
                          ((void *)(*(void **)resource)));
#endif
        }
    }
    if (sound != 0) {
        SoundElement_PlaySoundAtPosition(sound,
                      player->position, 0, -1);
    }
    if (callback != 0) {
        SoundElement_PlayDialogGroup(callback);
    }
    return 1;
}

void *Pickup_FindBonusEntry(s32 bonusId) {
    char *v1;
    s32 i;
    Shared_PickupAmmoDefinition *record;

    v1 = (char *)g_pickupAmmoDefinitions;
    i = 15;
    do {
        record = (Shared_PickupAmmoDefinition *)v1;
        i -= 1;
        if (record->id != bonusId) {
            v1 += sizeof(PickupDefinition24);
        } else {
            return v1;
        }
    } while (i != -1);
    return 0;
}

/** Apply optional resource, sound, and callback effects for an actor. */
void Pickup_ShowFeedback(void *recipientActor, void *resource, s32 sound, s32 callback) {
    if (((uintptr_t)(((Shared_ActorView *)recipientActor)->message))!= 0) {
#line 81
        Gsky_StartFade(((void *)(((Shared_ActorView *)recipientActor)->message)),
#line 82
                      128, 50, 50, 75, 0, 0, 2);
        if (resource != 0) {
            Camera_PostScreenMessage(&g_frontendScreenStatus,
                          ((struct ScreenMessagePool *)(((Shared_ActorView *)recipientActor)->message)),
#line 86
#if defined(VERSION_EU) || defined(VERSION_EU_X)
                          ((void **)resource)[g_frontendScreenStatus.settings.language]);
#else
                          ((void *)(*(void **)resource)));
#endif
        }
    }
    if (sound != 0) {
        SoundElement_PlaySoundAtPosition((s16)sound,
                      ((LevelActor *)recipientActor)->position0, 0, -1);
    }
    if (callback != 0) {
        SoundElement_PlayDialogGroup(callback);
    }
}

s32 Pickup_ToggleEffectAndFlash(Shared_ActorView *actorView) {
    f32 value;
    f32 input;
    f32 threshold;
    u32 converted;

    actorView->pickupEffectToggle =
        actorView->pickupEffectToggle == 0;
    if (((uintptr_t)(actorView->message))!= 0) {
#line 111
        input = k_pickupBonusSelectionConstants[0];
        (((RacerViewport *)(actorView->message)))->pad124 = 0;
#line 113
        value = Graphu64_RandomFloat(input);
        {
            extern u32 R_F32ToU32(f32);
            converted = (s32)R_F32ToU32(value);
        }
        Gsky_StartFade(((void *)(actorView->message)), 0xFF, 0xFF, 0xFF,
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
