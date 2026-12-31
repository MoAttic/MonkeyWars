#include "PORT/GAME_AUDIO.H"
#include "PORT/VALUE_BITS.H"
#include "COMMON/WORLD.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "ENGINE/GRAPHU64_MATH.H"
#include "SYSTEM/DEFS.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "RENDER/GETPACKSECTION.H"
#include "SYSTEM/CONTACT_EFFECT.H"
#include "particle/PARTICLE_BUILDMATRIX.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAME_SESSION.H"
#include "PORT/GAME_FAIL.H"
#include "renderer/r_interp.h"

#include <string.h>

/* Spawns the effects that template block 2 of the system lists for a kind: for each template in the kind's range it filters by player mask, existing owner effects, anchor distance, mode, team flags and a percent chance, builds a spawn matrix (source matrix, mirror, translation or rotation), then for a random count allocates effects, fills their timing, spread, colour, render and direction fields from the template's packed floats, links them into their group, aims shots at the held target for kinds 0x2D and 0x4F, and plays their sound. Returns the number spawned. */

/* These canonical scalar owners are immutable ROM rodata. */

#include "COMMON/LONE/COLLISION_CURRENT_ACTOR.H"
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"




extern f32 g_particleInitialVelocityScale;

extern void Graphu64_TransformDirection(MatrixF *, CVector3 *, CVector3 *);
extern void Graphu64_IdentityMatrix(MatrixF *);
extern CQuatern Gobjinst_BuildTargetAimOrientation(LevelActor *, CVector3);
extern void BuildDirectionMatrix(MatrixF *, CVector3 *);
extern void Graphu64_ConvertMatrixToFloat(MatrixF *, PackedMatrixWords *);
extern void ScaleMatrixLocal(MatrixF *, f32, f32, f32);
extern void TranslateMatrix(void *, f32, f32, f32);
extern void Particle_Release(EffectSystem *, Shared_Particle *);
extern void Textload_LocateTextureResource(u32 *, s32);
extern void GameObject_ResetActorMotion(Shared_Particle *);
extern f32 Rumble_SamplePackedFloatRange(s32);
#define Rumble_SamplePackedFloatRange(cell) Rumble_SamplePackedFloatRange(VALUE_BITS(s32, cell))


extern void Playerai_StartTransitionState(void *, int);
extern void Fx_AttachActorRibbon(void *, Shared_Particle *, s32);
extern void *Gdynlight_AllocateWorldLight(void *, s32);
extern void Particle_PlayAttachedSound(Shared_Particle *, s32);
extern void Particle_StopSound(void *);
extern void Gregion_ShiftColorHue(s8, u8, u8, u8, u8 *, u8 *, u8 *);

extern void Gregion_DarkenColor(u8, u8, u8, u8, u8 *, u8 *, u8 *);

/* The flag words of an effect are signed in their records; these read and write them as bit sets. */
#define EFFECT_HAS(value, mask) (((u32)(value) & (u32)(mask)) != 0U)
#define EFFECT_SET(field, mask) ((field) = (__typeof__(field))((u32)(field) | (u32)(mask)))

/* The effect lists of a system: the active list an effect record names. */
enum { EFFECT_LISTS = 3 };

static inline u8 effect_spawn_list_index(u8 index) {
    if (index >= EFFECT_LISTS) {
        G_Fatal("an effect names list %u of %d", (unsigned)index, EFFECT_LISTS);
    }
    return index;
}

/* A count in 0 to range. A range of -1 leaves no value to draw, as a range of 0 does. */
static inline s32 effect_spawn_random_count(s32 range) {
    return range != 0 && range != -1 ? Graphu64_NextRandom() % (range + 1) : 0;
}

static inline Shared_Particle *effect_spawn_find_owned(IntrusiveList *list, void *ownerId, EffectEntry *entry) {
    Shared_Particle *effect;

    effect = ((Shared_Particle *)(list->head));
#line 67
    if (entry != 0) {
        for (; effect != 0; effect = ((Shared_Particle *)(effect->next))) {
#line 69
            if (((void *)(effect->effectOwnerId))== ownerId && ((EffectEntry *)(effect->desc))== entry) {
#line 70
                return effect;
            }
        }
    } else {
        for (; effect != 0; effect = ((Shared_Particle *)(effect->next))) {
#line 75
            if (((void *)(effect->effectOwnerId))== ownerId) {
#line 76
                return effect;
            }
        }
    }
    return 0;
}

