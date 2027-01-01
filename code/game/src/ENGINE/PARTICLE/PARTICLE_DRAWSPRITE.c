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
#include "TEXTURE/TEXTURE_PALETTE.H"
#include "particle/PARTICLE_BINDFRAME.H"
#include "particle/PARTICLE_BUILDMATRIX.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/IMAGE_PLAY.H"
#include "qcommon/com_rng.h"
#include "renderer/r_lights.h"
#include "renderer/r_shots.h"
#include "renderer/r_soft.h"
#include "ENGINE/PARTICLE/PARTICLE_DRAWSPRITE.H"

struct Shared_AnimInfo;

/* Draws one particle for a view: fades particles hidden behind geometry in or out, blends its colours towards the
 * descriptor's targets (greyscale for views that ask for it), picks the animation frame, builds its matrix (once per
 * frame for a shared camera, per view otherwise), selects the texture and render mode, works out its alpha from life,
 * fade-in, fade-out and distance from the view, and emits the colour and draw commands. */

extern float g_frameElapsedTime;
extern s32 g_lightingBufferIndex;



void *Textload_RequestTextureVariation(s32 *, s32, s32);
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

/* Tells whether an effect fades while something hides it. */
static bool fades_by_sight(const EffectEntry *desc) {
    return ((u32)desc->flags & 0x80000U) != 0U && desc->alphaMode == 1;
}

/* Fades a particle out while something hides it from the view and in again when nothing does. */
static void fade_by_sight(Shared_Particle *particle, GameplayCamera *view) {
    f32 fade;
    s32 opacity;

    if (!Particle_IsSpriteOccluded(particle, view)) {
        fade = (f32)particle->opacity + g_frameElapsedTime * 128.0f;
        opacity = (fade > 255.0f) ? 255 : (s32)fade;
    } else {
        fade = (f32)particle->opacity - g_frameElapsedTime * 128.0f;
        opacity = (fade < 0.0f) ? 0 : (s32)fade;
    }
    particle->opacity = (__typeof__(particle->opacity))opacity;
}

/* Ends a sprite that plays once with the last frame of its texture. */
static void end_played_out(Shared_Particle *particle) {
    struct Shared_AnimInfo info;
    void *model = Textload_RequestTextureVariation(particle->texture, -1, Particle_TexturePalette(particle));

    if (model == 0) {
        return;
    }
    Textload_ReadTextureAnimationInfo(model, &info);
    if (info.count > 0 && (s32)particle->frame >= info.count - 1) {
        particle->time = (f32)particle->life;
    }
    Cache_UnlockResource(0, model);
}

static void step_sprite(Shared_Particle *particle) {
    const EffectEntry *desc = particle->desc;

    if (particle->inst.region != NULL || desc->rangeModeFlag != 0 || particle->time < 0.0f) {
        return;
    }
    if (fades_by_sight(desc)) {
        /* Such a sprite does not age. Only type 96 keeps its time. */
        if (particle->inst.type != 96) {
            particle->time = 0.0f;
        }
        for (GameplayCamera *view = g_gameSession.players->active.head; view != NULL; view = view->next) {
            fade_by_sight(particle, view);
        }
    }
    if (desc->alphaMode == 0) {
        end_played_out(particle);
    }
}

void Particle_StepSprites(EffectSystem *world) {
    for (Shared_Particle *node = (Shared_Particle *)(world->groups.head); node != NULL;
         node = (Shared_Particle *)(node->groupNext)) {
        step_sprite(node);
    }
}

/* The two colours of a sprite. */
typedef struct SpriteColors {
    u8 env[3];
    u8 prim[3];
} SpriteColors;

/* Blends the colours of a particle toward those its effect ends in, and lifts them by the glow of a shot. A view of one
 * colour turns them to its own. */
static SpriteColors sprite_colors(const Shared_Particle *particle, const GameplayCamera *view, f32 glow) {
    const f32 ratio = Particle_LifeRatio(particle->time, particle->life);
    const struct Shared_ParticleColors *colors = Effect_PackRef(g_world.batchSlotPool.resource, ((EffectEntry *)(particle->desc))->colorRef);
    SpriteColors out;

    if (colors == 0) {
        G_Fatal("a sprite is drawn with no effect data loaded");
    }
    for (s32 channel = 0; channel < 3; ++channel) {
        out.env[channel] = R_ShotLift(Particle_BlendChannel(particle->env[channel], colors->env[channel], ratio), glow);
        out.prim[channel] = R_ShotLift(Particle_BlendChannel(particle->prim[channel], colors->prim[channel], ratio), glow);
    }
    if (view->monochrome != 0) {
        s32 gray = (out.env[0] + out.env[1] + out.env[2]) / 12;
        out.env[0] = (u8)(gray * 2);
        out.env[1] = 0;
        out.env[2] = 0;
        gray = (out.prim[0] + out.prim[1] + out.prim[2]) / 12;
        out.prim[0] = (u8)(gray * 2);
        out.prim[1] = (u8)(gray * 3);
        out.prim[2] = 0;
    }
    return out;
}

