/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file doll_touch.c
 * @brief The pairs of bones of one ragdoll that stop at each other, from the boxes it begins with.
 */
#include "fighter/doll_touch.h"

#include <math.h>

enum { SIDES = 3 };
/** Metres two bones may be in each other as they begin and still touch. The physics parts them within a few frames. */
static constexpr float BEGIN_DEEPEST = 0.03f;
/** Two edges closer to parallel than this give no axis of their own. The faces of the boxes cover that case. */
static constexpr float CROSS_LEAST = 0.01f;

/**
 * Gives the axes of a box in the world.
 * @param box The box.
 * @param out Receives three unit vectors.
 */
static void axes_of(const DollBox *box, MoTechVec3 out[SIDES]) {
    out[0] = motech_quat_rotate(box->place.rotation, motech_vec3(1.0f, 0.0f, 0.0f));
    out[1] = motech_quat_rotate(box->place.rotation, motech_vec3(0.0f, 1.0f, 0.0f));
    out[2] = motech_quat_rotate(box->place.rotation, motech_vec3(0.0f, 0.0f, 1.0f));
}

/**
 * Tells how far a box reaches from its middle along a way.
 * @param axes Its axes.
 * @param half Half its sides.
 * @param way A unit vector.
 * @return Metres.
 */
static float reach(const MoTechVec3 axes[SIDES], MoTechVec3 half, MoTechVec3 way) {
    return fabsf(motech_vec3_dot(axes[0], way)) * half.x + fabsf(motech_vec3_dot(axes[1], way)) * half.y +
           fabsf(motech_vec3_dot(axes[2], way)) * half.z;
}

/**
 * Tells how deep two boxes are in each other.
 * @param a One box.
 * @param b The other.
 * @return Metres of the shortest way apart, 0 for two that do not meet.
 */
float DollTouch_Depth(const DollBox *a, const DollBox *b) {
    MoTechVec3 of_a[SIDES], of_b[SIDES], ways[2 * SIDES + SIDES * SIDES];
    uint32_t count = 0;
    axes_of(a, of_a);
    axes_of(b, of_b);
    for (uint32_t i = 0; i < SIDES; ++i) {
        ways[count++] = of_a[i];
        ways[count++] = of_b[i];
        for (uint32_t k = 0; k < SIDES; ++k) {
            const MoTechVec3 across = motech_vec3_cross(of_a[i], of_b[k]);
            if (motech_vec3_length(across) > CROSS_LEAST) {
                ways[count++] = motech_vec3_normalize(across);
            }
        }
    }
    const MoTechVec3 apart = motech_vec3_sub(b->place.position, a->place.position);
    float least = INFINITY;
    for (uint32_t i = 0; i < count; ++i) {
        const float both = reach(of_a, a->half, ways[i]) + reach(of_b, b->half, ways[i]);
        least = fminf(least, both - fabsf(motech_vec3_dot(apart, ways[i])));
    }
    return fmaxf(least, 0.0f);
}

/**
 * Lists the pairs that share no joint and begin at most BEGIN_DEEPEST in each other.
 * @param boxes The bones as the ragdoll begins.
 * @param count The bones, 1 to MOTECH_RAGDOLL_MAX_JOINTS.
 * @param out Receives for each bone the bits of the lower bones it touches.
 */
void DollTouch_List(const DollBox *boxes, uint32_t count, uint64_t *out) {
    for (uint32_t i = 0; i < count; ++i) {
        out[i] = 0;
        for (uint32_t k = 0; k < i; ++k) {
            const bool tied = boxes[i].parent == (int32_t)k;
            if (!tied && DollTouch_Depth(&boxes[i], &boxes[k]) <= BEGIN_DEEPEST) {
                out[i] |= UINT64_C(1) << k;
            }
        }
    }
}
