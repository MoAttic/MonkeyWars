/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The red glow of lava, as a few dynamic lights near the camera.
 *
 * A level marks its lava in the region record of each floor polygon (region flag N64C_LAVA_REGION_FLAG). When a level
 * is new, the game hands every lava polygon to this module once (n64c_lava_scan_begin, n64c_lava_add_triangle,
 * n64c_lava_scan_end). The polygons fold into clusters on a fixed grid: a hash of the grid cell finds the cluster, so
 * a scan is linear in the polygon count, and a level never holds more than N64C_LAVA_MAX_CLUSTERS clusters.
 *
 * Each camera then takes the N64C_LAVA_MAX_LIGHTS clusters closest to it in one linear pass over the clusters
 * (n64c_lava_emit). The cost does not grow with the player count beyond one pass per camera, and no pair of clusters
 * or players is ever compared. The lights are N64C_LIGHT_LAVA, which a full frame gives up first, so lava never takes a
 * slot from combat. They go through the dynamic light sidecar, so the 1:1 mode (Dynamic Lighting off) shows none.
 *
 * Compiled only under RAGE_NATIVE_SETTINGS so Original builds stay byte-identical. */
#ifndef N64C_LAVA_LIGHTS_H
#define N64C_LAVA_LIGHTS_H

#ifdef __cplusplus
extern "C" {
#endif

enum {
    N64C_LAVA_MAX_CLUSTERS = 64, /* clusters one level keeps */
    N64C_LAVA_HASH_SLOTS = 128,  /* open addressed grid cell hash, twice the cluster count */
    N64C_LAVA_MAX_LIGHTS = 3     /* lava lights one camera adds a frame */
};

/* The region record flag (Shared_Surface flags, +0x44) of a lava floor. It selects collision surface kind 7 in
 * CPolyCollision_TraceCeilingTriangle, the lava splash, as the Turok engine's lava area flag. */
#define N64C_LAVA_REGION_FLAG 0x400000u
/* The edge of a clustering grid cell in world units. */
#define N64C_LAVA_CELL 448.0f
/* The light sits this far above the lava's mean height, so it reaches walls, pillars, bridges and actors. */
#define N64C_LAVA_LIFT 28.0f
/* A polygon smaller than this (square world units) is a seam sliver and adds nothing. */
#define N64C_LAVA_MIN_AREA 1.0f

typedef struct N64cLavaCluster {
    float pos[3];   /* area weighted centre of the lava in the cluster */
    float area;     /* lava area in square world units */
    float extent;   /* half the diagonal of the cluster's lava bounds */
} N64cLavaCluster;

typedef struct N64cLavaLight {
    float pos[3];
    float radius;
    float color[3];
    float intensity;
    float falloff;
    float wrap;
    float spec_scale;
    unsigned flags;
} N64cLavaLight;

/* Forget every cluster and the scanned level. */
void n64c_lava_reset(void);
/* Non-zero when the level named by key has not been scanned yet. */
int n64c_lava_needs_scan(unsigned key);
/* Start a scan of the level named by key, clearing the clusters of the last one. */
void n64c_lava_scan_begin(unsigned key);
/* Fold one lava polygon into its cluster. */
void n64c_lava_add_triangle(const float a[3], const float b[3], const float c[3]);
/* Finish the scan: the clusters hold their centres and extents. */
void n64c_lava_scan_end(void);

/* The clusters of the scanned level. */
const N64cLavaCluster *n64c_lava_clusters(int *count);
/* Polygons the last scan folded in, and polygons it set aside once the cluster table was full and merged into the
 * nearest cluster instead. */
int n64c_lava_scanned_triangles(void);
int n64c_lava_merged_triangles(void);

/* The indices of the clusters closest to (x, y, z) that can reach it, nearest first. Returns how many (at most
 * N64C_LAVA_MAX_LIGHTS). */
int n64c_lava_select(float x, float y, float z, int out[N64C_LAVA_MAX_LIGHTS]);
/* The light a cluster shines at time t seconds (a slow, gentle breathing). */
void n64c_lava_light(const N64cLavaCluster *cluster, int index, float t, N64cLavaLight *out);
/* Add the lava lights of the camera at (x, y, z) to the frame at time t seconds. Returns how many it added. */
int n64c_lava_emit(float x, float y, float z, float t);
/* The host clock the game passes as t: seconds since the module was first asked. */
float n64c_lava_clock(void);

#ifdef __cplusplus
}
#endif

#endif /* N64C_LAVA_LIGHTS_H */
