/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The reach of a view through fog. Each formula is the inverse of the one the mesh shader draws the fog with
 * (code/sys/shaders/triangle.frag and fog_depth.glsl). */
#include "renderer/r_fog_range.h"

#include "renderer/r_lights.h"
#include "renderer/r_public.h"
#include "renderer/r_rig.h"

#include <math.h>

/* The share of fog on a surface at which nobody can tell it from the fog any more. */
static constexpr float HIDDEN_SHARE = 0.98f;

/**
 * Gives the point of a linear fog at which it hides a surface.
 *
 * @param start Where the fog starts.
 * @param full Where it is full.
 * @return The point, in the unit of both.
 */
static float linear_end(float start, float full) {
    return start + HIDDEN_SHARE * (full - start);
}

/* NOLINTBEGIN(bugprone-easily-swappable-parameters): the clip planes go near then far. */
/**
 * Gives the view distance of an encoded depth.
 *
 * @param depth The depth, 0 to 1.
 * @param near_clip Distance of the near clip plane.
 * @param far_clip Distance of the far clip plane.
 * @return The view distance.
 */
static float depth_distance(float depth, float near_clip, float far_clip) {
    return far_clip * near_clip / (far_clip - depth * (far_clip - near_clip));
}

/**
 * Gives the view distance past which a view shows nothing.
 *
 * @param fog_start Start of the linear fog of the view, as encoded depth of 0 to 1.
 * @param near_clip Distance of the near clip plane, above 0.
 * @param far_clip Distance of the far clip plane, above near_clip.
 * @return The distance, at most far_clip.
 */
float R_FogVisibleRange(float fog_start, float near_clip, float far_clip) {
    const R_FogState submitted = {
        .enabled = true, .mode = R_FOG_LINEAR_DEPTH, .near_plane = fog_start, .far_plane = 1.0f};
    const R_FogState fog = R_FogResolve(&submitted);
    float rig_near = 0.0f, rig_far = 0.0f;
    const bool rig = R_LightsMode() == R_LIGHT_MODE_DYNAMIC && R_RigFog(&rig_near, &rig_far);
    const bool clear_air = rig && !(rig_far > rig_near); /* a level without an atmosphere */
    if (!fog.enabled || clear_air)
        return far_clip;
    if (fog.mode == R_FOG_VOLUMETRIC)
        return fminf(far_clip, -logf(1.0f - HIDDEN_SHARE) / fog.near_plane);
    if (rig)
        return fminf(far_clip, linear_end(rig_near, rig_far));
    return fminf(far_clip, depth_distance(linear_end(fog_start, 1.0f), near_clip, far_clip));
}
/* NOLINTEND(bugprone-easily-swappable-parameters) */
