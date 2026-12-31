#include "ENGINE/BITS.H"
#include <math.h>
#include "include_asm.h"
#include "COMMON/LONE/PARTICLE_PITCH_MATRIX_SCRATCH.H"
#include "COMMON/GAMEPLAY_ROUND_RULES.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "TYPES.H"
#include "GAME/BUILDDIRECTIONMATRIX.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "particle/PARTICLE_BUILDMATRIX.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "GREGION/GREGION.H"

extern void BuildDirectionMatrix(void *matrix, CVector3 *direction);
extern f32 Region_GetPolygonHeight(Node75 *node, f32 x, f32 z);
extern void MatrixFromQuaternion(f32 *, f32 *);
extern void Graphu64_MultiplyAffineMatrices(f32 *out, f32 *left, f32 *right);








/* Returns the matrix a particle's alignment places it in, or null for world space. Matrices built here go to the
 * scratch matrix g_particleYawMatrixScratch; g_particlePitchMatrixScratch is the lying-flat basis (a quarter turn about X), tilted to the floor's
 * slope for a floor particle on the floor and to the cached slope for a ceiling one. */
f32 *Particle_ParentTransform(Shared_Particle *particle, GameplayCamera *camera) {
    f32 tilt[16];
    CQuatern up;
    f32 *matrix;
    f32 value;

    switch (particle->space) {
    case PARTICLE_ALIGN_TRAVEL:
        matrix = g_particleYawMatrixScratch;
        BuildDirectionMatrix(matrix, &particle->direction);
        return matrix;
    case PARTICLE_ALIGN_BILLBOARD_UPRIGHT:
        if (camera == 0) {
            return 0;
        }
        return camera->faceScreenUpright;
    case PARTICLE_ALIGN_BILLBOARD:
    case PARTICLE_ALIGN_BILLBOARD_ALT:
        if (camera == 0) {
            return 0;
        }
        return camera->faceScreen;
    case PARTICLE_ALIGN_FLOOR:
        value = Region_GetPolygonHeight(0, particle->inst.pos.x, particle->inst.pos.z);
        if (particle->inst.pos.y - value <= 0.01f) {
            Region_GetPolygonUpQuat(&up, 0);
            MatrixFromQuaternion(&up.x, tilt);
            matrix = g_particleYawMatrixScratch;
            Graphu64_MultiplyAffineMatrices(matrix, g_particlePitchMatrixScratch, tilt);
            return matrix;
        }
        /* off the floor it lies flat */
        [[fallthrough]];
    case PARTICLE_ALIGN_FLAT:
        return g_particlePitchMatrixScratch;
    case PARTICLE_ALIGN_CEILING:
        Region_GetCachedUpQuat(&up, 0);
        MatrixFromQuaternion(&up.x, tilt);
        matrix = g_particleYawMatrixScratch;
        Graphu64_MultiplyAffineMatrices(matrix, g_particlePitchMatrixScratch, tilt);
        return matrix;
    case PARTICLE_ALIGN_EDGE_0:
    case PARTICLE_ALIGN_EDGE_1:
    case PARTICLE_ALIGN_EDGE_2:
        value = Region_GetTriangleEdgeAngle(0, particle->space);
        BuildYawMatrix(g_particleYawMatrixScratch, value);
        return g_particleYawMatrixScratch;
    default:
        break;
    }
    return 0;
}

/* Refreshes a particle that rides something and returns its position and direction through optional pointers: a
 * particle riding a target (flag 0x10000) of one of the bone-mounted types takes its position and direction from
 * the target's draw matrix for its collision node (or just the target's position when the target has no draw
 * matrices) and clears its region; a particle carried by its owner (flag 0x400000) places its local position through
 * the owner's orientation, or for a player owner (flags 0x300000) through its camera's view orientation, or the
 * player view transform when the player has no camera. */
extern void Graphu64_ConvertMatrixToFloat(f32 *dst, PackedMatrixWords *src);
extern void Graphu64_TransformDirection(void *matrix, CVector3 *in, CVector3 *out);
extern void Player_BuildPlayerViewTransform(SharedPlayer *player, f32 out[4][4]);
/* The types of particle that ride a bone of their target. */
static bool is_bone_mounted(u16 type) {
    switch (type) {
    case 2:
    case 11:
    case 15:
    case 45:
    case 79:
    case 86:
    case 294:
    case 298:
    case 306:
    case 1054:
        return true;
    default:
        return false;
    }
}

