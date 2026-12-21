#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/GAME_SESSION.H"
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
#include "RENDER/SETN64_GETPACKSECTION.H"
#include "GFX/TEXT/PLAYERAI_APPLYDAMAGEOVERTIME_DATA.H"


extern void *Scene_FindActorDefinition(Shared_World *world, s32 selection, s32 modelKind);


#undef g_playerWeaponClassMode
extern unsigned char g_playerWeaponClassMode[];
#define g_playerWeaponClassMode STORAGE_VIEW(g_playerWeaponClassMode, s32)
extern int use_hd_weapon_models(int player_weapon_class_mode);
extern int use_hd_actor_weapon_models(int computer, int player_weapon_class_mode);







extern void GameObject_DrawBlobShadow(void *actor, CVector3 *offset, s32 raised);



extern void Playerai_ApplyPeriodicHazardDamage(s32 player, s32 unused);

/** Report whether the nested pointer's word at 0x564 is nonzero. */
int Playerai_HasActiveView(void *object) {
    LinkedActorOwnerView *object_record = object;
#if __SIZEOF_POINTER__ > 4
    View *nested = GUEST_GET(object_record->owner, View *);
#else
#line 47
    View *nested = object_record->owner;
#endif
#line 48
    if (nested != 0) {
        return nested->shieldActive != 0;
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

    modelKind = ((Shared_ActorView *)actor)->state;
#if __SIZEOF_POINTER__ > 4
    if (g_gameSettings.counters.m_bFragTagOn != 0 && GUEST_GET(((Shared_ActorView *)actor)->controls, struct Shared_ControlView *)->transientFlag == 1) {
#else
#line 64
    if (g_gameSettings.counters.m_bFragTagOn != 0 && ((Shared_ActorView *)actor)->controls->transientFlag == 1) {
#endif
#line 65
        modelKind = 19;
    }
    result = Scene_FindActorDefinition(&g_world, 11, modelKind);
    if (result != 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(((Shared_ActorView *)actor)->model, result);
#else
#line 69
        ((Shared_ActorView *)actor)->model = result;
#endif
#line 70
    } else {
        result = Scene_FindActorDefinition(&g_world, 11, -1);
        if (result != 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(((Shared_ActorView *)actor)->model, result);
#else
#line 73
            ((Shared_ActorView *)actor)->model = result;
#endif
#line 74
        } else {
            result = Scene_FindActorDefinition(&g_world, -1, -1);
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(((Shared_ActorView *)actor)->model, result);
#else
#line 76
            ((Shared_ActorView *)actor)->model = result;
#endif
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
#if __SIZEOF_POINTER__ > 4
    } else if (base->fragTagEnabled != 0 && GUEST_GET(((Shared_ActorView *)actor)->controls, struct Shared_ControlView *)->transientFlag != 0) {
#else
#line 91
    } else if (base->fragTagEnabled != 0 && ((Shared_ActorView *)actor)->controls->transientFlag != 0) {
#endif
#line 92
        modelKind = g_fragTagModelId;
    } else {
#if __SIZEOF_POINTER__ > 4
        modelKind = g_characterModelIds[GUEST_GET(((LevelActor *)actor)->definition, struct ActorDefinitionHeader *)->character];
#else
#line 94
        modelKind = g_characterModelIds[((LevelActor *)actor)->definition->character];
#endif
#line 95
#if __SIZEOF_POINTER__ > 4
        ((Shared_ActorView *)actor)->id = GUEST_GET(((Shared_ActorView *)actor)->controls, struct Shared_ControlView *)->playerId;
#else
#line 95
        ((Shared_ActorView *)actor)->id = ((Shared_ActorView *)actor)->controls->playerId;
#endif
#line 96
    }
    ((void (*)(void *, void *, s32, s32))Scene_ChangeInstanceModel)(&g_world, actor, modelKind, ((Shared_ActorView *)actor)->effectId);
}

void Playerai_UpdateHeldWeaponModel(Player *actor) {
    s32 modelOffset;

    if (actor->computer != 0) {
        if (g_gameSettings.counters.transitionActive == 0) {
            modelOffset = use_hd_actor_weapon_models(1, g_playerWeaponClassMode) ? 0 : 23;
            goto after;
        }
    }
    modelOffset = use_hd_weapon_models(g_playerWeaponClassMode) ? 0 : 23;
after:
    ((void (*)(void *, void *, s32, s32))Scene_ChangeInstanceModel)(&g_world, &actor->weaponModel,
#if __SIZEOF_POINTER__ > 4
        ((WeaponInfo *)GUEST_GET(g_weaponInfoByType[actor->selectedAction], void *))->model + modelOffset,
#else
#line 112
        ((WeaponInfo *)g_weaponInfoByType[actor->selectedAction])->model + modelOffset,
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(actor->weaponAnimationTable, struct AiBehaviourTable *)->defaultAnimation);
#else
#line 113
        actor->weaponAnimationTable->defaultAnimation);
#endif
#line 114
}

void Playerai_DrawCachedModelAndShadow(void *actorIn, s32 shadowMode) {
    CVector3 viewOffset;
    void *animationResource;
    Shared_ActorView *actor;
    PlayerCameraTargetView *message;
    ActorAnimationResourceView *object = actorIn;

    if (object->flags & 0x40000) {
        animationResource = Cache_RequestResource(0, object->resource, object->resource, object->resourceFlags, 4, 0, 0, g_playerModelResourceTag, 1);
        if (animationResource != 0) {
#if __SIZEOF_POINTER__ > 4
            actor = GUEST_GET(object->owner, Shared_ActorView *);
#else
#line 126
            actor = object->owner;
#endif
#line 127
#if __SIZEOF_POINTER__ > 4
            Gobjinst_UpdateModelBounds(actorIn, GUEST_WORD(s32, SetN64_GetPackSection(GUEST_GET(*(N64cGuestPtr *)animationResource, void *), 0)));
#else
#line 127
            Gobjinst_UpdateModelBounds(actorIn, (s32)SetN64_GetPackSection(*(void **)animationResource, 0));
#endif
#line 128
            if (shadowMode != 0) {
#if __SIZEOF_POINTER__ > 4
                message = GUEST_GET(actor->message, PlayerCameraTargetView *);
#else
#line 129
                message = actor->message;
#endif
#line 130
                if (message != 0) {
                    viewOffset.x = message->position.x - object->position.x;
                    viewOffset.y = 0.0f;
#if __SIZEOF_POINTER__ > 4
                    viewOffset.z = (GUEST_GET(actor->message, PlayerCameraTargetView *))->position.z - object->position.z;
#else
#line 133
                    viewOffset.z = ((PlayerCameraTargetView *)actor->message)->position.z - object->position.z;
#endif
#line 134
                    GameObject_DrawBlobShadow(actorIn, &viewOffset, shadowMode);
                }
            }
            Cache_UnlockResource(0, animationResource);
        }
    }
}

void Playerai_SetInheritedMotionFlags(void *player, void *source, s32 enabled) {
    PlayerDamageOverTimeView *object = player;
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
            object->effectTimer = 0;
        } else {
            Playerai_ApplyDamageOverTime(player, source);
        }
        if (flag_8000) {
            Playerai_NoopDamageSourceCallback_de(player, source);
        }
        if (flag_10000) {
#if __SIZEOF_POINTER__ > 4
            Playerai_ApplyPeriodicHazardDamage(GUEST_WORD(s32, player), GUEST_WORD(s32, source));
#else
#line 164
            Playerai_ApplyPeriodicHazardDamage(GUEST_WORD(int, player), GUEST_WORD(int, source));
#endif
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
void Playerai_ApplyDamageOverTime(Shared_ActorView *player, void *source) {
    s32 missing;
    s32 amount;
    f32 elapsed;
    f32 previous;
    f32 step;
    previous = player->recoveryTime;
    step = g_frameElapsedTime;
    elapsed = previous + step;
    if (elapsed - previous != step) {
        player->recoveryTime = elapsed;
    } else {
        player->recoveryTime = elapsed;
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
        player->recoveryTime -= 22.5f;
    }
}
