#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/MODEL_RENDER.H"
#include "include_asm.h"
#include "SCENE/SIMPLE_INSTANCE_RECORD.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PROPGEOMETRY.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/FRUSTUM.H"
#include "TYPES.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "GAME/BUILDDIRECTIONMATRIX.H"
#include "SYSTEM/TEXTLOAD_RESETTEXTURECACHE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/WORLD.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
void *Scene_GetActorDefinition(void *world, s32 index);
void Simple_InitSimpleInstance(StaticObject *inst, CROMSimpleInstance *rec, s32 owner, char *segments) {
    CVector3 v;
    inst->state = 3;
    inst->id = rec->type;
    inst->scene = rec->visBits;
    inst->position = rec->position;
    inst->position.y = inst->position.y + 10.24f;
    inst->angle = rec->rotY * (3.1415927f / 127.0f);
    inst->scale = 0.35f;
    inst->height = 0.0f;
    inst->bounds.min.x = rec->position.x - rec->maxRadius;
    inst->bounds.min.y = rec->position.y - rec->maxRadius;
    inst->bounds.min.z = rec->position.z - rec->maxRadius;
    inst->bounds.max.x = rec->position.x + rec->maxRadius;
    inst->bounds.max.y = rec->position.y + rec->maxRadius;
    inst->bounds.max.z = rec->position.z + rec->maxRadius;
    inst->animationKey = owner;
    inst->animation = -1;
    inst->resource = 0;
    inst->resourceSize = 0;
    if (rec->variation == 0xFFFF) {
        ((inst->type) = (&g_defaultEffectDefinition.header));
    } else {
        ((inst->type) = (Scene_GetActorDefinition(&g_world, rec->variation)));
    }
    if (rec->region == 0xFFFF) {
        ((inst->room) = (0));
    } else {
        ((inst->room) = (segments + (uintptr_t)rec->region * sizeof(Node75)));
    }
    inst->flags = rec->flags | 2;
    inst->scaleTime = 0.0f;
    inst->frameDelta = 0.0f;
    inst->levelIndex = rec->id;
    v.x = inst->position.x;
    v.y = inst->position.y + Gobjinst_GetActorHeight(inst) * 0.5f;
    v.z = inst->position.z;
    inst->particleLights = g_playerModelLighting[0];
    inst->cached = 0;
}
extern void **Simpinst_RequestModelVariant(StaticObject *, s32);
extern void ScaleMatrixLocal(MatrixF *, f32, f32, f32);
extern s32 Graphu64_LimitVectorLength(CVector3 *, f32);
extern void TranslateMatrix(void *, f32, f32, f32);
extern void SwapMatrixUpForward(MatrixF *);
extern void Graphu64_ConvertMatrixToFixed(void *, void *);
extern void Simpinst_SpawnModelEffect(StaticObject *, void **);
#include "renderer/r_lights.h"
#include "renderer/r_particle_lights.h"
#include "renderer/r_interp.h"
extern int InstHdr_GetActorType(void *prop);
void Simple_DrawCachedModel(StaticObject *obj) {
    MatrixF matrix;
    void **resource;
    {
        const s32 *obj_type = ((const s32 *)(obj->type));
        if (obj_type != 0 && *obj_type == 8) {
            const R_ParticleLight *pl = R_PickupLight((unsigned)InstHdr_GetActorType(obj));
            if (pl != 0) {
                R_LightsAddEx(obj->position.x, obj->position.y + obj->height, obj->position.z,
                                   pl->radius, pl->tint[0], pl->tint[1], pl->tint[2], pl->intensity,
                                   pl->falloff, pl->wrap, pl->spec_scale, pl->flags);
            }
        }
    }
    Geometry_InvalidateMaterialKeys();
    TextLoad_ResetTextureCache();
    resource = Simpinst_RequestModelVariant(obj, obj->model);
    if (resource == 0) {
        return;
    }
    if (*((s32 *)(obj->type)) == 8) {
        BuildYawMatrix(&matrix, g_world.elapsed);
    } else {
        BuildYawMatrix(&matrix, obj->angle);
    }
    ScaleMatrixLocal(&matrix, obj->scale, obj->scale, obj->scale);
    Graphu64_LimitVectorLength(&obj->position, 20000.0f);
    TranslateMatrix(&matrix, obj->position.x, obj->position.y + obj->height, obj->position.z);
    SwapMatrixUpForward(&matrix);
    Graphu64_ConvertMatrixToFixed(&matrix, obj->matrices[g_lightingBufferIndex]);
    R_InterpGlobalRecord((uint64_t)(uintptr_t)obj, R_INTERP_SIMPLE, 0, (uint64_t)(uint32_t)obj->model,
                         (uintptr_t)obj->matrices[g_lightingBufferIndex], (const float *)&matrix, R_INTERP_FLAG_NONE);
    if (*((s32 *)(obj->type)) != 12) {
        Geometry_DrawModelResource(resource, obj->matrices[g_lightingBufferIndex], 0, obj->lights, 0, obj->material);
        if (!((uintptr_t)(obj->cached))) {
            Simpinst_SpawnModelEffect(obj, resource);
            ((obj->cached) = (void *)(uintptr_t)(1));
        }
    }
    Cache_UnlockResource(0, resource);
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