/* Takes the position and direction of a particle that rides a target from the target. */
static void ride_target(Shared_Particle *particle, CVector3 *position, CVector3 *direction) {
    const LevelActor *target = ((const LevelActor *)(particle->target));
    f32 matrix[16];

    if (is_bone_mounted(particle->inst.type)) {
        PackedMatrixWords *drawMatrices = ((PackedMatrixWords *)(target->animationMatrices));
        if (drawMatrices != 0) {
            Graphu64_ConvertMatrixToFloat(matrix, &drawMatrices[particle->collisionNode]);
            Graphu64_TransformPoint(matrix, &particle->attachmentPosition, position);
            Graphu64_TransformDirection(matrix, &particle->inst.velocity, direction);
            particle->direction = *direction;
        } else {
            *position = target->position0;
        }
        particle->inst.pos = *position;
    }
    particle->inst.region = 0;
}

/* The orientation that carries the local position of a particle on its owner. A fighter carries it by its view. */
static f32 *carrier_orientation(LevelActor *owner, f32 viewTransform[4][4]) {
    if (!((u32)owner->flags & 0x300000U)) {
        return owner->transform;
    }
    struct SharedPlayer *player = (struct SharedPlayer *)(owner->behavior.animation);
    if (player->view != 0) {
        return ((struct GameplayCamera *)(player->view))->viewOrient;
    }
    Player_BuildPlayerViewTransform(player, viewTransform);
    return viewTransform[0];
}

void Particle_Attach(Shared_Particle *particle, CVector3 *outPosition, CVector3 *outDirection) {
    CVector3 position = particle->inst.pos;
    CVector3 direction = particle->inst.velocity;
    f32 viewTransform[4][4];

    if ((u32)particle->flags & 0x10000U) {
        ride_target(particle, &position, &direction);
    }
    if ((u32)particle->flags & 0x400000U) {
        f32 *transform = carrier_orientation(((LevelActor *)(particle->owner)), viewTransform);
        Graphu64_TransformPoint(transform, &particle->attachmentPosition, &position);
        particle->inst.pos = position;
    }
    if (outPosition != 0) {
        *outPosition = position;
    }
    if (outDirection != 0) {
        *outDirection = direction;
    }
}

#include "COMMON/MTX.H"
#include "TYPES.H"
#include "COMMON/APPROACHLOCATION.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/MATH_HELPERS.H"
#include "particle/CAMERA_SCALE.H"
#include "ENGINE/SCENE_SAMPLEWORLDLIGHTING.H"

void Graphu64_CrossVectors(CVector3 *out, CVector3 *a, CVector3 *b);
void Graphu64_MatrixFromEulerXYZ(f32 *m, f32 x, f32 y, f32 z);
void Graphu64_IdentityMatrix(void *matrix);
void BuildRollMatrix(void *matrix, f32 angle);
extern void TranslateMatrix(void *, f32, f32, f32);
f32 Graphu64_GetTrianglePlaneHeight(void *node, f32 x, f32 z);
s32 Graphu64_LimitVectorLength(f32 *vector, f32 limit);
void ScaleMatrixLocal(void *matrix, f32 sx, f32 sy, f32 sz);
void SwapMatrixUpForward(void *matrix);
extern void CopyMatrix(void *, void *);
void Graphu64_BuildTranslationMatrix(void *matrix, f32 x, f32 y, f32 z);
void YawMatrix(void *matrix, f32 angle);
void PitchMatrix(void *matrix, f32 angle);
void Graphu64_ClampMatrixToFixedRange(f32 *matrix);
extern void Graphu64_ConvertMatrixToFixed(void *, void *);



/* Gap kept between a particle and the floor or ceiling it is clamped to, and how far a travel-aligned one is drawn
 * ahead of its position. */
