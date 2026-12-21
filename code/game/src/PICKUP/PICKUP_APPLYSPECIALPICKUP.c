#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "PORT/STORAGE_VIEW.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/VECTOR4F.H"
#include "include_asm.h"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "TYPES.H"
#include "COMMON/MENU_ABBDC_VERSIONS.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/OBJRECV5.H"
#include "COMMON/ENTRYRECATE.H"
#include "SYSTEM/SOUND_CONTEXT_MUSIC_AND_VOICE_CONTROL.H"
#include "COMMON/CHANNEL.H"

/* 802ABDBC_9.CPP */
extern void *g_pickupFlagCarriedText[];
extern void *g_pickupReactionOneText[];
extern void *g_pickupReactionTwoText[];
extern void *g_pickupReactionFourText[];
extern void *g_pickupReactionEightText[];
extern void *g_pickupReactionSixteenText[];
extern void *g_pickupReactionThirtyTwoText[];
extern void *g_pickupReactionSixtyFourText[];
extern void *g_pickupReactionOneTwentyEightText[];
extern void *g_pickupReactionTwoFiftySixText[];
extern void *g_pickupReactionFiveTwelveText[];
extern void *g_pickupReactionOneThousandTwentyFourText[];
extern void *g_pickupReactionTwoThousandFortyEightText[];
extern void *g_pickupReactionFourThousandNinetySixText[];
extern void *g_pickupReactionDefaultText[];
extern void *g_pickupEffectClearedText[];

typedef struct CPersistentPlayerData_t CPersistentPlayerData;
struct CPersistentPlayerData_t {
    u8 pad0[16]; /* +0x0: src/Pickup_ApplySpecialPickup.c */
    s32 m_PowerOfViper; /* +0x10: src/Pickup_ApplySpecialPickup.c */
    s8 m_PowerOfBear; /* +0x14: src/Pickup_ApplySpecialPickup.c */
    s8 m_SpiritOfCoyote; /* +0x15: src/Pickup_ApplySpecialPickup.c */
    s8 m_SpiritOfCougar; /* +0x16: src/Pickup_ApplySpecialPickup.c */
    s8 m_FragFestTimeTrialIcons; /* +0x17: src/Pickup_ApplySpecialPickup.c */
    u8 pad18[376]; /* +0x18: src/Pickup_ApplySpecialPickup.c */
};

typedef struct Shared_MenuBonusColumn Shared_MenuBonusColumn;
struct Shared_MenuBonusColumn {
    u8 value; /* +0x0: src/Pickup_ApplySpecialPickup.c */
    u8 rest[399]; /* +0x1: src/Pickup_ApplySpecialPickup.c */
};

typedef struct Shared_MenuAmountColumn Shared_MenuAmountColumn;
struct Shared_MenuAmountColumn {
    s32 value; /* +0x0: src/Pickup_ApplySpecialPickup.c */
    u8 rest[396]; /* +0x4: src/Pickup_ApplySpecialPickup.c */
};

#include "COMMON/PICKUP_VIEWS.H"

#line 304
void Player_IncrementLevelProgress(void *, int);

s32 XPlus_NextRandomInteger(void);
s32 Track_RequestTrackByKey(s32);
typedef CPersistentPlayerData PlayerMenuData;
extern unsigned char g_localPlayerProfiles[];
#define g_localPlayerProfiles STORAGE_VIEW(g_localPlayerProfiles, PlayerMenuData [])
typedef Shared_MenuBonusColumn MenuBonusColumn;


#include "COMMON/PROFILE_FIELDS.H"
#define g_playerFirstBonusProfileCounters ((MenuBonusColumn *)(ProfileStorage() + 0x15))


#include "COMMON/PROFILE_FIELDS.H"
#define g_playerSecondBonusProfileCounters ((MenuBonusColumn *)(ProfileStorage() + 0x16))


#include "COMMON/PROFILE_FIELDS.H"
#define g_playerPickupProfileCounters ((MenuBonusColumn *)(ProfileStorage() + 0x17))

typedef Shared_MenuAmountColumn MenuAmountColumn;

#include "COMMON/PROFILE_FIELDS.H"
#define g_characterHealthBonuses ((MenuAmountColumn *)(ProfileStorage() + 0x10))


