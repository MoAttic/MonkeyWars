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

#include "LIGHTING/LIT_MODEL.H"
extern void GameObject_BuildLitActorResource(uintptr_t argument, struct ResourceLoadRequest *loadRequest);



extern void GameObject_DrawActorShadow(char *obj, void *unused, char *info);

extern void Cache_UnlockResource(void *, void *);
extern s32 Geometry_GetViewEffect(void);
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
extern struct Shared_Particle *Particle_GetLastSpawnedEffect(void *system);

static inline void spawn(LevelActor *actor) {
    CVector3 position;

    position = actor->position0;
    position.y += Gobjinst_GetActorHeight(actor) * g_actorModelViewEffectHeightScale;
    Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, actor, actor, 0, 0, 148,
                  actor->position1, actor->rotation, position, 0, -1, 0);
}

void Gobjinst_DrawTeamMaskedModel(LevelActor *actor,
                                  struct Dest *unusedShadowContext,
                                  struct ActorRenderSettings *settings) {
    Lookup *params = (Lookup *)settings;
    struct Shared_Particle *effect;
    f32 scale;
    s32 *node;
    void *resource;
    s32 *header;
    char *data;

    /* A team of -1 or past the mask's bits selects no team. */
    actor->behavior.handle = actor->team >= 0 && actor->team < 31 ? (s32)(1u << (u32)actor->team) : 0;
    if (params->drawShadow != 0) {
        GameObject_DrawActorShadow(actor, unusedShadowContext, params);
    }
    if (params->drawModel == 0 || params->value == 0) {
        return;
    }
    LitModel *light = Lighting_RequestLitModel(&actor->lightSerial, &actor->litModel, params->value, NULL, 0, actor,
                                               GameObject_BuildLitActorResource);
    Geometry_DrawModelResource(((void **)(params->value)), ((void *)(actor->animationMatrices)), 1, 0, light, actor->renderPass);
    if (Geometry_GetViewEffect() != 0 && *((void **)(params->value)) != 0) {
        const uint32_t key = Geometry_ModelBlockKey(*((void **)(params->value)));
        if (Geometry_ModelPartCount(key) > 0 && (Geometry_ModelPartFlags(key, 0) & 0x8000u)) {
            spawn(actor);
            effect = Particle_GetLastSpawnedEffect(&g_world.batchSlotPool);
            if (effect != 0) {
                scale = g_actorModelViewEffectScale;
                effect->size.x = Gobjinst_GetActorRadius(actor) * scale;
                effect->size.y = Gobjinst_GetActorHeight(actor) * scale;
            }
        }
    }
}