/* Clears all that an earlier effect left in a slot taken from the free list. The slot keeps its kind and definition, and
 * the list it joins sets its links. A slot freed by eviction still holds its looping voice, which ends here. */
static inline void effect_spawn_clear(Shared_Particle *effect) {
    const u8 kind = effect->inst.kind;
    void *const definition = effect->inst.definition;

    Particle_StopSound(effect);
    memset(effect, 0, sizeof *effect);
    effect->inst.kind = kind;
    effect->inst.definition = definition;
    effect->flags = 0x100;
}

static inline Shared_Particle *effect_spawn_allocate(EffectSystem *sys, u8 index) {
    Shared_Particle *effect;
    IntrusiveList *list;
    s32 i;

    index = effect_spawn_list_index(index);
    if (((uintptr_t)(sys->free.head))== 0) {
#line 89
        for (i = 0; i <= index; i++) {
            if (((uintptr_t)((&sys->lists[i])->tail))!= 0) {
#line 91
                Particle_Release(sys, ((Shared_Particle *)((&sys->lists[i])->tail)));
#line 92
                break;
            }
        }
    }
    effect = ((Shared_Particle *)(sys->free.head));
#line 97
    if (effect == 0) {
        return 0;
    }
    List_RemoveIntrusive(&sys->free, effect);
    effect_spawn_clear(effect);
    list = &sys->lists[index];
    List_PrependIntrusive(list, effect);
    effect->list = list;
    return effect;
}

static inline void effect_spawn_aim(Shared_Particle *effect, CollisionResult *aimTarget, CVector3 *vel, s32 sourceType) {
    MatrixF targetMtx;
    MatrixF targetInv;
    CVector3 up;
    LevelActor *targetActor;
    s32 targetTeam;

    if (aimTarget->matrixIndex != -1) {
        effect->space = -4;
        targetActor = ((LevelActor *)(g_currentActorInstance.actor));
#line 120
        targetTeam = aimTarget->bounds.effectKind + 0; /* promoted with its sign */
        Graphu64_ConvertMatrixToFloat(&targetMtx, &((PackedMatrixWords *)(targetActor->animationMatrices))[g_currentActorInstance.matrixIndex]);
#line 122
        Graphu64_InvertAffineMatrix(targetInv.m[0], targetMtx.m[0]);
        Graphu64_TransformPoint(&targetInv, &aimTarget->origin, &effect->attachmentPosition);
        up = g_currentActorInstance.direction;
        Graphu64_NormalizeVec3(&up.x);
        Graphu64_TransformDirection(&targetInv, &up, vel);
        effect->target = targetActor;
#line 128
        EFFECT_SET(effect->flags, 0x10000U);
        effect->collisionNode = (__typeof__(effect->collisionNode))g_currentActorInstance.matrixIndex;
        if (effect->inst.type == 86 && targetTeam == sourceType) {
            EFFECT_SET(effect->flags, 0x4000000U);
        }
    }
}

/* What one call of Particle_SpawnEffectGroup works with: its arguments, the template in hand and what that template set
 * up for its effects. A template of attachment mode 4 can change the requested mode for the templates after it, and an
 * aimed effect leaves its matrix and its direction for the effects after it. */
typedef struct EffectSpawn {
    EffectSystem *sys;
    void *resource;
    void *source;
    void *owner;
    void *ownerId;
    s32 *refCount;
    void *followTarget;
    const SharedPlayer *anchor;
    CVector3 *aim;
    CVector3 inheritedVelocity;
    CQuatern rotation;
    CVector3 pos;
    s32 kind;
    s32 requestedMode;
    s32 spawnFlags;
    u8 playerMask;
    EffectEntry *entry;
    s32 mode;
    s32 extraFlags;
    MatrixF mtx;
    CVector3 direction;
} EffectSpawn;

static const struct EffectParams *spawn_general(const EffectSpawn *spawn) {
    return Effect_PackRef(spawn->resource, spawn->entry->generalRef);
}

/* Draws a number from the range a cell of a template record holds. */
static f32 spawn_sample(const EffectSpawn *spawn, u32 ref, s32 cell) {
    return Rumble_SamplePackedFloatRange(((CharacterScreenCell *)(Effect_PackRef(spawn->resource, ref)))[cell]);
}

