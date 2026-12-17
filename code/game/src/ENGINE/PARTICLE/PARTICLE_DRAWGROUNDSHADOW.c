#include "PORT/STORAGE_VIEW.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "RSP/RANDOM_DIRECTION_AND_AFFINE_MATH.H"
#include "abi.h"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "gbi.h"
#include "COMMON/GFX.H"
#include "COMMON/MATH_HELPERS.H"
#include "TYPES.H"
#include "ENGINE/PARTICLE.H"
#include "particle/PARTICLE_BUILDMATRIX.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
extern void Cache_ReleaseResource(void *cache, void *resource);

/* Draws an actor's ground shadow: probes the ground under the actor through Collision_ProbeGround_de into g_currentActorInstance, and when ground is found tilts the shadow model from g_actorMatrixPool to the ground normal, scales it by the actor's size shrinking with height above the ground, fades it with height (and with lost health for actors flagged 1), places it on the ground and draws it through Geometry_DrawIntensityMask between render-mode commands. */
extern char g_actorMatrixPool;

extern struct CollisionInfo g_defaultProbeMotionSettings;
#define g_defaultProbeMotionSettings STORAGE_VIEW(g_defaultProbeMotionSettings, char)

extern GUEST_PTR_FIELD(void *) g_currentActorInstance;
#define g_currentActorInstance STORAGE_VIEW(g_currentActorInstance, Ground)


#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 26
extern Gfx *g_displayListCursor;
#endif

extern s32 Unicol_MoveActorWithCollision(Shared_ParticleInstance *, CVector3, void *);

extern CQuatern Graphu64_BuildDirectionQuaternion(CVector3 *);

extern void MultiplyQuaternions(CQuatern *out, CQuatern *a, CQuatern *b);

extern s32 Graphu64_LimitVectorLength(CVector3 *, f32);

extern void MatrixFromQuaternion(f32 *, f32 *);

extern void ScaleMatrixLocal(f32 *, f32, f32, f32);

extern void TranslateMatrix(void *, f32, f32, f32);

extern void Graphu64_ConvertMatrixToFixed(void *, void *);

extern void Geometry_DrawIntensityMask(void *model, s32 pass, unsigned int alpha);

#undef g_playerWeaponClassMode
extern unsigned char g_playerWeaponClassMode[];
#define g_playerWeaponClassMode STORAGE_VIEW(g_playerWeaponClassMode, s32)


extern char s_particleModelResourceTag;

extern char g_simpPartModelsIndexText;

extern const char s_simpPartModelText[16];
#define s_simpPartModelText STORAGE_VIEW(s_simpPartModelText, char)

extern char g_simpleModelResourceCallbackAddress;




extern s32 SetN64_GetDirectoryEntry(s32 *, s32, s32);


extern void *Cache_RequestWordCountedResource(s32, void **, s32, void *, s32);

extern s32 SetN64_LocatePackSection(void *, s32, s32, s32 *);
#line 68

extern void Geometry_QueueModelInstance(void **, void *, s32, void *, void *, s32);

extern void Cache_UnlockResource(void *, void *);
extern int Map_ReserveEntries(void *, s32);

