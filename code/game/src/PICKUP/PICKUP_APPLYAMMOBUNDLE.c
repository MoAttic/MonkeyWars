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

#if __SIZEOF_POINTER__ > 4
    resource = GUEST_GET(ammoBundle->effect.resource, void *);
#else
#line 33
    resource = ammoBundle->effect.resource;
#endif
#line 34
    sound = ammoBundle->effect.sound;
    callback = ammoBundle->effect.callback;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(player->owner)!= 0) {
#else
#line 36
    if (player->owner != 0) {
#endif
#line 37
#if __SIZEOF_POINTER__ > 4
        Gsky_StartFade(GUEST_GET(player->owner, void *),
#else
#line 37
        Gsky_StartFade(player->owner,
#endif
#line 38
                      128, 50, 50, 75, 0, 0, 2);
        if (resource != 0) {
            Camera_PostScreenMessage(&g_frontendScreenStatus,
#if __SIZEOF_POINTER__ > 4
                          GUEST_GET(player->owner, struct ScreenMessagePool *),
#else
#line 41
                          player->owner,
#endif
#line 42
#if defined(VERSION_EU) || defined(VERSION_EU_X)
                          ((void **)resource)[g_languageIndex]);
#else
#if __SIZEOF_POINTER__ > 4
                          GUEST_GET(*(N64cGuestPtr *)resource, void *));
#else
#line 45
                          *(void **)resource);
#endif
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
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(((Shared_ActorView *)recipientActor)->message)!= 0) {
#else
#line 80
    if (((Shared_ActorView *)recipientActor)->message != 0) {
#endif
#line 81
#if __SIZEOF_POINTER__ > 4
        Gsky_StartFade(GUEST_GET(((Shared_ActorView *)recipientActor)->message, void *),
#else
#line 81
        Gsky_StartFade(((Shared_ActorView *)recipientActor)->message,
#endif
#line 82
                      128, 50, 50, 75, 0, 0, 2);
        if (resource != 0) {
            Camera_PostScreenMessage(&g_frontendScreenStatus,
#if __SIZEOF_POINTER__ > 4
                          GUEST_GET(((Shared_ActorView *)recipientActor)->message, struct ScreenMessagePool *),
#else
#line 85
                          ((Shared_ActorView *)recipientActor)->message,
#endif
#line 86
#if defined(VERSION_EU) || defined(VERSION_EU_X)
                          ((void **)resource)[g_frontendScreenStatus.settings.language]);
#else
#if __SIZEOF_POINTER__ > 4
                          GUEST_GET(*(N64cGuestPtr *)resource, void *));
#else
#line 89
                          *(void **)resource);
#endif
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
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(actorView->message)!= 0) {
#else
#line 110
    if (actorView->message != 0) {
#endif
#line 111
        input = k_pickupBonusSelectionConstants[0];
#if __SIZEOF_POINTER__ > 4
        (GUEST_GET(actorView->message, RacerViewport *))->pad124 = 0;
#else
#line 112
        ((RacerViewport *)actorView->message)->pad124 = 0;
#endif
#line 113
        value = Graphu64_RandomFloat(input);
#if RAGE_NATIVE_SETTINGS
        {
            extern u32 n64c_f32_to_u32(f32);
            converted = (s32)n64c_f32_to_u32(value);
        }
#else
        threshold = k_pickupBonusSelectionConstants[1];
        if (!(threshold <= value)) {
            converted = (s32)value;
        } else {
            converted = (s32)(value - threshold) | 0x80000000;
        }
#endif
#if __SIZEOF_POINTER__ > 4
        Gsky_StartFade(GUEST_GET(actorView->message, void *), 0xFF, 0xFF, 0xFF,
#else
#line 120
        Gsky_StartFade(actorView->message, 0xFF, 0xFF, 0xFF,
#endif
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
