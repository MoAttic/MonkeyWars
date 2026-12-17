#include "PORT/STORAGE_VIEW.H"
#include "PORT/VALUE_BITS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "include_asm.h"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "TYPES.H"
#include "ENGINE/PARTICLE.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "SYSTEM/EVENTS_DELIVERCONTACTEFFECT.H"
extern char g_actorParticleScene, g_dynamicLightPool;

/* Sets an actor's field 0x14C to 1 when something is near it: a world object from g_world_AchieveUpdateresultsscreen whose field 0x174 is positive within 256 units, a player from the g_transientPlayerList list other than the actor's owner whose field 0x5E4 is positive within 256 units, or another actor of type 0xC or 0x22 from the given list within 512 units (all compared as squared distances). */








#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_transientPlayerList;
#else
#line 24
extern GUEST_PTR_FIELD(void *) g_transientPlayerList;
#define g_transientPlayerList STORAGE_VIEW(g_transientPlayerList, SharedPlayer *)
#endif
extern void Graphu64_SubtractVectors(CVector3 *out, CVector3 *a, CVector3 *b);

void Particle_MarkCrowdedActor(s32 unused, ActorParticleMarkCrowdedActor *actor, ActorParticleMarkCrowdedActor **others, s32 count) {
    CVector3 delta;
    Shared_World *world;
    SharedPlayer *player;
    s32 i;
    s32 objectCount;

    world = &g_world;
    objectCount = world->kind1Count;
    for (i = 0; i < objectCount; i++) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(world->kind1[i], struct LevelActor *)->active > 0) {
#else
#line 37
        if (world->kind1[i]->active > 0) {
#endif
#line 38
#if __SIZEOF_POINTER__ > 4
            Graphu64_SubtractVectors(&delta, &GUEST_GET(world->kind1[i], struct LevelActor *)->position0, &actor->position);
#else
#line 38
            Graphu64_SubtractVectors(&delta, &world->kind1[i]->position0, &actor->position);
#endif
#line 39
            if (delta.x * delta.x + delta.y * delta.y + delta.z * delta.z <= 65536.0f) {
                actor->crowded = 1;
                return;
            }
        }
    }
#if __SIZEOF_POINTER__ > 4
    for (player = GUEST_GET(g_transientPlayerList, SharedPlayer *); player != 0; player = GUEST_GET(player->views16E0.view16E0_1.next, SharedPlayer *)) {
#else
#line 45
    for (player = g_transientPlayerList; player != 0; player = player->views16E0.view16E0_1.next) {
#endif
#line 46
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(actor->owner, SharedPlayer *)!= player && player->views5E4.view5E4_2.health > 0) {
#else
#line 46
        if (actor->owner != player && player->views5E4.view5E4_2.health > 0) {
#endif
#line 47
            Graphu64_SubtractVectors(&delta, &player->views0.view8_4.position, &actor->position);
            if (delta.x * delta.x + delta.y * delta.y + delta.z * delta.z <= 65536.0f) {
                actor->crowded = 1;
                return;
            }
        }
    }
    for (i = 0; i < count; i++) {
        if (others[i] != actor && (others[i]->type == 12 || others[i]->type == 34)) {
            Graphu64_SubtractVectors(&delta, &others[i]->position, &actor->position);
            if (delta.x * delta.x + delta.y * delta.y + delta.z * delta.z <= 262144.0f) {
                actor->crowded = 1;
                return;
            }
        }
    }
}

#include "TYPES.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
/* Views of the SN debug records this pass reads, with their original member names: CParticle_t (0x1F8 bytes),
 * CParticleSystem_t (0xFC70), CROMParticleEffect_t (0x3C), CROMParticleImpact_t (0xC4) and CDLight_t (0x18). */
