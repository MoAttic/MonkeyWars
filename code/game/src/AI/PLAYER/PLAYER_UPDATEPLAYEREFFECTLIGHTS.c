#include "RSP/RANDOM_DIRECTION_AND_AFFINE_MATH.H"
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

extern u8 g_playerAimHudEnabled; /* MIXED Playerai_DrawAimHud */
void Playerai_DrawAimHud(SharedPlayer *player, void *view) {
    s32 icon;
    s32 show;
    f32 scale;

    player->views5E8.view7BC_102.timer += g_frameElapsedTime;
    if (player->views5E8.view788_94.icons == 0) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(player->views5D8.view5D8_9.profile, struct Shared_Profile *)->remote == 1 && g_gameSettings.counters.m_bFragTagOn != 0) {
#else
#line 23
    if (player->views5D8.view5D8_9.profile->remote == 1 && g_gameSettings.counters.m_bFragTagOn != 0) {
#endif
#line 24
        return;
    }
    if (player->views5E8.view650_17.action == 39) {
        return;
    }
    if (player->views1C.view594_40.mode == 2 && player->views5E8.view62E_14.weapon == 3) {
        return;
    }
    if (Tsmos_IsFrontendActive() != 0) {
        return;
    }
    if (player->views5E8.view798_96.carried == 730) {
        if (player->views1C.view594_40.mode == 1) {
            if (player->views1C.viewE4_7.kind != g_playerSpecialModelIds[0] && player->views1C.viewE4_7.kind != g_playerSpecialModelIds[1]) {
                player->views5E8.view798_96.carried = 751;
                if ((u8) player->views1C.view48C_35.state - 2U < 2) {
                    player->views5E8.view7BC_102.timer = 0.0f;
                } else if (player->views1C.view523_37.busy != 0) {
                    player->views5E8.view7BC_102.timer = 0.0f;
                } else {
                    player->views5E8.view7BC_102.timer = 1.0f;
                }
            }
        } else if (player->views1C.viewE4_7.kind != g_playerSpecialModelIds[0] && player->views1C.viewE4_7.kind != g_playerSpecialModelIds[1]) {
            player->views5E8.view798_96.carried = 753;
            if (player->views5E8.view62E_14.weapon == 9 && player->views1C.view5A0_42.charge > 0.0f) {
                player->views5E8.view7BC_102.timer = 1.0f;
            } else if (player->views1C.view48C_35.state == 11 || player->views1C.view48C_35.state == 3 || player->views1C.view48C_35.state == 2) {
                player->views5E8.view7BC_102.timer = 0.0f;
            } else if (player->views1C.view523_37.busy != 0) {
                player->views5E8.view7BC_102.timer = 0.0f;
            } else {
                player->views5E8.view7BC_102.timer = 1.0f;
            }
        } else {
            player->views5E8.view798_96.carried = 770;
            player->views5E8.view7BC_102.timer = 0.0f;
        }
    }
    Onscrn_SetupSpriteMode(0xFF);

    icon = player->views5E8.view7B8_100.target;
    show = 1;
    if (icon == 730 && g_frontendScreenStatus.settings.local != 0) {
        show = g_playerAimHudEnabled;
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
            Playerai_DrawProjectedAimIcon(view, &player->views5E8.view7C0_104.targetPosition, icon, player->views5E8.view7BC_102.timer, scale, 1.0f);
        }
    }

    icon = player->views5E8.view798_96.carried;
    show = 1;
    if (icon == 730 && g_frontendScreenStatus.settings.local != 0) {
        show = g_playerAimHudEnabled;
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
            Playerai_DrawProjectedAimIcon(view, &player->views5E8.view79C_98.carriedPosition, icon, player->views5E8.view7BC_102.timer, scale, 1.0f);
        }
    }
}

#include "COMMON/AIPROFILE.H"
#if __SIZEOF_POINTER__ > 4
struct PlayerEffectLight {
    u8 pad0[8];
    N64cGuestPtr pattern;
    f32 radius;
    s16 x, y, z;
    s16 active;
};
#else
#line 131
struct PlayerEffectLight {
    u8 pad0[8];
    void *pattern;
    f32 radius;
    s16 x, y, z;
    s16 active;
};
#endif
#if defined(VERSION_US)
#define PLAYER_SECOND_LIGHT_RADIUS g_playerSecondLightRadiusUs
#else
#define PLAYER_SECOND_LIGHT_RADIUS g_playerSecondLightRadius
#endif
extern f32 PLAYER_SECOND_LIGHT_RADIUS;
#if defined(VERSION_DE)
#define PLAYER_EFFECT_LIGHT_PATTERN g_playerEffectLightPatternGerman
#define PLAYER_MODE_LIGHT_PATTERN g_playerModeLightPatternGerman
#elif defined(VERSION_EU)
#define PLAYER_EFFECT_LIGHT_PATTERN g_playerEffectLightPatternEuropean
#define PLAYER_MODE_LIGHT_PATTERN g_playerModeLightPatternEuropean
#elif defined(VERSION_EU_X)
#define PLAYER_EFFECT_LIGHT_PATTERN g_playerEffectLightPatternWords
#define PLAYER_MODE_LIGHT_PATTERN g_playerModeLightPatternEuropeanX
#elif defined(VERSION_US)
#define PLAYER_EFFECT_LIGHT_PATTERN g_playerEffectLightPatternUs
#define PLAYER_MODE_LIGHT_PATTERN g_playerModeLightPatternUs
#elif defined(VERSION_US_REV1)
#define PLAYER_EFFECT_LIGHT_PATTERN g_playerEffectLightPatternUsRev1
#define PLAYER_MODE_LIGHT_PATTERN g_playerModeLightPatternUsRev1
#endif
extern char PLAYER_EFFECT_LIGHT_PATTERN[], g_playerSecondaryLightPattern[], PLAYER_MODE_LIGHT_PATTERN[], g_playerAlternateModeLightPattern[];
#if RAGE_NATIVE_SETTINGS
#include "gfx/n64c_particle_lights.h"
/* The kind of a g_dynamicLightPool light, named by the descriptor it was allocated with: the range light patterns
 * (rangeNodes 0 and 1) and the mode light patterns (rangeNodes 2) below are the player's own, every other descriptor
 * is a level light record an effect shines. */