#include "COMMON/PROFILE_FIELDS.H"
#define g_playerAmmoBonusProfileCounters ((MenuBonusColumn *)(ProfileStorage() + 0x14))

extern void * g_gamePlayerAndMenuState;
#define g_gamePlayerAndMenuState STORAGE_VIEW(g_gamePlayerAndMenuState, Shared_FullPlayerMenuGlobals)

           /* const */

           /* const */

           /* const */

           /* const */

           /* const */

           /* const */

           /* const */

           /* const */

           /* const */

 /* const */

           /* const */

           /* const */

           /* const */

           /* const */

           /* const */

typedef SpecialPickupRecipientView ObjRecV4;
typedef SpecialPickupDefinition ObjRecV9;
typedef SpecialPickupMatchModeView ObjRecV12;
typedef SpecialPickupPlayerOptions ObjRecV13;
typedef SpecialPickupLinkedPlayerView ObjRecV3;

typedef Shared_FullPlayerMenuGlobals FullPlayerMenuGlobals;

/* PAL builds declare the match globals inside the game root, so their message context and language
   come from g_gamePlayerAndMenuState; the other builds post through g_frontendScreenStatus with the one language. */
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#define PICKUP_CONTEXT (&g_gamePlayerAndMenuState.game.match)
#define PICKUP_TEXT(table) ((table)[PICKUP_CONTEXT->settings.language])
#else
#define PICKUP_CONTEXT (&g_frontendScreenStatus)
#define PICKUP_TEXT(table) ((u8 *)((table)[0]))
#endif
/* Special pickup handler; pickupRow is the pickup row (text per language, id, sound, event). The id selects the effect:
   match-mode switches (0xBD6, 0xBD7, which tells every other player), a random reaction (0xBD8: one of 13 flags
   with its tint, duration and message), level progress (0x1389, 0x138A) and health or ammunition bonuses
   (0x1398..0x13C1). A handled pickup then flashes the view, posts the row text, plays its sound and raises its
   event. Returns 1 when handled. */