#define PARTICLE_SURFACE_GAP 5.12f
/* A settling particle closer to the floor than this lands on it. */
#define PARTICLE_LANDING_HEIGHT 1.024f
/* Particles are drawn this many times deeper than their size. */
#define PARTICLE_DEPTH_STRETCH 10.24f
/* Model units per particle size unit. */
#define PARTICLE_MODEL_SCALE (35.0f / 1024.0f)
/* Particles further than this from the origin are pulled back to it before drawing. */
#define PARTICLE_MAX_DISTANCE 20000.0f
/* A stuck particle quivers about a point this far behind it, by up to 5 degrees at full strength. */
#define PARTICLE_QUIVER_PIVOT 66.56f
#define PARTICLE_QUIVER_STRENGTH_MAX 127.0f
#define PARTICLE_QUIVER_SWING (RW_PI_F6 * 5 / 180)

/* The share of a drawn wobble a particle has: it fades in over the first frames of its descriptor. */
static f32 wobble_fade(const EffectEntry *desc, f32 frame) {
    const s32 fadeInFrames = (s32)((struct Shared_ParticleSineWave *)(Effect_PackRef(g_world.batchSlotPool.resource, desc->sineWaveRef)))->fadeInFrames;
    if (fadeInFrames == 0) {
        return 1.0f;
    }
    const f32 fadeInLength = (f32)fadeInFrames;
    if (frame < fadeInLength) {
        return frame / fadeInLength;
    }
    return 1.0f;
}

/* Moves a drawn position along a side by a distance. */
static void offset_along(CVector3 *position, CVector3 *side, f32 distance) {
    CVector3 offset;
    Graphu64_ScaleVector(&offset, side, distance);
    Graphu64_AddVec3(position, position, &offset);
}

/* Negative sine amplitudes only offset where the particle is drawn (the particle update moves it for positive ones),
 * fading in over the descriptor's first frames: X across the travel direction, Y up from it. */
static void draw_wobble(Shared_Particle *particle, const EffectEntry *desc, CVector3 *position) {
    CVector3 up = {0, 1.0f, 0};
    CVector3 across;
    CVector3 side;
    CVector3 travel;

    if (particle->flags & ((u32)PARTICLE_FLAG_RIDING | (u32)PARTICLE_FLAG_STUCK)) {
        return;
    }
    const f32 frame = particle->time;
    if (!(frame > 0.0f)) {
        return;
    }
    const f32 fade = wobble_fade(desc, frame);
    travel = particle->direction;
    if (particle->sineAmplitudeX < 0.0f) {
        Graphu64_CrossVectors(&side, &up, &travel);
        offset_along(position, &side, sinf(particle->sineAngleX) * -particle->sineAmplitudeX * fade);
    }
    if (particle->sineAmplitudeY < 0.0f) {
        Graphu64_CrossVectors(&across, &up, &travel);
        Graphu64_CrossVectors(&side, &across, &travel);
        offset_along(position, &side, sinf(particle->sineAngleY) * -particle->sineAmplitudeY * fade);
    }
}

/* A free model points its Z axis along the direction it was attached with (else its travel), its X axis level, and
 * turns by its rotation on top, a quarter turn pitched up. */
static void free_model_orientation(const Shared_Particle *particle, CVector3 attachedDirection, f32 *local) {
    f32 orientation[16], basis[16];
    CVector3 up = {0, 1.0f, 0};
    CVector3 axisX;
    CVector3 axisY;
    CVector3 axisZ;

    Graphu64_MatrixFromEulerXYZ(orientation, particle->rot.x + RW_PI_F6 / 2, particle->rot.y, particle->rot.z);
    if ((attachedDirection.x == 0.0f) && (attachedDirection.y == 0.0f) && (attachedDirection.z == 0.0f)) {
        axisZ = particle->direction;
    } else {
        axisZ = attachedDirection;
    }
    Graphu64_NormalizeVec3(&axisZ.x);
    Graphu64_CrossVectors(&axisX, &up, &axisZ);
    Graphu64_CrossVectors(&axisY, &axisX, &axisZ);
    Graphu64_IdentityMatrix(basis);
    Graphu64_NormalizeVec3(&axisX.x);
    Graphu64_NormalizeVec3(&axisY.x);
    Graphu64_NormalizeVec3(&axisZ.x);
    basis[0] = axisX.x;
    basis[1] = axisX.y;
    basis[2] = axisX.z;
    basis[4] = axisY.x;
    basis[5] = axisY.y;
    basis[6] = axisY.z;
    basis[8] = axisZ.x;
    basis[9] = axisZ.y;
    basis[10] = axisZ.z;
    Graphu64_MultiplyAffineMatrices(local, orientation, basis);
}