typedef struct CDLight_t CDLight_t;
typedef struct CROMParticleImpact_t {
    struct IntPair m_ImpactEventValue[14];
    u16 m_ImpactParticleType[14];
    u16 m_ImpactEventType[14];
    u16 m_ImpactSoundType[14];
} CROMParticleImpact_t;
#if __SIZEOF_POINTER__ > 4
typedef struct CROMParticleEffect_t {
    u32 m_dwFlags;
    char pad4[0x18 - 0x4];
    N64cGuestPtr m_pImpact;
    char pad1C[0x3C - 0x1C];
} CROMParticleEffect_t;
#else
#line 78
typedef struct CROMParticleEffect_t {
    u32 m_dwFlags;
    char pad4[0x18 - 0x4];
    CROMParticleImpact_t *m_pImpact;
    char pad1C[0x3C - 0x1C];
} CROMParticleEffect_t;
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct CParticle_t {
    char pad0[0x4];
    u16 m_nObjType; /* ah.ih.m_nObjType */
    char pad6[0x2];
    CVector3 m_vPos; /* ah.ih.m_vPos */
    char pad14[0x5C - 0x14];
    u32 m_dwFlags;
    char pad60[0x118 - 0x60];
    N64cGuestPtr m_pEffect;
    char pad11C[0x130 - 0x11C];
    N64cGuestPtr m_pOwnerCount;
    char pad134[0x4];
    N64cGuestPtr m_pDLight;
    char pad13C[0x4];
    f32 m_cFrame;
    char pad144[0x14C - 0x144];
    s16 m_nFrames;
    char pad14E[0x198 - 0x14E];
    f32 m_Alpha;
    char pad19C[0x1D0 - 0x19C];
    s8 m_Alignment;
    char pad1D1[0x1D9 - 0x1D1];
    u8 m_ActiveSwooshes;
    char pad1DA[0x1E4 - 0x1DA];
    N64cGuestPtr m_pActiveList;
    N64cGuestPtr m_pLast;
    N64cGuestPtr m_pNext;
    N64cGuestPtr m_pDrawLast;
    N64cGuestPtr m_pDrawNext;
} CParticle_t;
#else
#line 84
typedef struct CParticle_t {
    char pad0[0x4];
    u16 m_nObjType; /* ah.ih.m_nObjType */
    char pad6[0x2];
    CVector3 m_vPos; /* ah.ih.m_vPos */
    char pad14[0x5C - 0x14];
    u32 m_dwFlags;
    char pad60[0x118 - 0x60];
    CROMParticleEffect_t *m_pEffect;
    char pad11C[0x130 - 0x11C];
    s32 *m_pOwnerCount;
    char pad134[0x4];
    CDLight_t *m_pDLight;
    char pad13C[0x4];
    f32 m_cFrame;
    char pad144[0x14C - 0x144];
    s16 m_nFrames;
    char pad14E[0x198 - 0x14E];
    f32 m_Alpha;
    char pad19C[0x1D0 - 0x19C];
    s8 m_Alignment;
    char pad1D1[0x1D9 - 0x1D1];
    u8 m_ActiveSwooshes;
    char pad1DA[0x1E4 - 0x1DA];
    IntrusiveList *m_pActiveList;
    struct CParticle_t *m_pLast;
    struct CParticle_t *m_pNext;
    struct CParticle_t *m_pDrawLast;
    struct CParticle_t *m_pDrawNext;
} CParticle_t;
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct CParticleSystem_t {
    CParticle_t m_ParticleVars[128];
    IntrusiveList m_FreeList;
    IntrusiveList m_DrawList;
    IntrusiveList m_ActiveList[3];
    N64cGuestPtr m_pParticleData;
    N64cGuestPtr m_pLastCreatedParticle;
} CParticleSystem_t;
#else
#line 114
typedef struct CParticleSystem_t {
    CParticle_t m_ParticleVars[128];
    IntrusiveList m_FreeList;
    IntrusiveList m_DrawList;
    IntrusiveList m_ActiveList[3];
    void *m_pParticleData;
    CParticle_t *m_pLastCreatedParticle;
} CParticleSystem_t;
#endif
extern const f32 g_particleLightColorFadeScale,g_particleLightMovementDistanceSquared;
extern void Particle_Update(void *),Particle_FinishActorEffects(void *),Particle_UpdateMatrix(void *);
extern void Fx_DetachParticleSwooshes(void *,void *);
extern void Particle_SpawnChildEffect(void *,s32,s32,s32);
extern int SoundElement_PlaySoundAtPosition(s16,CVector3,s32,s32);
extern void Graphu64_SubtractVectors(CVector3 *,CVector3 *,CVector3 *);
/* Frees a particle: runs its end hook (and its swoosh teardown when it has swooshes), hands its dynamic light back to
 * g_dynamicLightPool, drops one owner count, unlinks it from its active list onto the free list and, when flagged, from the
 * draw list. */
