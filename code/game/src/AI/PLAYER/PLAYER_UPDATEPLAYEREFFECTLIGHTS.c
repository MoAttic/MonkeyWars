#include "PORT/MENU_SEAM.H"
#include "PORT/MATCH_ROLES.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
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

/* The species whose held weapon the crosshair does not follow. */
static bool keeps_pack_crosshair(const SharedPlayer *player) {
    return player->actor.type == g_playerSpecialModelIds[0] || player->actor.type == g_playerSpecialModelIds[1];
}

/* Whether the weapon is at work, which restarts the frames of the crosshair. A charging weapon nine is not. */
static bool weapon_at_work(const SharedPlayer *player) {
    if (player->selectedWeapon == 9 && player->weapon.behavior.chargeLevel > 0.0f) {
        return false;
    }
    switch (player->weapon.behavior.state) {
    case 2:
    case 3:
    case 11:
        return true;
    default:
        return player->weapon.behavior.busy != 0;
    }
}

/* Turns the plain carried crosshair into the one of the fire mode and sets its frame. */
static void pick_carried_crosshair(SharedPlayer *player) {
    if (player->carried != 730) {
        return;
    }
    if (player->weapon.behavior.fireMode == 1) {
        if (keeps_pack_crosshair(player)) {
            return;
        }
        player->carried = 751;
        const bool firing = (u8)player->weapon.behavior.state - 2U < 2 || player->weapon.behavior.busy != 0;
        player->targetTimer = firing ? 0.0f : 1.0f;
    } else if (!keeps_pack_crosshair(player)) {
        player->carried = 753;
        player->targetTimer = weapon_at_work(player) ? 0.0f : 1.0f;
    } else {
        player->carried = 770;
        player->targetTimer = 0.0f;
    }
}

/* The drawn scale of an icon. The wide reticles of the locked marker never ride on the carried one. */
static f32 icon_scale(s32 icon, bool marker) {
    switch (icon) {
    case 730:
    case 751:
    case 752:
        return 8.0f;
    case 700:
    case 740:
    case 753:
    case 754:
    case 770:
    case 800:
        return 32.0f;
    case 810:
    case 811:
    case 860:
    case 861:
        return marker ? 32.0f : 16.0f;
    default:
        return 16.0f;
    }
}

/* Whether the settings show the plain crosshair in a shared match. */
static bool icon_shown(s32 icon) {
    if (icon == 730 && g_gameSettings.local != 0) {
        return g_gameSettings.bonusIcon != 0;
    }
    return true;
}

static void draw_locked_icon(SharedPlayer *player, void *view) {
    const s32 icon = player->target;
    if (icon == -1 || !icon_shown(icon)) {
        return;
    }
    Playerai_DrawProjectedAimIcon(view, &player->targetPosition, icon, player->targetTimer, icon_scale(icon, true), 1.0f);
}

static void draw_carried_icon(SharedPlayer *player, void *view) {
    s32 icon = player->carried;
    if (icon == -1 || !icon_shown(icon)) {
        return;
    }
    f32 scale = icon_scale(icon, false);
    own_crosshair(player, &icon, &scale);
    Playerai_DrawProjectedAimIcon(view, &player->carriedPosition, icon, player->targetTimer, scale, 1.0f);
}

/* Whether the player sees no aim marker: none is up, or its state or a front end covers it. */
static bool aim_hud_hidden(const SharedPlayer *player) {
    if (player->icons == 0 || G_IsMonkey(player->record)) {
        return true;
    }
    if (player->actionState == 39) {
        return true;
    }
    if (player->weapon.behavior.fireMode == 2 && player->selectedWeapon == 3) {
        return true;
    }
    return G_FrontendActive();
}

void Playerai_DrawAimHud(SharedPlayer *player, void *view) {
    player->targetTimer += Player_WeaponFrameStep(player, g_frameElapsedTime);
    if (aim_hud_hidden(player)) {
        return;
    }
    pick_carried_crosshair(player);
    draw_locked_icon(player, view);
    draw_carried_icon(player, view);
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
    /* Through s32: a position past the halfword range wraps instead of being undefined. */
    light->x = (s16)(s32)position.x;
    light->y = (s16)(s32)(position.y + Gobjinst_GetActorHeight(player) * *heightScale);
    light->z = (s16)(s32)position.z;
    light->m_ColorFade = *radius;
}

