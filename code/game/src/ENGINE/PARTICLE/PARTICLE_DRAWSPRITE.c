#include "PORT/STORAGE_VIEW.H"
#include "ANIM/ANIMATION_FRAME.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "gbi.h"
#include "TYPES.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "particle/PARTICLE_BUILDMATRIX.H"




struct Shared_AnimInfo;

/* Draws one particle for a view: fades particles hidden behind geometry in or out, blends its colours towards the
 * descriptor's targets (greyscale for views that ask for it), picks the animation frame, builds its matrix (once per
 * frame for a shared camera, per view otherwise), selects the texture and render mode, works out its alpha from life,
 * fade-in, fade-out and distance from the view, and emits the colour and draw commands. */

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 22
extern Gfx *g_displayListCursor;
#endif
#include "COMMON/DISPLAY.H"
extern float g_frameElapsedTime;
extern s32 g_lightingBufferIndex;
extern struct CollisionInfo g_defaultProbeMotionSettings;
#define g_defaultProbeMotionSettings STORAGE_VIEW(g_defaultProbeMotionSettings, char)
#undef g_playerWeaponClassMode
extern unsigned char g_playerWeaponClassMode[];
#define g_playerWeaponClassMode STORAGE_VIEW(g_playerWeaponClassMode, s32)
extern GUEST_PTR_FIELD(void *) g_gameplayCameraList;
#define g_gameplayCameraList STORAGE_VIEW(g_gameplayCameraList, GlobalsMenuSetOptionsSceneSelection)

extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, s32)

extern unsigned char g_particleSpriteVertices[];
#define g_particleSpriteVertices STORAGE_VIEW(g_particleSpriteVertices, char)

void *Textload_RequestTextureVariation(s32 *, s32);
void Textload_ReadTextureAnimationInfo(void *, struct Shared_AnimInfo *);
#if defined(VERSION_US_REV1)
void Textload_LoadTextureFrameTiles(s32 *, void *, s32, s32, s32, s32, s32, s32, s32);
#else
void Textload_LoadTextureFrame(s32 *, void *, s32, s32, s32, s32, s32, s32, s32);
#endif
Shared_ParticleInstance *Gsky_FindScreenMessage(GameplayCamera *);
s32 Unicol_MoveActorWithCollision(Shared_ParticleInstance *, CVector3, void *);
int Map_ReserveEntries(void *, s32);
void Geometry_SetCombineMode(u32);
s32 Geometry_SetModePreset(s32);
void Cache_UnlockResource(void *, void *);
s32 Graphu64_NextRandom(void);

static inline s32 Particle_IsSpriteOccluded(Shared_Particle *particle, GameplayCamera *view) {
    Shared_ParticleInstance *inst;
    s32 hit;

    inst = Gsky_FindScreenMessage(view);
    if (inst != 0 && view->bobSuppressed == 0) {
        Shared_ParticleInstance saved;
        saved = *inst;
        inst->pos = view->position;
        hit = Unicol_MoveActorWithCollision(inst, particle->inst.pos, &g_defaultProbeMotionSettings);
        *inst = saved;
    } else {
        Shared_ParticleInstance probe;
        probe = particle->inst;
        probe.pos = view->position;
        hit = Unicol_MoveActorWithCollision(&probe, particle->inst.pos, &g_defaultProbeMotionSettings);
    }
    return hit;
}

static inline s32 Particle_GetSpriteViewMode(Shared_Particle *particle) {
    s32 mode = 0;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(particle->desc, struct Shared_ParticleDesc *)->flags & 0x2000000) {
#else
#line 72
    if (particle->desc->flags & 0x2000000) {
#endif
#line 73
        if (particle->flags & 2) {
            mode = 2;
        } else if (g_particleSpriteViewMode == 2) {
            mode = 1;
        }
    }
    return mode;
}

static inline s32 Particle_GetNonnegativeScaledSpriteSize(f32 value, f32 div) {
    return (value < 0.0f) ? 0 : (s32)((s32)value / div);
}

static inline f32 lesser(f32 a, f32 b) { return a > b ? b : a; }
static inline f32 greater(f32 a, f32 b) { return a < b ? b : a; }

#if __SIZEOF_POINTER__ > 4
/* The sprite quad as a native draw (render/native_model.h, render/native_queue.h). */
extern void native_view_modelview(const void *record);
extern void native_material_scale(unsigned int scale_s, unsigned int scale_t);
extern void native_material_prim(unsigned int r, unsigned int g, unsigned int b, unsigned int a);
extern void native_material_env(unsigned int r, unsigned int g, unsigned int b, unsigned int a);
extern unsigned long long native_model_submit_vertices(const void *records, unsigned int count,
                                                       const unsigned short *indices, unsigned int index_count);
