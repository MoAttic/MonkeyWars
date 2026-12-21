#include "PORT/STORAGE_VIEW.H"
#include "COMMON/BOX_CONTACT.H"
#include "PORT/VALUE_BITS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/TARGET.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "SYSTEM/EVENT_DAMAGE_AND_IMPACT_VIEWS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "COMMON/VIEWFLAGS.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "SYSTEM/EVENTS_COMPUTEDAMAGESCALE.H"
#include "SYSTEM/EVENTS_APPLYDAMAGEEVENT.H"
extern void Events_ApplyDamageEvent(void *, void *, s32, CVector3, Shared_DamageParameters, s32, s32, s32);
#line 16

/* Returns how strongly a blast at a position with a radius affects an actor: finds the shield covering the position (the held carrier shield g_currentActorInstance of the actor for an object target other than the two 0x402/0x404 types, otherwise Gobjinst_FindNearestBoneBounds's shield in g_damageBoneBoundsShield), reports it, scales by the shield factor unless friendly fire is off for team damage, and when falloff is asked returns zero for an invulnerable player's untouched full hit, zero beyond the radius plus the actor's width, or the scale times one minus the distance to the actor's body over that reach. */


















extern GUEST_PTR_FIELD(void *) g_currentActorInstance;
#define g_currentActorInstance STORAGE_VIEW(g_currentActorInstance, Carrier)


extern s32 Gobjinst_FindNearestBoneBounds(ActorEventsComputeDamageScale *, CVector3, Shield *);

extern f32 Gobjinst_GetActorHeight(ActorEventsComputeDamageScale *);

extern f32 Gobjinst_GetActorRadius(ActorEventsComputeDamageScale *);

extern f32 Graphu64_GetPointDistance(CVector3 *, CVector3 *);

/* Spawns a hit effect when the target has a rider: turns the negated hit direction into the victim's frame through Player_TransformPointByViewOrOwnerMatrix, makes it relative to the victim rider's centre and converts it to a rotation, resolves the hit position on the attacker through InstHdr_CopyActorPositionAndModel, spawns effect 0xE9 there raised by k_playerEventClipHeightAndAngle (size 3 for kind 5, otherwise 1), and starts effect 3 on the victim's emitter. */












extern f32 k_playerEventClipScale;

extern unsigned char g_actorParticleEffectSystem[];
#define g_actorParticleEffectSystem STORAGE_VIEW(g_actorParticleEffectSystem, char)

extern void Player_TransformPointByViewOrOwnerMatrix(SharedPlayer *, CVector3 *);

extern CQuatern Graphu64_BuildDirectionQuaternion(CVector3 *);

extern void InstHdr_CopyActorPositionAndModel(void *, Triple, void *, s32 *, s32, s32);

#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"

extern void CScene_StartEventClips(void *, void *, s32, CVector3, f32, f32);
#line 73

/* Forwards a position and extent to Events_ApplyDamageEvent with zero flags and priority 0x80, but only when
   the first byte of the given object is 1. Adapted from the matched twin Events_ApplyRadialDamage with the object
   type test added and the leading flag changed to 0. */







extern void Events_UpdateNodeAtPosition(void *actor, CVector3 input, s32 enableNodeFlag);
#line 85

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_gameplayCameraList;
#else
#line 86
extern void *g_gameplayCameraList;
#endif

#if __SIZEOF_POINTER__ > 4
extern s32 Gsky_ContainsVisiblePoint(void *cameraAddress, CVector3 testPoint);
#else
extern s32 Gsky_ContainsVisiblePoint(int cameraAddress, Triple testPoint);
#endif


