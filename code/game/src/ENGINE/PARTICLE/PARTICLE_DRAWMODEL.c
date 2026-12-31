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
#include "particle/PARTICLE_SHOOTER.H"
#include "particle/MINE_LAMP.H"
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
extern s32 Scene_GetIndexedModelResource(Shared_World *world, s32 type);

/** Tells whether a particle is a PFM Mine on the ground: 1078 as it arms and 1035 armed. */
static bool particle_is_placed_mine(const Shared_Particle *particle) {
    return particle->inst.type == 1035 || particle->inst.type == 1078;
}

/**
 * Finds the pack section of a model.
 *
 * @param model Number of the model in the cartridge.
 * @param section Receives the section. It keeps its value while the tables of the model are not resident.
 * @param size Receives the size of the section.
 */
static void particle_model_section(s32 model, s32 *section, s32 *size) {
    void *modelTable;
    void **resource = (void **)Cache_RequestResource(0, (u32)model, (u32)model, 24, 0, 0, 0, &s_particleModelResourceTag, 1);
    if (resource == 0) {
        return;
    }
    const s32 key = GetDirectoryEntry(((s32 *)(*(void **)resource)), model, 1);
    Cache_ReleaseResource(0, (void *)resource);
    void *found = (void *)Cache_RequestWordCountedResource(0, &modelTable, key, &g_simpPartModelsIndexText, 1);
    if (found != 0) {
        *section = LocatePackSection(modelTable, key, 0, size);
        Geometry_ModelKeyRegisterIndexedVariant((uint32_t)*section, model, 0);
        Cache_ReleaseResource(0, found);
    }
}

void Particle_DrawModel(Shared_Particle *particle, GameplayCamera *view) {
    CVector3 delta;
    PackedMatrixWords *matrix;
    void **resource;
    s32 section = 0;
    s32 size = 0;
    f32 amount;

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

    if (particle_is_placed_mine(particle)) {
        /* Each view of a split screen sees its own lamp, so the particle keeps no section for a mine. */
        const struct SharedPlayer *owner = Particle_Shooter(particle);
        const bool own = owner != 0 && ((const GameplayCamera *)(owner->view)) == view;
        particle_model_section(Scene_GetIndexedModelResource(&g_world, own ? MINE_LAMP_GREEN : MINE_LAMP_RED), &section,
                               &size);
    } else {
        if (particle->resource == 0) {
            particle_model_section((s32)((EffectEntry *)(particle->desc))->rangeModeFlag, &particle->resource,
                                   &particle->resourceSize);
        }
        section = particle->resource;
        size = particle->resourceSize;
    }
    if (section == 0) {
        return;
    }

    resource = (void **)Cache_RequestResource(0, (u32)section, (u32)section, (u32)size,
                            0, 0, (void *)&Geometry_ExpandModelWithSentinel, s_simpPartModelText, 1);
    if (resource != 0) {
        Geometry_QueueModelInstance(resource, matrix, 0,
                      &particle->lighting[g_lightingBufferIndex], 0, -1, (uint64_t)(uintptr_t)particle);
        Cache_UnlockResource(0, (void *)resource);
    }
}
