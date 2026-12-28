#include <math.h>

#include "ANIM/ANIMATION_FRAME.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "RENDER/NATIVE_EFFECT.H"
#include "TYPES.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "particle/PARTICLE_BUILDMATRIX.H"
#include "PORT/GAME_FAIL.H"
#include "qcommon/com_rng.h"
#include "renderer/r_lights.h"
#include "renderer/r_shots.h"

struct Shared_AnimInfo;

/* Draws one particle for a view: fades particles hidden behind geometry in or out, blends its colours towards the
 * descriptor's targets (greyscale for views that ask for it), picks the animation frame, builds its matrix (once per
 * frame for a shared camera, per view otherwise), selects the texture and render mode, works out its alpha from life,
 * fade-in, fade-out and distance from the view, and emits the colour and draw commands. */

extern float g_frameElapsedTime;
extern s32 g_lightingBufferIndex;



void *Textload_RequestTextureVariation(s32 *, s32);
extern int g_geometryAntialiasingEnabled;
Shared_ParticleInstance *Gsky_FindScreenMessage(GameplayCamera *);
s32 Unicol_MoveActorWithCollision(Shared_ParticleInstance *, CVector3, void *, f32);
void *Map_ReserveEntries(s32);
void Cache_UnlockResource(void *, void *);
void Graphu64_ConvertMatrixToFloat(f32 *, PackedMatrixWords *);
void Graphu64_ConvertMatrixToFixed(f32 *, PackedMatrixWords *);

/* A drawn frame pick uses the sprite generator and never moves the match stream. */
static inline s32 Particle_PickSpriteFrame(s32 count) {
    u32 frame;

    if (count <= 0 ||
        motech_rng_range_u32(Com_RngLocal(COM_RNG_SPRITE), 0, (u32)count, &frame) != MOTECH_OK) {
        G_Fatal("the sprite frame draw refused a frame count of %d", count);
    }
    return (s32)frame;
}

static inline s32 Particle_IsSpriteOccluded(Shared_Particle *particle, GameplayCamera *view) {
    Shared_ParticleInstance *inst;
    s32 hit;

    inst = Gsky_FindScreenMessage(view);
    if (inst != 0 && view->bobSuppressed == 0) {
        Shared_ParticleInstance saved;
        saved = *inst;
        inst->pos = view->position;
        hit = Unicol_MoveActorWithCollision(inst, particle->inst.pos, &g_defaultProbeMotionSettings, g_frameElapsedTime);
        *inst = saved;
    } else {
        Shared_ParticleInstance probe;
        probe = particle->inst;
        probe.pos = view->position;
        hit = Unicol_MoveActorWithCollision(&probe, particle->inst.pos, &g_defaultProbeMotionSettings, g_frameElapsedTime);
    }
    return hit;
}

static inline s32 Particle_GetSpriteViewMode(Shared_Particle *particle) {
    s32 mode = 0;

    if (((u32)((EffectEntry *)(particle->desc))->flags & 0x2000000U) != 0U) {
#line 73
        if (((u32)particle->flags & 2U) != 0U) {
            mode = 2;
        } else if (g_gameSettings.bloodMode == 2) {
            mode = 1;
        }
    }
    return mode;
}

static inline s32 Particle_GetNonnegativeScaledSpriteSize(f32 value, f32 div) {
    return (value < 0.0f) ? 0 : (s32)((f32)(s32)value / div);
}

/* The channel a ratio of the way from one colour to another, kept in a byte. */
static inline u8 Particle_BlendChannel(u8 from, u8 to, f32 ratio) {
    const f32 value = (f32)(to - from) * ratio + (f32)from;

    if (value > 255.0f)
        return 255;
    return (u8)(u32)(value < 0.0f ? 0.0f : value);
}

/* The share of its life a particle has lived, up to all of it. A particle with no lifetime has lived it. */
f32 Particle_LifeRatio(f32 time, s32 life);
f32 Particle_LifeRatio(f32 time, s32 life) {
    if (life <= 0) {
        return 1.0f;
    }
    return time / (f32)life > 1.0f ? 1.0f : time / (f32)life;
}

/* Draws a bullet as a faint streak back along its last step, with the texture its sprite has bound, and tells whether it
 * did. Original lighting shows the cartridge's picture, which has no streak. */