/* Draws a vector from three cells of a template record, one step of cells apart. */
static CVector3 spawn_sample_vector(const EffectSpawn *spawn, u32 ref, s32 first, s32 step) {
    CVector3 drawn;
    drawn.x = spawn_sample(spawn, ref, first);
    drawn.y = spawn_sample(spawn, ref, first + step);
    drawn.z = spawn_sample(spawn, ref, first + 2 * step);
    return drawn;
}

static s32 spawn_source_kind(const EffectSpawn *spawn) {
    return ((const LevelActor *)(spawn->source))->kind;
}

/* Whether a template that spawns once for an owner has no effect of that owner yet. */
static bool spawn_owner_is_free(const EffectSpawn *spawn) {
    if (!EFFECT_HAS(spawn->entry->flags, 0x80U) || spawn->ownerId == 0) {
        return true;
    }
    IntrusiveList *list = &spawn->sys->lists[effect_spawn_list_index((u8)spawn_general(spawn)->listIndex)];
    return effect_spawn_find_owned(list, spawn->ownerId, spawn->entry) == 0;
}

/* Whether the first player stands where a template wants it: near for one kind and far for another. */
static bool spawn_distance_fits(const EffectSpawn *spawn) {
    CVector3 pos = spawn->pos;
    CVector3 anchor;
    CVector3 delta = {0.0f, 0.0f, 0.0f};
    f32 distSq;

    if (spawn->anchor != 0) {
        anchor = spawn->anchor->actor.position0;
        Graphu64_SubtractVectors(&delta, &pos, &anchor);
    }
    distSq = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
    if (EFFECT_HAS(spawn->entry->flags, 0x400000U)) {
        return !(262144.0f <= distSq);
    }
    if (EFFECT_HAS(spawn->entry->flags, 0x200000U)) {
        return !(distSq <= 262144.0f);
    }
    return true;
}

/* The mode of a template that takes it from the request: one of the three surface modes, or the floor. */
static s32 spawn_surface_mode(s32 requestedMode) {
    switch (requestedMode) {
        case -5:
        case -3:
        case -2:
            return requestedMode;
        default:
            return -3;
    }
}

/* Sets the frame the effects of a template are placed in. Tells whether the request fits the template. */
static bool spawn_choose_mode(EffectSpawn *spawn) {
    const Shared_Particle *particleSource = spawn->source;

    switch (spawn_general(spawn)->attachmentMode) {
        case 6:
            spawn->mode = -7;
            return true;
        case 5:
            spawn->mode = -6;
            return true;
        case 0:
            spawn->mode = -4;
            return true;
        case 1:
            spawn->mode = -5;
            return true;
        case 3:
            spawn->mode = spawn->requestedMode >= 0 ? spawn->requestedMode : 0;
            return spawn->requestedMode >= 0;
        case 4:
            if (spawn_source_kind(spawn) == 2 && particleSource->space == -8) {
                spawn->requestedMode = -8;
                g_currentActorInstance.normal = particleSource->direction;
            }
            spawn->mode = spawn->requestedMode;
            return true;
        default:
            spawn->mode = spawn_surface_mode(spawn->requestedMode);
            return true;
    }
}

/* Whether the blood setting shows a template: one of blood needs it on and one that stands in for blood needs it off. */
static bool spawn_blood_fits(const EffectSpawn *spawn) {
    const bool blood = EFFECT_HAS(spawn->entry->flags, 0x2000000U);
    const bool standIn = EFFECT_HAS(spawn->entry->flags, 0x4000000U);
    const bool shown = g_gameSettings.bloodMode != 0 && EFFECT_HAS(spawn->spawnFlags, 1U);

    if (blood && !shown) {
        return false;
    }
    return !standIn || g_gameSettings.bloodMode == 0;
}

/* Rolls the chance of a template. One that is sure rolls nothing. */
static bool spawn_chance_hits(const EffectSpawn *spawn) {
    const s32 chance = (s32)spawn_general(spawn)->chance;
    return chance == 100 || Graphu64_NextRandom() % 1000 + 1 <= chance * 10;
}

/* Whether a template spawns for this call. Every check runs, since the mode of one template carries to the next and the
 * chance takes its roll from the stream of the match also for a template that another check stopped. */
