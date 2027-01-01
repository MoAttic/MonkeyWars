#include <stdio.h>
#include "COMMON/FIXED_STEP.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "PORT/MATCH_ROLES.H"
#include "PORT/PLAYER_BODY.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/MODEL_RENDER.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/OBJRECV5.H"
#include "COMMON/GAMEPLAY_REACTION_RULES.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "abi.h"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MESSAGESEMAPHORE.H"
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/MESSAGESEMAPHORE.H"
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
extern void Gobjinst_DrawActorPartsWithViewEffects(LevelActor *, SharedPlayer *, void *, Lookup *);

static f32 tintLevel(f32 level) {
    return level < 0.0f ? 0.0f : level;
}

/* Starts a yellow fill that fades with the tint time, from the given alpha. */
static CQuatern *startYellowFill(const SharedPlayer *player, f32 alpha) {
    CQuatern *colour = (CQuatern *)g_menuModelFillColor;

    g_menuModelFillEnabled = 1;
    colour->x = tintLevel(255.0f - player->fxTime * 17.0f);
    colour->y = tintLevel(255.0f - player->fxTime * 17.0f);
    colour->z = 0.0f;
    colour->w = tintLevel(alpha - player->fxTime * 8.533334f);
    return colour;
}

static void drawOwnerPass(LevelActor *actor, SharedPlayer *player, const Lookup *draw) {
    Geometry_DrawOwnerFilteredPass(((void **)(draw->value)), player, ((void *)(actor->animationMatrices)), 1,
                                   &actor->lighting[g_lightingBufferIndex], 0, -1);
}

void Player_DrawTintedPlayer(LevelActor *actor, void *animationContext, Lookup *draw) {
    if (actor == 0 || actor->behavior.animation == 0) {
        return;
    }
    SharedPlayer *player = ((SharedPlayer *)(actor->behavior.animation));
    actor->team = Player_BodyPart(player);
    if (player->fxStage == 0) {
        CQuatern *colour = startYellowFill(player, 255.0f);
        Gobjinst_DrawActorPartsWithViewEffects(actor, player, animationContext, draw);
        colour->w = tintLevel(255.0f - colour->w * 2.0f);
        drawOwnerPass(actor, player, draw);
    } else if (player->fxStage == 1) {
        startYellowFill(player, 128.0f);
        drawOwnerPass(actor, player, draw);
    } else if (player->fxStage == 3) {
        g_menuModelFillEnabled = 1;
        g_menuModelFillColor[3] = tintLevel(player->fxTime * 0.425f);
        Gobjinst_DrawActorPartsWithViewEffects(actor, player, animationContext, draw);
    }
    g_menuModelFillEnabled = 0;
}

/* Whether the source of damage is a player whose hits are boosted. */
static bool isBoostedSource(const void *source) {
    if (source == 0 || *(const u8 *)source != 1) {
        return false;
    }
    const SharedPlayer *player = source;
    return ((u32)player->actor.flags & 0x300000u) && ((u32)player->fxFlags & 0x200u);
}

void Playerai_UpdateDamageTimers(void *actor, f32 frameStep) {
    CDamageInfo damage;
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
            damageProgressValue = frameStep;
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
            if (isBoostedSource(damageSource)) {
                frameDamage *= g_playerDamageTimerFrameScale.value;
            }
            if (damageEffect->m_bIsInflator != 0) {
                /* The share of one authored frame, which slow motion never held back. */
                Playerai_AddReactionReserve(actor, 0.0933333337f * Game_StepScale(g_frameElapsedTime),
                                            damageEffect->m_pDamageSource);
                if ((f32)((SharedPlayer *)(actor))->health <= frameDamage) {
                    frameDamage = g_playerDamageTimerFrameDefault.value;
                }
            }
            Barrel_FillDamagePacket(&damage, damageEffect->m_pDamageSource,
                          (s32)frameDamage, 25.599998f, 0x100080, 0);
            Playerai_ApplyDamagePacket(actor, &((SharedPlayer *)(actor))->actor.behavior, &damage);
        }
    }
}

/* Gives a player an amount of one ammunition type, up to Player_GetAmmoCapacity, and announces it: the message
   "<amount> <type name>" with a plural suffix for more than one is shown through Playerai_PostMessageHistoryEntry. */

extern const char *Weapon_GetIndexedTableValue(int tableIndex);
extern void Playerai_PostMessageHistoryEntry(SharedPlayer *, char *, f32);

void Player_GiveAmmoWithMessage(SharedPlayer *player, s32 type, s32 amount) {
    char message[32];

    /* A type outside the ammunition slots gives nothing. */
    if (amount != 0 && type >= 0 && type < (s32)(sizeof player->ammo / sizeof player->ammo[0])) {
        const s32 total = player->ammo[type] + amount;
        const s32 capacity = Player_GetAmmoCapacity(player, type);

        player->ammo[type] = (s16)(total < capacity ? total : capacity);
        const char *suffix = amount >= 2 ? (const char *)s_ammoPickupPluralSuffix : "";
        if (snprintf(message, sizeof message, "%d%s%s%s", amount, (const char *)s_ammoPickupMessageSeparator,
                     Weapon_GetIndexedTableValue(type), suffix) >= 0) {
            Playerai_PostMessageHistoryEntry(player, message, 1.0f);
        }
    }
}

/* ROM-grounded data: src/k_PlayerDrawtintedplayerEncodedWordsBlock2_PlayerDrawtintedplayer.c */
const float k_PlayerDrawtintedplayerEncodedWordsBlock2[3] = {
    256.0f, 11.0f, 255744.0f,
};
