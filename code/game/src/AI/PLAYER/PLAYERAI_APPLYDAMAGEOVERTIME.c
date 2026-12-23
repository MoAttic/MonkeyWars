#include "include_asm.h"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/PLAYER_RECORD_AND_FRAGTAG_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAMEPLAY_ROUND_RULES.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/ACTORRESOURCEHEADER.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "ENGINE/SCENE_DRAWOPAQUEACTORS.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "RENDER/GETPACKSECTION.H"
#include "GFX/TEXT/PLAYERAI_APPLYDAMAGEOVERTIME_DATA.H"


extern void *Scene_FindActorDefinition(Shared_World *world, s32 selection, s32 modelKind);


extern int use_hd_weapon_models(int player_weapon_class_mode);
extern int use_hd_actor_weapon_models(int computer, int player_weapon_class_mode);







extern void GameObject_DrawBlobShadow(void *actor, CVector3 *offset, s32 raised);



extern void Playerai_ApplyPeriodicHazardDamage(void *player, void *unused);

/** Report whether the nested pointer's word at 0x564 is nonzero. */
int Playerai_HasActiveView(void *object) {
    SharedPlayer *object_record = object;
    GameplayCamera *nested = ((GameplayCamera *)(object_record->view));
#line 48
    if (nested != 0) {
        return nested->messageList.list.count != 0;
    }
    return 0;
}

/** Report whether the global state word is nonzero. */
int Player_IsClockPaused(void) {
    return g_gameSession.clockPaused != 0;
}

void Playerai_LoadActorModel(void *actor) {
    s32 modelKind;
    void *result;

    modelKind = ((SharedPlayer *)actor)->slot;
    if (g_gameSettings.counters.m_bFragTagOn != 0 && ((Shared_PlayerSettingsRecord *)(((SharedPlayer *)actor)->record))->fragTagEnabled == 1) {
#line 65
        modelKind = 19;
    }
    result = Scene_FindActorDefinition(&g_world, 11, modelKind);
    if (result != 0) {
        ((((SharedPlayer *)actor)->actor.definition) = (result));
#line 70
    } else {
        result = Scene_FindActorDefinition(&g_world, 11, -1);
        if (result != 0) {
            ((((SharedPlayer *)actor)->actor.definition) = (result));
#line 74
        } else {
            result = Scene_FindActorDefinition(&g_world, -1, -1);
            ((((SharedPlayer *)actor)->actor.definition) = (result));
#line 77
        }
    }
    ((LevelActor *)actor)->scale.x = ((PlayerSequenceResourceView *)result)->scaleX;
    ((LevelActor *)actor)->scale.y = ((PlayerSequenceResourceView *)result)->scaleY;
    ((LevelActor *)actor)->scale.z = ((PlayerSequenceResourceView *)result)->scaleZ;
}

void Playerai_UpdateCharacterModel(void *actor) {
    s32 modelKind;
    Shared_Game *base;

    base = &g_gameSettings;
    if (base->local == 0) {
        modelKind = 102;
    } else if (base->fragTagEnabled != 0 && ((Shared_PlayerSettingsRecord *)(((SharedPlayer *)actor)->record))->fragTagEnabled != 0) {
#line 92
        modelKind = g_fragTagModelId;
    } else {
        modelKind = g_characterModelIds[((struct ActorDefinitionHeader *)(((LevelActor *)actor)->definition))->character];
#line 95
        ((SharedPlayer *)actor)->actor.renderPass = ((Shared_PlayerSettingsRecord *)(((SharedPlayer *)actor)->record))->variant;
#line 96
    }
    ((void (*)(void *, void *, s32, s32))Scene_ChangeInstanceModel)(&g_world, actor, modelKind, ((SharedPlayer *)actor)->animationId);
}

