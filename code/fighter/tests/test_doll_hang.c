/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The bodies of a skeleton hang as its skin does, also where joints show none. */
#include "fighter/doll_hang.h"

#include "test_check.h"

enum { JOINTS = 22 };
/* The skeleton of the Lord of the Dead, as the death stage measured it. */
static const int32_t LORD[JOINTS] = {-1, 0,  1, 2,  3,  1,  5, 6,  1,  8,  9,
                                     10, 11, 9, 13, 14, 15, 9, 17, 18, 19, 20};
static const float LORD_SIZES[JOINTS] = {0.0f, 5.6f, 1.9f,  4.6f, 4.9f, 2.0f, 4.5f, 4.9f,
                                         0.0f, 0.0f, 29.0f, 3.5f, 0.0f, 0.0f, 0.5f, 5.1f,
                                         0.0f, 0.0f, 0.5f,  0.5f, 2.6f, 0.0f};
enum { HIPS = 1, THIGH = 2, WAIST = 8, CHEST = 10, HEAD = 11, ARM_RIGHT = 14, ARM_LEFT = 18 };

/**
 * Finds the body of a joint.
 * @param hangs The listed bodies.
 * @param count How many there are.
 * @param joint The joint.
 * @return The body. The test stops when there is none.
 */
static const DollHang *body_of(const DollHang *hangs, uint32_t count, uint32_t joint) {
    for (uint32_t i = 0; i < count; ++i) {
        if (hangs[i].joint == joint)
            return &hangs[i];
    }
    Test_Check(false, "a body for the joint");
    return hangs;
}

/**
 * Gives the joint of the body another hangs on.
 * @param hangs The listed bodies.
 * @param body A body that hangs on one.
 * @return The joint.
 */
static uint32_t joint_above(const DollHang *hangs, const DollHang *body) {
    Test_Check(body->parent >= 0, "it hangs on one");
    return hangs[body->parent].joint;
}

/** The arms and the head of the Lord of the Dead hang on his chest and his legs on his hips. */
static void lord_hangs_together(void) {
    DollHang hangs[JOINTS];
    const uint32_t count = DollHang_List(LORD, LORD_SIZES, JOINTS, hangs);
    Test_Check(count == 14, "a body for each joint with skin");
    Test_Check(hangs[0].joint == HIPS && hangs[0].parent == -1, "the hips are the first");
    for (uint32_t i = 1; i < count; ++i)
        Test_Check(hangs[i].parent >= 0 && (uint32_t)hangs[i].parent < i,
                   "each stands after the one it hangs on");
    const DollHang *chest = body_of(hangs, count, CHEST);
    Test_Check(joint_above(hangs, chest) == HIPS && chest->rise == 2,
               "the chest turns at the waist and not at the neck");
    Test_Check(LORD[LORD[CHEST]] == WAIST, "which is two joints above it");
    Test_Check(joint_above(hangs, body_of(hangs, count, ARM_RIGHT)) == CHEST,
               "the right arm hangs on the chest");
    Test_Check(joint_above(hangs, body_of(hangs, count, ARM_LEFT)) == CHEST,
               "the left arm hangs on the chest");
    Test_Check(joint_above(hangs, body_of(hangs, count, HEAD)) == CHEST, "and so does the head");
    Test_Check(joint_above(hangs, body_of(hangs, count, THIGH)) == HIPS,
               "the legs hang on the hips");
}

/**
 * The arm stands before the chest that carries it and the first joint shows nothing, and still the
 * chest is listed first.
 */
static void order_follows_the_bodies(void) {
    static const int32_t parents[] = {-1, 0, 1, 1};
    static const float sizes[] = {0.0f, 0.0f, 1.0f, 9.0f};
    DollHang hangs[4];
    Test_Check(DollHang_List(parents, sizes, 4, hangs) == 2, "two bodies");
    Test_Check(hangs[0].joint == 3 && hangs[0].parent == -1 && hangs[0].rise == 2,
               "the chest is first");
    Test_Check(hangs[1].joint == 2 && hangs[1].parent == 0 && hangs[1].rise == 0,
               "and the arm hangs on it");
}

/** A loop and a skeleton without skin list no body, and a chain hangs link on link. */
static void refuses_what_is_no_skeleton(void) {
    static const int32_t loops[] = {-1, 2, 1};
    static const float sizes[] = {1.0f, 1.0f, 1.0f}, bare[] = {0.0f, 0.0f, 0.0f};
    static const int32_t chain[] = {-1, 0, 1};
    DollHang hangs[3];
    Test_Check(DollHang_List(loops, sizes, 3, hangs) == 0, "a loop");
    Test_Check(DollHang_List(chain, bare, 3, hangs) == 0, "no skin");
    Test_Check(DollHang_List(chain, sizes, 0, hangs) == 0, "no joints");
    Test_Check(DollHang_List(chain, sizes, 3, hangs) == 3 && hangs[2].parent == 1,
               "a chain hangs link on link");
}

/**
 * Runs the tests.
 * @return EXIT_SUCCESS. A failed check stops the program.
 */
int main(void) {
    lord_hangs_together();
    order_follows_the_bodies();
    refuses_what_is_no_skeleton();
    return 0;
}
