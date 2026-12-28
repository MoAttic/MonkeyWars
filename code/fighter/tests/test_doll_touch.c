/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Which bones of one ragdoll stop at each other: those that begin apart and share no joint. */
#include "fighter/doll_touch.h"

#include <math.h>

#include "test_check.h"

static constexpr float CLOSE = 0.001f;
static constexpr float EIGHTH = 0.39269908f; /* half of an eighth of a full turn, for a quaternion */

/**
 * Makes a cube with sides of 0.2 m.
 * @param x Its middle along x.
 * @param y Its middle along y.
 * @param parent The bone it hangs on, or -1.
 * @return The box.
 */
static DollBox cube(float x, float y, int32_t parent) {
    return (DollBox){{{x, y, 0.0f}, motech_quat_identity()}, {0.1f, 0.1f, 0.1f}, parent};
}

/** The depth is the shortest way apart, the same from both sides, and 0 for two that do not meet. */
static void depth_is_the_way_out(void) {
    const DollBox here = cube(0.0f, 0.0f, -1), near = cube(0.15f, 0.02f, -1), far = cube(0.25f, 0.0f, -1);
    Test_Check(fabsf(DollTouch_Depth(&here, &near) - 0.05f) < CLOSE, "5 cm deep along x");
    Test_Check(fabsf(DollTouch_Depth(&near, &here) - 0.05f) < CLOSE, "the same the other way round");
    Test_Check(DollTouch_Depth(&here, &far) == 0.0f, "5 cm apart");
    Test_Check(fabsf(DollTouch_Depth(&here, &here) - 0.2f) < CLOSE, "a box in itself leaves by its whole side");
}

/** A turned box reaches as far as its corner, and boxes whose edges cross are told apart. */
static void depth_knows_turned_boxes(void) {
    const DollBox here = cube(0.0f, 0.0f, -1);
    DollBox turned = cube(0.23f, 0.0f, -1);
    turned.place.rotation = motech_quat(0.0f, 0.0f, sinf(EIGHTH), cosf(EIGHTH));
    Test_Check(fabsf(DollTouch_Depth(&here, &turned) - (0.1f + 0.1f * sqrtf(2.0f) - 0.23f)) < CLOSE,
               "its corner is in the first");
    /* two thin rods, each turned by an eighth about an axis of its own: only the way across both edges is free */
    DollBox rod = {{{0.0f, 0.0f, 0.0f}, motech_quat(sinf(EIGHTH), 0.0f, 0.0f, cosf(EIGHTH))}, {1.0f, 0.1f, 0.1f}, -1};
    DollBox over = {{{0.0f, 0.26f, 0.0f}, motech_quat(0.0f, 0.0f, sinf(EIGHTH), cosf(EIGHTH))}, {0.1f, 0.1f, 1.0f}, -1};
    Test_Check(DollTouch_Depth(&rod, &over) > 0.0f, "their edges meet");
    over.place.position.y = 0.29f;
    Test_Check(DollTouch_Depth(&rod, &over) == 0.0f, "3 cm higher they do not");
}

/** Bones on one joint and bones that begin in each other pass. All others touch. */
static void lists_what_begins_apart(void) {
    /* hips, chest on the hips, head on the chest, a hand in the hips, a hand that only grazes them */
    const DollBox boxes[] = {cube(0.0f, 0.0f, -1), cube(0.0f, 0.18f, 0), cube(0.0f, 0.4f, 1), cube(0.1f, 0.0f, 1),
                             cube(0.18f, 0.0f, 1)};
    uint64_t touches[5] = {99, 99, 99, 99, 99};
    DollTouch_List(boxes, 5, touches);
    Test_Check(touches[0] == 0, "the first bone has none below it");
    Test_Check(touches[1] == 0, "the chest hangs on the hips");
    Test_Check(touches[2] == 1, "the head stops at the hips and not at the chest");
    Test_Check(touches[3] == 4, "the hand in the hips stops at the head alone");
    Test_Check((touches[4] & UINT64_C(1)) != 0, "2 cm deep is parted and touches");
    Test_Check((touches[4] & UINT64_C(8)) == 0, "the other hand is in it");
}

/** The last of the most bones a ragdoll may have still names the first. */
static void holds_the_most_bones(void) {
    DollBox boxes[MOTECH_RAGDOLL_MAX_JOINTS];
    uint64_t touches[MOTECH_RAGDOLL_MAX_JOINTS];
    for (uint32_t i = 0; i < MOTECH_RAGDOLL_MAX_JOINTS; ++i)
        boxes[i] = cube((float)i, 0.0f, (int32_t)i - 1);
    DollTouch_List(boxes, MOTECH_RAGDOLL_MAX_JOINTS, touches);
    const uint32_t last = MOTECH_RAGDOLL_MAX_JOINTS - 1;
    Test_Check(touches[last] == (UINT64_C(1) << (last - 1)) - 1, "all but the one it hangs on");
}

/**
 * Runs the tests.
 * @return EXIT_SUCCESS. A failed check stops the program.
 */
int main(void) {
    depth_is_the_way_out();
    depth_knows_turned_boxes();
    lists_what_begins_apart();
    holds_the_most_bones();
    return 0;
}