static bool spawn_template_applies(EffectSpawn *spawn) {
    bool applies = (spawn->entry->playerMask & spawn->playerMask) != 0;
    applies = spawn_owner_is_free(spawn) && applies;
    applies = spawn_distance_fits(spawn) && applies;
    applies = spawn_choose_mode(spawn) && applies;
    applies = spawn_blood_fits(spawn) && applies;
    applies = spawn_chance_hits(spawn) && applies;
    return applies;
}

/* Builds the matrix of the particle an effect comes from, once for the frame. One view alone turns it to its camera. */
static void spawn_build_source_matrix(Shared_Particle *source) {
    CVector3 local;

    if (EFFECT_HAS(source->flags, PARTICLE_FLAG_MATRIX_BUILT)) {
        return;
    }
    if (g_gameSession.players->active.count == 1) {
        GameplayCamera *camera = g_gameSession.players->active.head;
        Graphu64_TransformPoint(camera->worldToView, &source->inst.pos, &local);
        Particle_BuildMatrix(source, &source->mtx[g_lightingBufferIndex], camera, local.z < 0.0f ? -local.z : local.z);
    } else {
        Particle_BuildMatrix(source, &source->mtx[g_lightingBufferIndex], 0, 0.0f);
    }
    EFFECT_SET(source->flags, PARTICLE_FLAG_MATRIX_BUILT);
}

/* Takes the frame of the particle an effect comes from, in the units of its picture and at the foot of one that stands. */
static void spawn_use_particle_frame(EffectSpawn *spawn) {
    Shared_Particle *source = spawn->source;
    f32 scale = 0.09765625f;

    spawn_build_source_matrix(source);
    Graphu64_ConvertMatrixToFloat(&spawn->mtx, &source->mtx[g_lightingBufferIndex]);
    if (source->desc->rangeModeFlag != 0) {
        scale = 2.857143f;
    }
    ScaleMatrixLocal(&spawn->mtx, scale, scale, scale);
    if (EFFECT_HAS(source->desc->flags, 8U)) {
        TranslateMatrix(&spawn->mtx, 0.0f, -source->size.y * source->size.z, 0.0f);
    }
}

/* Takes the frame of what an effect comes from. An effect of a fighter carries the flag of one placed through it. */
static void spawn_use_source_frame(EffectSpawn *spawn) {
    const LevelActor *source = spawn->source;

    switch (source->kind) {
        case 2:
            spawn_use_particle_frame(spawn);
            break;
        case 1:
            spawn->extraFlags = PARTICLE_FLAG_CARRIED;
            Graphu64_BuildScaleMatrix(&spawn->mtx, -1.0f, 1.0f, -1.0f);
            break;
        default:
            Graphu64_BuildTranslationMatrix(&spawn->mtx, source->position0.x, source->position0.y, source->position0.z);
            break;
    }
}

/* Builds the matrix that turns the directions and offsets of a template. */
static void spawn_build_matrix(EffectSpawn *spawn) {
    CQuatern turn = spawn->rotation;

    spawn->extraFlags = 0;
    if (EFFECT_HAS(spawn->entry->flags, 0x8000U)) {
        spawn_use_source_frame(spawn);
    } else if (EFFECT_HAS(spawn->entry->flags, 0x1000000U)) {
        Graphu64_IdentityMatrix(&spawn->mtx);
    } else {
        if (EFFECT_HAS(spawn->entry->flags, 0x40000U)) {
            turn = Gobjinst_BuildTargetAimOrientation(spawn->owner, spawn->pos);
        }
        MatrixFromQuaternion(&turn.x, &spawn->mtx.m[0][0]);
    }
}

/* Names a fresh effect: its template, its texture and those it belongs to. */
static void spawn_identify(const EffectSpawn *spawn, Shared_Particle *effect) {
    u32 *bits = (u32 *)&effect->model;

    /* A slot taken from the pool never glides from the shot that had it before. */
    R_InterpGlobalCutOwner((uint64_t)(uintptr_t)effect);
    Textload_LocateTextureResource(bits, spawn->entry->textureId);
    GameObject_ResetActorMotion(effect);
    effect->inst.type = (u16)spawn->kind;
    effect->desc = spawn->entry;
    effect->space = (__typeof__(effect->space))spawn->mode;
    if (spawn_source_kind(spawn) == 2) {
        effect->source = spawn->source;
    }
    effect->effectOwnerId = spawn->ownerId;
    effect->owner = spawn->owner;
    effect->ownerId = spawn->refCount;
    if (spawn->refCount != 0) {
        (*spawn->refCount)++;
    }
    effect->target = spawn->followTarget;
    EFFECT_SET(effect->flags, (u32)spawn->spawnFlags | (u32)spawn->extraFlags);
}

