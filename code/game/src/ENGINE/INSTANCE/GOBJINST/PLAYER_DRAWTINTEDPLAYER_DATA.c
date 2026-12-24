#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/WORLD.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/MODEL_RENDER.H"
#include "COMMON/OBJRECV5.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "TYPES.H"
#include "RENDER/GETPACKSECTION.H"
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"

/* GOBJINST_6.CPP */
/* Refreshes the actor's animation from the lookup through GameObject_DrawActorShadow and Geometry_DrawModelResource and, when the lookup's third node carries flag 0x8000, spawns a 0x94 effect at the actor scaled by its size, then clears g_menuModelFillEnabled. Adapted from Gobjinst_SpawnAnimatedModelViewEffect with its body moved into a static inline helper, the Gobjinst_DrawMaskedModel update calls added before it, the g_actorModelViewEffectConstants scale constants and the trailing g_menuModelFillEnabled clear changed. */


extern void GameObject_DrawActorShadow(char *obj, void *unused, char *info);

extern s32 Geometry_GetViewEffect(void);

extern struct Shared_Particle *Particle_GetLastSpawnedEffect(void *system);

extern f32 Gobjinst_GetActorRadius(void *actor);
extern f32 Gobjinst_GetActorHeight(void *actor);
static inline void Gobjinst_SpawnViewEffectForModel(LevelActor *actor, Lookup *lookup) {
    CVector3 position;
    struct Shared_Particle *effect;
    f32 scale;
    s32 *node;

    if (Geometry_GetViewEffect() != 0) {
        node = GetPackSection(((void *)(*((void **)(lookup->value)))), 2);
#line 36
        if ((*node != 0) &&
            (*((s32 *)GetPackSection(GetPackSection(node, 0), 0)) & 0x8000)) {
            position = actor->position0;
            position.y += Gobjinst_GetActorHeight(actor) * g_actorModelViewEffectConstants[1];
            Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, actor, actor, 0, 0, 148,
                          actor->position1, actor->rotation, position, 0, -1, 0);
            effect = Particle_GetLastSpawnedEffect(&g_world.batchSlotPool);
            if (effect != 0) {
                scale = g_actorPartsViewEffectTuning[0];
                effect->size.x = Gobjinst_GetActorRadius(actor) * scale;
                effect->size.y = Gobjinst_GetActorHeight(actor) * scale;
            }
        }
    }
}

static inline void spawn(LevelActor *actor) {
    CVector3 position;

    position = actor->position0;
    position.y += Gobjinst_GetActorHeight(actor) * g_actorPartsViewEffectTuning[1];
    Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, actor, actor, 0, 0, 148,
                  actor->position1, actor->rotation, position, 0, -1, 0);
}

void Gobjinst_DrawActorModelWithViewEffects(LevelActor *actor, void *context, Lookup *lookup) {
    s32 one;

    if (lookup->drawShadow != 0) {
        GameObject_DrawActorShadow(actor, context, lookup);
#line 66
    }
    if (lookup->drawModel != 0) {
        one = 1;
        Geometry_DrawModelResource(((void **)(lookup->value)), ((void *)(actor->animationMatrices)), one,
#line 70
                      &actor->lighting[g_lightingBufferIndex],
                      0, actor->renderPass);
        Gobjinst_SpawnViewEffectForModel(actor, lookup);
    }
    g_menuModelFillEnabled = 0;
}

void Gobjinst_DrawActorPartsWithViewEffects(LevelActor *actor, SharedPlayer *player, void *animationContext, Lookup *params) {
    struct Shared_Particle *effect;
    f32 scale;
    s32 *node;

    if (params->drawShadow != 0) {
        GameObject_DrawActorShadow(actor, animationContext, params);
    }
    if (params->drawModel != 0) {
        Geometry_DrawActorModelParts(((void **)(params->value)), player, ((void *)(actor->animationMatrices)), 1, &actor->lighting[g_lightingBufferIndex], 0, actor->renderPass);
#line 87
        if (Geometry_GetViewEffect() != 0) {
            node = GetPackSection(((void *)(*((void **)(params->value)))), 2);
#line 89
            if ((*node != 0) &&
                (*((s32 *)GetPackSection(GetPackSection(node, 0), 0)) & 0x8000)) {
                spawn(actor);
                effect = Particle_GetLastSpawnedEffect(&g_world.batchSlotPool);
                if (effect != 0) {
                    scale = g_actorBlendedViewEffectTuning[0];
                    effect->size.x = Gobjinst_GetActorRadius(actor) * scale;
                    effect->size.y = Gobjinst_GetActorHeight(actor) * scale;
                }
            }
        }
    }
    g_menuModelFillEnabled = 0;
}
