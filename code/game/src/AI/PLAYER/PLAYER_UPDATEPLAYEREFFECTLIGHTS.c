#include "PORT/MENU_SEAM.H"
#include "PORT/MATCH_ROLES.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/WORLD.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "ENGINE/GRAPHU64_MATH.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/OBJRECAT4V6.H"
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SCENE_FRAME_AND_EFFECT_UPDATES.H"
#include "COMMON/GAMEPLAY_MOVEMENT.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "ONSCRN/PACK_PICTURE.H"
#include "WEAPONS/WEAPON_RACK.H"
#include "AI/PLAYER/PLAYER_UPDATEPLAYEREFFECTLIGHTS.H"

/* Puts the crosshair of a pack weapon in place of the one of the game. */
static void own_crosshair(const SharedPlayer *player, s32 *icon, f32 *scale) {
    const WeaponOperations *const operations = Weapon_Operations(player, player->selectedWeapon);
    if (operations != NULL && operations->crosshair >= 0) {
        *icon = operations->crosshair;
        *scale = 0.5f * (f32)PACK_PICTURE_SIDE;
    }
}

void Playerai_DrawAimHud(SharedPlayer *player, void *view) {
    s32 icon;
    s32 show;
    f32 scale;

    player->targetTimer += g_frameElapsedTime;
    if (player->icons == 0) {
        return;
    }
    if (G_IsMonkey(player->record)) {
#line 24
        return;
    }
    if (player->actionState == 39) {
        return;
    }
    if (player->weapon.behavior.fireMode == 2 && player->selectedWeapon == 3) {
        return;
    }
    if (G_FrontendActive()) {
        return;
    }
    if (player->carried == 730) {
        if (player->weapon.behavior.fireMode == 1) {
            if (player->actor.type != g_playerSpecialModelIds[0] && player->actor.type != g_playerSpecialModelIds[1]) {
                player->carried = 751;
                if ((u8) player->weapon.behavior.state - 2U < 2 || player->weapon.behavior.busy != 0) {
                    player->targetTimer = 0.0f;
                } else {
                    player->targetTimer = 1.0f;
                }
            }
        } else if (player->actor.type != g_playerSpecialModelIds[0] && player->actor.type != g_playerSpecialModelIds[1]) {
            player->carried = 753;
            if (!(player->selectedWeapon == 9 && player->weapon.behavior.chargeLevel > 0.0f)
                && (player->weapon.behavior.state == 11 || player->weapon.behavior.state == 3 || player->weapon.behavior.state == 2
                    || player->weapon.behavior.busy != 0)) {
                player->targetTimer = 0.0f;
            } else {
                player->targetTimer = 1.0f;
            }
        } else {
            player->carried = 770;
            player->targetTimer = 0.0f;
        }
    }

    icon = player->target;
    show = 1;
    if (icon == 730 && g_gameSettings.local != 0) {
        show = g_gameSettings.bonusIcon;
    }
    if (icon != -1) {
        switch (icon) {
        case 730:
        case 751:
        case 752:
            scale = 8.0f;
            break;
        case 700:
        case 740:
        case 753:
        case 754:
        case 770:
        case 800:
        case 810:
        case 811:
        case 860:
        case 861:
            scale = 32.0f;
            break;
        default:
            scale = 16.0f;
            break;
        }
        if (show) {
            Playerai_DrawProjectedAimIcon(view, &player->targetPosition, icon, player->targetTimer, scale, 1.0f);
        }
    }

    icon = player->carried;
    show = 1;
    if (icon == 730 && g_gameSettings.local != 0) {
        show = g_gameSettings.bonusIcon;
    }
    if (icon != -1) {
        switch (icon) {
        case 730:
        case 751:
        case 752:
            scale = 8.0f;
            break;
        case 700:
        case 740:
        case 753:
        case 754:
        case 770:
        case 800:
            scale = 32.0f;
            break;
        case 755:
        case 756:
        default:
            scale = 16.0f;
            break;
        }
        if (show) {
            own_crosshair(player, &icon, &scale);
            Playerai_DrawProjectedAimIcon(view, &player->carriedPosition, icon, player->targetTimer, scale, 1.0f);
        }
    }
}

#include "COMMON/AIPROFILE.H"
extern f32 g_playerSecondLightRadius;
extern char g_playerEffectLightPatternUsRev1[], g_playerSecondaryLightPattern[], g_playerModeLightPatternUsRev1[], g_playerAlternateModeLightPattern[];
#include "renderer/r_particle_lights.h"
/* The kind of a g_dynamicLightPool light, named by the descriptor it was allocated with: the range light patterns
 * (effectLights 0 and 1) and the mode light patterns (effectLights 2) below are the player's own, every other descriptor
 * is a level light record an effect shines. */