/* The orientation of a model particle, or the roll and slide of a sprite. */
static void orient_particle(Shared_Particle *particle, CVector3 attachedDirection, f32 *local) {
    if (((EffectEntry *)(particle->desc))->rangeModeFlag != 0) {
        if (particle->space == PARTICLE_ALIGN_WORLD) {
            free_model_orientation(particle, attachedDirection, local);
        } else {
            Graphu64_MatrixFromEulerXYZ(local, particle->rot.x, particle->rot.y + RW_PI_F6, particle->rot.z);
        }
        Scene_SampleWorldLighting(&g_world, &particle->inst.pos, &particle->lighting[g_lightingBufferIndex]);
        return;
    }
    BuildRollMatrix(local, particle->rot.z);
    /* A sprite rolls by rot.z and slides by -rot.x, -rot.y in its own plane. */
    if ((particle->rot.x != 0.0f) || (particle->rot.y != 0.0f)) {
        TranslateMatrixLocal(local, -particle->rot.x, -particle->rot.y, 0.0f);
    }
}

/* Keeps a floor particle on or just above the floor. */
static void rest_on_floor(Shared_Particle *particle, const EffectEntry *desc, CVector3 *position) {
    const f32 floorHeight = Region_GetPolygonHeight(0, position->x, position->z);
    if ((u32)desc->flags & (u32)PARTICLE_EFFECT_SETTLES) {
        if (position->y < floorHeight + PARTICLE_LANDING_HEIGHT) {
            position->y = floorHeight;
            BITS_SET(particle->flags, PARTICLE_FLAG_ON_GROUND);
        }
        return;
    }
    const f32 resting = floorHeight + PARTICLE_SURFACE_GAP;
    position->y = (position->y <= resting) ? resting : position->y;
}

/* Moves the drawn position to where the alignment of the particle puts it. */
static void align_position(Shared_Particle *particle, const EffectEntry *desc, f32 lift, CVector3 *position) {
    switch (particle->space) {
    case PARTICLE_ALIGN_TRAVEL:
        position->x += particle->direction.x * PARTICLE_SURFACE_GAP;
        position->y += particle->direction.y * PARTICLE_SURFACE_GAP;
        position->z += particle->direction.z * PARTICLE_SURFACE_GAP;
        break;
    case PARTICLE_ALIGN_FLAT:
        if (desc->wallBehavior != 0) {
            position->y = RW_MAX_GT(position->y, Region_GetPolygonHeight(0, position->x, position->z) + PARTICLE_SURFACE_GAP);
        }
        break;
    case PARTICLE_ALIGN_FLOOR:
        rest_on_floor(particle, desc, position);
        break;
    case PARTICLE_ALIGN_CEILING:
        if (desc->wallBehavior != 0) {
            position->y = RW_MIN_LT(position->y, Graphu64_GetTrianglePlaneHeight(0, position->x, position->z) - PARTICLE_SURFACE_GAP);
        }
        break;
    case PARTICLE_ALIGN_BILLBOARD_UPRIGHT:
    case PARTICLE_ALIGN_BILLBOARD:
    case PARTICLE_ALIGN_BILLBOARD_ALT:
        position->y += lift;
        break;
    case PARTICLE_ALIGN_WORLD:
    case PARTICLE_ALIGN_EDGE_0:
    case PARTICLE_ALIGN_EDGE_1:
    case PARTICLE_ALIGN_EDGE_2:
        break;
    default:
        break;
    }
}

/* The models of these types are built inside out. */
static bool is_built_inside_out(u16 type) {
    switch (type) {
    case 1035:
    case 1039:
    case 1054:
    case 1078:
        return true;
    default:
        return false;
    }
}

static void size_particle(const Shared_Particle *particle, f32 scale, f32 *local) {
    const bool model = ((EffectEntry *)(particle->desc))->rangeModeFlag != 0;
    f32 unit = scale * particle->size.z;
    if (model) {
        unit *= PARTICLE_MODEL_SCALE;
        if (is_built_inside_out(particle->inst.type)) {
            ScaleMatrixLocal(local, -1.0f, -1.0f, -1.0f);
        }
    }
    ScaleMatrixLocal(local, particle->size.x * unit, particle->size.y * unit, unit * PARTICLE_DEPTH_STRETCH);
    if (model) {
        SwapMatrixUpForward(local);
    }
}