extern void native_queue_draw(const void *at, unsigned long long id);
#endif
void Particle_DrawSprite(Shared_Particle *particle, GameplayCamera *view) {
    struct Shared_AnimInfo info;
    u8 env[3];
    u8 prim[3];
    CVector3 viewPos;
    void *model;
    struct Shared_ParticleDesc *desc;
    void *mtx;
    f32 fade;
    f32 ratio;
    f32 dist;
    s32 hit;
    s32 alpha;
    s8 duration;
    s32 mode;
    s32 frame;
    s32 time;
    s32 textured;
    s32 shiftS;
    s32 shiftT;
    s32 sum;
    s16 gray;
    u8 *envTo;
    u8 *primTo;
    u8 *envFrom;
    u8 *primFrom;

#if __SIZEOF_POINTER__ > 4
    if (g_displayListCapacityUsRev1 - (GUEST_WORD(u32, GUEST_GET(g_displayListCursor, Gfx *)) - (u32)GUEST_GET(g_gameSession.ring.current, Frame *)->commands) / sizeof(Gfx) < 3000) {
#else
#line 116
    if (g_displayListCapacityUsRev1 - ((u32)g_displayListCursor - (u32)g_gameSession.ring.current->commands) / sizeof(Gfx) < 3000) {
#endif
#line 117
        return;
    }
    if (particle->time < 0.0f) {
        return;
    }
    model = Textload_RequestTextureVariation(&particle->model, -1);
    if (model == 0) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    desc = GUEST_GET(particle->desc, struct Shared_ParticleDesc *);
#else
#line 126
    desc = particle->desc;
#endif
#line 127
    if ((desc->flags & 0x80000) && desc->playback == 1) {
        if (particle->inst.type != 96) {
            particle->time = 0.0f;
        }
        hit = Particle_IsSpriteOccluded(particle, view);
        if (!hit) {
            fade = particle->opacity + g_frameElapsedTime * 128.0f;
            alpha = (fade > 255.0f) ? 255 : (s32)fade;
        } else {
            fade = particle->opacity - g_frameElapsedTime * 128.0f;
            alpha = (fade < 0.0f) ? 0 : (s32)fade;
        }
        particle->opacity = alpha;
        if (alpha == 0.0f) {
            Cache_UnlockResource(0, model);
            return;
        }
    }

    particle->flags |= 8 << view->index;
    particle->alpha = 255.0f;
    ratio = particle->time / particle->life > 1.0f ? 1.0f : particle->time / particle->life;
    primFrom = particle->prim;
    envFrom = particle->env;
#if __SIZEOF_POINTER__ > 4
    primTo = GUEST_GET(desc->colors, struct Shared_ParticleColors *)->prim;
#else
#line 151
    primTo = desc->colors->prim;
#endif
#line 152
#if __SIZEOF_POINTER__ > 4
    envTo = GUEST_GET(desc->colors, struct Shared_ParticleColors *)->env;
#else
#line 152
    envTo = desc->colors->env;
#endif
#line 153
    env[0] = (u32)((((envTo[0] - envFrom[0]) * ratio + envFrom[0]) > 255.0f ? 255.0f : ((envTo[0] - envFrom[0]) * ratio + envFrom[0])) < 0.0f ? 0.0f : (((envTo[0] - envFrom[0]) * ratio + envFrom[0]) > 255.0f ? 255.0f : ((envTo[0] - envFrom[0]) * ratio + envFrom[0])));
    env[1] = (u32)((((envTo[1] - envFrom[1]) * ratio + envFrom[1]) > 255.0f ? 255.0f : ((envTo[1] - envFrom[1]) * ratio + envFrom[1])) < 0.0f ? 0.0f : (((envTo[1] - envFrom[1]) * ratio + envFrom[1]) > 255.0f ? 255.0f : ((envTo[1] - envFrom[1]) * ratio + envFrom[1])));
    env[2] = (u32)((((envTo[2] - envFrom[2]) * ratio + envFrom[2]) > 255.0f ? 255.0f : ((envTo[2] - envFrom[2]) * ratio + envFrom[2])) < 0.0f ? 0.0f : (((envTo[2] - envFrom[2]) * ratio + envFrom[2]) > 255.0f ? 255.0f : ((envTo[2] - envFrom[2]) * ratio + envFrom[2])));
    prim[0] = (u32)((((primTo[0] - primFrom[0]) * ratio + primFrom[0]) > 255.0f ? 255.0f : ((primTo[0] - primFrom[0]) * ratio + primFrom[0])) < 0.0f ? 0.0f : (((primTo[0] - primFrom[0]) * ratio + primFrom[0]) > 255.0f ? 255.0f : ((primTo[0] - primFrom[0]) * ratio + primFrom[0])));
    prim[1] = (u32)((((primTo[1] - primFrom[1]) * ratio + primFrom[1]) > 255.0f ? 255.0f : ((primTo[1] - primFrom[1]) * ratio + primFrom[1])) < 0.0f ? 0.0f : (((primTo[1] - primFrom[1]) * ratio + primFrom[1]) > 255.0f ? 255.0f : ((primTo[1] - primFrom[1]) * ratio + primFrom[1])));
    prim[2] = (u32)((((primTo[2] - primFrom[2]) * ratio + primFrom[2]) > 255.0f ? 255.0f : ((primTo[2] - primFrom[2]) * ratio + primFrom[2])) < 0.0f ? 0.0f : (((primTo[2] - primFrom[2]) * ratio + primFrom[2]) > 255.0f ? 255.0f : ((primTo[2] - primFrom[2]) * ratio + primFrom[2])));

    if (view->monochrome != 0) {
        gray = env[0] + env[1] + env[2];
        gray /= 12;
        env[0] = gray * 2;
        env[1] = 0;
        env[2] = 0;
        gray = prim[0] + prim[1] + prim[2];
        gray /= 12;
        prim[0] = gray * 2;
        prim[1] = gray * 3;
        prim[2] = 0;
    }

    mode = Particle_GetSpriteViewMode(particle);
    Textload_ReadTextureAnimationInfo(model, &info);
    frame = particle->frame;
    time = particle->time;
    switch (desc->playback) {
        case 0:
            if (frame >= info.count - 1) {
                time = particle->life;
                frame = info.count - 1;
                particle->time = time;
            }
            break;
        case 1:
            if (frame >= info.count) {
                frame = info.count - 1;
            }
            break;
        case 2:
            frame %= info.count;
            break;
        case 3:
            if (info.count * 2 - 2 > 0) {
                frame %= info.count * 2 - 2;
            } else {
                frame = 0;
            }
            if (frame >= info.count) {
                frame = (info.count * 2 - 2) - frame;
            }
            break;
        case 4:
            frame = Graphu64_NextRandom() % info.count;
            break;
        case 5:
            if (particle->fixedSpriteFrame == -1) {
                particle->fixedSpriteFrame = Graphu64_NextRandom() % info.count;
            }
            frame = particle->fixedSpriteFrame;
            break;
    }

    if (!(particle->flags & 0x100000)) {
        if (g_playerWeaponClassMode == 1) {
#if __SIZEOF_POINTER__ > 4
            GameplayCamera *camera = GUEST_GET(g_gameplayCameraList.camera, GameplayCamera *);
#else
#line 216
            GameplayCamera *camera = g_gameplayCameraList.camera;
#endif
#line 217
            CVector3 local;
            f32 depth;
            Graphu64_TransformPoint(camera->worldToView, &particle->inst.pos, &local);
            depth = local.z;
            if (depth < 0.0f) {
                depth = -depth;
            }
            Particle_BuildMatrix(particle, &particle->mtx[g_lightingBufferIndex], camera, depth);
        } else {
            Particle_BuildMatrix(particle, &particle->mtx[g_lightingBufferIndex], 0, 0.0f);
        }
        particle->spriteFrame = frame;
        particle->flags |= 0x100000;
    }
    Graphu64_TransformPoint(view->worldToView, &particle->inst.pos, &viewPos);
    dist = viewPos.z;
    if (dist < 0.0f) {
        dist = -dist;
    }
    if (g_playerWeaponClassMode == 1) {
#if __SIZEOF_POINTER__ > 4
        native_view_modelview(&particle->mtx[g_lightingBufferIndex]);
        gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), &particle->mtx[g_lightingBufferIndex], G_MTX_LOAD);
#else
#line 237
        gSPMatrix(g_displayListCursor++, &particle->mtx[g_lightingBufferIndex], G_MTX_LOAD);
#endif
    } else {
        mtx = GUEST_PTR(Map_ReserveEntries(&g_actorMatrixPool, 1), void *);
        if (mtx == 0) {
            Cache_UnlockResource(0, model);
            return;
        }
        Particle_BuildMatrix(particle, mtx, view, dist);
#if __SIZEOF_POINTER__ > 4
        native_view_modelview(mtx);
        gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), GUEST_WORD(u32, mtx), G_MTX_LOAD);
