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
#include "COMMON/ACTOR_CALLS.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "PORT/PACK_ARMS.H"
#include "ENGINE/INSTANCE/SIMPINST/SIMPLE_DRAWCACHEDMODEL.H"
void *Scene_GetActorDefinition(void *world, s32 index);
void Simple_InitSimpleInstance(StaticObject *inst, CROMSimpleInstance *rec, s32 owner, char *segments) {
    CVector3 v;
    inst->state = 3;
    inst->id = rec->type;
    inst->scene = rec->visBits;
    inst->position = rec->position;
    inst->position.y = inst->position.y + 10.24f;
    inst->angle = (f32)rec->rotY * (3.1415927f / 127.0f);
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
    inst->flags = (__typeof__(inst->flags))((u32)rec->flags | 2U);
    inst->scaleTime = 0.0f;
    inst->frameDelta = 0.0f;
    inst->levelIndex = rec->id;
    v.x = inst->position.x;
    v.y = inst->position.y + Gobjinst_GetActorHeight(inst) * 0.5f;
    v.z = inst->position.z;
    inst->particleLights = g_playerModelLighting[0];
}
extern void **Simpinst_RequestModelVariant(StaticObject *, s32);
#include "renderer/r_lights.h"
#include "renderer/r_particle_lights.h"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "WORLD/BARREL_SPAWNACTOREFFECT_DATA.H"
#include "WORLD/CONTACT_SHADOW.H"
#include "PORT/PICKUP_LOOK.H"
/** The radius of the contact shadow of a pickup at its full scale. */
static constexpr f32 PICKUP_SHADOW_RADIUS = 36.0f, PICKUP_SCALE = 0.35f;
extern int InstHdr_GetActorType(void *prop);
void Simple_DrawCachedModel(StaticObject *obj) {
    void **resource;
    Geometry_InvalidateMaterialKeys();
    TextLoad_ResetTextureCache();
    resource = Simpinst_RequestModelVariant(obj, obj->model);
    if (resource == 0) {
        return;
    }
    Simpinst_BuildObjectTransform(obj);
    if (*((s32 *)(obj->type)) != 12) {
        Geometry_PoseOwner(obj);
        if (*((s32 *)(obj->type)) == 8) { /* a pickup, which stays readable in the dark */
            /* A pickup of a weapon may show one of a pack. */
            if (Pickup_FindPowerup(InstHdr_GetActorType(obj)) == NULL || !PackArms_DrawLying(obj, obj->lights)) {
                if (!Pickup_DrawDressed(obj)) {
                    Geometry_DrawPickupModel(resource, obj->matrices[g_lightingBufferIndex], obj->lights, obj->material);
                }
            }
            const CVector3 base = {obj->position.x, obj->position.y + obj->height, obj->position.z};
            ContactShadow_Add(base, obj->room, false, PICKUP_SHADOW_RADIUS * obj->scale / PICKUP_SCALE);
        } else {
            Geometry_DrawModelResource(resource, obj->matrices[g_lightingBufferIndex], 0, obj->lights, 0, obj->material);
        }
        Geometry_PoseOwner(NULL);
    }
    Cache_UnlockResource(0, (struct CacheResourceNode *)resource);
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
