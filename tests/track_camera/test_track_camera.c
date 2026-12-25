/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The keyframe camera of the arena flyover lands its pose on the fields the sequence view reads, and on no other. */
#include "MENU/TRACK_CAMERA_POSE.H"
#include "test_check.h"

#include <stddef.h>
#include <string.h>

/* The pose fields in bytes, so the rest of the record can be compared whole. */
static void blank_pose(GameplayCamera *camera)
{
    camera->lensFlareInputOne = 0.0f;
    camera->lensFlareInputTwo = 0.0f;
    camera->floorSampleX = 0.0f;
    camera->floorSampleY = 0.0f;
    camera->floorSampleZ = 0.0f;
}

int main(void)
{
    GameplayCamera camera;
    GameplayCamera reference;
    const CVector3 eye = {120.0f, 340.0f, -560.0f};

    /* Every other byte holds a marker, so a pose that strays onto the pointers, counters or roll shows. */
    memset(&camera, 0x5A, sizeof camera);
    memcpy(&reference, &camera, sizeof camera);

    Track_StoreCameraPose(&camera, &eye, 1.25f, 0.5f);

    Test_Check(camera.lensFlareInputOne == 1.25f, "the heading lands on the first lens input");
    Test_Check(camera.lensFlareInputTwo == -0.5f, "the pitch lands negated on the second lens input");
    Test_Check(camera.floorSampleX == 120.0f && camera.floorSampleY == 340.0f && camera.floorSampleZ == -560.0f,
               "the eye lands on the floor sample the sequence view positions itself from");

    blank_pose(&camera);
    blank_pose(&reference);
    Test_Check(memcmp((const unsigned char *)&camera, (const unsigned char *)&reference, sizeof camera) == 0,
               "the pose touches neither the roll, the second heading term, the state counters nor the pointers");

    /* The heading a sequence view reads is the first term plus the third: the third stays what it was. */
    memset(&camera, 0, sizeof camera);
    camera.lensFlareInputThree = 0.0f;
    Track_StoreCameraPose(&camera, &eye, -3.0f, 0.0f);
    Test_Check(camera.lensFlareInputOne + camera.lensFlareInputThree == -3.0f, "the sequence heading is the stored heading");
    Test_Check(camera.lensFlareInputFour == 0.0f, "the roll stays level");

    return 0;
}