/* A stuck particle quivers about a pivot behind it: a swing about Y three times and about X seven times over the decay
 * of its strength, both shrinking with its square. Gives the matrix to draw: the quivered one, or world itself. */
static f32 *quiver_matrix(const Shared_Particle *particle, f32 *world, f32 *quivered) {
    f32 quivering[16];
    const s32 quiver = (s32)particle->quiver;
    if (!((u32)particle->flags & (u32)PARTICLE_FLAG_STUCK) || quiver == 0) {
        return world;
    }
    const f32 strength = (f32)quiver * (1.0f / PARTICLE_QUIVER_STRENGTH_MAX);
    const f32 strengthSq = strength * strength;
    const f32 swing = strengthSq * PARTICLE_QUIVER_SWING;
    Graphu64_BuildTranslationMatrix(quivering, 0.0f, 0.0f, -PARTICLE_QUIVER_PIVOT);
    const f32 yawWave = sinf(strengthSq * (6 * RW_PI_F6)) * 0.25f;
    YawMatrix(quivering, swing * yawWave);
    PitchMatrix(quivering, swing * sinf(strengthSq * (14 * RW_PI_F6)));
    TranslateMatrix(quivering, 0.0f, 0.0f, PARTICLE_QUIVER_PIVOT);
    Graphu64_MultiplyAffineMatrices(quivered, quivering, world);
    return quivered;
}

/* Builds a particle's display matrix: its size scaled for camera depth and field of view, the drawn-only part of its
 * sine wobble, its orientation (model particles) or roll and tilt (sprites), its placement for its alignment, and the
 * quiver of a stuck particle, then packs the result into the fixed-point matrix the display list loads. */
void Particle_BuildMatrixFov(Shared_Particle *particle, PackedMatrixWords *out, GameplayCamera *camera, f32 depth, f32 fovY) {
    f32 local[16], world[16], quivered[16];
    CVector3 position;
    CVector3 attachedDirection;
    const EffectEntry *desc = ((const EffectEntry *)(particle->desc));
    f32 scale = 1.0f;
    f32 lift = 0.0f;

    if (camera != 0) {
        scale = particleFovScale(particle, depth, fovY);
    }
    /* A standing sprite pivots about its base: it is lifted by its height before it turns. */
    if ((u32)desc->flags & (u32)PARTICLE_EFFECT_STANDING) {
        lift = particle->size.y * particle->size.z * scale;
    }
    Particle_Attach(particle, &position, &attachedDirection);
    draw_wobble(particle, desc, &position);
    orient_particle(particle, attachedDirection, local);
    if (lift != 0.0f) {
        TranslateMatrixLocal(local, 0.0f, lift, 0.0f);
        TranslateMatrix(local, 0.0f, -lift, 0.0f);
    }
    BITS_CLEAR(particle->flags, PARTICLE_FLAG_ON_GROUND);
    align_position(particle, desc, lift, &position);
    Graphu64_LimitVectorLength(&position.x, PARTICLE_MAX_DISTANCE);
    if (((u32)desc->flags & (u32)PARTICLE_EFFECT_OPACITY_SIZE) && (desc->alphaMode == 1)) {
        scale = scale * ((f32)particle->opacity / 255.0f);
    }
    size_particle(particle, scale, local);
    f32 *parent = Particle_ParentTransform(particle, camera);
    if (parent != 0) {
        Graphu64_MultiplyAffineMatrices(world, local, parent);
    } else {
        CopyMatrix(world, local);
    }
    TranslateMatrix(world, position.x, position.y, position.z);
    f32 *final = quiver_matrix(particle, world, quivered);
    Graphu64_ClampMatrixToFixedRange(final);
    Graphu64_ConvertMatrixToFixed(final, out);
}
void Particle_BuildMatrix(Shared_Particle *particle, PackedMatrixWords *out, GameplayCamera *camera, f32 depth) {
    Particle_BuildMatrixFov(particle, out, camera, depth, camera != 0 ? camera->spriteFovY : 0.0f);
}
