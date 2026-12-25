#include <math.h>
#include "PORT/GAME_AUDIO.H"
#include "PORT/QUICKMATCH.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include <stddef.h>
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/VECTOR4F.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "COMMON/CACHE_RELEASERESOURCE.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/SCENE_FRAME_AND_EFFECT_UPDATES.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/OBJRECAT4V6.H"
#include "COMMON/SOUNDINFO.H"
#include "TYPES.H"
#include "WORLD/PLAYERAI_RESPAWNFRAGTAGPLAYER.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "RENDER/PLAYER_SPAWN_PLACEMENT.H"

extern f32 Graphu64_GetTrianglePlaneHeight(void *node, f32 x, f32 z);

extern f32 Region_GetPolygonHeight(void *, f32, f32);


extern s32 Particle_CountOwnerListOneEffects(void *, void *);

extern s32 InstHdr_GetActorMotionState(void *levelActor);




extern void *g_playerSequenceActor;

extern void Player_UpdateRunEndPlayer(void *);



extern void Cache_DrainAndCompactResources(s32 a);




extern void TeamSelect_EmptyWeaponWheelHook(void);



extern void Playerai_InitializePlayerHealth(void *player);

void Playerai_ToggleActionFlagMode(SharedPlayer *player) {
    if (g_gameSettings.local != 0) {
        return;
    }
    if (g_gameSession.settings.lockFlag != 0) {
        if ((u32)player->inputFlags & 0x20u) {
            return;
        }
    }
    if (!((u32)player->actionFlags & 0x800u)) {
        return;
    }
    if (player->toggleState != 0) {
        player->toggleState = 0;
        return;
    }
    player->toggleState = 1;
}

void Playerai_SelectAlternateWeapon(SharedPlayer *player) {
    WeaponRecord *weaponDefinition;
    s16 alternate;
    u16 alternateWeaponBits;

    if (g_gameSettings.local != 0) {
        return;
    }
    if (player->weaponWheel.m_QuickSelect != 0) {
        if (player->weaponWheel.m_Mode != 0) {
            return;
        }
    }
    if (g_gameSession.settings.lockFlag != 0) {
        if ((u32)player->inputFlags & 0x20u) {
            return;
        }
    }
    if (!((u32)player->actionFlags & 0x200u)) {
        return;
    }
    if ((u32)player->requestedWeapon >= (u32)WEAPON_COUNT) {
        return;
    }
    weaponDefinition = g_weaponInfoByType[player->requestedWeapon];
    alternate = weaponDefinition->fields.alternate;
    alternateWeaponBits = (u16)weaponDefinition->fields.alternate;
    if (alternate == -1) {
        return;
    }
    if (player->slots[alternate].kind != 0) {
        player->requestedWeapon = (s16)alternateWeaponBits;
    }
}

void Playerai_UpdateSurfaceHeightEffect(void *surface, CVector3 *position) {
    f32 first;
    f32 amount;

    if (surface != 0 && position != 0 &&
        ((u32)((Shared_CollisionSurface *)surface)->flags & 0x40u)) {
        first = Graphu64_GetTrianglePlaneHeight(surface,
            position->x, position->z);
        amount = truncf(first - Region_GetPolygonHeight(surface,
#line 118
            position->x, position->z));
        if (amount < g_playerSurfaceAudioHeightThreshold) {
            G_EffectMix(g_playerSurfaceAudioBaseLevel - (amount * g_playerSurfaceAudioHeightScale));
            return;
        }
    }
    G_EffectMix(0.0f);
}

/** Perform no work for callers at VRAM 0x8022EAF4. */
void Playerai_EmptySurfaceHeightEffectHook(void) {
}

/** Test whether an actor satisfies the condition selected by an entry type. */
s32 Playerai_PlayerHasAmmoForWeapon(void *player, s32 requestedWeaponType) {
    const SharedPlayer *owner = player;
    const s16 *condition;

    if ((u32)requestedWeaponType >= (u32)WEAPON_COUNT) {
        return 0;
    }
    switch (requestedWeaponType) {
    case 3:
        return owner->ammo[0] >= 3;
    case 4:
        return owner->ammo[0] >= 5;
    case 12:
        if (owner->ammo[2] != 0) {
            return 1;
        }
        return Particle_CountOwnerListOneEffects(&g_world.batchSlotPool, player);
    case 16:
    case 17:
        return 0;
    /* Old legacy quirk, kept: weapons 0 and 18 to 21 always count as armed here, whatever their ammunition slot holds,
     * while the held model (Weapon_DrawWeaponLookupModel) and the fire check do need it. */
    case 0:
    case 18:
    case 19:
    case 20:
    case 21:
        return 1;
    default:
        condition = (const s16 *)g_weaponInfoByType[requestedWeaponType]->classes.weaponClass;
        return owner->ammo[condition[0]] >= condition[3];
    }
}

