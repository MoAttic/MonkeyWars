#include "PORT/STORAGE_VIEW.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/MODEL_RENDER.H"
#include "COMMON/GFX.H"
#include "COMMON/OBJRECV5.H"
#include "COMMON/GAMEPLAY_REACTION_RULES.H"
#include "abi.h"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MESSAGESEMAPHORE.H"
#include "gbi.h"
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
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 44
extern Gfx *g_displayListCursor;
#endif
extern struct CGameStatus_t g_matchRoundCounters;
#define g_matchRoundCounters STORAGE_VIEW(g_matchRoundCounters, Shared_MatchRules [])
extern s32 g_lightingBufferIndex;
extern void Geometry_SetCombineMode(u32);
extern void Gobjinst_DrawActorPartsWithViewEffects(LevelActor *, PlayerControllerView *, s32, Draw *);

void Player_DrawTintedPlayer(LevelActor *actor, s32 animationContext, Draw *draw) {
    PlayerControllerView *player;
    Gfx *gfx;

    if (actor != 0) {
#if __SIZEOF_POINTER__ > 4
        player = GUEST_GET(actor->controller, PlayerControllerView *);
#else
#line 55
        player = actor->controller;
#endif
#line 56
        if (player != 0) {
#if __SIZEOF_POINTER__ > 4
            gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0xC4404B50, 0);
#else
#line 57
            gDPSetRenderMode(g_displayListCursor++, 0xC4404B50, 0);
#endif
            Geometry_SetCombineMode(2);
#if __SIZEOF_POINTER__ > 4
            if (g_matchRoundCounters->countRule != 0 && GUEST_GET(player->controls, FragTagProfileFlagView *)->fragTagEnabled != 0) {
#else
#line 59
            if (g_matchRoundCounters->countRule != 0 && player->controls->fragTagEnabled != 0) {
#endif
#line 60
                actor->team = MatchRules_GetFragTagPalette(g_matchRoundCounters);
            } else {
#if __SIZEOF_POINTER__ > 4
                actor->team = (u8)GUEST_GET(actor->definition, struct ActorDefinitionHeader *)->first;
#else
#line 62
                actor->team = (u8)actor->definition->first;
#endif
#line 63
            }
            if (player->tintMode == 0) {
                CQuatern *colour;

                g_menuModelFillEnabled = 1;
                colour = (CQuatern *)g_menuModelFillColor;
                colour->x = ((255.0f - player->tintTime * 17.0f) < 0.0f ? 0.0f : (255.0f - player->tintTime * 17.0f));
                colour->y = ((255.0f - player->tintTime * 17.0f) < 0.0f ? 0.0f : (255.0f - player->tintTime * 17.0f));
                colour->z = 0.0f;
                colour->w = ((255.0f - player->tintTime * 8.533334f) < 0.0f ? 0.0f : (255.0f - player->tintTime * 8.533334f));
                Gobjinst_DrawActorPartsWithViewEffects(actor, player, animationContext, draw);
                colour->w = ((255.0f - colour->w * 2.0f) < 0.0f ? 0.0f : (255.0f - colour->w * 2.0f));
#if __SIZEOF_POINTER__ > 4
                Geometry_DrawOwnerFilteredPass(GUEST_GET(draw->model, void **), player, GUEST_GET(actor->animationMatrices, void *), 1,
#else
#line 75
                Geometry_DrawOwnerFilteredPass(draw->model, player, actor->animationMatrices, 1,
#endif
#line 76
                              &actor->lighting[g_lightingBufferIndex], 0, -1);
            } else if (player->tintMode == 1) {
                CQuatern *colour;

                g_menuModelFillEnabled = 1;
                colour = (CQuatern *)g_menuModelFillColor;
                colour->x = ((255.0f - player->tintTime * 17.0f) < 0.0f ? 0.0f : (255.0f - player->tintTime * 17.0f));
                colour->y = ((255.0f - player->tintTime * 17.0f) < 0.0f ? 0.0f : (255.0f - player->tintTime * 17.0f));
                colour->z = 0.0f;
                colour->w = ((128.0f - player->tintTime * 8.533334f) < 0.0f ? 0.0f : (128.0f - player->tintTime * 8.533334f));
#if __SIZEOF_POINTER__ > 4
                Geometry_DrawOwnerFilteredPass(GUEST_GET(draw->model, void **), player, GUEST_GET(actor->animationMatrices, void *), 1,
#else
#line 86
                Geometry_DrawOwnerFilteredPass(draw->model, player, actor->animationMatrices, 1,
#endif
#line 87
                              &actor->lighting[g_lightingBufferIndex], 0, -1);
            } else if (player->tintMode == 3) {
                g_menuModelFillEnabled = 1;
                g_menuModelFillColor[3] = ((player->tintTime * 0.425f) < 0.0f ? 0.0f : (player->tintTime * 0.425f));
                Gobjinst_DrawActorPartsWithViewEffects(actor, player, animationContext, draw);
            }
            g_menuModelFillEnabled = 0;
        }
    }
}

#if __SIZEOF_POINTER__ > 4
extern void Barrel_FillDamagePacket(void *packet, void *damageSource, s32 damage, f32 radius, s32 damageFlags, void *shield);
#else
extern void Barrel_FillDamagePacket(void *packet, s32 damageSource, s32 damage, float radius, s32 damageFlags, s32 shield);
#endif
extern void Playerai_ApplyDamagePacket(void *attacker, void *damageState, void *packet);

extern float g_frameElapsedTime;
#define g_frameElapsedTime STORAGE_VIEW(g_frameElapsedTime, ScalarFloatView)
void Playerai_UpdateDamageTimers(void *actor) {
    Slot damage;
    f32 scaledTotalDamage;
    f32 damageProgressValue;
    f32 damageUnitScale;
    f32 remainingFrames;
    f32 frameDamage;
    f32 zero;
    s32 damageEffectOffset;
    s32 i;
    void *damageSource;
    void *damageEffect;

    zero = 0.0f;
    damageUnitScale = g_playerDamageTimerConstants[1];
    i = 0;
    damageEffectOffset = 4680;
    do {
        damageEffect = (char *)actor + damageEffectOffset;
        remainingFrames = ((CPlayerDamageOverTime *)(damageEffect))->m_FramesRemaining;
        if (remainingFrames > zero) {
            damageProgressValue = g_frameElapsedTime.value;
            frameDamage = *(f32 *)damageEffect * damageProgressValue;
            damageProgressValue = remainingFrames - damageProgressValue;
            frameDamage *= damageUnitScale;
            ((CPlayerDamageOverTime *)(damageEffect))->m_FramesRemaining = damageProgressValue;
            damageProgressValue = ((CPlayerDamageOverTime *)(damageEffect))->m_DamageIssued + (f32)(s32)frameDamage;
            ((CPlayerDamageOverTime *)(damageEffect))->m_DamageIssued = damageProgressValue;
            if (((CPlayerDamageOverTime *)(damageEffect))->m_FramesRemaining <= zero) {
                scaledTotalDamage = ((CPlayerDamageOverTime *)(damageEffect))->m_TotalDamage * damageUnitScale;
                if (damageProgressValue < scaledTotalDamage) {
                    frameDamage += scaledTotalDamage - damageProgressValue;
                }
            }
#if __SIZEOF_POINTER__ > 4
            damageSource = GUEST_GET(((CPlayerDamageOverTime *)(damageEffect))->m_pDamageSource, void *);
#else
#line 136
            damageSource = ((CPlayerDamageOverTime *)(damageEffect))->m_pDamageSource;
#endif
#line 137
            if (damageSource != 0 && *(u8 *)damageSource == 1 &&
                (((DamageSourceFlagsView *)(damageSource))->flags & 0x300000) &&
                (((DamageSourceFlagsView *)(damageSource))->statusFlags & 0x200)) {
                frameDamage *= g_playerDamageTimerFrameScale.value;
            }
            if (((CPlayerDamageOverTime *)(damageEffect))->m_bIsInflator != 0) {
#if __SIZEOF_POINTER__ > 4
                Playerai_AddReactionReserve(actor, 0.0933333337f, GUEST_GET(((CPlayerDamageOverTime *)(damageEffect))->m_pDamageSource, void *));
#else
#line 143
                Playerai_AddReactionReserve(actor, 0.0933333337f, GUEST_WORD(int, ((CPlayerDamageOverTime *)(damageEffect))->m_pDamageSource));
#endif
#line 144
                if ((f32)((PlayerDamageVisualState *)(actor))->health <= frameDamage) {
                    frameDamage = g_playerDamageTimerFrameDefault.value;
                }
            }
#if __SIZEOF_POINTER__ > 4
            Barrel_FillDamagePacket((void *)&damage, GUEST_GET(((CPlayerDamageOverTime *)(damageEffect))->m_pDamageSource, void *),
#else
#line 148
            Barrel_FillDamagePacket((void *)&damage, (s32)((CPlayerDamageOverTime *)(damageEffect))->m_pDamageSource,
#endif
#line 149
                          (s32)frameDamage, 25.599998f, 0x100080, 0);
            Playerai_ApplyDamagePacket(actor, &((PlayerDamageVisualState *)(actor))->damageState, (void *)&damage);
        }
        i++;
        damageEffectOffset += 24;
    } while (i < 5);
}

/* Transfers a randomly selected inventory quantity into an empty recipient slot. */

s32 Graphu64_NextRandom(void); /* extern */

void Player_TransferRandomInventoryItems(Inventory *inventory, Receiver *receiver) {
 s32 amount;
 s32 index;
 s32 value;
 void *scan;
 if (receiver->amount == 0) {
  amount=15;
  index=Graphu64_NextRandom()%3;
  value=inventory->items[index];
  if(value<16) amount=value;
  if(amount==0) {
   Graphu64_NextRandom();
   scan=inventory;
   for(index=0;index<3;index++) {
    s16 item=inventory->items[index];
    if(item>0) { s32 v=item; if(amount<v) v=amount; amount=v; }
   }
   index=2;
  }
  if(amount!=0) {
   inventory->items[index]-=amount;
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

extern void XPlus_CopyString(char *, char *);
extern void XPlus_AppendString(char *, char *);
extern int Weapon_GetIndexedTableValue(int tableIndex);
extern void Playerai_PostMessageHistoryEntry(SharedPlayer *, char *, f32);

static inline s32 max_ammo(SharedPlayer *player, s32 type) {
    s32 max;

    if (type == -1) {
        return 0;
    }
    if (g_gameSettings.controllerMode != 1) {
#if __SIZEOF_POINTER__ > 4
        max = GUEST_GET(player->views18.view18_4.character, struct Character *)->caps[type];
#else
#line 206
        max = player->views18.view18_4.character->caps[type];
#endif
#line 207
    } else {
        max = g_baseAmmoCapacities[type];
        if (player->views1450.view1450_3.unlimited == 0) {
            if (type == 0) {
                max += g_localPlayerProfiles[player->views1C.view5D4_47.profile].bonus0;
            } else if (type == 1) {
                max += g_localPlayerProfiles[player->views1C.view5D4_47.profile].bonus1;
            } else if (type == 2) {
                max += g_localPlayerProfiles[player->views1C.view5D4_47.profile].bonus2;
            }
        }
    }
    return max;
}

void Player_GiveAmmoWithMessage(SharedPlayer *player, s32 type, s32 amount) {
    char number[8];
    char message[32];

    if (amount != 0) {
        player->views5E8.view5F4_12.ammo[type] = ((player->views5E8.view5F4_12.ammo[type] + amount) < (max_ammo(player, type)) ? (player->views5E8.view5F4_12.ammo[type] + amount) : (max_ammo(player, type)));
        XPlus_FormatDecimalInteger(amount, number);
        XPlus_CopyString(message, number);
        XPlus_AppendString(message, s_ammoPickupMessageSeparator);
#if __SIZEOF_POINTER__ > 4
        XPlus_AppendString(message, GUEST_PTR(Weapon_GetIndexedTableValue(type), char *));
#else
#line 231
        XPlus_AppendString(message, GUEST_PTR(Weapon_GetIndexedTableValue(type), void *));
#endif
#line 232
        if (amount >= 2) {
            XPlus_AppendString(message, s_ammoPickupPluralSuffix);
        }
        Playerai_PostMessageHistoryEntry(player, message, 1.0f);
    }
}

/* ROM-grounded data: src/k_PlayerDrawtintedplayerEncodedWordsBlock2_PlayerDrawtintedplayer.c */
const float k_PlayerDrawtintedplayerEncodedWordsBlock2[3] = {
    256.0f, 11.0f, 255744.0f,
};