/* The frame of a sequence that runs forth and back. */
static s32 ping_pong_frame(s32 frame, s32 count) {
    const s32 length = count * 2 - 2;

    if (length <= 0) {
        return 0;
    }
    frame %= length;
    if (frame >= count) {
        frame = length - frame;
    }
    return frame;
}

/* The frame an effect that runs through its texture shows at a place of its run: once up to the last one, around, or forth
 * and back. */
static s32 played_frame(s32 playback, s32 frame, s32 count) {
    switch (playback) {
        case 0:
        case 1:
            return frame >= count ? count - 1 : frame;
        case 2:
            return frame % count;
        default:
            return ping_pong_frame(frame, count);
    }
}

/* Picks the frame of a sprite texture by the playback of the effect. */
static s32 sprite_frame(Shared_Particle *particle, s32 count) {
    const s32 frame = (s32)particle->frame;
    const s32 playback = ((EffectEntry *)(particle->desc))->alphaMode + 0; /* promoted with its sign */

    switch (playback) {
        case 0:
        case 1:
        case 2:
        case 3:
            return played_frame(playback, frame, count);
        case 4:
            return Particle_PickSpriteFrame(count);
        case 5:
            if (particle->fixedSpriteFrame == -1) {
                particle->fixedSpriteFrame = (__typeof__(particle->fixedSpriteFrame))Particle_PickSpriteFrame(count);
            }
            return particle->fixedSpriteFrame + 0; /* promoted with its sign */
        default:
            return frame;
    }
}

/* Fades the sprite through the frames it ran through in this frame of the game, where animated textures fade. A sprite with
 * a random frame runs through none. Tells whether a picture is left to draw: a frame of one value holds none, and with
 * blending off it would cover the whole square. */
static bool play_sprite(const Shared_Particle *particle, void *model, s32 frame, s32 count) {
    const s32 playback = ((EffectEntry *)(particle->desc))->alphaMode + 0; /* promoted with its sign */
    const bool runs = playback >= 0 && playback <= 3 && particle->frameBuild == g_gameFrameCounter;
    R_ImagePlay play = {0};
    s32 first = 0;

    if (runs && R_ModelTextureInterp()) {
        play = Image_PlayMoved(particle->frame, particle->frameMoved, &first);
    }
    if (play.rate <= 0.0f) {
        return !Textload_FrameBlank(model, (u32)frame);
    }
    bool shows = false;
    for (s32 i = 0; i < 3; ++i) {
        play.images[i] = (u32)played_frame(playback, first + i, count);
        shows = shows || !Textload_FrameBlank(model, play.images[i]);
    }
    Textload_PlayEffectFrames(model, &play);
    return shows;
}

/* The distance of a point from the plane of a view. */
static f32 view_distance(GameplayCamera *view, CVector3 *point) {
    CVector3 local;

    Graphu64_TransformPoint(view->worldToView, point, &local);
    return local.z < 0.0f ? -local.z : local.z;
}

/* Builds the matrix of a particle once for the frame. One view alone turns it to its camera. */
static void build_frame_matrix(Shared_Particle *particle, s32 frame) {
    if (((u32)particle->flags & 0x100000U) != 0U) {
        return;
    }
    if (g_gameSession.players->active.count == 1) {
        GameplayCamera *camera = g_gameSession.players->active.head;
        Particle_BuildMatrix(particle, &particle->mtx[g_lightingBufferIndex], camera, view_distance(camera, &particle->inst.pos));
    } else {
        Particle_BuildMatrix(particle, &particle->mtx[g_lightingBufferIndex], 0, 0.0f);
    }
    particle->spriteFrame = (__typeof__(particle->spriteFrame))frame;
    particle->flags = (__typeof__(particle->flags))((u32)particle->flags | 0x100000U);
}

/* The matrix a sprite is drawn with: the one of the frame for a view alone, and one of its own for each of several. It is
 * NULL when no room is left for one. */