s32 Pickup_ApplySpecialPickup(ObjRecV4 *recipientActor, ObjRecV9 *pickupActor) {
    f32 zeroReactionValue;
    f32 loopBonus;
    f32 old_unk11E4;
    f32 flashAlpha;
    f32 flashDuration;
    s32 soundId;
    s32 feedbackDialogId;
    s16 pickupId;
    s32 preservedReactionFlags;
    s32 selectedReaction;
    s32 unusedAmmoProfileOffset;
    s32 unusedSecondBonusProfileOffset;
    s32 unusedFirstBonusProfileOffset;
    s32 unusedHealthProfileOffset;
    s32 reactionFlags;
    s32 unusedCounterProfileOffset;
    register s32 playerIndex;
    s32 unusedPickupScratch;
    s32 handled;
    u8 **feedbackText;
    u8 previousFlagState;
    void *messageCamera;
    void *messageCamera10;
    void *messageCamera11;
    void *messageCamera2;
    void *messageCamera3;
    void *messageCamera4;
    void *messageCamera5;
    void *messageCamera6;
    void *messageCamera7;
    void *messageCamera8;
    void *messageCamera9;
    ObjRecV3 *linkedPlayer;
    ObjRecV3 **loopEntries;
    FullPlayerMenuGlobals *menuGlobals;
    ObjRecV12 *loopMenuData;
    ObjRecV12 *commandMenuData;
    ObjRecV13 *playerOptions;

    handled = 0;
    if (recipientActor->health > 0) {
        pickupId = pickupActor->id;
        {
            if (pickupId < 5023) {
                if (pickupId < 5017) {
                    if (pickupId == 5001) goto case_1389;
                    if (pickupId < 5002) {
                        if (pickupId == 3031) goto case_BD7;
                        if (pickupId < 3032) {
                            if (pickupId == 3030) goto case_BD6;
                            goto command_done;
                        }
                        if (pickupId == 3032) goto case_BD8;
                        if (pickupId == 5000) goto mark_handled;
                        goto command_done;
                    }
                    if (pickupId < 5016) {
                        handled = 1;
                        if (pickupId >= 5003) goto mark_handled;
                        goto block_126;
                    }
                    goto case_1398;
                }
                handled = 1;
                goto command_done;
            }
            if (pickupId < 5035) {
                if (pickupId < 5033) {
                    if (pickupId == 5024) goto case_13A0;
                    if (pickupId < 5024) goto case_139F;
                    if (pickupId < 5032) handled = 1;
                    goto command_done;
                }
                goto mark_handled;
            }
            if (pickupId == 5052) { handled = 1; goto command_done; }
            if (pickupId < 5053) {
                if (pickupId == 5037) goto mark_handled;
                goto command_done;
            }
            if (pickupId == 5053) goto case_13BD;
            if (pickupId == 5057) goto case_13C1;
            goto command_done;
case_BD6:
                playerOptions = ((struct SpecialPickupLinkedPlayerOptions *)(recipientActor->options));
                previousFlagState = playerOptions->carryingFlag;
                if ((previousFlagState == 1) && ((commandMenuData = &g_gamePlayerAndMenuState.game.view.modes)->flagPickupEnabled != 0)) {
                    playerOptions->carryingFlag = 0U;
                    ((struct SpecialPickupPlayerOptions *)(recipientActor->options))->flagReturned = previousFlagState;
                    commandMenuData->flagReturnState = 2;
                    g_pickupSavedMusicPlaybackEnabled = SoundElement_GetMusicPlaybackEnabled();
                    if (SoundElement_GetMusicPlaybackEnabled() != 0) {
                        SoundElement_SetMusicPlaybackEnabled(61);
                    }
                    handled = 1;
                }
                goto command_done;
case_BD7:
            {
                ObjRecV12 *listMenuData = &g_gamePlayerAndMenuState.game.view.modes;
#if defined(VERSION_EU) || defined(VERSION_EU_X)
                MenuSettings *settings;
                MenuMatchGlobals *game;
#endif
                listMenuData->flagDropped = 0;
                listMenuData->flagCarried = 1;
                ((struct SpecialPickupPlayerOptions *)(recipientActor->options))->carryingFlag = 1U;
                linkedPlayer = ((struct SpecialPickupLinkedPlayerView *)(g_gamePlayerAndMenuState.players));
                handled = 1;
                if (linkedPlayer != 0) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
                    game = PICKUP_CONTEXT;
                    settings = &game->settings;
#endif
                    do {
                    if ((const void *)linkedPlayer != (const void *)recipientActor) {
                        messageCamera = ((void *)(linkedPlayer->messageCamera));
                        if (messageCamera != 0) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
                            Camera_PostScreenMessage(game, messageCamera, ((u8 *)(g_pickupFlagCarriedText[settings->language])));
#else
                            Camera_PostScreenMessage(PICKUP_CONTEXT, messageCamera, PICKUP_TEXT(g_pickupFlagCarriedText));
#endif
                        }
                    }
                    linkedPlayer = ((struct SpecialPickupLinkedPlayerView *)(linkedPlayer->nextPlayer));
                    } while (linkedPlayer != 0);
                }
                goto command_done;
            }
case_BD8:
                old_unk11E4 = recipientActor->pickupDelay;
                recipientActor->tintAlpha = 0.0f;
                zeroReactionValue = recipientActor->tintAlpha;
                handled = 1;
                recipientActor->tintRed = 0;
                recipientActor->tintGreen = 0;
                recipientActor->tintBlue = 0;
                if (old_unk11E4 != zeroReactionValue) {
                    messageCamera2 = ((void *)(recipientActor->messageCamera));
                    recipientActor->pickupDelay = zeroReactionValue;
                    recipientActor->pickupExpiryKind = 0;
                    if (messageCamera2 != 0) {
                        Camera_PostScreenMessage(PICKUP_CONTEXT, messageCamera2, PICKUP_TEXT(g_pickupEffectClearedText));
                    }
                } else {
                    preservedReactionFlags = recipientActor->reactionFlags & 0x6000;
                    selectedReaction = 1 << (XPlus_NextRandomInteger() % 13);
                    recipientActor->reactionFlags = selectedReaction;
                    if (selectedReaction & 0x20) {
                        recipientActor->reactionTarget = -1;
                        recipientActor->reactionDuration = zeroReactionValue;
                    } else {
                        recipientActor->reactionDuration = 105.0f;
                    }
                    reactionFlags = recipientActor->reactionFlags;
                    switch (reactionFlags) {            /* switch 3; irregular */
                    case 1:                       /* switch 3 */
                        SoundElement_PlayDialogGroup(350);
                        playerIndex = 0;
                        if (playerIndex < g_gamePlayerAndMenuState.count) {
                            menuGlobals = &g_gamePlayerAndMenuState;
                            loopEntries = &menuGlobals->entries;
                            loopMenuData = &menuGlobals->game.view.modes;
                            loopBonus = 195.0f;
                            do {
                                linkedPlayer = &((ObjRecV3 *)(*(void **)loopEntries))[playerIndex];
                                if ((linkedPlayer != 0) && ((const void *)linkedPlayer != (const void *)recipientActor) && (((loopMenuData->teamMode) == 0) || (((struct SpecialPickupLinkedPlayerOptions *)(linkedPlayer->options))->team != ((struct SpecialPickupLinkedPlayerOptions *)(recipientActor->options))->team))) {
                                    linkedPlayer->reactionFlags = (s32) (linkedPlayer->reactionFlags | 0x2000);
                                    linkedPlayer->bonusDuration = (f32) (linkedPlayer->bonusDuration + loopBonus);
                                }
                                messageCamera3 = ((void *)(linkedPlayer->messageCamera));
                                if (messageCamera3 != 0) {
                                    Camera_PostScreenMessage(PICKUP_CONTEXT, messageCamera3, PICKUP_TEXT(g_pickupReactionOneText));
                                }
                            } while (++playerIndex < g_gamePlayerAndMenuState.count);
                        }
                        break;
                    case 2:                       /* switch 3 */
                        recipientActor->reactionDuration = 300.0f;
                        SoundElement_PlayDialogGroup(356);
                        messageCamera4 = ((void *)(recipientActor->messageCamera));
                        if (messageCamera4 != 0) {
                            Camera_PostScreenMessage(PICKUP_CONTEXT, messageCamera4, PICKUP_TEXT(g_pickupReactionTwoText));
                        }
                        flashAlpha = 255.0f;
                        flashDuration = recipientActor->reactionDuration;
                        recipientActor->tintRed = 0xFF;
                        goto block_115;
                    case 4:                       /* switch 3 */
                        recipientActor->reactionDuration = 225.0f;
                        SoundElement_PlayDialogGroup(351);
                        messageCamera11 = ((void *)(recipientActor->messageCamera));
                        if (messageCamera11 != 0) {
                            Camera_PostScreenMessage(PICKUP_CONTEXT, messageCamera11, PICKUP_TEXT(g_pickupReactionFourText));
                        }
                        break;
                    case 8:                       /* switch 3 */
                        recipientActor->reactionDuration = 150.0f;
                        SoundElement_PlayDialogGroup(357);
                        messageCamera5 = ((void *)(recipientActor->messageCamera));
                        if (messageCamera5 != 0) {
                            Camera_PostScreenMessage(PICKUP_CONTEXT, messageCamera5, PICKUP_TEXT(g_pickupReactionEightText));
                        }
                        flashAlpha = 255.0f;
                        flashDuration = recipientActor->reactionDuration;
                        recipientActor->tintRed = 0xFF;
block_114:
                        recipientActor->tintGreen = 0xFF;
                        goto block_115;
                    case 16:                      /* switch 3 */
                        recipientActor->reactionDuration = 150.0f;
                        SoundElement_PlayDialogGroup(352);
                        messageCamera6 = ((void *)(recipientActor->messageCamera));
                        if (messageCamera6 != 0) {
                            Camera_PostScreenMessage(PICKUP_CONTEXT, messageCamera6, PICKUP_TEXT(g_pickupReactionSixteenText));
                        }
                        flashAlpha = 255.0f;
                        flashDuration = recipientActor->reactionDuration;
                        recipientActor->tintRed = 0xFF;
                        recipientActor->tintBlue = 0xFF;
                        goto block_115;
                    case 32:                      /* switch 3 */
                        recipientActor->reactionDuration = 180.0f;
                        SoundElement_PlayDialogGroup(358);
                        messageCamera11 = ((void *)(recipientActor->messageCamera));
                        if (messageCamera11 != 0) {
                            Camera_PostScreenMessage(PICKUP_CONTEXT, messageCamera11, PICKUP_TEXT(g_pickupReactionThirtyTwoText));
                        }
                        break;
                    case 64:                      /* switch 3 */
                        recipientActor->reactionDuration = 225.0f;
                        SoundElement_PlayDialogGroup(353);
                        messageCamera11 = ((void *)(recipientActor->messageCamera));
                        if (messageCamera11 != 0) {
                            Camera_PostScreenMessage(PICKUP_CONTEXT, messageCamera11, PICKUP_TEXT(g_pickupReactionSixtyFourText));
                        }
                        break;
                    case 128:                      /* switch 3 */
                        recipientActor->reactionDuration = 225.0f;
                        SoundElement_PlayDialogGroup(361);
                        messageCamera11 = ((void *)(recipientActor->messageCamera));
                        if (messageCamera11 != 0) {
                            Camera_PostScreenMessage(PICKUP_CONTEXT, messageCamera11, PICKUP_TEXT(g_pickupReactionOneTwentyEightText));
                        }
                        break;
                    case 0x100:                     /* switch 3 */
                        recipientActor->reactionDuration = 450.0f;
                        SoundElement_PlayDialogGroup(354);
                        messageCamera11 = ((void *)(recipientActor->messageCamera));
                        if (messageCamera11 != 0) {
                            Camera_PostScreenMessage(PICKUP_CONTEXT, messageCamera11, PICKUP_TEXT(g_pickupReactionTwoFiftySixText));
                        }
                        break;
                    case 0x200:                     /* switch 3 */
                        recipientActor->reactionDuration = 270.0f;
                        SoundElement_PlayDialogGroup(362);
                        messageCamera7 = ((void *)(recipientActor->messageCamera));
                        if (messageCamera7 != 0) {
                            Camera_PostScreenMessage(PICKUP_CONTEXT, messageCamera7, PICKUP_TEXT(g_pickupReactionFiveTwelveText));
                        }
                        flashAlpha = 255.0f;
                        flashDuration = recipientActor->reactionDuration;
                        recipientActor->tintAlpha = flashAlpha;
                        goto block_116;
                    case 0x400:                     /* switch 3 */
                        recipientActor->reactionDuration = 180.0f;
                        SoundElement_PlayDialogGroup(355);
                        messageCamera8 = ((void *)(recipientActor->messageCamera));
                        if (messageCamera8 != 0) {
                            Camera_PostScreenMessage(PICKUP_CONTEXT, messageCamera8, PICKUP_TEXT(g_pickupReactionOneThousandTwentyFourText));
                        }
                        flashAlpha = 255.0f;
                        flashDuration = recipientActor->reactionDuration;
                        recipientActor->tintRed = 0xFF;
                        recipientActor->tintGreen = 0xFF;
                        recipientActor->tintBlue = 0xFF;
                        goto block_115;
                    case 0x800:                     /* switch 3 */
                        recipientActor->reactionDuration = 300.0f;
                        SoundElement_PlayDialogGroup(360);
                        messageCamera9 = ((void *)(recipientActor->messageCamera));
                        if (messageCamera9 != 0) {
                            Camera_PostScreenMessage(PICKUP_CONTEXT, messageCamera9, PICKUP_TEXT(g_pickupReactionTwoThousandFortyEightText));
                        }
                        flashAlpha = 255.0f;
                        flashDuration = recipientActor->reactionDuration;
                        recipientActor->tintBlue = 0xFF;
                        goto block_115;
                    case 0x1000:                    /* switch 3 */
                        recipientActor->reactionDuration = 300.0f;
                        SoundElement_PlayDialogGroup(351);
                        messageCamera10 = ((void *)(recipientActor->messageCamera));
                        if (messageCamera10 != 0) {
                            Camera_PostScreenMessage(PICKUP_CONTEXT, messageCamera10, PICKUP_TEXT(g_pickupReactionFourThousandNinetySixText));
                        }
                        flashAlpha = 255.0f;
                        flashDuration = recipientActor->reactionDuration;
                        recipientActor->tintGreen = 0xFF;
                        goto block_115;
                    default:                        /* switch 3 */
                        goto block_default;
                    }
                    goto block_after_alpha;
block_115:
                    recipientActor->tintAlpha = flashAlpha;
block_116:
                    recipientActor->rightAxisValue = (f32) (flashAlpha / flashDuration);
                    goto block_after_alpha;
block_default:
                    messageCamera11 = ((void *)(recipientActor->messageCamera));
                    if (messageCamera11 != 0) {
                        Camera_PostScreenMessage(PICKUP_CONTEXT, messageCamera11, PICKUP_TEXT(g_pickupReactionDefaultText));
                    }
block_after_alpha:
                    recipientActor->reactionFlags = (s32) (recipientActor->reactionFlags | preservedReactionFlags);
                }
                goto command_done;
case_1398:
                unusedAmmoProfileOffset = recipientActor->playerIndex * 400;
                handled = 1;
                g_playerAmmoBonusProfileCounters[recipientActor->playerIndex].value += 10;
                recipientActor->ammoBonusCount = (u16) (recipientActor->ammoBonusCount + 10);
                Track_RequestTrackByKey(501);
                goto command_done;
case_13A0:
            unusedFirstBonusProfileOffset = recipientActor->playerIndex * 400;
            handled = 1;
            g_playerFirstBonusProfileCounters[recipientActor->playerIndex].value += 50;
            recipientActor->firstBonusCount = (u16) (recipientActor->firstBonusCount + 50);
            Track_RequestTrackByKey(503);
            goto command_done;
case_139F:
            handled = 1;
            unusedSecondBonusProfileOffset = recipientActor->playerIndex * 400;
            g_playerSecondBonusProfileCounters[recipientActor->playerIndex].value += 50;
            recipientActor->secondBonusCount = (u16) (recipientActor->secondBonusCount + 50);
            Track_RequestTrackByKey(502);
            goto command_done;
case_13C1:
            handled = 1;
            unusedHealthProfileOffset = recipientActor->playerIndex * 400;
            g_characterHealthBonuses[recipientActor->playerIndex].value += 1280;
            recipientActor->health = (s32) (recipientActor->health + 1280);
            Track_RequestTrackByKey(504);
            goto command_done;
case_1389:
                Player_IncrementLevelProgress(&g_localPlayerProfiles[recipientActor->playerIndex], (s32) ((struct SpecialPickupActorDefinitionView *)(recipientActor->definition))->levelProgressId);
block_126:
                handled = 1;
                Player_IncrementLevelProgress(&g_localPlayerProfiles[recipientActor->playerIndex], (s32) ((struct SpecialPickupActorDefinitionView *)(recipientActor->definition))->levelProgressId);
                Track_RequestTrackByKey(500);
                goto command_done;
case_13BD:
            unusedCounterProfileOffset = recipientActor->playerIndex * 400;
            handled = 1;
            g_playerPickupProfileCounters[recipientActor->playerIndex].value += 1;
            goto command_done;
mark_handled:
            handled = 1;
            goto command_done;
        }
