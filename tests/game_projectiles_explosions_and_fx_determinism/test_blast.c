/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Blast falloff over distance and height, self and friendly fire rules, and overlapping blasts. */
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "PORT/VALUE_BITS.H"
#include "fxdet_digest.h"

#include <math.h>
#include <string.h>

typedef struct PushStrength {
    u16 value;
    u16 pad;
} PushStrength;
typedef struct PushScale {
    s8 value;
} PushScale;

extern f32 Events_ComputeDamageScale(LevelActor *self, LevelActor *target, CVector3 position,
                                     f32 radius, s32 falloff, s32 flags, struct Shield **found);
extern s32 Events_CanAffectActor(char *actor, char *target);
extern void Events_IncrementNearbyPlayerCounter(void *sourceActor, void *player, s32 kind,
                                                CVector3 position, ContactEffectStyle params);
extern void Events_ComputeRadialImpulse(struct SharedPlayer *actor, u8 *other,
                                        PushStrength strength, PushScale scale, CVector3 *out);

enum { ACTOR_HEIGHT = 40, ACTOR_RADIUS = 10, BLAST_RADIUS = 90 };

static union {
    s32 kind;
    f32 values[64];
} definition;

static SharedPlayer shooter, victim;
static LevelActor body, blast;

static void reset(int poison) {
    memset(&definition, 0, sizeof definition);
    definition.kind = 1;
    definition.values[0x28 / 4] = ACTOR_RADIUS;
    definition.values[0x30 / 4] = ACTOR_HEIGHT;
    memset(&body, poison, sizeof body);
    body.kind = 1;
    body.flags = 0;
    body.definition = &definition;
    body.position0 = (CVector3){0, 0, 0};
    body.eyeHeight = 0.0f;
    body.behavior.health = 100;
    body.animationMatrices = NULL;
    body.alternateAnimationMatrices = NULL;
    memset(&blast, poison, sizeof blast);
    blast.kind = 2;
    blast.modelIndex = 1;
    memset(&shooter, poison, sizeof shooter);
    memset(&victim, poison, sizeof victim);
    memset(&g_currentActorInstance, 0, sizeof g_currentActorInstance);
    g_gameSettings.local = 0;
}

static f32 scale_at(LevelActor *actor, CVector3 at, s32 falloff, s32 flags) {
    struct Shield *found = (struct Shield *)&definition;
    const f32 scale =
        Events_ComputeDamageScale(actor, &blast, at, BLAST_RADIUS, falloff, flags, &found);
    Test_Check(found == NULL, "an actor with no pose has no shield");
    return scale;
}

/* The height picks the point of the body the distance is measured to: feet, head or level with the
 * blast. */
static uint64_t falloff(int poison, int height) {
    uint64_t digest = FXDET_SEED;
    f32 last = 2.0f;

    reset(poison);
    for (int x = 0; x <= 110; x += 5) {
        const CVector3 at = {(f32)x, (f32)height, 0};
        const f32 nearest = (f32)(height > ACTOR_HEIGHT ? ACTOR_HEIGHT : height < 0 ? 0 : height);
        const f32 distance = hypotf((f32)x, (f32)height - nearest);
        const f32 reach = BLAST_RADIUS + ACTOR_RADIUS;
        const f32 got = scale_at(&body, at, 1, 0);
        const f32 want = reach < distance ? 0.0f : 1.0f - distance / reach;
        Test_Check(fabsf(got - want) < 0.001f, "damage falls in a straight line to the reach");
        Test_Check(got <= last, "further is never stronger");
        last = got;
        FXDET_FOLD(&digest, got);
        Test_Check(scale_at(&body, at, 0, 0) == 1.0f, "without falloff the hit is full");
    }
    return digest;
}

/* A player hurt by their own kind of blast: the immunity bit cancels it only for a blast marked for
 * that. */
static uint64_t self_damage(int poison, int flags) {
    uint64_t digest = FXDET_SEED;

    reset(poison);
    body.flags = 0x300000;
    body.behavior.animation = &victim;
    victim.mount = 0;
    victim.heightDelta = ACTOR_HEIGHT;
    for (int immune = 0; immune <= 2; immune += 2) {
        victim.fxFlags = immune;
        const f32 got = scale_at(&body, (CVector3){30, 10, 0}, 1, flags);
        const int cancelled = immune != 0 && ((u32)flags & 0x200U) != 0;
        Test_Check(cancelled ? got == 0.0f : got > 0.0f,
                   "only an immune player ignores a marked blast");
        FXDET_FOLD(&digest, got);
    }
    Fxdet_FoldInt(&digest, flags);
    return digest;
}

