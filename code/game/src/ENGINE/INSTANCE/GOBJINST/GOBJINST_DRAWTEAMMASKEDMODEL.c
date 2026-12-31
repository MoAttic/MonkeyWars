#include "COMMON/MODEL_RENDER.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/WORLD.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/GETPACKSECTION.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "ENGINE/INSTANCE/GOBJINST/GOBJINST_DRAWTEAMMASKEDMODEL.H"
struct CacheResourceNode;
extern void Cache_MarkResourceInUse(s32 heap, struct CacheResourceNode *resource);

#include "LIGHTING/LIT_MODEL.H"
extern void GameObject_BuildLitActorResource(uintptr_t argument, struct ResourceLoadRequest *loadRequest);




extern void Cache_UnlockResource(void *, void *);
extern s32 Geometry_GetViewEffect(void);
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
extern struct Shared_Particle *Particle_GetLastSpawnedEffect(void *system);


void Gobjinst_DrawTeamMaskedModel(LevelActor *actor,
                                  struct Dest *unusedShadowContext,
                                  struct ActorRenderSettings *settings) {
    (void)unusedShadowContext;
    Lookup *params = (Lookup *)settings;

    /* A team of -1 or past the mask's bits selects no team. */
    actor->behavior.handle = actor->team >= 0 && actor->team < 31 ? (s32)(1u << (u32)actor->team) : 0;
    if (params->drawModel == 0 || params->value == 0) {
        return;
    }
    LitModel *light = Lighting_RequestLitModel(&actor->lightSerial, &actor->litModel, (void **)params->value, NULL, 0, actor,
                                               GameObject_BuildLitActorResource);
    Geometry_DrawModelResource(((void **)(params->value)), ((void *)(actor->animationMatrices)), 1, 0, light, actor->renderPass);
}