/* Sets when an effect starts, how it sways and which frame it begins with. */
static void spawn_set_timing(const EffectSpawn *spawn, Shared_Particle *effect, s32 life) {
    const u32 wave = spawn->entry->sineWaveRef;
    const s32 spread = spawn_general(spawn)->emitSpread + 0; /* signed */

    if (spread < 0) {
        effect->time = (f32)spread;
    } else {
        effect->time = -(f32) (effect_spawn_random_count(spread));
    }
    effect->sineAngleX = spawn_sample(spawn, wave, 2) * g_particleAngularVelocityScale;
    effect->sineAngleSpeedX = spawn_sample(spawn, wave, 1) * 0.41887906f;
    effect->sineAmplitudeX = spawn_sample(spawn, wave, 0);
    effect->sineAngleY = spawn_sample(spawn, wave, 5) * g_particleAngularVelocityScale;
    effect->sineAngleSpeedY = spawn_sample(spawn, wave, 4) * 0.41887906f;
    effect->sineAmplitudeY = spawn_sample(spawn, wave, 3);
    if (EFFECT_HAS(spawn->entry->flags, 2U)) {
        effect->frame = (f32)(effect_spawn_random_count(life));
    }
    effect->lifetime = spawn_general(spawn)->animationParameter;
    effect->life = (__typeof__(effect->life))life;
    effect->fixedSpriteFrame = -1;
}

static bool spawn_is_nonzero(const CVector3 *vector) {
    return vector->x != 0.0f || vector->y != 0.0f || vector->z != 0.0f;
}

/* Draws the direction of an effect from its template and turns it by the matrix. */
static void spawn_draw_direction(EffectSpawn *spawn) {
    CVector3 drawn = spawn_sample_vector(spawn, spawn->entry->directionRef, 0, 1);

    Graphu64_NormalizeVec3(&drawn.x);
    if (spawn_is_nonzero(&drawn)) {
        Graphu64_TransformPoint(&spawn->mtx, &drawn, &spawn->direction);
    } else {
        spawn->direction = drawn;
    }
}

/* Points an effect along the normal of the contact. */
static void spawn_face_contact(Shared_Particle *effect) {
    effect->direction = g_currentActorInstance.normal;
    Graphu64_NormalizeVec3(&effect->direction.x);
}

/* Points an effect that has no aim. It draws its direction also when it takes the one of the contact. */
static void spawn_point(EffectSpawn *spawn, Shared_Particle *effect) {
    spawn_draw_direction(spawn);
    if (spawn->mode == -8) {
        spawn_face_contact(effect);
    } else {
        effect->direction = spawn->direction;
    }
}

/* Points an effect at its aim. One in the frame of a contact takes the normal of it and draws nothing. */
static void spawn_point_at_aim(EffectSpawn *spawn, Shared_Particle *effect) {
    CVector3 aimDelta;

    Graphu64_SubtractVectors(&aimDelta, spawn->aim, &effect->inst.pos);
    Graphu64_NormalizeVec3(&aimDelta.x);
    BuildDirectionMatrix(&spawn->mtx, &aimDelta);
    if (spawn->mode == -8) {
        spawn_face_contact(effect);
    } else {
        spawn_draw_direction(spawn);
        effect->direction = spawn->direction;
    }
}

/* Sets the size, the turn and the opacity an effect starts with, and how the first two change. */
static void spawn_set_shape(const EffectSpawn *spawn, Shared_Particle *effect) {
    effect->size = spawn_sample_vector(spawn, spawn->entry->scaleRef, 0, 2);
    effect->growth = spawn_sample_vector(spawn, spawn->entry->scaleRef, 1, 2);
    effect->rot = spawn_sample_vector(spawn, spawn->entry->rotationRef, 0, 2);
    effect->rotSpeed = spawn_sample_vector(spawn, spawn->entry->rotationRef, 1, 2);
    if (EFFECT_HAS(spawn->entry->flags, 0x80000U) && spawn->entry->alphaMode == 1) {
        effect->opacity = 0;
        effect->alpha = 0.0f;
    } else {
        effect->opacity = 0xFF;
        effect->alpha = 255.0f;
    }
}