f32 Events_ComputeDamageScale(ActorEventsComputeDamageScale *self, Target *target, CVector3 position, f32 radius, s32 falloff, s32 flags, Shield **found) {
    PlayerDamageFlagsView *player;
    s32 shielded;
    s32 scaled;
    s32 special;
    Shield *shield;
    f32 scale;
    f32 bottom;
    f32 top;
    f32 reach;
    f32 distance;
    CVector3 body;

    special = 0;
    shielded = 1;
    player = 0;
    scale = k_damageEuropeanFalloffScale[1];
    scaled = 1;
    if (self->flags & 0x300000) {
#if __SIZEOF_POINTER__ > 4
        player = GUEST_GET(self->player, PlayerDamageFlagsView *);
#else
#line 110
        player = self->player;
#endif
#line 111
    }
    if (g_gameSettings.local != 0 && (flags & 0x200)) {
        shielded = 0;
    }
    if (target->kind == 2) {
        if (target->type == 1028 || target->type == 1026) {
            special = 1;
        }
#if __SIZEOF_POINTER__ > 4
        if (target->kind == 2 && GUEST_GET(g_currentActorInstance.owner, ActorEventsComputeDamageScale *)== self && g_currentActorInstance.slot != -1 && !special) {
#else
#line 119
        if (target->kind == 2 && g_currentActorInstance.owner == self && g_currentActorInstance.slot != -1 && !special) {
#endif
#line 120
            shield = &g_currentActorInstance.shield;
            falloff = 0;
            goto have;
        }
    }
    shield = Gobjinst_FindNearestBoneBounds(self, position, &g_damageBoneBoundsShield) ? &g_damageBoneBoundsShield : 0;
have:
    *found = shield;
    if (shielded && shield != 0) {
        scale *= shield->factor;
    }
    if (falloff != 0) {
        if (player != 0 && (player->flags & 2) && scale == k_damageSpecialScale && (flags & 0x200)) {
            scale = 0.0f;
        } else {
            body = self->position;
            bottom = self->position.y + self->height;
            top = bottom + Gobjinst_GetActorHeight(self);
            if (top < position.y) {
                body.y = top;
            } else if (position.y < bottom) {
                body.y = bottom;
            } else {
                body.y = position.y;
            }
            reach = radius + Gobjinst_GetActorRadius(self);
            distance = Graphu64_GetPointDistance(&position, &body);
            if (reach < distance) {
                return 0.0f;
            }
            if (scaled) {
                scale *= (1.0f) - distance / reach;
            }
        }
    }
    return scale;
}

void Events_SpawnRiderImpactEffect(SharedPlayer *target, ActorEventsSpawnRiderImpactEffect *actor, Triple position, CVector3 direction, s32 kind) {
    SharedPlayer *player;
    CVector3 v;
    Triple point;
    Triple zero;
    CQuatern rotation;
    s32 unused;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(target->views5DC.view5DC_5.rider)== 0) {
#else
#line 166
    if (target->views5DC.view5DC_5.rider == 0) {
#endif
#line 167
        return;
    }
#if __SIZEOF_POINTER__ > 4
    player = GUEST_GET(actor->player, SharedPlayer *);
#else
#line 169
    player = actor->player;
#endif
#line 170
    v.x = -direction.x;
    v.y = direction.y;
    v.z = direction.z;
    Player_TransformPointByViewOrOwnerMatrix(player, &v);
#if __SIZEOF_POINTER__ > 4
    v.x -= GUEST_GET(player->views5DC.view5DC_5.rider, struct TurretRiderTargetView *)->position.x;
#else
#line 174
    v.x -= player->views5DC.view5DC_5.rider->position.x;
#endif
#line 175
#if __SIZEOF_POINTER__ > 4
    v.y -= GUEST_GET(player->views5DC.view5DC_5.rider, struct TurretRiderTargetView *)->position.y;
#else
#line 175
    v.y -= player->views5DC.view5DC_5.rider->position.y;
#endif
#line 176
#if __SIZEOF_POINTER__ > 4
    v.z -= GUEST_GET(player->views5DC.view5DC_5.rider, struct TurretRiderTargetView *)->position.z;
#else
#line 176
    v.z -= player->views5DC.view5DC_5.rider->position.z;
#endif
#line 177
    rotation = Graphu64_BuildDirectionQuaternion(&v);
    InstHdr_CopyActorPositionAndModel(actor, position, &point, &unused, 0, 1);
    point = position;
    ((CVector3 *)&point)->y += k_playerEventClipHeightAndAngle[0];
    zero.x = 0;
    zero.y = 0;
    zero.z = 0;
    Particle_SpawnEffectGroup((struct EffectSystem *)&g_actorParticleEffectSystem, (struct EffectActor *)actor, (struct EffectActor *)actor, 0, 0, 233, *(CVector3 *)&zero, *(CQuatern *)&rotation, *(CVector3 *)&point, 0, -1, kind == 5 ? 3 : 1);
    point.x = 0;
    point.y = 0;
    point.z = 0;
    CScene_StartEventClips(&g_world, &((ControllerProfile *)GUEST_GET(player->views5E8.view698_37.emitter, ControllerProfile *))->effectPool, 3, *(CVector3 *)&point, k_playerEventClipHeightAndAngle[1], k_playerEventClipScale);
#line 189
}

_Static_assert(sizeof(struct IntPair) == sizeof(ContactEffectStyle), "Events_ApplyDirectDamage payload has the size of the handler payload");
void Events_ApplyDirectDamage(void *sourceArg, void *target, s32 kind, CVector3 position, ContactEffectStyle paramsBits) {
    unsigned char * source = sourceArg;
    struct IntPair params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
    if (*source == 1) {
        Events_ApplyDamageEvent(source, target, kind, position, VALUE_BITS(Shared_DamageParameters, params), 0, 0, 128);
    }
}

_Static_assert(sizeof(struct IntPair) == sizeof(ContactEffectStyle), "Events_ApplyRadialDamage payload has the size of the handler payload");
void Events_ApplyRadialDamage(void *source, void *target, s32 kind, CVector3 position, ContactEffectStyle paramsBits) {
    struct IntPair params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
    Events_ApplyDamageEvent(source, target, kind, position, VALUE_BITS(Shared_DamageParameters, params), 1, 0, 128);
}

_Static_assert(sizeof(struct IntPair) == sizeof(ContactEffectStyle), "Events_ApplyRadialDamageWithKnockback payload has the size of the handler payload");
void Events_ApplyRadialDamageWithKnockback(void *source, void *target, s32 kind, CVector3 position, ContactEffectStyle paramsBits) {
    struct IntPair params;
    __builtin_memcpy(&params, &paramsBits, sizeof params);
    Events_ApplyDamageEvent(source, target, kind, position, VALUE_BITS(Shared_DamageParameters, params), 1, 1, 128);
}

void Events_PreserveEventArgument(int unused0, int unused1, int unused2, int eventArgument) {
    int *p = &eventArgument;
    *p = eventArgument;
}

_Static_assert(sizeof(struct IntPair) == sizeof(ContactEffectStyle), "Events_RunFirstNodeOperation payload has the size of the handler payload");
void Events_RunFirstNodeOperation(void *actor, void *unusedTarget, s32 unusedKind, CVector3 input, ContactEffectStyle unusedParamsBits) {
  Events_UpdateNodeAtPosition(actor, input, 1);
}

_Static_assert(sizeof(struct IntPair) == sizeof(ContactEffectStyle), "Events_RunSecondNodeOperation payload has the size of the handler payload");
void Events_RunSecondNodeOperation(void *actor, void *unusedTarget, s32 unusedKind, CVector3 input, ContactEffectStyle unusedParamsBits) {
  Events_UpdateNodeAtPosition(actor, input, 0);
}

#if __SIZEOF_POINTER__ > 4
_Static_assert(sizeof(CEventValueFormat7a) == sizeof(ContactEffectStyle), "Events_StartCameraFadeAtPoint payload has the size of the handler payload");
void Events_StartCameraFadeAtPoint(void *unused0, void *unused1, s32 unused2, CVector3 testPoint, ContactEffectStyle fadeParamsBits) {
    CEventValueFormat7a fadeParams;
    __builtin_memcpy(&fadeParams, &fadeParamsBits, sizeof fadeParams);
#else
void Events_StartCameraFadeAtPoint(s32 unused0, s32 unused1, s32 unused2, Triple testPoint, CEventValueFormat7a fadeParams) {
#endif
    NodeEventsStartCameraFadeAtPoint *node;

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(g_gameplayCameraList, void *);
#else
#line 231
    node = g_gameplayCameraList;
#endif
    while (node != 0) {
#if __SIZEOF_POINTER__ > 4
        if (Gsky_ContainsVisiblePoint(node, testPoint) != 0) {
#else
        if (Gsky_ContainsVisiblePoint((int)node, testPoint) != 0) {
#endif
            Gsky_StartFade(node, fadeParams.a, fadeParams.b, fadeParams.c, fadeParams.m_u8_Value4,
                          fadeParams.m_u8_Value5, fadeParams.f, fadeParams.m_u8_Value7);
        }
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(node->next, NodeEventsStartCameraFadeAtPoint *);
#else
#line 237
        node = node->next;
#endif
#line 238
    }
}

void Events_ConsumeEventArgument(int unused0, int unused1, int unused2, int eventArgument) {
    int *p = &eventArgument;
    *p = eventArgument;
}

/* Moves the target actor's linked player to the requested position, then raises the event on the actor. */
_Static_assert(sizeof(struct IntPair) == sizeof(ContactEffectStyle), "Events_RequestActorPosition payload has the size of the handler payload");
void Events_RequestActorPosition(void *source, void *target, s32 kind, CVector3 position, ContactEffectStyle positionParamsBits) {
    struct IntPair positionParams;
    __builtin_memcpy(&positionParams, &positionParamsBits, sizeof positionParams);
    s32 mode = positionParams.first;
    LevelActor *actor = (LevelActor *)target;
#if __SIZEOF_POINTER__ > 4
    (GUEST_GET(actor->controller, Player *))->requestedPosition = position;
#else
#line 250
    ((Player *)actor->controller)->requestedPosition = position;
#endif
#line 251
#if __SIZEOF_POINTER__ > 4
    Weapon_SpawnTargetPlayerFireEffect(actor, GUEST_WORD(s32, &actor->behaviorFlags), mode);
#else
#line 251
    Weapon_SpawnTargetPlayerFireEffect(actor, (s32) &actor->behaviorFlags, mode);
#endif
#line 252
}