void Playerai_UpdateHeldWeaponModel(SharedPlayer *actor) {
    s32 modelOffset;

    if (((SharedPlayer *)actor)->computerControlled != 0) {
        if (g_gameSettings.counters.transitionActive == 0) {
            modelOffset = use_hd_actor_weapon_models(1, g_gameSession.players->active.count) ? 0 : 23;
            goto after;
        }
    }
    modelOffset = use_hd_weapon_models(g_gameSession.players->active.count) ? 0 : 23;
after:
    ((void (*)(void *, void *, s32, s32))Scene_ChangeInstanceModel)(&g_world, &((SharedPlayer *)actor)->weapon,
        ((WeaponInfo *)((void *)(g_weaponInfoByType[((SharedPlayer *)actor)->selectedWeapon])))->model + modelOffset,
        (s32)((uintptr_t *)((WeaponInfo *)g_weaponInfoByType[((SharedPlayer *)actor)->selectedWeapon])->animation)[4]);
#line 114
}

void Playerai_DrawCachedModelAndShadow(void *actorIn, s32 shadowMode) {
    CVector3 viewOffset;
    void *animationResource;
    SharedPlayer *actor;
    GameplayCamera *message;
    LevelActor *object = actorIn;

    if (object->flags & 0x40000) {
        animationResource = Cache_RequestResource(0, object->resource, object->resource, object->resourceFlags, 4, 0, 0, g_playerModelResourceTag, 1);
        if (animationResource != 0) {
            actor = ((SharedPlayer *)(object->behavior.animation));
#line 127
            Gobjinst_UpdateModelBounds(actorIn, GetPackSection(((void *)(*(void **)animationResource)), 0));
#line 128
            if (shadowMode != 0) {
                message = ((GameplayCamera *)(actor->view));
#line 130
                if (message != 0) {
                    viewOffset.x = message->position.x - object->position0.x;
                    viewOffset.y = 0.0f;
                    viewOffset.z = (((GameplayCamera *)(actor->view)))->position.z - object->position0.z;
#line 134
                    GameObject_DrawBlobShadow(actorIn, &viewOffset, shadowMode);
                }
            }
            Cache_UnlockResource(0, animationResource);
        }
    }
}

void Playerai_SetInheritedMotionFlags(void *player, void *source, s32 enabled) {
    SharedPlayer *object = player;
    ActorFlagsWordView *argument = source;
    s32 flags;
    s32 flag_1000;
    s32 flag_8000;
    s32 flag_10000;

    if (enabled != 0) {
        flags = argument->flags;
        flag_1000 = flags & 0x1000;
        flag_8000 = flags & 0x8000;
        flag_10000 = flags & 0x10000;
        if (flag_1000 == 0) {
            object->surfaced = 0;
        } else {
            Playerai_ApplyDamageOverTime(player, source);
        }
        if (flag_8000) {
            Playerai_NoopDamageSourceCallback_de(player, source);
        }
        if (flag_10000) {
            Playerai_ApplyPeriodicHazardDamage(player, source);
#line 165
        }
    }
}

extern void Player_ApplyPlayerDamage(void *player, void *attacker, s32 amount, s32 damageFlags, s32 kind);
/* Damage over time while the source's effect flag 0x1000 is set (Playerai_SetInheritedMotionFlags): advances the player's
 * effect timer by the frame step; past 300 it marks the player and deals max(1, (150 - health / 256) / 15)
 * points (8.8 fixed) of kind 0x1F, then winds the timer back by 22.5 so the next tick follows sooner.
 * HONEST-FORM-OPEN: the step check stores the same value in both arms. jump2 cross-jumps the arms and
 * deletes the test, but its reads of `previous` and `step` keep both live past the sum, which puts the
 * sum in $f2 as in the ROM (REV1-ONE-65B RESULT.md). */
void Playerai_ApplyDamageOverTime(SharedPlayer *player, void *source) {
    s32 missing;
    s32 amount;
    f32 elapsed;
    f32 previous;
    f32 step;
    previous = player->surfaced;
    step = g_frameElapsedTime;
    elapsed = previous + step;
    if (elapsed - previous != step) {
        player->surfaced = elapsed;
    } else {
        player->surfaced = elapsed;
    }
    if (300.0f < elapsed) {
        missing = 150 - (player->health >> 8);
        amount = 1;
        if (missing > 0) {
            missing /= 15;
            if (missing > 0) {
                amount = missing;
            }
        }
        player->collisionState = 1;
        Player_ApplyPlayerDamage(player, source, amount << 8, 0, 31);
        player->surfaced -= 22.5f;
    }
}