void Particle_DrawGroundShadow(Shared_Particle *actor, GameplayCamera *view) {
    f32 matrix[16];
    CVector3 point;
    CQuatern rotation;
    CQuatern tilt;
    CQuatern roll;
    Shared_ParticleInstance probe;
    void *model;
    Ground *ground;
    f32 angle;
    f32 height;
    f32 alpha;
    f32 size;
    f32 health;
    f32 floor;
    f32 shrink;

    model = GUEST_PTR(Map_ReserveEntries(&g_actorMatrixPool, 1), void *);
    if (model == 0) {
        return;
    }
    probe = actor->inst;
    probe.velocity.x = 0.0f;
    probe.velocity.y = 0.0f;
    probe.velocity.z = 0.0f;
    probe.pos.y += 10.24f;
    point.x = probe.pos.x;
    point.y = probe.pos.y - 102400.0f;
    point.z = probe.pos.z;
    Unicol_MoveActorWithCollision(&probe, point, &g_defaultProbeMotionSettings);
    ground = &g_currentActorInstance;
    if (ground->found == 0) {
        return;
    }
    angle = 0.78539824f;
    tilt = Graphu64_BuildDirectionQuaternion(&ground->normal);
    roll.x = g_turretAimSine = Gu_Sinf(angle);
    roll.y = 0.0f;
    roll.z = 0.0f;
    roll.w = Math_Cosf(angle);
    MultiplyQuaternions(&rotation, &roll, &tilt);
    floor = ground->height;
    height = actor->inst.pos.y - floor;
    alpha = ((RW_MIN(200.0f - height * 0.30517578f, 255.0f)) < (0.0f) ? (0.0f) : (RW_MIN(200.0f - height * 0.30517578f, 255.0f)));
    size = actor->size.z * 7.68f;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(actor->desc, struct Shared_ParticleDesc *)->renderModel != 0) {
#else
#line 117
    if (actor->desc->renderModel != 0) {
#endif
#line 118
        size *= 8.0f;
    }
#if __SIZEOF_POINTER__ > 4
    size *= GUEST_GET(GUEST_GET(actor->desc, struct Shared_ParticleDesc *)->scaling, struct Shared_ParticleScaling *)->shadowScale;
#else
#line 120
    size *= actor->desc->scaling->shadowScale;
#endif
#line 121
    shrink = height * 0.1f;
    size = ((({ f32 _m = (size - shrink); if (!(_m <= (size))) _m = (size); _m; })) < (0.0f) ? (0.0f) : (({ f32 _m = (size - shrink); if (!(_m <= (size))) _m = (size); _m; })));
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(actor->desc, struct Shared_ParticleDesc *)->flags & 1) {
#else
#line 123
    if (actor->desc->flags & 1) {
#endif
#line 124
        health = actor->life;
        if (0.0f < health) {
            alpha *= (health - actor->time) / health;
        }
    }
    point.x = actor->inst.pos.x;
    point.z = actor->inst.pos.z;
    point.y = floor;
    Graphu64_LimitVectorLength(&point, 20000.0f);
    MatrixFromQuaternion(&rotation, matrix);
    ScaleMatrixLocal(matrix, size, 1.0f, size);
    TranslateMatrix(matrix, point.x, point.y, point.z);
    Graphu64_ConvertMatrixToFixed(matrix, model);
    {
#if __SIZEOF_POINTER__ > 4
        Gfx *cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 138
        Gfx *cmd = g_displayListCursor++;
#endif
        gDPPipeSync(cmd);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 140
        cmd = g_displayListCursor++;
#endif
        gDPSetCycleType(cmd, G_CYC_2CYCLE);
    }
    Geometry_DrawIntensityMask(model, 1, (u32)alpha);
    {
#if __SIZEOF_POINTER__ > 4
        Gfx *cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 145
        Gfx *cmd = g_displayListCursor++;
#endif
        gDPPipeSync(cmd);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 147
        cmd = g_displayListCursor++;
#endif
        gDPSetCycleType(cmd, G_CYC_1CYCLE);
    }
}

void Particle_DrawModel(Shared_Particle *particle, GameplayCamera *view) {
    CVector3 delta;
    void *modelTable;
    PackedMatrixWords *matrix;
    void **resource;
    s32 key;
    s32 found;
    s32 index;
    f32 amount;

    index = 0;
    if (g_playerWeaponClassMode == 1) {
        matrix = &particle->mtx[g_lightingBufferIndex];
    } else {
        matrix = GUEST_PTR(Map_ReserveEntries(&g_actorMatrixPool, 1), void *);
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
#if __SIZEOF_POINTER__ > 4
        resource = Cache_RequestResource(0, GUEST_GET(particle->desc, struct Shared_ParticleDesc *)->renderModel,
#else
#line 179
        resource = Cache_RequestResource(0, particle->desc->renderModel,
#endif
#line 180
#if __SIZEOF_POINTER__ > 4
                                GUEST_GET(particle->desc, struct Shared_ParticleDesc *)->renderModel, 24,
#else
#line 180
                                particle->desc->renderModel, 24,
#endif
#line 181
                                0, 0, 0, &s_particleModelResourceTag, 1);
        if (resource != 0) {
#if __SIZEOF_POINTER__ > 4
            key = SetN64_GetDirectoryEntry(GUEST_GET(*(N64cGuestPtr *)resource, s32 *),
                                GUEST_GET(particle->desc, struct Shared_ParticleDesc *)->renderModel, 1);
            Cache_ReleaseResource(0, resource);
            found = GUEST_WORD(s32, Cache_RequestWordCountedResource(0, &modelTable, key, &g_simpPartModelsIndexText, 1));
#else
#line 183
            key = SetN64_GetDirectoryEntry(*resource,
                                particle->desc->renderModel, 1);
            Cache_ReleaseResource(0, resource);
            found = GUEST_WORD(int, Cache_RequestWordCountedResource(0, &modelTable, key, &g_simpPartModelsIndexText, 1));
#endif
#line 187
            if (found != 0) {
                particle->resource = SetN64_LocatePackSection(
#if __SIZEOF_POINTER__ > 4
                    modelTable, key, index % *(s32 *)modelTable,
                    &particle->resourceSize);
                Cache_ReleaseResource(0, GUEST_PTR(found, void *));
#else
#line 189
                    GUEST_PTR(modelTable, void *), key, index % *(s32 *)modelTable,
                    &particle->resourceSize);
                Cache_ReleaseResource(0, (void *)found);
#endif
#line 192
            }
        }
        if (particle->resource == 0) {
            return;
        }
    }

    resource = Cache_RequestResource(0, particle->resource,
                            particle->resource, particle->resourceSize,
                            0, 0, &g_simpleModelResourceCallbackAddress, &s_simpPartModelText, 1);
    if (resource != 0) {
        Geometry_QueueModelInstance(resource, matrix, 0,
                      &particle->lighting[g_lightingBufferIndex], 0, -1);
        Cache_UnlockResource(0, resource);
    }
}