command_done:
        ;
    }
    if (handled != 0) {
        feedbackText = ((u8 **)(pickupActor->text));
        soundId = pickupActor->sound;
        feedbackDialogId = pickupActor->event;
        if (((void *)(recipientActor->messageCamera)) != 0) {
            Gsky_StartFade(((void *)(recipientActor->messageCamera)), 128, 50, 50, 75, 0, 0, 2);
            if (feedbackText != 0) {
                Camera_PostScreenMessage(&g_frontendScreenStatus, ((void *)(recipientActor->messageCamera)), ((u8 *)(((void **)feedbackText)[MENU_LANGUAGE])));
            }
        }
        if (soundId != 0) {
            SoundElement_PlaySoundAtPosition(soundId, recipientActor->position, 0, -1);
        }
        if (feedbackDialogId != 0) {
            SoundElement_PlayDialogGroup((s32) feedbackDialogId);
        }
    }
    return handled;
}

/* A g_pickupPowerupDefinitions powerup row (0x18 bytes, three rows): the item entry head shared with the other item tables,
   the action slot the powerup fills, the ammunition it grants and its pickup handler. */
#line 622
typedef struct PowerupEntry {
    void *text; /* 0x0: pickup message, one per language */
    s16 id; /* 0x4: item id looked up by Pickup_DispatchHandler */
    s16 sound; /* 0x6 */
    s16 event; /* 0x8 */
    s16 reservedA; /* 0xA */
    s16 slot; /* 0xC: row in Player.actions */
    s16 ammoSlot; /* 0xE: Player.ammo index for Player_AddAmmo_PickupApplyspecialpickup */
    s16 ammoCount; /* 0x10 */
    s16 reserved12; /* 0x12 */
    void *handle; /* 0x14 */
} PowerupEntry;
/* Team ids that may always pick up items (Pickup_CanCollect reads the same pair). */
extern s32 g_playerSpecialModelIds[2];
extern int Player_AddAmmo(void *, int, int);
/* Pickup feedback: flash the player's view, post the entry's message in the current language,
   play its sound at the player and raise its event. */