static __inline__ void Particle_Free(CParticleSystem_t *world, CParticle_t *p) {
    Particle_FinishActorEffects(p);
    if (p->m_ActiveSwooshes) {
        Particle_UpdateMatrix(p);
        Fx_DetachParticleSwooshes(&g_actorParticleScene, p);
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(p->m_pDLight, CDLight_t *)) {
#else
#line 137
    if (p->m_pDLight) {
#endif
#if __SIZEOF_POINTER__ > 4
        Gdynlight_ReleaseLight(&g_dynamicLightPool, GUEST_PTR(GUEST_WORD(s32, GUEST_GET(p->m_pDLight, CDLight_t *)), struct RangeNode *));
#else
#line 138
        Gdynlight_ReleaseLight(&g_dynamicLightPool, GUEST_PTR(p->m_pDLight, void *));
#endif
#line 139
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(p->m_pDLight, 0);
#else
#line 139
        p->m_pDLight = 0;
#endif
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(p->m_pOwnerCount, s32 *)) {
#else
#line 141
    if (p->m_pOwnerCount) {
#endif
#if __SIZEOF_POINTER__ > 4
        --*GUEST_GET(p->m_pOwnerCount, s32 *);
#else
#line 142
        --*p->m_pOwnerCount;
#endif
    }
    p->m_dwFlags &= 0xFDFFFEFF;
#if __SIZEOF_POINTER__ > 4
    List_RemoveIntrusive(GUEST_GET(p->m_pActiveList, IntrusiveList *), p);
#else
#line 145
    List_RemoveIntrusive(p->m_pActiveList, p);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(p->m_pActiveList, 0);
#else
#line 146
    p->m_pActiveList = 0;
#endif
    List_PrependIntrusive(&world->m_FreeList, p);
    if (p->m_dwFlags & 0x01000000) {
        List_RemoveIntrusive(&world->m_DrawList, p);
    }
}
/* Steps the particle system once: marks every particle on the three active lists, then (outside a pause) advances the
 * ones in the play box (or of type 0x41E), fires the impact events of the expired ones and frees them, and lets each
 * collected type 34 particle react to the others and each type 87 particle expire the non-87 ones within range. */
void Particle_UpdateSystem(CParticleSystem_t *world) {
    CParticle_t *colliders[128];
    CParticle_t *stepped[128];
    struct IntPair value;
    CVector3 delta;
    CParticle_t *p;
    CParticle_t *node;
    CParticle_t *focus;
    CParticle_t **begin;
    CROMParticleEffect_t *effect;
    CDLight_t *light;
    s32 count;
    s32 idx;
    s32 pairCount;
    s32 i;
    s32 j;
    s32 event;
    u32 particleType;
    u32 eventType;
    u32 soundType;
    f32 savedStep;
    count = 0;
    savedStep = g_frameElapsedTime;
    for (idx = 0; idx < 3; idx++) {
#if __SIZEOF_POINTER__ > 4
        for (node = GUEST_GET((world->m_ActiveList + idx)->head, CParticle_t *); node != 0; node = GUEST_GET(node->m_pNext, struct CParticle_t *)) {
#else
#line 179
        for (node = (world->m_ActiveList + idx)->head; node != 0; node = node->m_pNext) {
#endif
#line 180
            node->m_dwFlags = (node->m_dwFlags & 0xFFEFFFFF) | 0x02000000;
            stepped[count++] = node;
        }
    }
    if (g_frontendScreenStatus.status[7] != 0 || g_world.frozen != 0) {
        return;
    }
    g_frameElapsedTime = savedStep;
    g_frameElapsedTime = savedStep * g_particleSimulationTimeScale;
    pairCount = 0;
    for (idx = 0; idx < count; idx++) {
        p = stepped[idx];
        if ((p->m_dwFlags & 0x02000100) != 0x02000100) {
            continue;
        }
        p->m_dwFlags &= 0xFFEFFF87;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(p->m_pDLight, CDLight_t *)) {
#else
#line 196
        if (p->m_pDLight) {
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(p->m_pDLight, CDLight_t *)->m_bEnabled = 0;
#else
#line 197
            p->m_pDLight->m_bEnabled = 0;
#endif
        }
        if (p->m_cFrame < (f32)p->m_nFrames && p->m_nFrames != 1 && !(p->m_dwFlags & 0x1000)) {
            if ((g_cameraVolumeBounds.max.x > p->m_vPos.x && g_cameraVolumeBounds.max.y > p->m_vPos.y && g_cameraVolumeBounds.max.z > p->m_vPos.z &&
                 g_cameraVolumeBounds.min.x <= p->m_vPos.x && g_cameraVolumeBounds.min.y <= p->m_vPos.y && g_cameraVolumeBounds.min.z <= p->m_vPos.z) ||
                p->m_nObjType == 1054) {
                Particle_Update(p);
#if __SIZEOF_POINTER__ > 4
                light = GUEST_GET(p->m_pDLight, CDLight_t *);
#else
#line 204
                light = p->m_pDLight;
#endif
                if (light) {
                    light->m_bEnabled = 1;
                    light->x = p->m_vPos.x;
                    light->y = p->m_vPos.y;
                    light->z = p->m_vPos.z;
                    light->m_ColorFade = p->m_Alpha * g_particleLightColorFadeScale;
                }
                p->m_cFrame += g_frameElapsedTime;
            } else {
                if (!(p->m_dwFlags & 0x100)) {
                    continue;
                }
                if (!(p->m_dwFlags & 0x800)) {
                    Particle_Free(world, p);
                }
            }
        } else {
#if __SIZEOF_POINTER__ > 4
            effect = GUEST_GET(p->m_pEffect, CROMParticleEffect_t *);
#else
#line 222
            effect = p->m_pEffect;
#endif
            event = Particle_HasSurfaceFlag(p) ? 12 : 10;
#if __SIZEOF_POINTER__ > 4
            particleType = GUEST_GET(effect->m_pImpact, CROMParticleImpact_t *)->m_ImpactParticleType[event];
#else
#line 224
            particleType = effect->m_pImpact->m_ImpactParticleType[event];
#endif
#if __SIZEOF_POINTER__ > 4
            eventType = GUEST_GET(effect->m_pImpact, CROMParticleImpact_t *)->m_ImpactEventType[event];
#else
#line 225
            eventType = effect->m_pImpact->m_ImpactEventType[event];
#endif
#if __SIZEOF_POINTER__ > 4
            value = GUEST_GET(effect->m_pImpact, CROMParticleImpact_t *)->m_ImpactEventValue[event];
#else
#line 226
            value = effect->m_pImpact->m_ImpactEventValue[event];
#endif
#if __SIZEOF_POINTER__ > 4
            soundType = GUEST_GET(effect->m_pImpact, CROMParticleImpact_t *)->m_ImpactSoundType[event];
#else
#line 227
            soundType = effect->m_pImpact->m_ImpactSoundType[event];
#endif
            if (eventType != 0xFFFF) {
                Events_DeliverContactEffect(p, p, eventType, -1, p->m_vPos, VALUE_BITS(ContactEffectStyle, value));
            }
            if (particleType != 0xFFFF) {
                Particle_SpawnChildEffect(p, particleType, p->m_Alignment, 1);
            }
            if (soundType != 0xFFFF) {
                SoundElement_PlaySoundAtPosition(soundType, p->m_vPos, 0, -1);
            }
            if (!(p->m_dwFlags & 0x100)) {
                continue;
            }
            if (!(p->m_dwFlags & 0x800)) {
                Particle_Free(world, p);
            }
        }
        if (p->m_dwFlags & 0x100) {
            switch (p->m_nObjType) {
            case 12:
            case 34:
            case 87:
                colliders[pairCount++] = p;
                break;
            }
        }
    }
    if (pairCount != 0) {
        begin = colliders;
        for (i = 0; i < pairCount; i++) {
            focus = begin[i];
            switch (focus->m_nObjType) {
            case 34:
#if __SIZEOF_POINTER__ > 4
                Particle_MarkCrowdedActor(GUEST_WORD(s32, world), focus, begin, pairCount);
#else
#line 260
                Particle_MarkCrowdedActor((s32)world, focus, begin, pairCount);
#endif
#line 261
                break;
            case 87:
                for (j = 0; j < pairCount; j++) {
                    p = begin[j];
                    if (p->m_nObjType != 87) {
                        Graphu64_SubtractVectors(&delta, &p->m_vPos, &focus->m_vPos);
                        if (delta.x * delta.x + delta.y * delta.y + delta.z * delta.z <= g_particleLightMovementDistanceSquared) {
                            p->m_nFrames = 1;
                        }
                    }
                }
                break;
            case 12:
                break;
            }
        }
    }
    g_frameElapsedTime = savedStep;
}

#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "gbi.h"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "particle/PARTICLE_BUILDMATRIX.H"
/* A particle on the world's render list; the list links through next. */
#if __SIZEOF_POINTER__ > 4
typedef struct DrawParticle {
    Shared_Particle particle;
    char reserved1DC[0x18];
    N64cGuestPtr next;
} DrawParticle;
#else
#line 288
typedef struct DrawParticle {
    Shared_Particle particle;
    char reserved1DC[0x18];
    struct DrawParticle *next;
} DrawParticle;
#endif
/* The particle world as the draw pass sees it: the free list, then the render list. */
typedef struct ParticleDrawWorld {
    char reserved[0xFC00];
    IntrusiveList free;
    IntrusiveList render;
} ParticleDrawWorld;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 341
extern Gfx *g_displayListCursor;
#endif
extern GUEST_PTR_FIELD(void *) g_gameplayCameraList;
#define g_gameplayCameraList STORAGE_VIEW(g_gameplayCameraList, GlobalsMenuSetOptionsSceneSelection)
#undef g_playerWeaponClassMode
extern unsigned char g_playerWeaponClassMode[];
#define g_playerWeaponClassMode STORAGE_VIEW(g_playerWeaponClassMode, s32)
extern s32 g_lightingBufferIndex;
extern float g_particleRibbonHeightScale;
extern void Geometry_SetColorDither(s32 ditherMode);
extern s32 Visdata_TestBoxAgainstFrustum(CQuatern *planes, Box *box);
extern void Particle_DrawSprite(Shared_Particle *particle, GameplayCamera *view);
extern void Fx_AddParticleRibbonSamples(ParticleRibbonStorageView *effectWorld, Shared_Particle *particle, PackedMatrixWords *matrix);
#if RAGE_NATIVE_SETTINGS
#include "gfx/n64c_lights.h"
#include "gfx/n64c_particle_lights.h"
#include "PORT/PARTICLE_PASS.H"
#include "particle/PARTICLE_BUILDMATRIX.H"
/* The pass says which particles one draw call emits and the lens it builds them with (PORT/PARTICLE_PASS.H). */
#define PARTICLE_BUILD_FOR_PASS(particle, out, camera, depth) \
    Particle_BuildMatrixFov((particle), (out), (camera), (depth), ParticlePass_FovY(pass, (camera)->fovY))

static s32 particle_is_view_weapon_effect(const Shared_Particle *particle, const GameplayCamera *view) {
    const Shared_ParticleOwner *owner;
    if (!(particle->flags & 0x400000) || view == 0 || view->mode != 0) {
        return 0;
    }
    owner = GUEST_GET(particle->owner, const Shared_ParticleOwner *);
    if (owner == 0 || !(owner->flags & 0x300000) || GUEST_GET(owner->player, const void *) == 0) {
        return 0;
    }
    return GUEST_GET(GUEST_GET(owner->player, const struct Player *)->camera, const GameplayCamera *) == view;
}
/* A shot of the player whose first person camera is drawing: its flash belongs on that player's own viewmodel. */
static s32 particle_is_shot_by_view(const Shared_Particle *particle, const GameplayCamera *view) {
    const Shared_ParticleOwner *owner;
    if (view == 0 || view->mode != 0) {
        return 0;
    }
    owner = GUEST_GET(particle->owner, const Shared_ParticleOwner *);
    if (owner == 0 || !(owner->flags & 0x300000) || GUEST_GET(owner->player, const void *) == 0) {
        return 0;
    }
    return GUEST_GET(GUEST_GET(owner->player, const struct Player *)->camera, const GameplayCamera *) == view;
}
void Particle_DrawRenderListPass(ParticleDrawWorld *world, GameplayCamera *view, ParticlePass pass) {
#else
#define PARTICLE_BUILD_FOR_PASS(particle, out, camera, depth) Particle_BuildMatrix((particle), (out), (camera), (depth))
#line 306
void Particle_DrawRenderList(ParticleDrawWorld *world, GameplayCamera *view) {
#endif
    Box box;
    CVector3 transformed;
    DrawParticle *node;
    s32 visible, built;
    f32 zScale, xyScale, xScale, maximum, height, radius;
    f32 minX, maxX, minY, maxY, minZ, maxZ;
    f32 depth;
    GameplayCamera *camera;
    u32 skipAttached;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(world->render.head)!= 0) {
#else
#line 317
    if (world->render.head != 0) {
#endif
#line 318
#if __SIZEOF_POINTER__ > 4
        gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 318
        gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetAlphaDither(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_AD_NOISE);
#else
#line 319
        gDPSetAlphaDither(g_displayListCursor++, G_AD_NOISE);
#endif
        Geometry_SetColorDither(128);
#if __SIZEOF_POINTER__ > 4
        gDPSetCycleType(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CYC_1CYCLE);
#else
#line 321
        gDPSetCycleType(g_displayListCursor++, G_CYC_1CYCLE);
#endif
#if __SIZEOF_POINTER__ > 4
        gSPGeometryMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x60400, 0);
#else
#line 322
        gSPGeometryMode(g_displayListCursor++, 0x60400, 0);
#endif
#if __SIZEOF_POINTER__ > 4
        for (node = GUEST_GET(world->render.head, DrawParticle *); node != 0; node = GUEST_GET(node->next, DrawParticle *)) {
#else
#line 323
        for (node = world->render.head; node != 0; node = node->next) {
#endif
#line 324
#if RAGE_NATIVE_SETTINGS
            /* Deployed mines, traps and waiting napalm gel shine no dynamic light, seen or not: the pool light the
             * game allocated for one is dropped from the frame Defs_SetupPointLights built. */
            if (node->particle.handle != 0 && n64c_particle_light_dark((unsigned)node->particle.inst.type)) {
                n64c_lights_drop_source((unsigned)node->particle.handle);
            }
            if (!ParticlePass_Draws(pass, ParticlePass_Splits(pass) &&
                                              particle_is_view_weapon_effect(&node->particle, view))) {
                continue;
            }
#else
#line 323
#endif
            visible = 0;
            built = node->particle.flags & 0x100000;
            if (node->particle.inst.region == 0) {
#if __SIZEOF_POINTER__ > 4
                if (!(node->particle.flags & 0x400000) && GUEST_GET(node->particle.desc, struct Shared_ParticleDesc *)->renderModel == 0) {
#else
#line 327
                if (!(node->particle.flags & 0x400000) && node->particle.desc->renderModel == 0) {
#endif
#line 328
                    zScale = node->particle.size.z;
                    xyScale = node->particle.size.y * zScale;
                    xScale = node->particle.size.x * zScale;
                    if (!(xScale <= xyScale)) xyScale = xScale;
                    maximum = zScale;
                    if (!(xyScale <= maximum)) maximum = xyScale;
                    height = maximum * g_particleRibbonHeightScale;
                    radius = height * g_particleOwnerImpactRadiusAndStrength[0];
                    minX = node->particle.inst.pos.x - radius;
                    box.min.x = minX;
                    maxX = node->particle.inst.pos.x + radius;
                    box.max.x = maxX;
                    minY = node->particle.inst.pos.y - radius;
                    box.min.y = minY;
                    maxY = node->particle.inst.pos.y + height;
                    box.max.y = maxY;
                    minZ = node->particle.inst.pos.z - radius;
                    box.min.z = minZ;
                    maxZ = node->particle.inst.pos.z + radius;
                    box.max.z = maxZ;
                    if (minX < view->clipBounds[1].x && view->clipBounds[0].x < maxX &&
                        minZ < view->clipBounds[1].z && view->clipBounds[0].z < maxZ &&
                        minY < view->clipBounds[1].y && view->clipBounds[0].y < maxY &&
                        Visdata_TestBoxAgainstFrustum(view->clipPlanes, &box)) {
                        visible = 1;
                    }
                } else visible = 1;
            }
            do {
                if (visible) {
                    if (!built) {
                        if (g_playerWeaponClassMode == 1) {
#if __SIZEOF_POINTER__ > 4
                            camera = GUEST_GET(g_gameplayCameraList.camera, GameplayCamera *);
#else
#line 360
                            camera = g_gameplayCameraList.camera;
#endif
#line 361
                            Graphu64_TransformPoint(camera->worldToView, &node->particle.inst.pos, &transformed);
                            depth = transformed.z;
                            if (depth < 0.0f) depth = -depth;
                            PARTICLE_BUILD_FOR_PASS(&node->particle, &node->particle.mtx[g_lightingBufferIndex], camera, depth);
                        } else {
                            Particle_BuildMatrix(&node->particle, &node->particle.mtx[g_lightingBufferIndex], 0, 0.0f);
                        }
                        node->particle.flags |= 0x100000;
                    }
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(node->particle.desc, struct Shared_ParticleDesc *)->renderModel != 0) Particle_DrawModel(&node->particle, view);
#else
#line 370
                    if (node->particle.desc->renderModel != 0) Particle_DrawModel(&node->particle, view);
#endif
#line 371
                    else Particle_DrawSprite(&node->particle, view);
#if RAGE_NATIVE_SETTINGS
                    {
                        /* Art-directed per-use-case particle lighting: blend particle RGB with each effect's
                         * artistic color temperature, falloff curve, wall-wrap diffuse, and shadow flag.
                         * A light the table marks FLARE decays its intensity and radius over the particle's life.
                         * A particle that holds a pool light handle and whose profile upgrades its own light
                         * replaces the light Defs_SetupPointLights added for that handle. A particle with no
                         * profile leaves its pool light as the game shines it. */
                        const Shared_Particle *sp = &node->particle;
                        const N64cParticleLight *light = n64c_particle_light((unsigned)sp->inst.type);
                        f32 lifeIntScale = 1.0f;
                        f32 lifeRadScale = 1.0f;
                        if (light != 0 && (sp->handle == 0 || light->upgrades_own != 0)) {
                            const f32 alphaNorm = sp->opacity * (1.0f / 255.0f);
                            const f32 pr = (f32)(sp->prim[0] > sp->env[0] ? sp->prim[0] : sp->env[0]) * (1.0f / 255.0f);
                            const f32 pg = (f32)(sp->prim[1] > sp->env[1] ? sp->prim[1] : sp->env[1]) * (1.0f / 255.0f);
                            const f32 pb = (f32)(sp->prim[2] > sp->env[2] ? sp->prim[2] : sp->env[2]) * (1.0f / 255.0f);
                            const f32 m = light->tint_mix;
                            const f32 inv = 1.0f - m;
                            const f32 cr = pr * inv + light->tint[0] * m;
                            const f32 cg = pg * inv + light->tint[1] * m;
                            const f32 cb = pb * inv + light->tint[2] * m;
                            if ((light->flags & N64C_LIGHT_FLARE) != 0) {
                                n64c_flare_lifetime_decay(sp->time, (f32)sp->life, &lifeIntScale, &lifeRadScale);
                            }
                            if (sp->handle != 0) {
                                n64c_lights_upgrade_source((unsigned)sp->handle,
                                                           sp->inst.pos.x, sp->inst.pos.y, sp->inst.pos.z,
                                                           light->radius * lifeRadScale, cr, cg, cb,
                                                           light->intensity * alphaNorm * lifeIntScale,
                                                           light->falloff, light->wrap, light->spec_scale, light->flags);
                            } else {
                                n64c_lights_add_ex(sp->inst.pos.x, sp->inst.pos.y, sp->inst.pos.z,
                                                   light->radius * lifeRadScale, cr, cg, cb,
                                                   light->intensity * alphaNorm * lifeIntScale,
                                                   light->falloff, light->wrap, light->spec_scale, light->flags);
                            }
                        }
                        {
                            /* A sidearm flash the weapon pass would soften to nothing also lights the shooter's own
                             * first person gun (N64C_LIGHT_VIEWMODEL), never the room or another player's view. */
                            const N64cParticleLight *flash = n64c_viewmodel_flash_light((unsigned)sp->inst.type);
                            if (flash != 0 && particle_is_shot_by_view(sp, view)) {
                                const f32 alphaNorm = sp->opacity * (1.0f / 255.0f);
                                const f32 pr = (f32)(sp->prim[0] > sp->env[0] ? sp->prim[0] : sp->env[0]) * (1.0f / 255.0f);
                                const f32 pg = (f32)(sp->prim[1] > sp->env[1] ? sp->prim[1] : sp->env[1]) * (1.0f / 255.0f);
                                const f32 pb = (f32)(sp->prim[2] > sp->env[2] ? sp->prim[2] : sp->env[2]) * (1.0f / 255.0f);
                                const f32 m = flash->tint_mix;
                                const f32 inv = 1.0f - m;
                                n64c_lights_add_ex(sp->inst.pos.x, sp->inst.pos.y, sp->inst.pos.z, flash->radius,
                                                   pr * inv + flash->tint[0] * m, pg * inv + flash->tint[1] * m,
                                                   pb * inv + flash->tint[2] * m, flash->intensity * alphaNorm,
                                                   flash->falloff, flash->wrap, flash->spec_scale, flash->flags);
                            }
                        }
                    }
#else
#line 371
#endif
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(node->particle.desc, struct Shared_ParticleDesc *)->flags & 0x100000) {
#else
#line 372
                    if (node->particle.desc->flags & 0x100000) {
#endif
#line 373
                        Particle_DrawGroundShadow(&node->particle, view);
                    }
                    if (!node->particle.drawWhenHidden || built) break;
#if __SIZEOF_POINTER__ > 4
                    skipAttached = GUEST_GET(node->particle.desc, struct Shared_ParticleDesc *)->flags & 0x10000;
#else
#line 376
                    skipAttached = node->particle.desc->flags & 0x10000;
#endif
#line 377
                } else {
                    if (!node->particle.drawWhenHidden || built) break;
                    if (g_playerWeaponClassMode == 1) {
#if __SIZEOF_POINTER__ > 4
                        camera = GUEST_GET(g_gameplayCameraList.camera, GameplayCamera *);
#else
#line 380
                        camera = g_gameplayCameraList.camera;
#endif
#line 381
                        Graphu64_TransformPoint(camera->worldToView, &node->particle.inst.pos, &transformed);
                        depth = transformed.z;
                        if (depth < 0.0f) depth = -depth;
                        PARTICLE_BUILD_FOR_PASS(&node->particle, &node->particle.mtx[g_lightingBufferIndex], camera, depth);
                    } else {
                        Particle_BuildMatrix(&node->particle, &node->particle.mtx[g_lightingBufferIndex], 0, 0.0f);
                    }
                    node->particle.flags |= 0x100000;
#if __SIZEOF_POINTER__ > 4
                    skipAttached = GUEST_GET(node->particle.desc, struct Shared_ParticleDesc *)->flags & 0x10000;
#else
#line 389
                    skipAttached = node->particle.desc->flags & 0x10000;
#endif
#line 390
                }
                if (!skipAttached) {
                    Fx_AddParticleRibbonSamples(&g_actorParticleScene, &node->particle, &node->particle.mtx[g_lightingBufferIndex]);
                }
            } while (0);
        }
#if __SIZEOF_POINTER__ > 4
        gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 396
        gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetCycleType(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CYC_2CYCLE);
#else
#line 397
        gDPSetCycleType(g_displayListCursor++, G_CYC_2CYCLE);
#endif
        Geometry_SetColorDither(0);
#if __SIZEOF_POINTER__ > 4
        gDPSetAlphaDither(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_AD_NOTPATTERN);
#else
#line 399
        gDPSetAlphaDither(g_displayListCursor++, G_AD_NOTPATTERN);
#endif
    }
}
#if RAGE_NATIVE_SETTINGS
void Particle_DrawRenderList(ParticleDrawWorld *world, GameplayCamera *view) {
    Particle_DrawRenderListPass(world, view, ParticlePass_All());
}
#endif

#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
typedef struct DraftActions827C8 {
    struct IntPair params[14]; u16 animation[14], effect[14], sound[14];
} DraftActions827C8;
#if __SIZEOF_POINTER__ > 4
typedef struct DraftModel827C8 { u8 pad[0x18]; N64cGuestPtr actions; } DraftModel827C8;
#else
#line 408
typedef struct DraftModel827C8 { u8 pad[0x18]; DraftActions827C8 *actions; } DraftModel827C8;
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct DraftActor827C8 {
    u8 pad[4]; u16 type; u8 pad6[2]; CVector3 position;
    u8 pad14[0x48]; u32 flags; u8 pad60[0xB8]; N64cGuestPtr model;
    u8 pad11C[0x10]; s32 owner; N64cGuestPtr refs; u8 pad134[4]; s32 effect;
    u8 pad13C[0x94]; s8 animation; u8 pad1D1[8]; u8 linked;
    u8 pad1DA[0xA]; N64cGuestPtr list; u8 pad1E8[4]; N64cGuestPtr next;
} DraftActor827C8;
#else
#line 409
typedef struct DraftActor827C8 {
    u8 pad[4]; u16 type; u8 pad6[2]; CVector3 position;
    u8 pad14[0x48]; u32 flags; u8 pad60[0xB8]; DraftModel827C8 *model;
    u8 pad11C[0x10]; s32 owner; s32 *refs; u8 pad134[4]; s32 effect;
    u8 pad13C[0x94]; s8 animation; u8 pad1D1[8]; u8 linked;
    u8 pad1DA[0xA]; void *list; u8 pad1E8[4]; struct DraftActor827C8 *next;
} DraftActor827C8;
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct DraftWorld827C8 { u8 pad[0xFC00]; u8 freeList[20], activeList[20], padFC28[0x14]; N64cGuestPtr actors; } DraftWorld827C8;
#else
#line 416
typedef struct DraftWorld827C8 { u8 pad[0xFC00]; u8 freeList[20], activeList[20], padFC28[0x14]; DraftActor827C8 *actors; } DraftWorld827C8;
#endif
extern void Particle_SpawnChildEffect(void *, s32, s32, s32), Particle_FinishActorEffects(void *), Particle_UpdateMatrix(void *);
extern void Fx_DetachParticleSwooshes(void *, void *);
void Particle_ReleaseOwnerEmitters(DraftWorld827C8 *world, s32 owner)
{
  DraftActor827C8 *actor;
  DraftActor827C8 *next;
  DraftActions827C8 *actions;
  DraftModel827C8 *model;
  struct IntPair params;
  s32 animation;
  s32 effect;
  s32 sound;
  s32 count = 0;
  s32 index;
#if __SIZEOF_POINTER__ > 4
  actor = GUEST_GET(world->actors, DraftActor827C8 *);
#else
#line 431
  actor = world->actors;
#endif
  while (actor)
  {
#if __SIZEOF_POINTER__ > 4
    next = GUEST_GET(actor->next, DraftActor827C8 *);
#else
#line 434
    next = actor->next;
#endif
    if (((actor->type == 1054) && (actor->flags & 0x100)) && (actor->owner == owner))
    {
#if __SIZEOF_POINTER__ > 4
      model = GUEST_GET(actor->model, DraftModel827C8 *);
#else
#line 437
      model = actor->model;
#endif
      actor->flags &= ~0x100;
      index = (Particle_HasSurfaceFlag(actor)) ? (12) : (10);
#if __SIZEOF_POINTER__ > 4
      actions = GUEST_GET(model->actions, DraftActions827C8 *);
#else
#line 440
      actions = model->actions;
#endif
      animation = actions->animation[index];
      effect = actions->effect[index];
      params = actions->params[index];
#if __SIZEOF_POINTER__ > 4
      sound = GUEST_GET(model->actions, DraftActions827C8 *)->sound[index];
#else
#line 444
      sound = model->actions->sound[index];
#endif
      if (effect != 0xFFFF)
      {
        Events_DeliverContactEffect(actor, actor, effect, -1, actor->position, VALUE_BITS(ContactEffectStyle, params));
      }
      if (animation != 0xFFFF)
      {
        Particle_SpawnChildEffect(actor, animation, actor->animation, 1);
      }
      if (sound != 0xFFFF)
      {
        SoundElement_PlaySoundAtPosition((s16) sound, actor->position, 0, -1);
      }
      actor->flags |= 0x100;
      if (actor->flags & 0x100)
      {
      if (!(actor->flags & 0x800))
      {
        Particle_FinishActorEffects(actor);
        if (actor->linked)
        {
          Particle_UpdateMatrix(actor);
          Fx_DetachParticleSwooshes(&g_actorParticleScene, actor);
        }
        if (actor->effect)
        {
#if __SIZEOF_POINTER__ > 4
          Gdynlight_ReleaseLight(&g_dynamicLightPool, GUEST_PTR(actor->effect, struct RangeNode *));
#else
#line 470
          Gdynlight_ReleaseLight(&g_dynamicLightPool, GUEST_PTR(actor->effect, void *));
#endif
#line 471
          actor->effect = 0;
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(actor->refs, s32 *))
#else
#line 473
        if (actor->refs)
#endif
        {
#if __SIZEOF_POINTER__ > 4
          --(*GUEST_GET(actor->refs, s32 *));
#else
#line 475
          --(*actor->refs);
#endif
        }
        actor->flags &= 0xFDFFFEFF;
#if __SIZEOF_POINTER__ > 4
        List_RemoveIntrusive(GUEST_GET(actor->list, void *), actor);
#else
#line 478
        List_RemoveIntrusive(actor->list, actor);
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(actor->list, 0);
#else
#line 479
        actor->list = 0;
#endif
        List_PrependIntrusive(world->freeList, actor);
        if (actor->flags & 0x1000000)
        {
          List_RemoveIntrusive(world->activeList, actor);
        }
      }
      }
      count++;
    }
    actor = next;
  }

  if (count)
  {
    SoundElement_PlayFlatSound(2330);
    SoundElement_PlayFlatSound(2330);
  }
}

#include "TYPES.H"

typedef struct EffectTable {
    struct IntPair pairs[14];
    u16 animations[14], effects[14], sounds[14];
} EffectTable;
#if __SIZEOF_POINTER__ > 4
typedef struct ActorDefinition {
    u32 flags;
    char pad04[0x14];
    N64cGuestPtr effects;
} ActorDefinition;
#else
#line 505
typedef struct ActorDefinition {
    u32 flags;
    char pad04[0x14];
    EffectTable *effects;
} ActorDefinition;
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct ParticleOwnedActor {
    char pad00[4]; u16 kind; char pad06[2];
    CVector3 position;
    char pad14[0x48]; u32 flags;
    char pad60[0xB8]; N64cGuestPtr definition;
    char pad11C[0x14]; N64cGuestPtr counter; N64cGuestPtr owner; s32 handle;
    char pad13C[0x94]; s8 channel; char pad1D1[8]; u8 linked;
    char pad1DA[0xA]; N64cGuestPtr list;
    char pad1E8[4]; N64cGuestPtr next;
} ParticleOwnedActor;
#else
#line 510
typedef struct ParticleOwnedActor {
    char pad00[4]; u16 kind; char pad06[2];
    CVector3 position;
    char pad14[0x48]; u32 flags;
    char pad60[0xB8]; ActorDefinition *definition;
    char pad11C[0x14]; s32 *counter; void *owner; s32 handle;
    char pad13C[0x94]; s8 channel; char pad1D1[8]; u8 linked;
    char pad1DA[0xA]; void *list;
    char pad1E8[4]; struct ParticleOwnedActor *next;
} ParticleOwnedActor;
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct ParticleOwnedActorWorld {
    char pad00[0xFC00]; IntrusiveList active, secondary;
    char padFC28[0x14]; N64cGuestPtr head;
} ParticleOwnedActorWorld;
#else
#line 520
typedef struct ParticleOwnedActorWorld {
    char pad00[0xFC00]; IntrusiveList active, secondary;
    char padFC28[0x14]; ParticleOwnedActor *head;
} ParticleOwnedActorWorld;
#endif
extern void Particle_SpawnChildEffect(void *, s32, s32, s32);
extern void Particle_FinishActorEffects(void *);
extern void Particle_UpdateMatrix(void *);

void Particle_RetireOwnedActors(ParticleOwnedActorWorld *world, void *owner) {
    ParticleOwnedActor *actor, *next;
    ActorDefinition *definition;
    s32 index;
    s32 animation, effect, sound;
    struct IntPair pair;
#if __SIZEOF_POINTER__ > 4
    actor = GUEST_GET(world->head, ParticleOwnedActor *);
#else
#line 534
    actor = world->head;
#endif
    while (actor != 0) {
#if __SIZEOF_POINTER__ > 4
        next = GUEST_GET(actor->next, struct ParticleOwnedActor *);
#else
#line 536
        next = actor->next;
#endif
        if ((actor->kind == 1054 || actor->kind == 1007) &&
#if __SIZEOF_POINTER__ > 4
            (actor->flags & 0x100) && GUEST_GET(actor->owner, void *) == owner) {
#else
#line 538
            (actor->flags & 0x100) && actor->owner == owner) {
#endif
#if __SIZEOF_POINTER__ > 4
            definition = GUEST_GET(actor->definition, ActorDefinition *);
#else
#line 539
            definition = actor->definition;
#endif
            index = Particle_HasSurfaceFlag(actor) ? 12 : 10;
#if __SIZEOF_POINTER__ > 4
            animation = GUEST_GET(definition->effects, EffectTable *)->animations[index];
#else
#line 541
            animation = definition->effects->animations[index];
#endif
#if __SIZEOF_POINTER__ > 4
            effect = GUEST_GET(definition->effects, EffectTable *)->effects[index];
#else
#line 542
            effect = definition->effects->effects[index];
#endif
#if __SIZEOF_POINTER__ > 4
            pair = GUEST_GET(definition->effects, EffectTable *)->pairs[index];
#else
#line 543
            pair = definition->effects->pairs[index];
#endif
#if __SIZEOF_POINTER__ > 4
            sound = GUEST_GET(definition->effects, EffectTable *)->sounds[index];
#else
#line 544
            sound = definition->effects->sounds[index];
#endif
            if (effect != 0xFFFF)
                Events_DeliverContactEffect(actor, actor, effect, -1, actor->position, VALUE_BITS(ContactEffectStyle, pair));
            if (animation != 0xFFFF)
                Particle_SpawnChildEffect(actor, animation, actor->channel, 1);
            if (sound != 0xFFFF)
                SoundElement_PlaySoundAtPosition((s16)sound, actor->position, 0, -1);
            if (actor->flags & 0x100) {
                if (!(actor->flags & 0x800)) {
                    Particle_FinishActorEffects(actor);
                    if (actor->linked) {
                        Particle_UpdateMatrix(actor);
                        Fx_DetachParticleSwooshes(&g_actorParticleScene, actor);
                    }
                    if (actor->handle) {
#if __SIZEOF_POINTER__ > 4
                        Gdynlight_ReleaseLight(&g_dynamicLightPool, GUEST_PTR(actor->handle, struct RangeNode *));
#else
#line 559
                        Gdynlight_ReleaseLight(&g_dynamicLightPool, GUEST_PTR(actor->handle, void *));
#endif
#line 560
                        actor->handle = 0;
                    }
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(actor->counter, s32 *)) --*GUEST_GET(actor->counter, s32 *);
#else
#line 562
                    if (actor->counter) --*actor->counter;
#endif
                    actor->flags &= 0xFDFFFEFF;
#if __SIZEOF_POINTER__ > 4
                    List_RemoveIntrusive(GUEST_GET(actor->list, void *), actor);
#else
#line 564
                    List_RemoveIntrusive(actor->list, actor);
#endif
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(actor->list, 0);
#else
#line 565
                    actor->list = 0;
#endif
                    List_PrependIntrusive(&world->active, actor);
                    if (actor->flags & 0x1000000)
                        List_RemoveIntrusive(&world->secondary, actor);
                }
            }
        }
        actor = next;
    }
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_PARTICLE_PARTICLE_UPDATESYSTEM_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_PARTICLE_PARTICLE_UPDATESYSTEM_C.H"
#endif
#endif
/* end of guest layout checks */