/* Puts an effect at the place of the call, moved by the offset of its template. */
static void spawn_place(EffectSpawn *spawn, Shared_Particle *effect) {
    CVector3 moved;
    CVector3 offset;

    effect->inst.pos = spawn->pos;
    offset = spawn_sample_vector(spawn, spawn->entry->offsetRef, 0, 1);
    if (!spawn_is_nonzero(&offset)) {
        return;
    }
    Graphu64_TransformPoint(&spawn->mtx, &offset, &moved);
    if (!EFFECT_HAS(spawn->entry->flags, 0x8000U)) {
        Graphu64_AddVec3(&moved, &spawn->pos, &moved);
    }
    effect->inst.pos = moved;
}

/* How far the colours of one effect stray from those of its template. */
typedef struct EffectTint {
    s8 hue;
    u8 saturation;
    u8 value;
} EffectTint;

/* Draws a number below a limit. A limit of zero draws nothing. */
static u8 spawn_random_below(s32 limit) {
    return limit != 0 ? (u8)(Graphu64_NextRandom() % limit) : 0;
}

/* Gives a colour of a template the tint of one effect. */
static void spawn_tint(const u8 from[3], EffectTint tint, u8 to[3]) {
    u8 hue, saturation, value;
    u8 red, green, blue;

    Gregion_ShiftColorHue(tint.hue, from[0], from[1], from[2], &hue, &saturation, &value);
    Gregion_DesaturateColor(tint.saturation, hue, saturation, value, &red, &green, &blue);
    Gregion_DarkenColor(tint.value, red, green, blue, &to[0], &to[1], &to[2]);
}

static void spawn_set_colors(const EffectSpawn *spawn, Shared_Particle *effect) {
    const struct CROMParticleColor_t *color = Effect_PackRef(spawn->resource, spawn->entry->colorRef);
    EffectTint tint = {0};

    if (color->m_RandomizeHue != 0) {
        tint.hue = (s8)(Graphu64_NextRandom() % (color->m_RandomizeHue * 2) - (u8) color->m_RandomizeHue);
    }
    tint.saturation = spawn_random_below(color->m_RandomizeSaturation);
    tint.value = spawn_random_below(color->m_RandomizeValue);
    spawn_tint(color->m_WhiteColor, tint, effect->prim);
    spawn_tint(color->m_BlackColor, tint, effect->env);
}

/* Whether an effect belongs to a fighter. */
static bool spawn_has_fighter(const Shared_Particle *effect) {
    const LevelActor *owner = effect->owner;
    return owner != NULL && owner->kind == 1 && EFFECT_HAS(owner->flags, 0x300000U);
}

/* Sets what an effect does at a hit and how it falls and slows down. */
static void spawn_set_physics(const EffectSpawn *spawn, Shared_Particle *effect) {
    const EffectEntry *entry = spawn->entry;
    const struct EffectMotion *motion = Effect_PackRef(spawn->resource, entry->physicsRef);

    effect->collisionFlags = (__typeof__(effect->collisionFlags))g_effectRenderDefaults.dwFlags;
    effect->mode0 = (__typeof__(effect->mode0))entry->instanceBehavior;
    effect->mode1 = (__typeof__(effect->mode1))entry->wallBehavior;
    effect->mode2 = (__typeof__(effect->mode2))entry->groundBehavior;
    effect->restGate = Rumble_SamplePackedFloatRange(motion->gravity);
    effect->bounceReturnEnergy = Menu_ExpandFloatHighWord(motion->bounceEnergy);
    effect->rotationScale = Menu_ExpandFloatHighWord(motion->groundFriction);
    effect->airFriction = Menu_ExpandFloatHighWord(motion->airFriction);
    effect->waterFriction = Menu_ExpandFloatHighWord(motion->waterFriction);
    const bool carries = effect->mode0 == 8 || effect->mode1 == 8 || effect->mode2 == 8;
    if (carries && spawn_has_fighter(effect)) {
        Playerai_StartTransitionState(((LevelActor *)(effect->owner))->behavior.animation, 0);
    }
}