static inline void announcePowerup(struct Player *player, PowerupEntry *entry)
{
    void **text = ((void **)(entry->text));
    s32 sound = entry->sound;
    s32 event = entry->event;
    if (((uintptr_t)(player->camera))) {
#line 644
        Gsky_StartFade(((void *)(player->camera)), 128, 50, 50, 75, 0, 0, 2);
#line 645
        if (text) Camera_PostScreenMessage(&g_frontendScreenStatus, ((struct ScreenMessagePool *)(player->camera)), ((u8 *)(text[MENU_LANGUAGE])));
#line 646
    }
    if (sound) SoundElement_PlaySoundAtPosition(sound, player->pos, 0, -1);
    if (event) SoundElement_PlayDialogGroup(event);
}
/* Powerup pickup handler (g_pickupPowerupDefinitions rows). A powerup the player already holds, or any pickup in a tag match by a
   player not on one of the g_playerSpecialModelIds teams, only gives the pickup feedback. Otherwise the powerup takes weapon key
   3 or 7, whichever no action slot uses yet (none free: refused, returns 0); outside tag matches it becomes the
   pending weapon. Then the feedback plays and the entry's ammunition is added. Returns 1 when taken. */
s32 Pickup_HandlePowerWeaponPickup(struct Player *player, PowerupEntry *entry)
{
    s32 key3Free = 1, key7Free = 1, i;
    s32 skipAmmo = 0;
    if (player->actions[entry->slot][1] != -1 &&
        (!((AiProfile *)(player->profile))->bonus || !g_frontendScreenStatus.modes.tag || player->objectId == g_playerSpecialModelIds[0] ||
#line 660
         player->objectId == g_playerSpecialModelIds[1])) {
        announcePowerup(player, entry);
    } else {
        for (i = 0; i < 22; i++) {
            if (player->actions[i][1] == 3) key3Free = 0;
            else if (player->actions[i][1] == 7) key7Free = 0;
        }
        player->actions[entry->slot][0] = 1;
        if (key3Free || key7Free) {
            if (!((AiProfile *)(player->profile))->bonus || !g_frontendScreenStatus.modes.tag) {
#line 670
                player->pendingWeapon = key3Free ? 3 : 7;
                player->actions[entry->slot][1] = key3Free ? 3 : 7;
            }
        } else {
            return 0;
        }
        announcePowerup(player, entry);
        if (!skipAmmo) Player_AddAmmo(player, entry->ammoSlot, entry->ammoCount);
    }
    return 1;
}