#else
#line 245
        gSPMatrix(g_displayListCursor++, (u32)mtx, G_MTX_LOAD);
#endif
#line 246
    }

    textured = particle->flags & 0x800000;
#if __SIZEOF_POINTER__ > 4
    shiftS = 1 << (((desc->flags & 0x100) ? 7 : 6) + GUEST_GET(info.frame, struct Shared_AnimFrame *)->shiftS);
#else
#line 249
    shiftS = 1 << (((desc->flags & 0x100) ? 7 : 6) + info.frame->shiftS);
#endif
#line 250
#if __SIZEOF_POINTER__ > 4
    shiftT = 1 << (((desc->flags & 0x200) ? 7 : 6) + GUEST_GET(info.frame, struct Shared_AnimFrame *)->shiftT);
#else
#line 250
    shiftT = 1 << (((desc->flags & 0x200) ? 7 : 6) + info.frame->shiftT);
#endif
#line 251
#if defined(VERSION_US_REV1)
    Textload_LoadTextureFrameTiles(&particle->model, model, frame, 0, shiftS, shiftT, 1, 1, 0);
#else
    Textload_LoadTextureFrame(&particle->model, model, frame, 0, shiftS, shiftT, 1, 1, 0);
#endif
#if __SIZEOF_POINTER__ > 4
    switch (GUEST_GET(info.frame, struct Shared_AnimFrame *)->kind) {
#else
#line 256
    switch (info.frame->kind) {
#endif
#line 257
        case 0:
        case 1:
            Geometry_SetCombineMode(24);
            break;
        case 3:
            Geometry_SetCombineMode(29);
            break;
    }
    if (textured) {
        Geometry_SetModePreset(15);
        {
#if __SIZEOF_POINTER__ > 4
            { native_material_scale((unsigned int)shiftS, (unsigned int)shiftT); gSPTextureL(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), shiftS, shiftT, 0, 0xFF, 0, G_ON); }
#else
#line 268
            gSPTextureL(g_displayListCursor++, shiftS, shiftT, 0, 0xFF, 0, G_ON);
#endif
        }
#if __SIZEOF_POINTER__ > 4
    } else if ((desc->flags & 0x400) && GUEST_GET(desc->fade, struct Shared_ParticleFade *)->modeSelector != 4) {
#else
#line 270
    } else if ((desc->flags & 0x400) && desc->fade->modeSelector != 4) {
#endif
#line 271
        Geometry_SetModePreset(15);
    } else if (desc->flags & 0x4000) {
        Geometry_SetModePreset(!(g_gameSettings & 0x200) ? 13 : 17);
    } else {
        Geometry_SetModePreset((g_gameSettings & 0x200) ? 18 : 19);
    }

    alpha = 0xFF;
    if ((desc->flags & 1) && particle->life > 0) {
        alpha = (particle->life - time) * 255.0f / particle->life;
    }
