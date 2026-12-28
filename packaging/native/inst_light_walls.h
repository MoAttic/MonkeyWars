/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_LIGHT_WALLS_H
#define INST_LIGHT_WALLS_H
/**
 * @module Lays the walls of a level into its light image. A wall is what the triangles of one piece make that lie in one plane
 * and share edges, and it takes a rectangle of texels. A tracked light file counts on the same walls in the same order, so
 * every number here is part of its form, and inst_light_walls_check tells when they differ.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { INST_LIGHT_WIDTH = 1024, INST_LIGHT_HIGHEST = 4096 }; /* texels of a row and of a column of the image */

/** One triangle in metres. The triangles of a piece stand together. */
typedef struct {
    double corner[3][3];
    uint32_t piece;
} InstLightFace;

/** One wall. Its triangles are count entries of members, from first on. */
typedef struct {
    double axes[2][3];
    double low[2], scale[2]; /* a place along an axis is at (place - low) * scale in texels */
    int size[2], corner[2];
    size_t first, count;
} InstLightWall;

/** The walls of a level. */
typedef struct {
    InstLightWall *walls;
    size_t count;
    uint32_t *members;    /* face numbers, wall after wall, in their order */
    double (*where)[3][2]; /* the corners of each face in texels of its wall */
    uint32_t *of;         /* the wall of each face */
    size_t height;        /* rows of the image */
} InstLightWalls;

/**
 * Lays out the walls.
 * @param faces The triangles.
 * @param count Their number, not 0.
 * @param density Texels for a metre.
 * @param out Receives the walls, released with inst_light_walls_free. Empty on failure.
 * @return False when memory is gone or a wall does not fit the image.
 */
bool inst_light_walls_make(const InstLightFace *faces, size_t count, double density, InstLightWalls *out);

/** Gives the crc32 of the sizes of all walls, two words each. */
uint32_t inst_light_walls_check(const InstLightWalls *walls);

/**
 * Finds the triangle of a wall under a texel, or the nearest one.
 * @param walls The walls.
 * @param faces The triangles that they were made of.
 * @param wall Number of the wall.
 * @param x Column in the wall.
 * @param y Row in it.
 * @param weights Receives the shares of the three corners there.
 * @return The number of the triangle.
 */
uint32_t inst_light_walls_face(const InstLightWalls *walls, const InstLightFace *faces, size_t wall, int x, int y,
                               double weights[3]);

/** Releases the walls. */
void inst_light_walls_free(InstLightWalls *walls);
#endif