/* Whether a hit of an effect runs the callback of its template, or its kind counts as one that does. */
static bool spawn_calls_back(const EffectSpawn *spawn) {
    /* 0xFFFF is an effect without a contact callback. */
    const u16 callbackKind = ((struct EffectModel *)(Effect_PackRef(spawn->resource, spawn->entry->impactRef)))->callbackKind;
    const bool named = callbackKind != 0xFFFF && EFFECT_HAS(g_effectCallbackFlags[callbackKind].flags, 1U);
    return named || spawn->kind == 104;
}

/* Carries the collision flags of a template over to its effect. */
static void spawn_set_collision_flags(const EffectSpawn *spawn, Shared_Particle *effect) {
    if (spawn->kind == 257 || spawn->kind == 296) {
        EFFECT_SET(effect->collisionFlags, 4U);
    }
    if (EFFECT_HAS(spawn->entry->flags, 0x100000U)) {
        EFFECT_SET(effect->collisionFlags, 0x40000U);
    }
    if (EFFECT_HAS(spawn->entry->flags, 0x800U)) {
        EFFECT_SET(effect->collisionFlags, 0x2000U);
    }
    if (EFFECT_HAS(spawn->entry->flags, 0x40000000U)) {
        EFFECT_SET(effect->collisionFlags, 0x4000U);
    }
    if (spawn_calls_back(spawn)) {
        EFFECT_SET(effect->collisionFlags, 0x20000U);
    }
}

/* Puts an effect into the draw list before the others of its template. The first of a template goes to the end its flag
 * names. */
static void spawn_join_group(const EffectSpawn *spawn, Shared_Particle *effect) {
    Shared_Particle *other = (Shared_Particle *)spawn->sys->groups.head;

    if (spawn_general(spawn)->groupMode == 3) {
        return;
    }
    while (other != 0 && other->desc != effect->desc) {
        other = (Shared_Particle *)other->groupNext;
    }
    if (other != 0) {
        List_InsertBeforeIntrusive(&spawn->sys->groups, other, effect);
    } else if (EFFECT_HAS(((EffectEntry *)(effect->desc))->flags, 0x2000U)) {
        List_PrependIntrusive(&spawn->sys->groups, effect);
    } else {
        List_AppendIntrusive(&spawn->sys->groups, effect);
    }
    EFFECT_SET(effect->flags, 0x1000000U);
}

/* Hangs the ribbon, the light and the sound of a template on its effect. */
static void spawn_attach(const EffectSpawn *spawn, Shared_Particle *effect) {
    const EffectEntry *entry = spawn->entry;
    const s32 sound = entry->sound;

    effect->initialMotion = g_particleInitialMotionValue;
    Particle_Attach((Shared_Particle *)effect, 0, 0);
    if (entry->ribbonId != -1) {
        Fx_AttachActorRibbon(&g_actorParticleScene, effect, entry->ribbonId);
    }
    if (entry->lightId != -1) {
        effect->handle = Gdynlight_AllocateWorldLight(&g_world.resources.dynamicLightPool, entry->lightId);
    }
    if (EFFECT_HAS(effect->flags, 0x200000U) || sound == 0) {
        return;
    }
    switch (effect->inst.type) {
        case 34:
        case 95:
        case 96:
            Particle_PlayAttachedSound(effect, sound);
            break;
        default:
            G_SoundShot((uint32_t)sound, effect->inst.pos, -1, spawn->source);
            break;
    }
}

/* Starts one effect of the template in hand. The order of the steps is the order of their draws from the stream of the
 * match. */