static PackedMatrixWords *view_matrix(Shared_Particle *particle, GameplayCamera *view, f32 dist) {
    PackedMatrixWords *placed;

    if (g_gameSession.players->active.count == 1) {
        return &particle->mtx[g_lightingBufferIndex];
    }
    placed = Map_ReserveEntries(1);
    if (placed != 0) {
        Particle_BuildMatrix(particle, placed, view, dist);
    }
    return placed;
}

void Particle_BindFrame(void *texture, const struct Shared_AnimFrame *format, u32 flags, s32 frame) {
    const s32 shiftS = (s32)(1U << (u32)(((flags & 0x100U) != 0U ? 7 : 6) + format->shiftS));
    const s32 shiftT = (s32)(1U << (u32)(((flags & 0x200U) != 0U ? 7 : 6) + format->shiftT));

    Textload_BindEffectFrame(texture, (unsigned int)frame, (unsigned int)shiftS, (unsigned int)shiftT, 1);
}

/* Binds the frame of the texture and sets how its texels take the two colours. */
static void bind_sprite(void *model, const struct Shared_AnimFrame *texture, u32 flags, s32 frame) {
    Particle_BindFrame(model, texture, flags, frame);
    switch (texture->kind) {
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
}

/* The fade of a sprite before the scene. One that lies on a surface touches it all over and has none. */
static f32 sprite_soft(const Shared_Particle *particle) {
    switch (particle->space) {
        case PARTICLE_ALIGN_BILLBOARD_UPRIGHT:
        case PARTICLE_ALIGN_BILLBOARD:
        case PARTICLE_ALIGN_BILLBOARD_ALT:
            return R_SoftSprite(fmaxf(particle->size.x, particle->size.y) * particle->size.z);
        default:
            return 0.0f;
    }
}

/* Sets how a sprite covers what is behind it, and tells whether it can fade before that: it tests depth and blends. */
static bool blend_sprite(const Shared_Particle *particle, const struct Shared_ParticleFade *fadeInfo, f32 glow) {
    const u32 flags = (u32)((EffectEntry *)(particle->desc))->flags;
    const bool solid = ((u32)g_gameSettings.flags & 0x200U) != 0U;
    const bool textured = ((u32)particle->flags & 0x800000U) != 0U;
    const bool depthTested = (flags & 0x400U) != 0U && fadeInfo->modeSelector != 4;
    bool fades = false;

    if (textured || depthTested) {
        Effect_SetBlend(R_BLEND_ALPHA);
        Effect_SetZbuffer(true);
        fades = true;
    } else if ((flags & 0x4000U) != 0U) {
        Effect_SetBlend(solid ? R_BLEND_NONE : R_BLEND_ALPHA);
        Effect_SetZbuffer(true);
        fades = !solid || glow > 0.0f;
    } else {
        Effect_SetBlend((solid && g_geometryAntialiasingEnabled) ? R_BLEND_NONE : R_BLEND_ALPHA);
        Effect_SetZbuffer(false);
    }
    /* It adds its light to what is behind it. A texture with colours of its own takes no lift, and this brightens it too. */
    if (glow > 0.0f) {
        Effect_SetBlend(R_BLEND_ADDITIVE);
    }
    return fades;
}

/* The alpha a particle has by its age: it fades over its life, in at the start and out at the end, as its effect asks. */
static s32 life_alpha(const Shared_Particle *particle, const struct Shared_ParticleFade *fadeInfo, s32 time) {
    s32 alpha = 0xFF;
    s32 duration = fadeInfo->fadeIn + 0; /* promoted with its sign */

    if (((u32)((EffectEntry *)(particle->desc))->flags & 1U) != 0U && particle->life > 0) {
        alpha = (s32)((f32)(particle->life - time) * 255.0f / (f32)particle->life);
    }
    if (duration != -1 && time < duration) {
        alpha = (s32)((f32)alpha * ((f32)time + 1.0f) / ((f32)duration + 1.0f));
    }
    duration = fadeInfo->fadeOut + 0;
    if (duration != -1) {
        f32 left = (f32)(particle->life - time);
        if ((left < 0.0f ? 0.0f : left) < (f32)duration) {
            alpha = Particle_GetNonnegativeScaledSpriteSize((f32)(alpha * (particle->life - time)), (f32)duration + 1.0f);
        }
    }
    return alpha;
}

/* The alpha left at a distance from a view with a far plane: faded toward the plane, or toward both ends of the range. */
static s32 range_alpha(const GameplayCamera *view, const struct Shared_ParticleFade *fadeInfo, f32 dist, s32 alpha) {
    const f32 range = view->farPlane;
    f32 half;
    f32 delta;

    if (!(range < -0.0001f || range > 0.0001f)) {
        return alpha;
    }
    switch (fadeInfo->rangeMode) {
        case 2:
            return (s32)((f32)alpha * (((range - dist) * 10.0f / range) > 1.0f ? 1.0f : ((range - dist) * 10.0f / range)));
        case 0:
            return (s32)((f32)alpha * (((range - dist) * 5.0f / range) > 1.0f ? 1.0f : ((range - dist) * 5.0f / range)));
        case 1:
            half = range * 0.5f;
            delta = half - dist;
            return (s32)((f32)alpha * (delta < 0.0f ? half + delta : half - delta) / half);
        default:
            return alpha;
    }
}

void Particle_OrderChannels(u8 color[3], s32 palette) {
    const u8 red = color[0];

    if (palette == TEXTURE_PALETTE_GREEN) {
        color[0] = color[1];
        color[1] = red;
    } else if (palette == TEXTURE_PALETTE_YELLOW) {
        color[1] = red;
    }
}

/* Draws the frame of a texture that has one. */
static void draw_frame(Shared_Particle *particle, GameplayCamera *view, void *model, const struct Shared_AnimInfo *info,
                       SpriteColors *colors, f32 glow) {
    const EffectEntry *desc = particle->desc;
    const struct Shared_AnimFrame *texture = info->frame;
    const s32 mode = Particle_TexturePalette(particle);
    const s32 started = (s32)particle->time;
    const s32 frame = sprite_frame(particle, info->count);
    const s32 time = desc->alphaMode == 0 && frame == info->count - 1 ? particle->life : started;
    const struct Shared_ParticleFade *fadeInfo;
    PackedMatrixWords *placed;
    f32 dist;
    s32 alpha;

    build_frame_matrix(particle, frame);
    dist = view_distance(view, &particle->inst.pos);
    Effect_Begin();
    Effect_SetOwner((uint64_t)(uintptr_t)particle);
    placed = view_matrix(particle, view, dist);
    if (placed == 0) {
        return;
    }
    Effect_SetModelview(placed);
    bind_sprite(model, texture, (u32)desc->flags, frame);
    const bool shows = play_sprite(particle, model, frame, info->count);
    fadeInfo = Effect_PackRef(g_world.batchSlotPool.resource, desc->generalRef);
    const bool fades = blend_sprite(particle, fadeInfo, glow);
    alpha = range_alpha(view, fadeInfo, dist, life_alpha(particle, fadeInfo, time));
    if (texture->kind == 3) {
        Particle_OrderChannels(colors->env, mode);
        Effect_SetEnv(colors->env[0], colors->env[1], colors->env[2], 255);
    }
    if (alpha > 255)
        alpha = 255;
    else if (alpha < 0)
        alpha = 0;
    particle->alpha = (f32)((u32)((s32)(R_ShotFade((f32)alpha, glow)) * particle->opacity) >> 8U);
    if (!shows) {
        return;
    }
    /* A flash that shares the type of a bullet has a glow and stays a sprite. */
    if (glow <= 0.0f && Particle_DrawTracer(particle, view, placed, colors->prim)) {
        return;
    }
    Particle_OrderChannels(colors->prim, mode);
    Effect_SetPrim(colors->prim[0], colors->prim[1], colors->prim[2], (u32)particle->alpha);
    if (fades) {
        Effect_SetSoft(sprite_soft(particle));
    }
    Effect_Check(Effect_DrawQuad(&g_particleSpriteVertices));
}

void Particle_DrawSprite(Shared_Particle *particle, GameplayCamera *view) {
    struct Shared_AnimInfo info;
    SpriteColors colors;
    void *model;
    f32 glow;

    if (particle->time < 0.0f) {
        return;
    }
    model = Textload_RequestTextureVariation(particle->texture, -1, Particle_TexturePalette(particle));
    if (model == 0) {
        return;
    }
    /* The step faded it. One faded to nothing is not drawn. */
    if (!fades_by_sight(particle->desc) || particle->opacity != 0) {
        particle->seenBy |= (u64)1 << (u32)view->index;
        particle->alpha = 255.0f;
        /* The flash of a gun is the brightest thing in the picture. */
        glow = R_ShotGlow(R_ShotFor(particle->inst.type), particle->life);
        colors = sprite_colors(particle, view, glow);
        Textload_ReadTextureAnimationInfo(model, &info);
        /* A sprite texture with no frame has nothing to draw. */
        if (info.count > 0) {
            draw_frame(particle, view, model, &info, &colors, glow);
        }
    }
    Cache_UnlockResource(0, model);
}
