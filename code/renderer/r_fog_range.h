/* SPDX-License-Identifier: GPL-3.0-or-later */
/* How far a view shows a surface through the fog in force. */
#ifndef R_FOG_RANGE_H
#define R_FOG_RANGE_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Gives the view distance past which a view shows nothing: INFINITY when distance fog is Off so AI sees across the full
 * unfogged arena, else where the fog of the r_fog level hides a surface, never past the far clip plane. The simulation reads
 * it, so it is the same under Authentic and Dynamic lighting: where the two draw other fog, the nearer end counts.
 *
 * @param fog_start Start of the linear fog of the view, as encoded depth of 0 to 1.
 * @param near_clip Distance of the near clip plane, above 0.
 * @param far_clip Distance of the far clip plane, above near_clip.
 * @return The distance, INFINITY when fog is Off, else at most far_clip.
 */
float R_FogVisibleRange(float fog_start, float near_clip, float far_clip);

#ifdef __cplusplus
}
#endif

#endif /* R_FOG_RANGE_H */
