#include <stdio.h>
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/MODEL_RENDER.H"
#include "COMMON/OBJRECV5.H"
#include "COMMON/GAMEPLAY_REACTION_RULES.H"
#include "abi.h"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MESSAGESEMAPHORE.H"
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "RESMGR/resmgr_string_memory.H"
#include "AI/PLAYER_DRAWTINTEDPLAYER.H"
#include "COMMON/PLAYERPROFILES.H"

const float k_PlayerDrawtintedplayerEncodedWords[14] = {
    0.06666667f, 0.016666668f, 6e+01f, 1.0f,
    3e+01f, 0.5f, 0.8f, 1e+01f,
    0.5f, 2e+01f, 0.5f, 7.0f,
    6.0f, 12.0f,
};

#if defined(VERSION_EU) || defined(VERSION_EU_X)
const float g_forceMarkerDurationEuropean = 150.0f;
#endif

const float k_PlayerDrawtintedplayerEncodedWordsBlock1[4] = {
    1.0f, 1e-05f, 100000000.0f, 0.5f,
};

/* Draws an actor's player model with its status tint: sets the other-mode lighting command and render
   mode 2, gives the model the low byte of the Frag Tag skin word at 0x70 when Frag Tag applies to the player
   (otherwise the model's own colour at 0xE), and by the player's tint mode at 0x1238
   sets a colour override (flag g_menuModelFillEnabled, colour g_menuModelFillColor) that fades with the tint time at 0x1230:
   mode 0 draws through Gobjinst_DrawActorPartsWithViewEffects in yellow fading from full alpha and then draws the second pass
   through Geometry_DrawOwnerFilteredPass with 255 less twice that alpha, mode 1 draws only the second pass in fading
   yellow starting at alpha 128, and mode 3 draws through Gobjinst_DrawActorPartsWithViewEffects with an alpha rising with the
   time; the override is switched off afterwards. */
extern s32 g_lightingBufferIndex;
extern void Gobjinst_DrawActorPartsWithViewEffects(LevelActor *, SharedPlayer *, void *, Draw *);

void Player_DrawTintedPlayer(LevelActor *actor, void *animationContext, Draw *draw) {
    SharedPlayer *player;

    if (actor != 0) {
        player = ((SharedPlayer *)(actor->behavior.animation));
#line 56
        if (player != 0) {
            if (g_matchRoundCounters.m_bFragTagOn != 0 && ((Shared_PlayerSettingsRecord *)(player->record))->fragTagEnabled != 0) {
#line 60
                actor->team = MatchRules_GetFragTagPalette(&g_matchRoundCounters);
            } else {
                actor->team = (u8)((struct ActorDefinitionHeader *)(actor->definition))->first;
#line 63
            }
            if (player->fxStage == 0) {
                CQuatern *colour;

                g_menuModelFillEnabled = 1;
                colour = (CQuatern *)g_menuModelFillColor;
                colour->x = ((255.0f - player->fxTime * 17.0f) < 0.0f ? 0.0f : (255.0f - player->fxTime * 17.0f));
                colour->y = ((255.0f - player->fxTime * 17.0f) < 0.0f ? 0.0f : (255.0f - player->fxTime * 17.0f));
                colour->z = 0.0f;
                colour->w = ((255.0f - player->fxTime * 8.533334f) < 0.0f ? 0.0f : (255.0f - player->fxTime * 8.533334f));
                Gobjinst_DrawActorPartsWithViewEffects(actor, player, animationContext, draw);
                colour->w = ((255.0f - colour->w * 2.0f) < 0.0f ? 0.0f : (255.0f - colour->w * 2.0f));
                Geometry_DrawOwnerFilteredPass(((void **)(draw->model)), player, ((void *)(actor->animationMatrices)), 1,
#line 76
                              &actor->lighting[g_lightingBufferIndex], 0, -1);
            } else if (player->fxStage == 1) {
                CQuatern *colour;

                g_menuModelFillEnabled = 1;
                colour = (CQuatern *)g_menuModelFillColor;
                colour->x = ((255.0f - player->fxTime * 17.0f) < 0.0f ? 0.0f : (255.0f - player->fxTime * 17.0f));
                colour->y = ((255.0f - player->fxTime * 17.0f) < 0.0f ? 0.0f : (255.0f - player->fxTime * 17.0f));
                colour->z = 0.0f;
                colour->w = ((128.0f - player->fxTime * 8.533334f) < 0.0f ? 0.0f : (128.0f - player->fxTime * 8.533334f));
                Geometry_DrawOwnerFilteredPass(((void **)(draw->model)), player, ((void *)(actor->animationMatrices)), 1,
#line 87
                              &actor->lighting[g_lightingBufferIndex], 0, -1);
            } else if (player->fxStage == 3) {
                g_menuModelFillEnabled = 1;
                g_menuModelFillColor[3] = ((player->fxTime * 0.425f) < 0.0f ? 0.0f : (player->fxTime * 0.425f));
                Gobjinst_DrawActorPartsWithViewEffects(actor, player, animationContext, draw);
            }
            g_menuModelFillEnabled = 0;
        }
    }
}

extern void Barrel_FillDamagePacket(void *packet, void *damageSource, s32 damage, f32 radius, s32 damageFlags, void *shield);
extern void Playerai_ApplyDamagePacket(void *attacker, void *damageState, void *packet);