static void spawn_start_effect(EffectSpawn *spawn, Shared_Particle *effect, s32 life) {
    CVector3 *velocity = &effect->inst.velocity;
    CollisionResult *aimTarget = &g_currentActorInstance;
    const struct EffectMotion *motion = Effect_PackRef(spawn->resource, spawn->entry->physicsRef);

    spawn_identify(spawn, effect);
    spawn_set_timing(spawn, effect, life);
    if (spawn->aim == 0) {
        spawn_point(spawn, effect);
    }
    spawn_set_shape(spawn, effect);
    spawn_place(spawn, effect);
    if (spawn->aim != 0) {
        spawn_point_at_aim(spawn, effect);
    }
    effect->prevPos = effect->inst.pos;
    effect->attachmentPosition = effect->inst.pos;
    Graphu64_ScaleVector(velocity, &spawn->direction, Rumble_SamplePackedFloatRange(motion->speed));
    if (EFFECT_HAS(spawn->entry->flags, 0x20U)) {
        Graphu64_AddVec3(velocity, velocity, &spawn->inheritedVelocity);
    }
    spawn_set_colors(spawn, effect);
    spawn_set_physics(spawn, effect);
    spawn_join_group(spawn, effect);
    spawn_set_collision_flags(spawn, effect);
    Graphu64_ScaleVector(velocity, velocity, g_particleInitialVelocityScale);
    const bool sticks = spawn->kind == 45 || spawn->kind == 79;
    if (sticks && spawn_source_kind(spawn) == 2 && aimTarget->actor != NULL) {
        effect_spawn_aim(effect, aimTarget, velocity, 2);
    }
    spawn_attach(spawn, effect);
    spawn->sys->last = effect;
}

/* Spawns the effects of the template in hand and returns how many there are. It stops early when no slot is free. */
static s32 spawn_template(EffectSpawn *spawn) {
    const struct EffectParams *general = spawn_general(spawn);
    s32 count = 0;
    s32 wanted;

    spawn_build_matrix(spawn);
    wanted = general->countBase + effect_spawn_random_count(general->countRange);
    for (s32 i = 0; i < wanted; i++) {
        const s32 life = general->lifeBase + effect_spawn_random_count(general->lifeRange);
        if (life == 0) {
            continue;
        }
        Shared_Particle *effect = effect_spawn_allocate(spawn->sys, (u8)general->listIndex);
        if (effect == 0) {
            break;
        }
        count++;
        spawn_start_effect(spawn, effect, life);
    }
    return count;
}

/* Sorts out what owns the effects. A prop owns them by its resource flags alone. */
static void spawn_set_owner(EffectSpawn *spawn, void *owner) {
    spawn->owner = owner;
    spawn->ownerId = 0;
    if (owner == 0) {
        return;
    }
    switch (((LevelActor *)(owner))->kind) {
        case 1:
        case 2:
            spawn->ownerId = owner;
            break;
        case 0:
            spawn->ownerId = (void *)(intptr_t)((LevelActor *)owner)->resourceFlags;
            spawn->owner = 0;
            break;
        default:
            break;
    }
}

s32 Particle_SpawnEffectGroup(EffectSystem *sys, void *source, void *owner, s32 *refCount, void *followTarget, s32 kind,
                  CVector3 inheritedVelocity, CQuatern rotation, CVector3 pos, CVector3 *aim, s32 requestedMode, s32 spawnFlags) {
    CollisionResult target;
    EffectSpawn spawn = {.sys = sys, .source = source, .refCount = refCount, .followTarget = followTarget, .aim = aim,
                         .inheritedVelocity = inheritedVelocity, .rotation = rotation, .pos = pos, .kind = kind,
                         .requestedMode = requestedMode, .spawnFlags = spawnFlags};
    EffectBlock *block;
    s32 first;
    s32 last;
    s32 count = 0;

    /* A paused world spawns nothing. The pause flag alone says so, and a resume clears it. */
    if (g_gameSession.simFrozen != 0) {
        return 0;
    }
    spawn.resource = sys->resource;
    g_collisionCurrentActor = &target;
    sys->last = NULL;
    block = GetPackSection(spawn.resource, 1);
    if (Defs_FindSortedGroupRange((u32 *)block->entries, block->count, (u32)kind, &first, &last) != 0) {
        EffectEntry *entries = ((EffectBlock *)GetPackSection(spawn.resource, 2))->entries;
        spawn.anchor = (const SharedPlayer *)g_transientPlayerList;
        spawn.playerMask = g_gameSettings.local != 0 ? 2 : 1;
        spawn_set_owner(&spawn, owner);
        for (s32 i = first; i <= last; i++) {
            spawn.entry = &entries[i];
            if (spawn_template_applies(&spawn)) {
                count += spawn_template(&spawn);
            }
        }
    }
    g_collisionCurrentActor = &g_currentActorInstance;
    return count;
}
