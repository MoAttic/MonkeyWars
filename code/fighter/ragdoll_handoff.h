/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The handoff of a body from its animation to its ragdoll. A ragdoll drive turns the joints but cannot hold the
 * root, so a body that only has the drive drops at once. This carries the root along the animation, holds it whole for a
 * while and then lets go on a cubic curve, so neither the place nor the velocity jumps. It knows bodies and poses of the
 * MoTech contracts alone, and every number comes from the config of the caller.
 */
#ifndef RAGDOLL_HANDOFF_H
#define RAGDOLL_HANDOFF_H

#include "motech/physics.h"
#include "motech/vec3.h"

typedef struct RagdollHandoffConfig {
    float hold;         /* the share of the blend in which the animation keeps all of its strength, 0 to below 1 */
    float follow_rate;  /* the share of the way to the animation that the root closes in a second, above 0 */
    float climb_most;   /* the fastest it rises or sinks to the height of the animation, metres in a second */
    float spin_most;    /* the fastest it turns to the animation, radians in a second */
    float drag;         /* the share of its own level speed that a held body loses in a second */
    float launch_speed; /* a push that lifts it faster than this throws it clear of its animation */
    float gravity;      /* metres in a second squared, downward */
} RagdollHandoffConfig;

/* The strength of the animation for the share of the blend that is left, from 1 to 0. It stays 1 through the hold and then
 * falls to 0 on a cubic that is level at both ends. */
float RagdollHandoff_Share(float left, float hold);

/* What one body remembers from one frame to the next. Zero starts one. */
typedef struct RagdollHandoff {
    MoTechVec3 given; /* the velocity that the animation gave the root last */
    bool flies;       /* it left its animation. Its place and its tumble are its own from there on */
} RagdollHandoff;

/* Where the animation wants the root in this frame. */
typedef struct RagdollHandoffGoal {
    MoTechQuat rotation;
    float height;    /* of the root in the world */
    MoTechVec3 lead; /* the velocity of the root in the animation. Its height is not read */
    bool grounded;   /* there is ground to stand on. Without it the body flies */
} RagdollHandoffGoal;

/* The change of the velocity and the spin of the whole body, turned about its root. */
typedef struct RagdollHandoffKick {
    MoTechVec3 velocity, spin;
} RagdollHandoffKick;

/* Steps the handoff by one frame. share is the strength of the animation at the root, 0 to 1. MOTECH_ERR_INVALID writes
 * nothing. */
int RagdollHandoff_Step(RagdollHandoff *handoff, const RagdollHandoffConfig *config, const RagdollHandoffGoal *goal,
                        const MoTechBodyState *root, float share, float seconds, RagdollHandoffKick *out);

#endif