s32 Player_EffectLightKind(const void *pattern) {
    if (pattern == PLAYER_EFFECT_LIGHT_PATTERN || pattern == g_playerSecondaryLightPattern) {
        return N64C_WORLD_LIGHT_PLAYER_RANGE;
    }
    if (pattern == PLAYER_MODE_LIGHT_PATTERN || pattern == g_playerAlternateModeLightPattern) {
        return N64C_WORLD_LIGHT_PLAYER_MODE;
    }
    return N64C_WORLD_LIGHT_EFFECT;
}
#endif
#line 162
extern void *Gdynlight_AllocateLightNode(void *, void *);
#include "ENGINE/INSTANCE/GOBJINST_GETACTOROFFSETPOSITIONANDMODEL.H"
/* Position one effect light, reading its scale and radius at their use sites. */
static inline void placePlayerLight(struct Player *player, struct PlayerEffectLight *light,
                                    f32 offsetZ, const f32 *heightScale, const f32 *radius) {
    CVector3 offset;
    CVector3 position;
    offset.x = 0.0f;
    offset.y = 0.0f;
    offset.z = offsetZ;
    Gobjinst_TransformVectorByActorAim(&position, player, offset);
    Graphu64_AddVec3(&position, &position, &player->pos);
    light->active = 1;
    light->x = (s16)position.x;
    light->y = (s16)(position.y + Gobjinst_GetActorHeight(player) * *heightScale);
    light->z = (s16)position.z;
    light->radius = *radius;
}
/* Keep the timer lights and the special-mode light in step with player state. */
void Player_UpdatePlayerEffectLights(struct Player *player) {
    struct PlayerEffectLight *light;
    s32 flicker;
    if (g_gameSettings.flags & 0x4000) {
        player->rangeTimer = 0.0f;
#if __SIZEOF_POINTER__ > 4
    } else if (GUEST_GET_WORD(player->rangeNodes[2])!= 0) {
#else
#line 185
    } else if (player->rangeNodes[2] != 0) {
#endif
#line 186
#if __SIZEOF_POINTER__ > 4
        Gdynlight_ReleaseLight(&g_dynamicLightPool, GUEST_PTR(((s32)GUEST_GET_WORD(player->rangeNodes[2])), struct RangeNode *));
#else
#line 186
        Gdynlight_ReleaseLight(&g_dynamicLightPool, GUEST_PTR(player->rangeNodes[2], void *));
#endif
#line 187
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(player->rangeNodes[2], 0);
#else
#line 187
        player->rangeNodes[2] = 0;
#endif
#line 188
    }
    if (player->rangeTimer != 0.0f) {
#if __SIZEOF_POINTER__ > 4
        light = GUEST_GET(player->rangeNodes[0], struct PlayerEffectLight *);
#else
#line 190
        light = (struct PlayerEffectLight *)player->rangeNodes[0];
#endif
#line 191
        if (light == 0) {
            light = Gdynlight_AllocateLightNode(&g_dynamicLightPool, PLAYER_EFFECT_LIGHT_PATTERN);
        }
        if (light != 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(player->rangeNodes[0], (struct RangeNode *)light);
#else
#line 195
            player->rangeNodes[0] = (struct RangeNode *)light;
#endif
#line 196
            placePlayerLight(player, light, g_playerFirstLightForwardOffset, &g_playerFirstLightHeight, &g_playerFirstLightRadius);
        }
#if __SIZEOF_POINTER__ > 4
        light = GUEST_GET(player->rangeNodes[1], struct PlayerEffectLight *);
#else
#line 198
        light = (struct PlayerEffectLight *)player->rangeNodes[1];
#endif
#line 199
        if (light == 0) {
            light = Gdynlight_AllocateLightNode(&g_dynamicLightPool, g_playerSecondaryLightPattern);
        }
        if (light != 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(player->rangeNodes[1], (struct RangeNode *)light);
#else
#line 203
            player->rangeNodes[1] = (struct RangeNode *)light;
#endif
#line 204
            placePlayerLight(player, light, g_playerSecondLightForwardOffset, &g_playerSecondLightHeight, &PLAYER_SECOND_LIGHT_RADIUS);
        }
        if (player->rangeTimer < g_playerRangeLightFirstInterval) {
            flicker = 1;
            if (player->rangeTimer < g_playerRangeLightSecondInterval) {
                flicker ^= (Graphu64_NextRandom() % 100) < 50;
            } else {
                if ((Graphu64_NextRandom() % 100) < 15) {
                    flicker = 0;
                }
            }
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(player->rangeNodes[0])!= 0) {
#else
#line 215
            if (player->rangeNodes[0] != 0) {
#endif
#line 216
#if __SIZEOF_POINTER__ > 4
                (GUEST_GET(player->rangeNodes[0], struct PlayerEffectLight *))->active = flicker;
#else
#line 216
                ((struct PlayerEffectLight *)player->rangeNodes[0])->active = flicker;
#endif
#line 217
            }
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(player->rangeNodes[1])!= 0) {
#else
#line 218
            if (player->rangeNodes[1] != 0) {
#endif
#line 219
#if __SIZEOF_POINTER__ > 4
                (GUEST_GET(player->rangeNodes[1], struct PlayerEffectLight *))->active = flicker;
#else
#line 219
                ((struct PlayerEffectLight *)player->rangeNodes[1])->active = flicker;
#endif
#line 220
            }
        }
    } else {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(player->rangeNodes[0])!= 0) {
#else
#line 223
        if (player->rangeNodes[0] != 0) {
#endif
#line 224
#if __SIZEOF_POINTER__ > 4
            Gdynlight_ReleaseLight(&g_dynamicLightPool, GUEST_PTR(((s32)GUEST_GET_WORD(player->rangeNodes[0])), struct RangeNode *));
#else
#line 224
            Gdynlight_ReleaseLight(&g_dynamicLightPool, GUEST_PTR(player->rangeNodes[0], void *));
#endif
#line 225
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(player->rangeNodes[0], 0);
#else
#line 225
            player->rangeNodes[0] = 0;
#endif
#line 226
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(player->rangeNodes[1])!= 0) {
#else
#line 227
        if (player->rangeNodes[1] != 0) {
#endif
#line 228
#if __SIZEOF_POINTER__ > 4
            Gdynlight_ReleaseLight(&g_dynamicLightPool, GUEST_PTR(((s32)GUEST_GET_WORD(player->rangeNodes[1])), struct RangeNode *));
#else
#line 228
            Gdynlight_ReleaseLight(&g_dynamicLightPool, GUEST_PTR(player->rangeNodes[1], void *));
#endif
#line 229
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(player->rangeNodes[1], 0);
#else
#line 229
            player->rangeNodes[1] = 0;
#endif
#line 230
        }
    }
    if (g_gameSettings.flags & 0x4000) {
#if __SIZEOF_POINTER__ > 4
        light = GUEST_GET(player->rangeNodes[2], struct PlayerEffectLight *);
#else
#line 233
        light = (struct PlayerEffectLight *)player->rangeNodes[2];
#endif
#line 234
        if (light == 0) {
            light = Gdynlight_AllocateLightNode(&g_dynamicLightPool, PLAYER_MODE_LIGHT_PATTERN);
        }
        if (light != 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(player->rangeNodes[2], (struct RangeNode *)light);
#else
#line 238
            player->rangeNodes[2] = (struct RangeNode *)light;
#endif
#line 239
            placePlayerLight(player, light, 0.0f, &g_playerRangeLightHeight, &g_playerRangeLightRadius);
        }
#if __SIZEOF_POINTER__ > 4
        if ((player->actionFlags & 0x20) && GUEST_GET_WORD(player->rangeNodes[2])!= 0) {
#else
#line 241
        if ((player->actionFlags & 0x20) && player->rangeNodes[2] != 0) {
#endif
#line 242
#if __SIZEOF_POINTER__ > 4
            struct PlayerEffectLight *entry = GUEST_GET(player->rangeNodes[2], struct PlayerEffectLight *);
#else
#line 242
            struct PlayerEffectLight *entry = (struct PlayerEffectLight *)player->rangeNodes[2];
#endif
#line 243
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(entry->pattern, void *) == PLAYER_MODE_LIGHT_PATTERN) {
#else
#line 243
            if (entry->pattern == PLAYER_MODE_LIGHT_PATTERN) {
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(entry->pattern, g_playerAlternateModeLightPattern);
#else
#line 244
                entry->pattern = g_playerAlternateModeLightPattern;
#endif
            } else {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(entry->pattern, PLAYER_MODE_LIGHT_PATTERN);
#else
#line 256
                entry->pattern = PLAYER_MODE_LIGHT_PATTERN;
#endif
            }
        }
    }
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_AI_PLAYER_PLAYER_UPDATEPLAYEREFFECTLIGHTS_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_AI_PLAYER_PLAYER_UPDATEPLAYEREFFECTLIGHTS_C.H"
#endif
#endif
/* end of guest layout checks */