static bool Particle_DrawTracer(const Shared_Particle *particle, const GameplayCamera *view, PackedMatrixWords *placed,
                                const u8 prim[3]) {
    const f32 left = 1.0f - particle->time / R_SHOT_TRACER_TIME;
    f32 sprite[16];
    f32 streak[16];
    PackedMatrixWords packed;
    SpriteVertex corners[4];

    const bool bullet = R_ShotTracer(particle->inst.type) && left > 0.0f;
    if (!bullet || R_LightsMode() != R_LIGHT_MODE_DYNAMIC) {
        return false;
    }
    Graphu64_ConvertMatrixToFloat(sprite, placed);
    const f32 half = sqrtf(sprite[0] * sprite[0] + sprite[1] * sprite[1] + sprite[2] * sprite[2]) * R_SHOT_TRACER_WIDTH;
    if (!R_ShotStreak((const f32[3]){particle->prevPos.x, particle->prevPos.y, particle->prevPos.z},
                      (const f32[3]){particle->inst.pos.x, particle->inst.pos.y, particle->inst.pos.z},
                      (const f32[3]){view->position.x, view->position.y, view->position.z}, half, streak)) {
        return false;
    }
    const u8 head = (u8)(particle->alpha * R_SHOT_TRACER_OPACITY * left);
    for (s32 corner = 0; corner < 4; ++corner) {
        corners[corner] = g_particleSpriteVertices[corner];
        corners[corner].color[0] = corners[corner].color[1] = corners[corner].color[2] = 255;
        corners[corner].color[3] = corners[corner].y > 0 ? head : 0;
        /* The head takes the middle of the picture, so it is its brightest, and the tail its edge. */
        if (corners[corner].y > 0) {
            corners[corner].t = (s16)((g_particleSpriteVertices[0].t + g_particleSpriteVertices[3].t) / 2);
        }
    }
    Graphu64_ConvertMatrixToFixed(streak, &packed);
    Effect_SetModelview(&packed);
    Effect_SetVertexColor(true);
    Effect_SetMix(R_MIX_DUOTONE_FADED);
    Effect_SetBlend(R_BLEND_ALPHA);
    Effect_SetZbuffer(true);
    /* A view of one colour keeps it. */
    const u32 red = view->monochrome != 0 ? prim[0] : R_SHOT_TRACER_RED;
    const u32 green = view->monochrome != 0 ? prim[1] : R_SHOT_TRACER_GREEN;
    const u32 blue = view->monochrome != 0 ? prim[2] : R_SHOT_TRACER_BLUE;
    Effect_SetPrim(red, green, blue, 255);
    Effect_SetEnv(red, green, blue, 255);
    Effect_Check(Effect_DrawQuad(corners));
    return true;
}

