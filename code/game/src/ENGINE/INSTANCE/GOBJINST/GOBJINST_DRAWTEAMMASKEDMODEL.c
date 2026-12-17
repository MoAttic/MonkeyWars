#include "PORT/STORAGE_VIEW.H"
#include "COMMON/MODEL_RENDER.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/SETN64_GETPACKSECTION.H"
struct CacheResourceNode;
extern void Cache_MarkResourceInUse(s32 heap, struct CacheResourceNode *resource);

extern char g_GameObject_BuildLitActorResourceAddress;
extern char s_actorLitModelResourceTag;


extern unsigned char g_actorParticleEffectSystem[];
#define g_actorParticleEffectSystem STORAGE_VIEW(g_actorParticleEffectSystem, char)

extern void GameObject_DrawActorShadow(char *obj, s32 unused, char *info);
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
    Particle_SpawnEffectGroup((struct EffectSystem *)&g_actorParticleEffectSystem, (struct EffectActor *)actor, (struct EffectActor *)actor, 0, 0, 148,
                  actor->position1, actor->rotation, position, 0, -1, 0);
}

void Gobjinst_DrawTeamMaskedModel(LevelActor *actor, s32 unusedShadowContext, Lookup *params) {
    SpawnedEffectMotionView *effect;
    f32 scale;
    s32 *node;
    void *resource;
    s32 *header;
    char *data;

    actor->mask = 1 << actor->team;
    if (params->drawShadow != 0) {
        GameObject_DrawActorShadow(actor, unusedShadowContext, params);
    }
    if (params->drawModel == 0) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    resource = Cache_RequestPairedResource(0, actor->flags2E4 | g_litGeometryResourceKeyFlags, GUEST_GET(params->value, void *), 0, 0,
#else
#line 49
    resource = Cache_RequestPairedResource(0, actor->flags2E4 | g_litGeometryResourceKeyFlags, params->value, 0, 0,
#endif
#line 50
                             actor, &g_GameObject_BuildLitActorResourceAddress, &s_actorLitModelResourceTag, 1);
    if (resource == 0) {
        return;
    }
    Cache_MarkResourceInUse(0, resource);
#line 55
#if __SIZEOF_POINTER__ > 4
    header = GUEST_GET(*(N64cGuestPtr *)resource, s32 *);
#else
#line 55
    header = *(s32 **)resource;
#endif
#line 56
    if (header[0] == 1) {
        char *object = (char *)header + header[1];

        Link_AnimateVertexColors(object, (char *)header + header[2]);
        data = object;
    } else {
        data = (char *)(header + 2);
    }
#if __SIZEOF_POINTER__ > 4
    Geometry_DrawModelResource(GUEST_GET(params->value, void **), GUEST_GET(actor->animationMatrices, void *), 1, 0, data, actor->renderPass);
#else
#line 64
    Geometry_DrawModelResource(params->value, actor->animationMatrices, 1, 0, data, actor->renderPass);
#endif
#line 65
    if (Geometry_GetViewEffect() != 0) {
#if __SIZEOF_POINTER__ > 4
        node = SetN64_GetPackSection(GUEST_GET(*GUEST_GET(params->value, N64cGuestPtr *), void *), 2);
#else
#line 66
        node = SetN64_GetPackSection(*params->value, 2);
#endif
#line 67
        if ((*node != 0) &&
            (*((s32 *)SetN64_GetPackSection(SetN64_GetPackSection(node, 0), 0)) & 0x8000)) {
            spawn(actor);
            effect = Particle_GetLastSpawnedEffect(&g_actorParticleEffectSystem);
            if (effect != 0) {
                scale = g_actorModelViewEffectScale;
                effect->radius = Gobjinst_GetActorRadius(actor) * scale;
                effect->height = Gobjinst_GetActorHeight(actor) * scale;
            }
        }
    }
#if __SIZEOF_POINTER__ > 4
    Cache_UnlockResource(0, (struct CacheResourceNode *)resource);
#else
    Cache_UnlockResource(0, resource);
#endif
}
