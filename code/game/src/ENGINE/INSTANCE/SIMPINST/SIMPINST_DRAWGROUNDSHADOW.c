#include <stddef.h>
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PROPGEOMETRY.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/MATH_HELPERS.H"
#include "COMMON/LEGACY_COLLISION_ACTOR.H"
#include "COMMON/OBJRECAT4V7.H"
#include "TYPES.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "SOUND/INSTHDR_GETACTORSHADOWRADIUS.H"
#include "PORT/GAME_FAIL.H"
#include "WORLD/SIMPINST_REFRESHMODELRESOURCEUSAGE.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "RENDER/GETPACKSECTION.H"

extern f32 g_simpleObjectViewEffectRotationAndHeight[2];




extern f32 Gobjinst_GetActorHeight(StaticObject *actor);

#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
extern void Cache_ReleaseResource(void *cache, void *resource);

#include "COMMON/SHARED_PARTICLEINSTANCE.H"
extern struct Shared_Particle *Particle_GetLastSpawnedEffect(void *system);

extern f32 Gobjinst_GetActorRadius(StaticObject *actor);

/* Places an actor's ground shadow: the shadow size is the smaller of half the vertical offset from
 * InstHdr_GetActorShadowRadius and that minus a tenth of the actor's height above its ground height at 0x40, vanishing
 * when negative; a transform is built from the actor's orientation, scaled flat by the shadow size,
 * positioned at the ground under the actor, stored as the actor's per-frame matrix and submitted through
 * Geometry_DrawIntensityMask. */


extern CQuatern Insthdr_BuildActorGroundRotation(void *);

extern void Graphu64_LimitVectorLength(CVector3 *, f32);

extern void MatrixFromQuaternion(f32 *, f32 *);

extern void ScaleMatrixLocal(f32 *, f32, f32, f32);

extern void TranslateMatrix(void *, f32, f32, f32);

extern void Graphu64_ConvertMatrixToFixed(void *, void *);

extern void Geometry_DrawIntensityMask(void *, s32, unsigned int);




extern s32 GetDirectoryEntry(s32 *, s32, s32);

extern s32 LocatePackSection(void *, s32, s32, s32 *);

extern void Cache_UnlockResource(void *, void *);

#include "RENDER/GEOMETRY_MODEL.H"




void Simpinst_SpawnModelEffect(StaticObject *actor, void **resource) {
    CVector3 position;
    CQuatern rotation;
    struct Shared_Particle *effect;
    f32 scale;

    if (Geometry_GetViewEffect() != 0 && resource != 0 && *resource != 0) {
        const uint32_t key = Geometry_ModelBlockKey(*resource);
        rotation.x = rotation.y = rotation.z = 0.0f;
        rotation.w = g_simpleObjectViewEffectRotationAndHeight[0];
        if (Geometry_ModelPartCount(key) > 0 && (Geometry_ModelPartFlags(key, 0) & 0x8000u)) {
            position = actor->position;
            position.y += Gobjinst_GetActorHeight(actor) * g_simpleObjectViewEffectRotationAndHeight[1];
            Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, actor, actor, 0, 0, 148,
                          actor->velocity, rotation, position, 0, -1, 0);
            effect = Particle_GetLastSpawnedEffect(&g_world.batchSlotPool);
            if (effect != 0) {
                scale = g_simpleObjectViewEffectScale;
                effect->size.x = Gobjinst_GetActorRadius(actor) * scale;
                effect->size.y = Gobjinst_GetActorHeight(actor) * scale;
            }
        }
    }
}

void Simpinst_DrawGroundShadow(void *actor) {
    f32 matrix[16];
    CVector3 position;
    CQuatern rotation;
    f32 ground;
    f32 height;
    f32 size;
    ground = ((LevelActor *)actor)->floorHeight;
    height = ((LevelActor *)actor)->position0.y - ground;
    if (!(RW_MIN_LT(InstHdr_GetActorShadowRadius(actor) * 0.5f, InstHdr_GetActorShadowRadius(actor) * 0.5f - height * 0.1f) < 0.0f)) {
        size = RW_MIN_LT(InstHdr_GetActorShadowRadius(actor) * 0.5f, InstHdr_GetActorShadowRadius(actor) * 0.5f - height * 0.1f);
    } else {
        size = 0.0f;
    }
    rotation = Insthdr_BuildActorGroundRotation(actor);
    position.x = ((LevelActor *)actor)->position0.x;
    position.z = ((LevelActor *)actor)->position0.z;
    position.y = ground;
    Graphu64_LimitVectorLength(&position, 20000.0f);
    MatrixFromQuaternion(&rotation.x, matrix);
    ScaleMatrixLocal(matrix, size, 1.0f, size);
    TranslateMatrix(matrix, position.x, position.y, position.z);
    Graphu64_ConvertMatrixToFixed(matrix, (char *)actor + ((size_t)g_lightingBufferIndex * 64U + offsetof(LevelActor, bounds)));
    Geometry_DrawIntensityMask((char *)actor + ((size_t)g_lightingBufferIndex * 64U + offsetof(LevelActor, bounds)), 1, 150);
}

void Simpinst_RefreshModelResourceUsage(StaticObject *staticObject) {
    void *variantDirectory;
    void **resource;
    s32 key;
    void **found;
    s32 index;

    index = staticObject->model + 0; /* promoted with its sign */
    if (index != staticObject->animation) {
        resource = (void **)Cache_RequestResource(0, staticObject->animationKey,
                                staticObject->animationKey, 24,
                                0, 0, 0, &g_simpleObjectModelResourceTagData + 4, 1);
        if (resource != 0) {
            key = GetDirectoryEntry(((s32 *)(*(void **)resource)), staticObject->animationKey, 1);
            Cache_ReleaseResource(0, (void *)resource);
            found = (void **)Cache_RequestWordCountedResource(0, &variantDirectory, key, g_simpModelsIndexText, 1);
#line 137
            if (found != 0) {
                if (*(s32 *)variantDirectory <= 0) {
                    G_Fatal("simple model directory %d holds no variant", (int)key);
                }
                const uint32_t variant = (uint32_t)(index % *(s32 *)variantDirectory);
                staticObject->resource = LocatePackSection(variantDirectory, key,
#line 139
                                                    (s32)variant,
                                                    &staticObject->resourceSize);
                Geometry_ModelKeyRegisterIndexedVariant((uint32_t)staticObject->resource, staticObject->animationKey, variant);
                staticObject->animation = index;
                Cache_ReleaseResource(0, (void *)found);
#line 143
            }
        }
    }
    if (staticObject->resource != 0) {
        resource = (void **)Cache_RequestResource(0, staticObject->resource,
                                staticObject->resource, staticObject->resourceSize,
                                0, 0, &Geometry_ExpandModelWithSentinel, g_simpModelText, 0);
    } else {
        resource = 0;
    }
    if (resource != 0) {
        Cache_UnlockResource(0, (void *)resource);
    }
}