/* The light of one slot, allocated from the pattern and lit on first use. NULL when the pool is full. */
static struct CDLight_t *held_light(SharedPlayer *player, int slot, char *pattern) {
    struct CDLight_t *light = player->effectLights[slot];
    if (light == 0) {
        light = Gdynlight_AllocateLightNode(&g_world.resources.dynamicLightPool, pattern);
        if (light != 0) {
            light->m_bEnabled = 1;
            player->effectLights[slot] = light;
        }
    }
    return light;
}

static void release_light(SharedPlayer *player, int slot) {
    if (player->effectLights[slot] != 0) {
        Gdynlight_ReleaseLight((IntrusiveList *)&g_world.resources.dynamicLightPool, player->effectLights[slot]);
        player->effectLights[slot] = 0;
    }
}

/* Lights the two timer lights. They blink as the powerup runs out, more often in its last part, and a blink lasts a
 * thirtieth of a second. */
static void flicker_range_lights(SharedPlayer *player) {
    const bool blinks = player->powerupCountdown < g_playerRangeLightFirstInterval;
    const f32 seconds = Game_StepSeconds(Player_FrameStep(player, g_frameElapsedTime));
    if (blinks && !Game_TimerStep(&player->blinkSeconds, seconds, Game_StepSeconds(GAME_AUTHORED_STEP))) {
        return;
    }
    s32 flicker = 1;
    if (blinks) {
        const s32 darkPercent = player->powerupCountdown < g_playerRangeLightSecondInterval ? 50 : 15;
        flicker = (Graphu64_NextRandom() % 100) < darkPercent ? 0 : 1;
    }
    for (int slot = 0; slot < 2; slot++) {
        struct CDLight_t *const light = player->effectLights[slot];
        if (light != 0) {
            light->m_bEnabled = (s16)flicker;
        }
    }
}

static void update_range_lights(SharedPlayer *player) {
    if (player->powerupCountdown == 0.0f) {
        release_light(player, 0);
        release_light(player, 1);
        return;
    }
    struct CDLight_t *light = held_light(player, 0, g_playerEffectLightPatternUsRev1);
    if (light != 0) {
        placePlayerLight(player, light, g_playerFirstLightForwardOffset, &g_playerFirstLightHeight, &g_playerFirstLightRadius);
    }
    light = held_light(player, 1, g_playerSecondaryLightPattern);
    if (light != 0) {
        placePlayerLight(player, light, g_playerSecondLightForwardOffset, &g_playerSecondLightHeight, &g_playerSecondLightRadius);
    }
    flicker_range_lights(player);
}

/* The light of the special mode, whose pattern swaps on each shot. */
static void update_mode_light(SharedPlayer *player) {
    struct CDLight_t *const light = held_light(player, 2, g_playerModeLightPatternUsRev1);
    if (light != 0) {
        placePlayerLight(player, light, 0.0f, &g_playerRangeLightHeight, &g_playerRangeLightRadius);
    }
    if (((u32)player->actionFlags & 0x20u) == 0U) {
        return;
    }
    struct CDLight_t *const entry = player->effectLights[2];
    if (entry == 0) {
        return;
    }
    if ((void *)entry->m_pROMLight == g_playerModeLightPatternUsRev1) {
        entry->m_pROMLight = g_playerAlternateModeLightPattern;
    } else {
        entry->m_pROMLight = g_playerModeLightPatternUsRev1;
    }
}

/* Keep the timer lights and the special-mode light in step with player state. */
void Player_UpdatePlayerEffectLights(SharedPlayer *player) {
    const bool special = ((u32)g_gameSettings.flags & 0x4000u) != 0U;
    if (special) {
        player->powerupCountdown = 0.0f;
    } else {
        release_light(player, 2);
    }
    update_range_lights(player);
    if (special) {
        update_mode_light(player);
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