#if __SIZEOF_POINTER__ > 4
    duration = GUEST_GET(desc->fade, struct Shared_ParticleFade *)->fadeIn;
#else
#line 282
    duration = desc->fade->fadeIn;
#endif
#line 283
    if (duration != -1 && time < duration) {
        alpha = alpha * (time + 1.0f) / (duration + 1.0f);
    }
#if __SIZEOF_POINTER__ > 4
    duration = GUEST_GET(desc->fade, struct Shared_ParticleFade *)->fadeOut;
#else
#line 286
    duration = desc->fade->fadeOut;
#endif
#line 287
    if (duration != -1) {
        f32 left = particle->life - time;
        if ((left < 0.0f ? 0.0f : left) < duration) {
            alpha = Particle_GetNonnegativeScaledSpriteSize(alpha * (particle->life - time), duration + 1.0f);
        }
    }
    if (view->farPlane < -0.0001f || view->farPlane > 0.0001f) {
        f32 range = view->farPlane;
        f32 half;
        f32 delta;
#if __SIZEOF_POINTER__ > 4
        switch (GUEST_GET(desc->fade, struct Shared_ParticleFade *)->rangeMode) {
#else
#line 297
        switch (desc->fade->rangeMode) {
#endif
#line 298
            case 2:
                alpha = alpha * (((range - dist) * 10.0f / range) > 1.0f ? 1.0f : ((range - dist) * 10.0f / range));
                break;
            case 0:
                alpha = alpha * (((range - dist) * 5.0f / range) > 1.0f ? 1.0f : ((range - dist) * 5.0f / range));
                break;
            case 1:
                half = range * 0.5f;
                delta = half - dist;
                alpha = alpha * (delta < 0.0f ? half + delta : half - delta) / half;
                break;
        }
    }

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(info.frame, struct Shared_AnimFrame *)->kind == 3) {
#else
#line 312
    if (info.frame->kind == 3) {
#endif
#line 313
        switch (mode) {
            case 0:
            default:
#if __SIZEOF_POINTER__ > 4
                { native_material_env(env[0], env[1], env[2], 255); gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), env[0], env[1], env[2], 255); }
#else
#line 316
                gDPSetEnvColor(g_displayListCursor++, env[0], env[1], env[2], 255);
#endif
                break;
            case 2:
#if __SIZEOF_POINTER__ > 4
                { native_material_env(env[0], env[0], env[2], 255); gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), env[0], env[0], env[2], 255); }
