/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The reach of a view through fog. Each formula is the inverse of the one the mesh shader draws the fog with
 * (code/sys/shaders/triangle.frag and fog_depth.glsl). */
#include "renderer/r_fog_range.h"

#include "renderer/r_public.h"
#include "renderer/r_rig.h"

#include <math.h>

/* The share of fog on a surface at which nobody can tell it from the fog any more. */
static constexpr float HIDDEN_SHARE = 0.98f;
/* Where fog_enhanced(t) = t + 0.65 * (smoothstep(t) - t) reaches HIDDEN_SHARE. */
static constexpr float ENHANCED_HIDDEN_SHARE = 0.9541f;

/**
 * Gives the point along a fog span at which it hides a surface.
 *
 * @param start Where the fog starts.
 * @param full Where it is full.
 * @param share Normalized fraction where the curve reaches HIDDEN_SHARE.
 * @return The point, in the unit of both.
 */
static float range_end(float start, float full, float share) {
    return start + share * (full - start);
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
 * Gives the view distance past which a view shows nothing under either lighting mode.
 *
 * @param fog_start Start of the linear fog of the view, as encoded depth of 0 to 1.
 * @param near_clip Distance of the near clip plane, above 0.
 * @param far_clip Distance of the far clip plane, above near_clip.
 * @return INFINITY when fog is Off, else the fog-limited distance, at most far_clip.
 */
float R_FogVisibleRange(float fog_start, float near_clip, float far_clip) {
    const R_FogState submitted = {
        .enabled = true, .mode = R_FOG_LINEAR_DEPTH, .near_plane = fog_start, .far_plane = 1.0f};
    const R_FogState fog = R_FogResolve(&submitted);
    if (!fog.enabled)
        return INFINITY;
    const float share = fog.mode == R_FOG_ENHANCED ? ENHANCED_HIDDEN_SHARE : HIDDEN_SHARE;
    const float cartridge = fminf(far_clip, depth_distance(range_end(fog_start, 1.0f, share), near_clip, far_clip));
    float level_near = 0.0f, level_far = 0.0f;
    const bool level = R_RigFog(&level_near, &level_far) && level_far > level_near;
    return level ? fminf(cartridge, range_end(level_near, level_far, share)) : cartridge;
}
/* NOLINTEND(bugprone-easily-swappable-parameters) */
