#include "COMMON/MODEL_RENDER.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/WORLD.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/GETPACKSECTION.H"
#include "RENDER/GEOMETRY_MODEL.H"
struct CacheResourceNode;
extern void Cache_MarkResourceInUse(s32 heap, struct CacheResourceNode *resource);

extern void GameObject_BuildLitActorResource();
extern char s_actorLitModelResourceTag;



extern void GameObject_DrawActorShadow(char *obj, void *unused, char *info);
extern void *Cache_RequestPairedResource(s32, s32, void *, void *, s32, void *, void *, void *, s32);
extern void Link_AnimateVertexColors(void *object, void *colors);

extern void Cache_UnlockResource(void *, void *);
extern s32 Geometry_GetViewEffect(void);
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
extern SpawnedEffectMotionView *Particle_GetLastSpawnedEffect(void *system);

static inline void spawn(LevelActor *actor) {
    CVector3 position;

    position = actor->position0;
    position.y += Gobjinst_GetActorHeight(actor) * g_actorModelViewEffectHeightScale;
    Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, actor, actor, 0, 0, 148,
                  actor->position1, actor->rotation, position, 0, -1, 0);
}

void Gobjinst_DrawTeamMaskedModel(LevelActor *actor, void *unusedShadowContext, Lookup *params) {
    SpawnedEffectMotionView *effect;
    f32 scale;
    s32 *node;
    void *resource;
    s32 *header;
    char *data;

    actor->behavior.handle = 1 << actor->team;
    if (params->drawShadow != 0) {
        GameObject_DrawActorShadow(actor, unusedShadowContext, params);
    }
    if (params->drawModel == 0 || params->value == 0) {
        return;
    }
    Geometry_DrawModelResource(((void **)(params->value)), ((void *)(actor->animationMatrices)), 1, 0, 0, actor->renderPass);
    if (Geometry_GetViewEffect() != 0 && *((void **)(params->value)) != 0) {
        const uint32_t key = Geometry_ModelBlockKey(*((void **)(params->value)));
        if (Geometry_ModelPartCount(key) > 0 && (Geometry_ModelPartFlags(key, 0) & 0x8000u)) {
            spawn(actor);
            effect = Particle_GetLastSpawnedEffect(&g_world.batchSlotPool);
            if (effect != 0) {
                scale = g_actorModelViewEffectScale;
                effect->radius = Gobjinst_GetActorRadius(actor) * scale;
                effect->height = Gobjinst_GetActorHeight(actor) * scale;
            }
        }
    }
}