s32 Player_EffectLightKind(const void *pattern) {
    if (pattern == g_playerEffectLightPatternUsRev1 || pattern == g_playerSecondaryLightPattern) {
        return R_WORLD_LIGHT_PLAYER_RANGE;
    }
    if (pattern == g_playerModeLightPatternUsRev1 || pattern == g_playerAlternateModeLightPattern) {
        return R_WORLD_LIGHT_PLAYER_MODE;
    }
    return R_WORLD_LIGHT_EFFECT;
}
#line 162
extern void *Gdynlight_AllocateLightNode(void *, void *);
#include "ENGINE/INSTANCE/GOBJINST_GETACTOROFFSETPOSITIONANDMODEL.H"
/* Position one effect light, reading its scale and radius at their use sites. */
static inline void placePlayerLight(SharedPlayer *player, struct CDLight_t *light,
                                    f32 offsetZ, const f32 *heightScale, const f32 *radius) {
    CVector3 offset;
    CVector3 position;
    offset.x = 0.0f;
    offset.y = 0.0f;
    offset.z = offsetZ;
    Gobjinst_TransformVectorByActorAim(&position, player, offset);
    Graphu64_AddVec3(&position, &position, &player->actor.position0);
    light->m_bEnabled = 1;
    /* Through s32: a position past the halfword range wraps instead of being undefined. */
    light->x = (s16)(s32)position.x;
    light->y = (s16)(s32)(position.y + Gobjinst_GetActorHeight(player) * *heightScale);
    light->z = (s16)(s32)position.z;
    light->m_ColorFade = *radius;
}
/* Keep the timer lights and the special-mode light in step with player state. */
void Player_UpdatePlayerEffectLights(SharedPlayer *player) {
    struct CDLight_t *light;
    s32 flicker;
    if ((u32)g_gameSettings.flags & 0x4000u) {
        player->powerupCountdown = 0.0f;
    } else if (player->effectLights[2] != 0) {
#line 186
        Gdynlight_ReleaseLight((IntrusiveList *)&g_world.resources.dynamicLightPool, player->effectLights[2]);
#line 187
        player->effectLights[2] = 0;
#line 188
    }
    if (player->powerupCountdown != 0.0f) {
        light = player->effectLights[0];
#line 191
        if (light == 0) {
            light = Gdynlight_AllocateLightNode(&g_world.resources.dynamicLightPool, g_playerEffectLightPatternUsRev1);
        }
        if (light != 0) {
            player->effectLights[0] = light;
#line 196
            placePlayerLight(player, light, g_playerFirstLightForwardOffset, &g_playerFirstLightHeight, &g_playerFirstLightRadius);
        }
        light = player->effectLights[1];
#line 199
        if (light == 0) {
            light = Gdynlight_AllocateLightNode(&g_world.resources.dynamicLightPool, g_playerSecondaryLightPattern);
        }
        if (light != 0) {
            player->effectLights[1] = light;
#line 204
            placePlayerLight(player, light, g_playerSecondLightForwardOffset, &g_playerSecondLightHeight, &g_playerSecondLightRadius);
        }
        if (player->powerupCountdown < g_playerRangeLightFirstInterval) {
            flicker = 1;
            if (player->powerupCountdown < g_playerRangeLightSecondInterval) {
                flicker = (Graphu64_NextRandom() % 100) < 50 ? 0 : 1;
            } else {
                if ((Graphu64_NextRandom() % 100) < 15) {
                    flicker = 0;
                }
            }
            if (((uintptr_t)(player->effectLights[0]))!= 0) {
#line 216
                (((struct CDLight_t *)(player->effectLights[0])))->m_bEnabled = (s16)flicker;
#line 217
            }
            if (((uintptr_t)(player->effectLights[1]))!= 0) {
#line 219
                (((struct CDLight_t *)(player->effectLights[1])))->m_bEnabled = (s16)flicker;
#line 220
            }
        }
    } else {
        if (player->effectLights[0] != 0) {
#line 224
            Gdynlight_ReleaseLight((IntrusiveList *)&g_world.resources.dynamicLightPool, player->effectLights[0]);
#line 225
            player->effectLights[0] = 0;
#line 226
        }
        if (player->effectLights[1] != 0) {
#line 228
            Gdynlight_ReleaseLight((IntrusiveList *)&g_world.resources.dynamicLightPool, player->effectLights[1]);
#line 229
            player->effectLights[1] = 0;
#line 230
        }
    }
    if ((u32)g_gameSettings.flags & 0x4000u) {
        light = player->effectLights[2];
#line 234
        if (light == 0) {
            light = Gdynlight_AllocateLightNode(&g_world.resources.dynamicLightPool, g_playerModeLightPatternUsRev1);
        }
        if (light != 0) {
            player->effectLights[2] = light;
#line 239
            placePlayerLight(player, light, 0.0f, &g_playerRangeLightHeight, &g_playerRangeLightRadius);
        }
        if (((u32)player->actionFlags & 0x20u) && ((uintptr_t)(player->effectLights[2]))!= 0) {
#line 242
            struct CDLight_t *entry = ((struct CDLight_t *)(player->effectLights[2]));
#line 243
            if (((void *)(entry->m_pROMLight)) == g_playerModeLightPatternUsRev1) {
                ((entry->m_pROMLight) = (g_playerAlternateModeLightPattern));
            } else {
                ((entry->m_pROMLight) = (g_playerModeLightPatternUsRev1));
            }
        }
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
