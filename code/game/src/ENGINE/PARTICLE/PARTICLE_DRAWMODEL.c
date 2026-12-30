#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "ENGINE/GRAPHU64_MATH.H"
#include "abi.h"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"

#include "COMMON/MATH_HELPERS.H"
#include "TYPES.H"
#include "ENGINE/PARTICLE.H"
#include "particle/PARTICLE_BUILDMATRIX.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
extern void Cache_ReleaseResource(void *cache, void *resource);

extern char s_particleModelResourceTag;

extern char g_simpPartModelsIndexText;


#include "RENDER/GEOMETRY_MODEL.H"




extern s32 GetDirectoryEntry(s32 *, s32, s32);



extern s32 LocatePackSection(void *, s32, s32, s32 *);
#line 68

struct LitModel;
extern void Geometry_QueueModelInstance(void **, void *, s32, void *, struct LitModel *, s32, uint64_t caster);

extern void Cache_UnlockResource(void *, void *);
extern void *Map_ReserveEntries(s32);

void Particle_DrawModel(Shared_Particle *particle, GameplayCamera *view) {
    CVector3 delta;
    void *modelTable;
    PackedMatrixWords *matrix;
    void **resource;
    s32 key;
    void *found;
    s32 index;
    f32 amount;

    index = 0;
    if (g_gameSession.players->active.count == 1) {
        matrix = &particle->mtx[g_lightingBufferIndex];
    } else {
        matrix = ((void *)(Map_ReserveEntries(1)));
        if (matrix == 0) {
            return;
        }
        Graphu64_TransformPoint(view->worldToView, &particle->inst.pos, &delta);
        amount = delta.z;
        if (amount < 0.0f) {
            amount = -amount;
        }
        Particle_BuildMatrix(particle, matrix, view, amount);
    }

    if (particle->resource == 0) {
        resource = Cache_RequestResource(0, (u32)((EffectEntry *)(particle->desc))->rangeModeFlag,
#line 180
                                (u32)((EffectEntry *)(particle->desc))->rangeModeFlag, 24,
#line 181
                                0, 0, 0, &s_particleModelResourceTag, 1);
        if (resource != 0) {
            key = GetDirectoryEntry(((s32 *)(*(void **)resource)),
                                ((EffectEntry *)(particle->desc))->rangeModeFlag, 1);
            Cache_ReleaseResource(0, resource);
            found = Cache_RequestWordCountedResource(0, &modelTable, key, &g_simpPartModelsIndexText, 1);
#line 187
            if (found != 0) {
                const uint32_t variant = (uint32_t)(index % *(s32 *)modelTable);
                particle->resource = LocatePackSection(
                    modelTable, key, (s32)variant,
                    &particle->resourceSize);
                Geometry_ModelKeyRegisterIndexedVariant((uint32_t)particle->resource,
                                          ((EffectEntry *)(particle->desc))->rangeModeFlag, variant);
                Cache_ReleaseResource(0, found);
#line 192
            }
        }
        if (particle->resource == 0) {
            return;
        }
    }

    resource = Cache_RequestResource(0, (u32)particle->resource,
                            (u32)particle->resource, (u32)particle->resourceSize,
                            0, 0, (void *)&Geometry_ExpandModelWithSentinel, s_simpPartModelText, 1);
    if (resource != 0) {
        Geometry_QueueModelInstance(resource, matrix, 0,
                      &particle->lighting[g_lightingBufferIndex], 0, -1, (uint64_t)(uintptr_t)particle);
        Cache_UnlockResource(0, resource);
    }
}
