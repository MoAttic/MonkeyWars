/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ragdoll_handoff.c
 * @brief The curve and the velocities that lead a body out of its animation into its ragdoll.
 */
#include "fighter/ragdoll_handoff.h"

#include <math.h>

#include "motech/status.h"

static constexpr float FULL_TURN = 6.2831853f;

float RagdollHandoff_Share(float left) {
    const float s = fminf(fmaxf(left, 0.0f), 1.0f);
    return s * s * (3.0f - 2.0f * s); /* the cubic Hermite curve from 0 to 1 with level ends */
}

float RagdollHandoff_Grip(float share) {
    return fmaxf(2.0f * share - 1.0f, 0.0f);
}

static bool finite3(MoTechVec3 v) {
    return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}

static bool above_zero(float v) {
    return isfinite(v) && v > 0.0f;
}

static bool from_zero(float v) {
    return isfinite(v) && v >= 0.0f;
}

static bool config_ok(const RagdollHandoffConfig *config) {
    const bool slows = from_zero(config->drag) && from_zero(config->gravity);
    const bool follows = above_zero(config->follow_rate) && above_zero(config->climb_most);
    const bool limits = above_zero(config->spin_most) && above_zero(config->launch_speed);
    const bool tips = above_zero(config->lean) && above_zero(config->lean_seconds);
    const bool ends = above_zero(config->lean_below) && config->lies_below > 0.0f && config->lies_below < 1.0f;
    const bool steers = slows && follows && limits;
    return steers && tips && ends;
}

static bool frame_ok(float share, float seconds) {
    const bool part = share >= 0.0f && share <= 1.0f;
    return part && above_zero(seconds);
}

static bool places_ok(const RagdollHandoffGoal *goal, const MoTechBodyState *root) {
    const bool wanted = isfinite(goal->height) && finite3(goal->lead);
    const bool moves = finite3(root->velocity) && finite3(root->spin);
    return wanted && moves && finite3(root->position);
}

static MoTechVec3 level(MoTechVec3 v) {
    return motech_vec3(v.x, 0.0f, v.z);
}

/* The level velocity of the body without what the animation gave it. Friction that ate a given velocity is no velocity of
 * its own the other way. */
static MoTechVec3 own_velocity(MoTechVec3 velocity, MoTechVec3 given) {
    const MoTechVec3 own = motech_vec3_sub(velocity, given);
    const MoTechVec3 way = motech_vec3_normalize(given);
    const float eaten = fminf(fmaxf(-motech_vec3_dot(own, way), 0.0f), motech_vec3_length(given));
    return motech_vec3_add(own, motech_vec3_scale(way, eaten));
}

/* What the animation adds to the speed upward. It holds the height at its whole strength. As it lets go it carries weight
 * alone and brakes no fall, so nothing hangs in the air on it. */
static float lifted(const RagdollHandoffConfig *config, float speed, float rise, float grip, float seconds) {
    const float whole = rise - speed;
    if (grip >= 1.0f || whole <= 0.0f) {
        return whole * grip;
    }
    return fminf(whole, config->gravity * seconds) * grip;
}

/* The spin that closes the gap to a rotation at the rate of the config. */
static MoTechVec3 spin_to(const RagdollHandoffConfig *config, MoTechQuat from, MoTechQuat to) {
    MoTechQuat gap = motech_quat_mul(to, motech_quat_inverse(from));
    if (gap.w < 0.0f) {
        gap = motech_quat(-gap.x, -gap.y, -gap.z, -gap.w); /* the short way round */
    }
    const MoTechVec3 axis = motech_vec3(gap.x, gap.y, gap.z);
    const float angle = 2.0f * atan2f(motech_vec3_length(axis), gap.w);
    return motech_vec3_scale(motech_vec3_normalize(axis), fminf(angle * config->follow_rate, config->spin_most));
}

int RagdollHandoff_Step(RagdollHandoff *handoff, const RagdollHandoffConfig *config, const RagdollHandoffGoal *goal,
                        const MoTechBodyState *root, float share, float seconds, RagdollHandoffKick *out) {
    if (handoff == nullptr || config == nullptr || goal == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    if (root == nullptr || out == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    if (!config_ok(config) || !frame_ok(share, seconds) || !places_ok(goal, root)) {
        return MOTECH_ERR_INVALID;
    }
    *out = (RagdollHandoffKick){0};
    /* what the animation itself lifted is no throw */
    const float thrown = root->velocity.y - fmaxf(handoff->given.y, 0.0f);
    handoff->flies = handoff->flies || !goal->grounded || thrown > config->launch_speed;
    if (handoff->flies) {
        return MOTECH_OK; /* its velocity and its tumble are those of the throw */
    }
    const MoTechVec3 turn = motech_vec3_sub(spin_to(config, root->rotation, goal->rotation), root->spin);
    const float grip = RagdollHandoff_Grip(share);
    out->spin = motech_vec3_scale(turn, grip);
    const float kept = 1.0f - fminf(config->drag * grip * seconds, 1.0f);
    const MoTechVec3 given = level(handoff->given);
    const MoTechVec3 own = own_velocity(level(root->velocity), given);
    const float gap = (goal->height - root->position.y) * config->follow_rate;
    /* half of what gravity takes in the frame, so the body ends the frame at the height and not under it */
    const float held = 0.5f * config->gravity * seconds;
    const float rise = fminf(fmaxf(gap, -config->climb_most), config->climb_most) + held;
    /* what it gave before and no longer steers stays with the body, so it falls on along its way */
    const MoTechVec3 steered = motech_vec3_scale(motech_vec3_sub(level(goal->lead), given), grip);
    handoff->given = motech_vec3_add(given, steered);
    MoTechVec3 wanted = motech_vec3_add(motech_vec3_scale(own, kept), handoff->given);
    wanted.y = root->velocity.y + lifted(config, root->velocity.y, rise, grip, seconds);
    handoff->given.y = rise * grip;
    out->velocity = motech_vec3_sub(wanted, root->velocity);
    return MOTECH_OK;
}

static bool stand_ok(const RagdollStand *stand, MoTechVec3 velocity) {
    const bool sized = isfinite(stand->height) && above_zero(stand->standing);
    return sized && finite3(stand->way) && finite3(velocity);
}

int RagdollHandoff_Tip(RagdollHandoff *handoff, const RagdollHandoffConfig *config, const RagdollStand *stand,
                       MoTechVec3 velocity, float seconds, MoTechVec3 *out) {
    const bool unset = handoff == nullptr || config == nullptr;
    if (unset || stand == nullptr || out == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    if (!config_ok(config) || !stand_ok(stand, velocity) || !from_zero(seconds)) {
        return MOTECH_ERR_INVALID;
    }
    *out = motech_vec3(0.0f, 0.0f, 0.0f);
    const bool down = stand->height < config->lies_below * stand->standing;
    handoff->lies = handoff->lies || down || handoff->leaned >= config->lean_seconds;
    if (handoff->lies || motech_vec3_length(velocity) >= config->lean_below) {
        return MOTECH_OK;
    }
    /* the side turns once round, so a wall on one side props nobody up */
    if (handoff->leaned == 0.0f) {
        handoff->side = atan2f(stand->way.z, stand->way.x);
    }
    const float side = handoff->side + FULL_TURN * handoff->leaned / config->lean_seconds;
    *out = motech_vec3_scale(motech_vec3(cosf(side), 0.0f, sinf(side)), config->lean * seconds);
    handoff->leaned += seconds;
    return MOTECH_OK;
}
