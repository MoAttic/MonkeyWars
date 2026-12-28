/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file doll_cast.c
 * @brief The two skeletons of the cartridge that leave a body.
 */
#include <string.h>

#include "fighter/doll_skeleton.h"

enum {
    SPINE = MOTECH_ANATOMY_SPINE,
    NECK = MOTECH_ANATOMY_NECK,
    CLAVICLE = MOTECH_ANATOMY_CLAVICLE,
    SHOULDER = MOTECH_ANATOMY_SHOULDER,
    ELBOW = MOTECH_ANATOMY_ELBOW,
    WRIST = MOTECH_ANATOMY_WRIST,
    HIP = MOTECH_ANATOMY_HIP,
    KNEE = MOTECH_ANATOMY_KNEE,
    ANKLE = MOTECH_ANATOMY_ANKLE,
    TAIL = MOTECH_ANATOMY_TAIL
};
enum { CAST_JOINTS = 22, RAPTOR_JOINTS = 26 };

/* All playable characters: the place between the feet, the pelvis, both legs, the trunk with the head, the arm that holds the
 * weapon and the other arm. Joint 16 is where a clip holds the weapon and no wrist, so the hand on it rides on the forearm. */
static const int32_t CAST_PARENTS[CAST_JOINTS] = {-1, 0, 1, 2, 3, 1, 5, 6, 1, 8, 9, 10, 11, 9, 13, 14, 15, 9, 17, 18, 19, 20};
static const uint32_t CAST_ANATOMIES[CAST_JOINTS] = {
    0,    SPINE, HIP,  KNEE,     ANKLE,    HIP,   KNEE,  ANKLE,    SPINE,    SPINE, NECK,
    NECK, NECK,  CLAVICLE, SHOULDER, ELBOW, 0,     CLAVICLE, SHOULDER, ELBOW, WRIST, WRIST};
/* The raptor, the first of the special players: the pelvis, the tail, both legs, the chest with the neck, the head and its jaw,
 * and two arms with a claw of two joints. */
static const int32_t RAPTOR_PARENTS[RAPTOR_JOINTS] = {-1, 0,  1,  2,  0,  4,  5,  6,  0,  8,  9,  10, 0,
                                                      12, 13, 13, 12, 16, 17, 18, 19, 12, 21, 22, 23, 24};
static const uint32_t RAPTOR_ANATOMIES[RAPTOR_JOINTS] = {
    0,    TAIL, TAIL, TAIL,     HIP,   KNEE,  ANKLE, ANKLE, HIP,      KNEE,  ANKLE, ANKLE, SPINE,
    NECK, NECK, NECK, SHOULDER, ELBOW, WRIST, WRIST, WRIST, SHOULDER, ELBOW, WRIST, WRIST, WRIST};

/* The game draws in the mirror of the space of its models, so the axes of both have z down. The cast faces -y and the raptor +y. */
static const DollSkeleton SKELETONS[] = {
    {CAST_PARENTS, CAST_ANATOMIES, CAST_JOINTS, {0.0f, 0.70710678f, -0.70710678f, 0.0f}},
    {RAPTOR_PARENTS, RAPTOR_ANATOMIES, RAPTOR_JOINTS, {0.70710678f, 0.0f, 0.0f, 0.70710678f}}};

/**
 * Finds the skeleton that joints make.
 * @param parents The joint above each joint, -1 for joint 0 alone.
 * @param count The joints.
 * @return The skeleton, null for one that this game does not know.
 */
const DollSkeleton *DollSkeleton_Find(const int32_t *parents, uint32_t count) {
    for (size_t i = 0; i < sizeof SKELETONS / sizeof SKELETONS[0]; ++i) {
        if (SKELETONS[i].count == count && memcmp(SKELETONS[i].parents, parents, count * sizeof *parents) == 0) {
            return &SKELETONS[i];
        }
    }
    return nullptr;
}