void Playerai_UpdateDamageTimers(void *actor) {
    Slot damage;
    f32 scaledTotalDamage;
    f32 damageProgressValue;
    f32 damageUnitScale;
    f32 remainingFrames;
    f32 frameDamage;
    f32 zero;
    s32 i;
    void *damageSource;
    PlayerDamageTimer *damageEffect;

    zero = 0.0f;
    damageUnitScale = g_playerDamageTimerConstants[1];
    for (i = 0; i < 5; i++) {
        damageEffect = &((SharedPlayer *)actor)->damageTimers[i];
        remainingFrames = damageEffect->m_FramesRemaining;
        if (remainingFrames > zero) {
            damageProgressValue = g_frameElapsedTime;
            frameDamage = damageEffect->m_DamagePerFrame * damageProgressValue;
            damageProgressValue = remainingFrames - damageProgressValue;
            frameDamage *= damageUnitScale;
            damageEffect->m_FramesRemaining = damageProgressValue;
            damageProgressValue = damageEffect->m_DamageIssued + (f32)(s32)frameDamage;
            damageEffect->m_DamageIssued = damageProgressValue;
            if (damageEffect->m_FramesRemaining <= zero) {
                scaledTotalDamage = damageEffect->m_TotalDamage * damageUnitScale;
                if (damageProgressValue < scaledTotalDamage) {
                    frameDamage += scaledTotalDamage - damageProgressValue;
                }
            }
            damageSource = damageEffect->m_pDamageSource;
            if (damageSource != 0 && *(u8 *)damageSource == 1 &&
                (((SharedPlayer *)(damageSource))->actor.flags & 0x300000) &&
                (((SharedPlayer *)(damageSource))->fxFlags & 0x200)) {
                frameDamage *= g_playerDamageTimerFrameScale.value;
            }
            if (damageEffect->m_bIsInflator != 0) {
                Playerai_AddReactionReserve(actor, 0.0933333337f, damageEffect->m_pDamageSource);
                if ((f32)((SharedPlayer *)(actor))->health <= frameDamage) {
                    frameDamage = g_playerDamageTimerFrameDefault.value;
                }
            }
            Barrel_FillDamagePacket((void *)&damage, damageEffect->m_pDamageSource,
                          (s32)frameDamage, 25.599998f, 0x100080, 0);
            Playerai_ApplyDamagePacket(actor, &((SharedPlayer *)(actor))->actor.behavior, (void *)&damage);
        }
    }
}

/* Transfers a randomly selected inventory quantity into an empty recipient slot. */

s32 Graphu64_NextRandom(void); /* extern */

void Player_TransferRandomInventoryItems(SharedPlayer *player, Receiver *receiver) {
 s32 amount;
 s32 index;
 s32 value;
 void *scan;
 if (receiver->amount == 0) {
  amount=15;
  index=Graphu64_NextRandom()%3;
  value=player->ammo[index];
  if(value<16) amount=value;
  if(amount==0) {
   Graphu64_NextRandom();
   scan=player;
   for(index=0;index<3;index++) {
    s16 item=player->ammo[index];
    if(item>0) { s32 v=item; if(amount<v) v=amount; amount=v; }
   }
   index=2;
  }
  if(amount!=0) {
   player->ammo[index]-=amount;
   receiver->index=index;
   receiver->amount=amount;
  }
 }
}

/* Gives a player an amount of one ammunition type and announces it: the count at 0x5F4 of that type
   rises by the amount up to the type's maximum (none for type -1, the character's table at 0x108 in
   multiplayer, otherwise g_baseAmmoCapacities plus the profile's bonus bytes in g_localPlayerProfiles unless ammunition is
   unlimited at 0x1450), and the message "<amount> <type name>" with a plural suffix for more than one
   is built and shown through Playerai_PostMessageHistoryEntry. */

extern const char *Weapon_GetIndexedTableValue(int tableIndex);
extern void Playerai_PostMessageHistoryEntry(SharedPlayer *, char *, f32);

static inline s32 max_ammo(SharedPlayer *player, s32 type) {
    s32 max;

    if (type == -1) {
        return 0;
    }
    if (g_gameSettings.controllerMode != 1) {
        max = ((struct Character *)(player->actor.definition))->caps[type];
#line 207
    } else {
        max = g_baseAmmoCapacities[type];
        if (player->computerControlled == 0) {
            if (type == 0) {
                max += g_localPlayerProfiles[player->playerIndex].bonus0;
            } else if (type == 1) {
                max += g_localPlayerProfiles[player->playerIndex].bonus1;
            } else if (type == 2) {
                max += g_localPlayerProfiles[player->playerIndex].bonus2;
            }
        }
    }
    return max;
}

void Player_GiveAmmoWithMessage(SharedPlayer *player, s32 type, s32 amount) {
    char number[8];
    char message[32];

    if (amount != 0) {
        player->ammo[type] = ((player->ammo[type] + amount) < (max_ammo(player, type)) ? (player->ammo[type] + amount) : (max_ammo(player, type)));
        snprintf(number, sizeof number, "%d", amount);
        snprintf(message, sizeof message, "%s%s%s%s", number, (const char *)s_ammoPickupMessageSeparator,
                 Weapon_GetIndexedTableValue(type), amount >= 2 ? (const char *)s_ammoPickupPluralSuffix : "");
        Playerai_PostMessageHistoryEntry(player, message, 1.0f);
    }
}

/* ROM-grounded data: src/k_PlayerDrawtintedplayerEncodedWordsBlock2_PlayerDrawtintedplayer.c */
const float k_PlayerDrawtintedplayerEncodedWordsBlock2[3] = {
    256.0f, 11.0f, 255744.0f,
};