#else
#line 319
                gDPSetEnvColor(g_displayListCursor++, env[0], env[0], env[2], 255);
#endif
                break;
            case 1:
#if __SIZEOF_POINTER__ > 4
                { native_material_env(env[1], env[0], env[2], 255); gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), env[1], env[0], env[2], 255); }
#else
#line 322
                gDPSetEnvColor(g_displayListCursor++, env[1], env[0], env[2], 255);
#endif
                break;
        }
    }
    alpha = (alpha > 255 ? 255 : alpha) < 0 ? 0 : (alpha > 255 ? 255 : alpha);
#if __SIZEOF_POINTER__ > 4
    gSPVertex(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), &g_particleSpriteVertices, 4, 0);
#else
#line 327
    gSPVertex(g_displayListCursor++, &g_particleSpriteVertices, 4, 0);
#endif
    if (textured) {
#if __SIZEOF_POINTER__ > 4
        { native_material_scale((unsigned int)shiftS, (unsigned int)shiftT); gSPTextureL(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), shiftS, shiftT, 0, 0xFF, 0, G_ON); }
#else
#line 329
        gSPTextureL(g_displayListCursor++, shiftS, shiftT, 0, 0xFF, 0, G_ON);
#endif
        }
    particle->alpha = (alpha * particle->opacity) >> 8;
    switch (mode) {
        case 0:
        default:
#if __SIZEOF_POINTER__ > 4
            { native_material_prim(prim[0], prim[1], prim[2], (u32)particle->alpha); gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, prim[0], prim[1], prim[2], (u32)particle->alpha); }
#else
#line 335
            gDPSetPrimColor(g_displayListCursor++, 0, 0, prim[0], prim[1], prim[2], (u32)particle->alpha);
#endif
            break;
        case 2:
#if __SIZEOF_POINTER__ > 4
            { native_material_prim(prim[0], prim[0], prim[2], (u32)particle->alpha); gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, prim[0], prim[0], prim[2], (u32)particle->alpha); }
#else
#line 338
            gDPSetPrimColor(g_displayListCursor++, 0, 0, prim[0], prim[0], prim[2], (u32)particle->alpha);
#endif
            break;
        case 1:
#if __SIZEOF_POINTER__ > 4
            { native_material_prim(prim[1], prim[0], prim[2], (u32)particle->alpha); gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, prim[1], prim[0], prim[2], (u32)particle->alpha); }
#else
#line 341
            gDPSetPrimColor(g_displayListCursor++, 0, 0, prim[1], prim[0], prim[2], (u32)particle->alpha);
#endif
            break;
    }
#if __SIZEOF_POINTER__ > 4
    {
        static const unsigned short quad[6] = {0, 1, 2, 0, 2, 3};
        unsigned long long nativeId = native_model_submit_vertices(&g_particleSpriteVertices, 4, quad, 6);
        if (nativeId != 0) {
            native_queue_draw(GUEST_GET(g_displayListCursor, Gfx *), nativeId);
        } else {
        gSP2Triangles(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 1, 2, 0, 2, 3, 0, 0);
        }
    }
#else
#line 344
    gSP2Triangles(g_displayListCursor++, 0, 1, 2, 0, 2, 3, 0, 0);
#endif
    Cache_UnlockResource(0, model);
}
