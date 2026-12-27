/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The red glow of lava, as a few dynamic lights near the camera.
 *
 * A level marks its lava in the region record of each floor polygon (region flag R_LAVA_REGION_FLAG). When a level
 * is new, the game hands every lava polygon to this module once (R_LavaScanBegin, R_LavaAddTriangle,
 * R_LavaScanEnd). The polygons fold into clusters on a fixed grid: a hash of the grid cell finds the cluster, so
 * a scan is linear in the polygon count, and a level never holds more than R_LAVA_MAX_CLUSTERS clusters.
 *
 * Each camera then takes the R_LAVA_MAX_LIGHTS clusters closest to it in one linear pass over the clusters
 * (R_LavaEmit). The cost does not grow with the player count beyond one pass per camera, and no pair of clusters
 * or players is ever compared. The lights are R_LIGHT_LAVA, which a full frame gives up first, so lava never takes a
 * slot from combat. They show only under Dynamic level lighting with the prop lights on (R_LightsPropsShine). */
#ifndef R_LAVA_LIGHTS_H
#define R_LAVA_LIGHTS_H

#ifdef __cplusplus
extern "C" {
#endif

enum {
    R_LAVA_MAX_CLUSTERS = 64, /* clusters one level keeps */
    R_LAVA_HASH_SLOTS = 128,  /* open addressed grid cell hash, twice the cluster count */
    R_LAVA_MAX_LIGHTS = 3     /* lava lights one camera adds a frame */
};

/* The region record flag (Shared_Surface flags, +0x44) of a lava floor. It selects collision surface kind 7 in
 * CPolyCollision_TraceCeilingTriangle, the lava splash, as the Turok engine's lava area flag. */
#define R_LAVA_REGION_FLAG 0x400000u
/* The edge of a clustering grid cell in world units. */
#define R_LAVA_CELL 448.0f
/* The light sits this far above the lava's mean height, so it reaches walls, pillars, bridges and actors. */
#define R_LAVA_LIFT 28.0f
/* The hue of the glow over lava (r_prop_glow.h): amber-orange, warmer and lighter than the crimson of the light,
 * which would read as a red wall when drawn as a shaft. */
#define R_LAVA_SUNBEAM_COLOR {1.00f, 0.42f, 0.08f}
/* A polygon smaller than this (square world units) is a seam sliver and adds nothing. */
#define R_LAVA_MIN_AREA 1.0f

typedef struct R_LavaCluster {
    float pos[3];   /* area weighted centre of the lava in the cluster */
    float area;     /* lava area in square world units */
    float extent;   /* half the diagonal of the cluster's lava bounds */
} R_LavaCluster;

typedef struct R_LavaLight {
    float pos[3];
    float radius;
    float color[3];
    float intensity;
    float falloff;
    float wrap;
    float spec_scale;
    unsigned flags;
} R_LavaLight;

/* Forget every cluster and the scanned level. */
void R_LavaReset(void);
/* Non-zero when the level named by key has not been scanned yet. */
int R_LavaNeedsScan(unsigned key);
/* Start a scan of the level named by key, clearing the clusters of the last one. */
void R_LavaScanBegin(unsigned key);
/* Fold one lava polygon into its cluster. */
void R_LavaAddTriangle(const float a[3], const float b[3], const float c[3]);
/* Finish the scan: the clusters hold their centres and extents. */
void R_LavaScanEnd(void);

/* The clusters of the scanned level. */
const R_LavaCluster *R_LavaClusters(int *count);
/* Polygons the last scan folded in, and polygons it set aside once the cluster table was full and merged into the
 * nearest cluster instead. */
int R_LavaScannedTriangles(void);
int R_LavaMergedTriangles(void);

/* The indices of the clusters closest to (x, y, z) that can reach it, nearest first. Returns how many (at most
 * R_LAVA_MAX_LIGHTS). */
int R_LavaSelect(float x, float y, float z, int out[R_LAVA_MAX_LIGHTS]);
/* The light a cluster shines at time t seconds (a slow, gentle breathing). */
void R_LavaClusterLight(const R_LavaCluster *cluster, int index, float t, R_LavaLight *out);
/* Add the lava lights of the camera at (x, y, z) to the frame at time t seconds. Returns how many it added. */
int R_LavaEmit(float x, float y, float z, float t);
/* The host clock the game passes as t: seconds since the module was first asked. */
float R_LavaClock(void);

#ifdef __cplusplus
}
#endif

#endif /* R_LAVA_LIGHTS_H */
