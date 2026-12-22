/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef MENU_TRACK_CAMERA_POSE_H
#define MENU_TRACK_CAMERA_POSE_H
#include "COMMON/GAMEPLAY_CAMERA.H"

/**
 * Hands the keyframe camera pose to the camera record. The sequence branch of Camera_BuildShakenViewTransform reads the
 * heading from the first and third lens inputs, the pitch from the second and the eye from the floor sample, so the pose
 * lands on those named fields and on nothing else.
 *
 * @param camera The camera that draws the sequence.
 * @param eye The eye position in world units.
 * @param yaw The heading in radians.
 * @param pitch The look angle in radians, stored negated.
 */
static inline void Track_StoreCameraPose(GameplayCamera *camera, const CVector3 *eye, f32 yaw, f32 pitch)
{
    camera->lensFlareInputOne = yaw;
    camera->lensFlareInputTwo = -pitch;
    camera->floorSampleX = eye->x;
    camera->floorSampleY = eye->y;
    camera->floorSampleZ = eye->z;
}

#endif
