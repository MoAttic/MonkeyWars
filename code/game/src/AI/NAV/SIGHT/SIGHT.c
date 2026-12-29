/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The sight of a bot, tied to the far plane and the fog of the picture its target sees. */
#include "AI/NAV/SIGHT.H"
#include "CAMERA/CAMERA_LENS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "CAMERA/FADE_AND_COLOR_BLEND_VIEWS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/VECTOR4F.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "TYPES.H"
#include "renderer/r_fog_range.h"

#include <math.h>

extern s32 CCollision_SweepPoint(void *actor, CVector3 from, CVector3 to, void *motionSettings);

/**
 * Gives how far a picture shows.
 *
 * @param fogNear Start of its linear fog, 0 to CAMERA_FOG_DEPTH_UNITS.
 * @param farPlane Its far plane.
 * @return The distance.
 */
static f32 pictureRange(s32 fogNear, f32 farPlane) {
    return R_FogVisibleRange((f32)fogNear / CAMERA_FOG_DEPTH_UNITS, CAMERA_NEAR_PLANE, farPlane);
}

/**
 * Gives the region record under a player. Off every floor it is the first one, as for a camera.
 *
 * @param player The player.
 * @return The record, or null in a world without regions.
 */
static const ColorBlendRecord *regionUnder(const SharedPlayer *player) {
    static const u16 firstRegion = 0;
    const u16 *floor = player->actor.model;
    if (floor == 0) {
        floor = &firstRegion;
    }
    return (const ColorBlendRecord *)Scene_GetModelRecordByIndexPointer(&g_world, floor);
}

/**
 * Gives how far a player can see.
 *
 * @param player The player.
 * @return The distance, or infinity in a world without regions.
 */
f32 Nav_SightLimit(const SharedPlayer *player) {
    const GameplayCamera *view = player->view;
    if (view != 0) {
        return pictureRange(view->fogNear, view->farPlane);
    }
    const ColorBlendRecord *region = regionUnder(player);
    if (region == 0) {
        return INFINITY;
    }
    return pictureRange((s32)region->n, region->a);
}

/**
 * Tells whether a target is near enough for a bot to see it, walls apart.
 *
 * @param bot The bot.
 * @param target The player it looks at.
 * @return 1 within the sight limit of the target.
 */
s32 Nav_WithinSight(const SharedPlayer *bot, const SharedPlayer *target) {
    const CVector3 *from = &bot->actor.position0;
    const CVector3 *to = &target->actor.position0;
    const f32 x = to->x - from->x;
    const f32 y = to->y - from->y;
    const f32 z = to->z - from->z;
    return sqrtf(x * x + y * y + z * z) <= Nav_SightLimit(target);
}

/**
 * Tells whether a player could see another one, with no wall between their eyes.
 *
 * @param viewer The player who looks.
 * @param target The player it looks for.
 * @return 1 when nothing hides the target.
 */
s32 Nav_CanSeePlayer(SharedPlayer *viewer, const SharedPlayer *target) {
    if (!Nav_WithinSight(viewer, target)) {
        return 0;
    }
    CVector3 from = viewer->actor.position0;
    CVector3 to = target->actor.position0;
    from.y += g_difficultyAimHeightOffset;
    to.y += g_difficultyAimHeightOffset;
    if (CCollision_SweepPoint(viewer, from, to, &g_particleCollisionProbeResult) == 0) {
        return 1;
    }
    return g_collisionCurrentActor->actor == (const void *)target;
}

/**
 * Tells whether a bot sees a target, with no wall between their eyes.
 *
 * @param brain The bot, or null.
 * @param target The player it looks at, or null.
 * @return 1 when it sees the target.
 */
s32 Nav_CanSeeTarget(const AiController *brain, const SharedPlayer *target) {
    return brain != 0 && target != 0 && Nav_CanSeePlayer(brain->player, target);
}
