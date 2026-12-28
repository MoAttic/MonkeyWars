/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Which body of a ragdoll hangs on which, for a skeleton where some joints show no skin and
 * so have no body. Such a joint moves with the largest body below it, as a bare spine joint moves
 * with the chest it carries. What else hangs on that joint then hangs on the same body, so the arms
 * are on the chest and not on the hips.
 */
#ifndef DOLL_HANG_H
#define DOLL_HANG_H

#include <stdint.h>

/** The joints a skeleton has at most. */
enum { DOLL_HANG_JOINTS = 256 };

typedef struct DollHang {
    uint32_t joint; /* the joint that shows the skin of the body */
    int32_t parent; /* the body it hangs on, an index below its own, or -1 for the first */
    uint32_t rise;  /* the joints without skin right above that move with it. It turns about the
                       highest of them */
} DollHang;

/**
 * Lists the bodies of a skeleton, each after the one it hangs on.
 * @param parents The joint above each joint, a lower index, or -1 for joint 0 alone.
 * @param sizes How large the body of each joint is, 0 for one without skin.
 * @param count The joints, 1 to DOLL_HANG_JOINTS.
 * @param out Receives the bodies, room for count.
 * @return The bodies, 0 when no joint has skin or the skeleton is not one.
 */
uint32_t DollHang_List(const int32_t *parents, const float *sizes, uint32_t count, DollHang *out);

#endif