/* Who may hurt whom, over every pairing of type and player bit, with the override off and on. */
static uint64_t friendly_fire(int poison, int local) {
    static const s32 flag_sets[] = {0, 0x10000, 0x100000, 0x200000};
    static union {
        s32 kind;
        u8 bytes[64];
    } view;
    static LevelActor source, target;
    uint64_t digest = FXDET_SEED;

    reset(poison);
    memset(&source, poison, sizeof source);
    memset(&target, poison, sizeof target);
    view.kind = 1;
    target.definition = &view;
    g_gameSettings.local = local;
    g_world.visibilityEnabled = 0;
    for (int type = 0; type < 2; ++type) {
        for (int i = 0; i < 4; ++i) {
            source.type = 5;
            target.type = (u16)(5 + type);
            source.flags = 0;
            target.flags = flag_sets[i];
            const s32 may = Events_CanAffectActor((char *)&source, (char *)&target);
            Test_Check(may == (local || (type != 0 && flag_sets[i] != 0)),
                       "friendly fire follows type and target bits");
            Fxdet_FoldInt(&digest, may);
        }
    }
    Fxdet_FoldInt(&digest, local);
    g_gameSettings.local = 0;
    return digest;
}

/* Several blasts around one player add up on the shooter's counter, which stops at 100. */
static uint64_t overlapping(int poison, int strength) {
    uint64_t digest = FXDET_SEED;
    const struct IntPair pair = {200, strength};
    ContactEffectStyle params;
    int total = 0;

    reset(poison);
    memcpy(&params, &pair, sizeof params);
    body.flags = 0x300000;
    body.behavior.animation = &shooter;
    shooter.score = 1;
    shooter.forceMarkerCounter = 0;
    shooter.actor.position0 = (CVector3){0, 0, 0};
    const f32 range = 200.0f * k_nearbyPlayerBlastConstants[1];
    for (int i = 0; i < 6; ++i) {
        victim.actor.position0 = (CVector3){range * 0.2f * (f32)i, 0, 0};
        Events_IncrementNearbyPlayerCounter(&body, &victim, 0, (CVector3){0, 0, 0}, params);
        const f32 x = victim.actor.position0.x;
        if (x * x <= range * range)
            total += (int)(((range * range - x * x) / (range * range)) * (f32)strength);
        if (total > 100)
            total = 100;
        Test_Check(shooter.forceMarkerCounter == total, "overlapping blasts add up to the cap");
        Fxdet_FoldInt(&digest, shooter.forceMarkerCounter);
    }
    return digest;
}

/* Two equal pushes from opposite sides cancel, and a push ends at its radius. */
static uint64_t impulses(int poison, int strength) {
    uint64_t digest = FXDET_SEED;
    CVector3 first, second, outside;

    reset(poison);
    victim.actor.position0 = (CVector3){0, 0, 0};
    shooter.actor.kind = 2;
    shooter.actor.position0 = (CVector3){-40, 0, 0};
    const PushStrength push = {(u16)strength, 0};
    Events_ComputeRadialImpulse(&victim, (u8 *)&shooter, push, (PushScale){4}, &first);
    shooter.actor.position0 = (CVector3){40, 0, 0};
    Events_ComputeRadialImpulse(&victim, (u8 *)&shooter, push, (PushScale){4}, &second);
    shooter.actor.position0 = (CVector3){60000, 0, 0};
    Events_ComputeRadialImpulse(&victim, (u8 *)&shooter, push, (PushScale){4}, &outside);
    Test_Check(first.x > 0.0f && second.x == -first.x, "opposite blasts push against each other");
    Test_Check(outside.x == 0.0f && outside.y == 0.0f && outside.z == 0.0f,
               "no push beyond the radius");
    FXDET_FOLD(&digest, first);
    FXDET_FOLD(&digest, second);
    return digest;
}

int main(void) {
    static const int heights[] = {-30, 20, 75};
    static const int blast_flags[] = {0, 0x100, 0x200};
    static const int overrides[] = {0, 1};
    static const int strengths[] = {20, 45, 90};
    static const int pushes[] = {1500, 2000, 3000}; /* radii of 60 to 120 units */

    Fxdet_Matrix(falloff, heights, 3, "falloff digests");
    Fxdet_Matrix(self_damage, blast_flags, 3, "self damage digests");
    Fxdet_Matrix(friendly_fire, overrides, 2, "friendly fire digests");
    Fxdet_Matrix(overlapping, strengths, 3, "overlapping blast digests");
    Fxdet_Matrix(impulses, pushes, 3, "impulse digests");
    puts("fxdet_blast: ok");
    return 0;
}