#if defined(VERSION_EU_X)
/* Pickup effect handler: applies the pickup's effect id (0x708..0x70F) to the player (two float settings, an accumulated float
   or a sound/effect spawn through ItemMenu_SetEntry) then shows the pickup text in the current language, plays its sound and
   raises its event. Returns one. */
extern f32 g_specialPickupShieldDurationEu, k_pickupEuropeanSecondEffectValue;
extern char g_pickupEuropeanEffectUpdateRomEntry[], g_pickupEuropeanEffectDrawRomEntry[];
extern void ItemMenu_SetEntry(char *menu, s32 entryValue, s32 entryKey,
                              s32 imageResource, s32 imageFrame, f32 restoreValue,
                              s32 restoreExtra, s32 selectCallbackAddress, s32 updateCallbackAddress);
s32 Pickup_ApplyEuropeanExtendedPowerup(struct Player *player, PowerupEntry *pickup, LevelActor *obj) {
    u8 **text;
    s32 sound;
    s32 event;
    f32 *data = (f32 *)(&obj->definition->flags);

    switch ((s16)(pickup->id - 1800)) {
    case 0: ((Shared_ActorView *)player)->shieldTime = g_specialPickupShieldDurationEu; break;
    case 1: ((Shared_ActorView *)player)->secondEffectTime = k_pickupEuropeanSecondEffectValue; break;
    case 2:
    case 3: ((Shared_ActorView *)player)->rangeTimer += data[3]; break;
    case 7: ItemMenu_SetEntry((char *)&((SharedPlayer *)player)->views5E8.viewD40_165.toggleMenu, 1, 0, 2045, 0, 0, 0, g_pickupEuropeanEffectUpdateRomEntry, g_pickupEuropeanEffectDrawRomEntry); break;
    case 4:
    case 5:
    case 6:
        break;
    }
    text = pickup->text;
    sound = pickup->sound;
    event = pickup->event;
    if (((Shared_ActorView *)player)->message != 0) {
        Gsky_StartFade(((Shared_ActorView *)player)->message, 128, 50, 50, 75, 0, 0, 2);
        if (text) Camera_PostScreenMessage(&g_frontendScreenStatus, ((Shared_ActorView *)player)->message, ((char **)text)[g_languageIndex]);
    }
    if (sound) SoundElement_PlaySoundAtPosition(sound, player->pos, 0, -1);
    if (event) SoundElement_PlayDialogGroup(event);
    return 1;
}
#endif

