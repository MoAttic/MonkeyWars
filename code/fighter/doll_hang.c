/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file doll_hang.c
 * @brief The bodies of a skeleton and what each hangs on.
 */
#include "fighter/doll_hang.h"

enum { NONE = -1 };

/**
 * Tells whether the parents make one skeleton: joint 0 is its root and every other joint stands
 * after its parent.
 * @param parents The joint above each joint.
 * @param count The joints.
 * @return True when they do and there are 1 to DOLL_HANG_JOINTS of them.
 */
static bool skeleton_ok(const int32_t *parents, uint32_t count) {
    if (count == 0 || count > DOLL_HANG_JOINTS || parents[0] != NONE) {
        return false;
    }
    for (uint32_t j = 1; j < count; ++j) {
        if (parents[j] < 0 || (uint32_t)parents[j] >= j) {
            return false;
        }
    }
    return true;
}

/**
 * Finds the joint whose body each joint moves with: its own, else the largest right below it.
 * @param parents The joint above each joint.
 * @param sizes How large the body of each joint is, 0 for one without skin.
 * @param count The joints.
 * @param movers Receives the joint for each, NONE for a joint with no body at or below it.
 */
static void find_movers(const int32_t *parents, const float *sizes, uint32_t count,
                        int32_t *movers) {
    for (uint32_t j = 0; j < count; ++j) {
        movers[j] = sizes[j] > 0.0f ? (int32_t)j : NONE;
    }
    for (uint32_t j = count; j-- > 1;) { /* a joint stands after the one above it */
        const uint32_t above = (uint32_t)parents[j];
        if (movers[j] == NONE || sizes[above] > 0.0f) {
            continue;
        }
        if (movers[above] == NONE || sizes[movers[j]] >= sizes[movers[above]]) {
            movers[above] = movers[j];
        }
    }
}

/**
 * Gives the body of a joint, with the joint it hangs on in place of the body.
 * @param parents The joint above each joint.
 * @param movers The joint whose body each joint moves with.
 * @param joint A joint with a body of its own.
 * @return The body.
 */
static DollHang hang_of(const int32_t *parents, const int32_t *movers, uint32_t joint) {
    DollHang hang = {.joint = joint, .parent = parents[joint]};
    while (hang.parent != NONE && movers[hang.parent] == (int32_t)joint) {
        hang.parent = parents[hang.parent];
        ++hang.rise;
    }
    return hang;
}

/**
 * Lists the bodies of a skeleton, each after the one it hangs on.
 * @param parents The joint above each joint, a lower index, or -1 for joint 0 alone.
 * @param sizes How large the body of each joint is, 0 for one without skin.
 * @param count The joints, 1 to DOLL_HANG_JOINTS.
 * @param out Receives the bodies, room for count.
 * @return The bodies, 0 when no joint has skin or the skeleton is not one.
 */
uint32_t DollHang_List(const int32_t *parents, const float *sizes, uint32_t count, DollHang *out) {
    int32_t movers[DOLL_HANG_JOINTS], places[DOLL_HANG_JOINTS];
    if (!skeleton_ok(parents, count)) {
        return 0;
    }
    find_movers(parents, sizes, count, movers);
    for (uint32_t j = 0; j < count; ++j) {
        places[j] = NONE;
    }
    uint32_t listed = 0, before;
    do { /* each round lists the bodies that hang on one listed already */
        before = listed;
        for (uint32_t j = 0; j < count; ++j) {
            if (movers[j] != (int32_t)j || places[j] != NONE) {
                continue;
            }
            DollHang hang = hang_of(parents, movers, j);
            if (hang.parent != NONE) {
                const int32_t body = movers[hang.parent];
                if (body == NONE || places[body] == NONE) {
                    continue;
                }
                hang.parent = places[body];
            }
            places[j] = (int32_t)listed;
            out[listed++] = hang;
        }
    } while (listed != before);
    return listed;
}