int Playerai_ReturnZero(void) {
    return 0;
}

s32 Playerai_TryEnterLandedState(void *player, LevelActor *actor) {
    if (actor->position1.y <= 0.0f && InstHdr_GetActorMotionState(actor) != 0) {
        Player_SetPlayerState(player, actor, 2);
        return 1;
    }
    return 0;
}

/** Update the object's state code from identity, mode, and height bounds. */







void Playerai_SelectMovementAnimation(SharedPlayer *object) {
    int suppress = 0;
    float value;

    if (object->animationId == 4420) {
        suppress = object->actor.currentTrack.blending == 0;
    }
    if (object->actor.type == g_fragTagModelId) {
        object->animationId = 2210;
        return;
    }
    if (!suppress) {
        value = object->movementSpeed;
        if (g_playerMovementForwardAnimationThreshold <= value) {
            object->animationId = 2210;
            return;
        }
        if (value <= g_playerMovementReverseAnimationThreshold) {
            object->animationId = 2215;
            return;
        }
        object->animationId = 20;
    }
}

/** Empty adjacent entry point included in Playerai_SelectMovementAnimation's Splat span. */
void Playerai_EmptyMovementAnimationHook(void) {
}

void Playerai_AdvanceCurrentRunEndState(void) {
    if (((SharedPlayer *)(g_playerSequenceActor))->health == 1) {
        Player_UpdateRunEndPlayer(((void *)(((uintptr_t)(((SharedPlayer *)(g_playerSequenceActor)))))));
#line 262
    } else {
        Player_SetPlayerState(((SharedPlayer *)(g_playerSequenceActor)), ((SharedPlayer *)(g_playerSequenceActor)), 34);
    }
    g_playerSequenceWindowEnabled = 1;
    g_playerSequenceCompletionPending = 0;
}

void Playerai_UpdateStoredRunEndPlayer(void) {
    Player_UpdateRunEndPlayer(g_playerTrackFiftyRequest);
}

void Playerai_ResetMotionAndSelectIdleAnimation(SharedPlayer *player)
{
  s32 clearedActorFlags;
  clearedActorFlags = (s32)((u32)player->actor.flags & 0xFF7FFFFFu);
  player->actor.flags = clearedActorFlags;
  player->actor.position1.x = 0;
  player->actor.position1.y = 0;
  player->actor.position1.z = 0;
  player->jumpCooldown = 0.0f;
  player->zoom = 0;
  player->actor.flags = (s32)((u32)clearedActorFlags | 0x01000000u);
  if (player->character == (&g_playerSpecialAnimationTable))
  {
    player->animationId = 24100;
    return;
  }
  player->animationId = 1;
}

void Playerai_ReleasePlayerResource(ResourceLoadState *resourceLoadState) {
    void *handle;

    Control_SetControllerMode(0);
    Cache_DrainAndCompactResources(0);
    handle = resourceLoadState->handle;
    if (handle != 0) {
        Cache_ReleaseResource(0, handle);
#line 301
        resourceLoadState->handle = 0;
        resourceLoadState->state4 = 0;
        resourceLoadState->state8 = 0;
    }
}

/** Preserve the empty hook at VRAM 0x8022EDE4. */
void Playerai_EmptyPlayerResourceHook(void) {
}

void Playerai_RespawnFragTagPlayer(void *player) {
    s32 mode;

    ((Shared_PlayerSettingsRecord *)(((SharedPlayer *)player)->record))->fragTagEnabled = 1;
#line 315
    mode = g_gameSettings.counters.m_nFragTagSkin;
    switch (mode) {
    case 0:
        G_SoundAt(6305, ((SharedPlayer *)player)->actor.position0, -1);
#line 321
        break;
    case 1:
        G_SoundAt(6505, ((SharedPlayer *)player)->actor.position0, -1);
#line 326
        break;
    case 2:
        G_SoundAt(6405, ((SharedPlayer *)player)->actor.position0, -1);
#line 331
        break;
    default:
        break;
    }
    TeamSelect_EmptyWeaponWheelHook();
    ((SharedPlayer *)player)->locked = 0;
    Actor_RequestActorState(&((SharedPlayer *)player)->weapon, &((SharedPlayer *)player)->weapon.behavior.flags, 1);
    Player_PlacePlayerAtSpawnPoint(player, ((SharedPlayer *)player)->currentItem, 0, 1);
    Playerai_InitializePlayerHealth(player);
}

s32 Playerai_CountTrailingSpaces(const u8 *textAddress, s32 length) {
    s32 characterIndex;
    s32 result;
    s32 space;

    result = 0;
    space = 32;
    for (characterIndex = length - 1; characterIndex >= 0 && textAddress[characterIndex] == space; characterIndex--) {
#line 351
        result += 1;
    }
    return result;
}