#if defined(VERSION_EU)
/* Pickup effect handler: applies the pickup's effect id (0x708..0x70F) to the player (two float settings, an accumulated float
   or a sound/effect spawn through ItemMenu_SetEntry) then shows the pickup text in the current language, plays its sound and
   raises its event. Returns one. */
extern f32 g_specialPickupShieldDurationEu, k_pickupEuropeanSecondEffectValue;
extern char g_pickupEuropeanEffectUpdateRomEntry[], g_pickupEuropeanEffectDrawRomEntry[];
extern void ItemMenu_SetEntry(char *menu, s32 entryValue, s32 entryKey,
                              s32 imageResource, s32 imageFrame, f32 restoreValue,
                              s32 restoreExtra, s32 selectCallbackAddress, s32 updateCallbackAddress);
s32 Pickup_ApplyEuropeanPowerup(struct Player *player, PowerupEntry *pickup, LevelActor *obj) {
    u8 **text;
    s32 sound;
    s32 event;
    f32 *data = (f32 *)(&((struct SpecialPickupActorDefinitionView *)(obj->definition))->flags);

    switch ((s16)(pickup->id - 1800)) {
    case 0: ((Shared_ActorView *)player)->shieldTime = g_specialPickupShieldDurationEu; break;
    case 1: ((Shared_ActorView *)player)->secondEffectTime = k_pickupEuropeanSecondEffectValue; break;
    case 2:
    case 3: ((Shared_ActorView *)player)->rangeTimer += data[3]; break;
    case 7: ItemMenu_SetEntry((char *)&((SharedPlayer *)player)->views5E8.viewD40_165.toggleMenu, 1, 0, 2045, 0, 0, 0, g_pickupEuropeanEffectUpdateRomEntry, g_pickupEuropeanEffectDrawRomEntry); break;
    case 4:
    case 5:
    case 6:
        break;
    }
    text = pickup->text;
    sound = pickup->sound;
    event = pickup->event;
    if (((Shared_ActorView *)player)->message != 0) {
        Gsky_StartFade(((Shared_ActorView *)player)->message, 128, 50, 50, 75, 0, 0, 2);
        if (text) Camera_PostScreenMessage(&g_frontendScreenStatus, ((Shared_ActorView *)player)->message, ((char **)text)[g_languageIndex]);
    }
    if (sound) SoundElement_PlaySoundAtPosition(sound, player->pos, 0, -1);
    if (event) SoundElement_PlayDialogGroup(event);
    return 1;
}
#endif

/* PICKUP_APPLYSPECIALPICKUP_DATA.CPP */

#if defined(__has_include)
#endif
/* end of guest layout checks */