void Particle_DrawSprite(Shared_Particle *particle, GameplayCamera *view) {
    struct Shared_AnimInfo info;
    u8 env[3];
    u8 prim[3];
    CVector3 viewPos;
    void *model;
    EffectEntry *desc;
    struct Shared_ParticleColors *colors;
    struct Shared_ParticleFade *fadeInfo;
    PackedMatrixWords *placed;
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
    s32 gray;
    u8 *envTo;
    u8 *primTo;
    u8 *envFrom;
    u8 *primFrom;

    if (particle->time < 0.0f) {
        return;
    }
    model = Textload_RequestTextureVariation(&particle->model, -1);
    if (model == 0) {
        return;
    }
    desc = ((EffectEntry *)(particle->desc));
#line 127
    if (((u32)desc->flags & 0x80000U) != 0U && desc->alphaMode == 1) {
        if (particle->inst.type != 96) {
            particle->time = 0.0f;
        }
        hit = Particle_IsSpriteOccluded(particle, view);
        if (!hit) {
            fade = (f32)particle->opacity + g_frameElapsedTime * 128.0f;
            alpha = (fade > 255.0f) ? 255 : (s32)fade;
        } else {
            fade = (f32)particle->opacity - g_frameElapsedTime * 128.0f;
            alpha = (fade < 0.0f) ? 0 : (s32)fade;
        }
        particle->opacity = (__typeof__(particle->opacity))alpha;
        if (alpha == 0) {
            Cache_UnlockResource(0, model);
            return;
        }
    }

    particle->flags = (__typeof__(particle->flags))((u32)particle->flags | (8U << (u32)view->index));
    particle->alpha = 255.0f;
    ratio = Particle_LifeRatio(particle->time, particle->life);
    primFrom = particle->prim;
    envFrom = particle->env;
    colors = ((struct Shared_ParticleColors *)(Effect_PackRef(g_world.batchSlotPool.resource, desc->colorRef)));
    if (colors == 0) {
        G_Fatal("a sprite is drawn with no effect data loaded");
    }
    primTo = colors->prim;
    envTo = colors->env;
#line 153
    for (s32 channel = 0; channel < 3; ++channel) {
        env[channel] = Particle_BlendChannel(envFrom[channel], envTo[channel], ratio);
        prim[channel] = Particle_BlendChannel(primFrom[channel], primTo[channel], ratio);
    }
    /* The flash of a gun is the brightest thing in the picture. */
    const f32 glow = R_ShotGlow(R_ShotFor(particle->inst.type), particle->life);
    for (s32 channel = 0; channel < 3; ++channel) {
        env[channel] = R_ShotLift(env[channel], glow);
        prim[channel] = R_ShotLift(prim[channel], glow);
    }

    if (view->monochrome != 0) {
        gray = (env[0] + env[1] + env[2]) / 12;
        env[0] = (u8)(gray * 2);
        env[1] = 0;
        env[2] = 0;
        gray = (prim[0] + prim[1] + prim[2]) / 12;
        prim[0] = (u8)(gray * 2);
        prim[1] = (u8)(gray * 3);
        prim[2] = 0;
    }

    mode = Particle_GetSpriteViewMode(particle);
    Textload_ReadTextureAnimationInfo(model, &info);
    /* A sprite texture with no frame has nothing to draw. */
    if (info.count <= 0) {
        Cache_UnlockResource(0, model);
        return;
    }
    frame = (s32)particle->frame;
    time = (s32)particle->time;
    switch (desc->alphaMode) {
        case 0:
            if (frame >= info.count - 1) {
                time = particle->life;
                frame = info.count - 1;
                particle->time = (f32)time;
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
            frame = Particle_PickSpriteFrame(info.count);
            break;
        case 5:
            if (particle->fixedSpriteFrame == -1) {
                particle->fixedSpriteFrame = (__typeof__(particle->fixedSpriteFrame))Particle_PickSpriteFrame(info.count);
            }
            frame = particle->fixedSpriteFrame + 0; /* promoted with its sign */
            break;
        default:
            break;
    }

    if (((u32)particle->flags & 0x100000U) == 0U) {
        if (g_gameSession.players->active.count == 1) {
            GameplayCamera *camera = g_gameSession.players->active.head;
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
        particle->spriteFrame = (__typeof__(particle->spriteFrame))frame;
        particle->flags = (__typeof__(particle->flags))((u32)particle->flags | 0x100000U);
    }
    Graphu64_TransformPoint(view->worldToView, &particle->inst.pos, &viewPos);
    dist = viewPos.z;
    if (dist < 0.0f) {
        dist = -dist;
    }
    Effect_Begin();
    Effect_SetOwner((uint64_t)(uintptr_t)particle);
    if (g_gameSession.players->active.count == 1) {
        placed = &particle->mtx[g_lightingBufferIndex];
    } else {
        placed = Map_ReserveEntries(1);
        if (placed == 0) {
            Cache_UnlockResource(0, model);
            return;
        }
        Particle_BuildMatrix(particle, placed, view, dist);
#line 246
    }
    Effect_SetModelview(placed);

    textured = (s32)((u32)particle->flags & 0x800000U);
    shiftS = (s32)(1U << (u32)((((u32)desc->flags & 0x100U) != 0U ? 7 : 6) + ((struct Shared_AnimFrame *)(info.frame))->shiftS));
#line 250
    shiftT = (s32)(1U << (u32)((((u32)desc->flags & 0x200U) != 0U ? 7 : 6) + ((struct Shared_AnimFrame *)(info.frame))->shiftT));
#line 251
    Textload_BindEffectFrame(model, frame, shiftS, shiftT, 1);
    switch (((struct Shared_AnimFrame *)(info.frame))->kind) {
#line 257
        case 0:
        case 1:
            Effect_SetMix(R_MIX_TEXEL);
            break;
        case 3:
            Effect_SetMix(R_MIX_DUOTONE);
            break;
        default:
            abort();
    }
    fadeInfo = ((struct Shared_ParticleFade *)(Effect_PackRef(g_world.batchSlotPool.resource, desc->generalRef)));
    const bool depthTested = ((u32)desc->flags & 0x400U) != 0U && fadeInfo->modeSelector != 4;
    if (textured || depthTested) {
        Effect_SetBlend(R_BLEND_ALPHA);
        Effect_SetZbuffer(true);
    } else if (((u32)desc->flags & 0x4000U) != 0U) {
        Effect_SetBlend(((u32)g_gameSettings.flags & 0x200U) != 0U ? R_BLEND_NONE : R_BLEND_ALPHA);
        Effect_SetZbuffer(true);
    } else {
        Effect_SetBlend((((u32)g_gameSettings.flags & 0x200U) != 0U && g_geometryAntialiasingEnabled) ? R_BLEND_NONE : R_BLEND_ALPHA);
        Effect_SetZbuffer(false);
    }
    /* It adds its light to what is behind it. A texture with colours of its own takes no lift, and this brightens it too. */
    if (glow > 0.0f) {
        Effect_SetBlend(R_BLEND_ADDITIVE);
    }

    alpha = 0xFF;
    if (((u32)desc->flags & 1U) != 0U && particle->life > 0) {
        alpha = (s32)((f32)(particle->life - time) * 255.0f / (f32)particle->life);
    }
    duration = (__typeof__(duration))fadeInfo->fadeIn;
#line 283
    if (duration != -1 && time < duration) {
        alpha = (s32)((f32)alpha * ((f32)time + 1.0f) / ((f32)duration + 1.0f));
    }
    duration = (__typeof__(duration))fadeInfo->fadeOut;
#line 287
    if (duration != -1) {
        f32 left = (f32)(particle->life - time);
        if ((left < 0.0f ? 0.0f : left) < (f32)duration) {
            alpha = Particle_GetNonnegativeScaledSpriteSize((f32)(alpha * (particle->life - time)), (f32)duration + 1.0f);
        }
    }
    if (view->farPlane < -0.0001f || view->farPlane > 0.0001f) {
        f32 range = view->farPlane;
        f32 half;
        f32 delta;
        switch (fadeInfo->rangeMode) {
#line 298
            case 2:
                alpha = (s32)((f32)alpha * (((range - dist) * 10.0f / range) > 1.0f ? 1.0f : ((range - dist) * 10.0f / range)));
                break;
            case 0:
                alpha = (s32)((f32)alpha * (((range - dist) * 5.0f / range) > 1.0f ? 1.0f : ((range - dist) * 5.0f / range)));
                break;
            case 1:
                half = range * 0.5f;
                delta = half - dist;
                alpha = (s32)((f32)alpha * (delta < 0.0f ? half + delta : half - delta) / half);
                break;
            default:
                break;
        }
    }

    if (((struct Shared_AnimFrame *)(info.frame))->kind == 3) {
#line 313
        switch (mode) {
            case 0:
            default:
                Effect_SetEnv(env[0], env[1], env[2], 255);
                break;
            case 2:
                Effect_SetEnv(env[0], env[0], env[2], 255);
                break;
            case 1:
                Effect_SetEnv(env[1], env[0], env[2], 255);
                break;
        }
    }
    if (alpha > 255)
        alpha = 255;
    else if (alpha < 0)
        alpha = 0;
    particle->alpha = (f32)((u32)((s32)R_ShotFade((f32)alpha, glow) * particle->opacity) >> 8U);
    /* A flash that shares the type of a bullet has a glow and stays a sprite. */
    if (glow <= 0.0f && Particle_DrawTracer(particle, view, placed, prim)) {
        Cache_UnlockResource(0, model);
        return;
    }
    switch (mode) {
        case 0:
        default:
            Effect_SetPrim(prim[0], prim[1], prim[2], (u32)particle->alpha);
            break;
        case 2:
            Effect_SetPrim(prim[0], prim[0], prim[2], (u32)particle->alpha);
            break;
        case 1:
            Effect_SetPrim(prim[1], prim[0], prim[2], (u32)particle->alpha);
            break;
    }
    Effect_Check(Effect_DrawQuad(&g_particleSpriteVertices));
    Cache_UnlockResource(0, model);
}
