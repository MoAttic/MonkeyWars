/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Gib splitting: cuts a posed fighter into head, torso, two arms and two legs by its gib sheet (assets/pack_gibs.h) and
 * closes every cut with a cap in the skin of the sheet. It takes any skinned model of one bone for each vertex, which every
 * fighter is. A status is MOTECH_OK or a negative MoTechStatus.
 */
#ifndef GIB_SPLIT_H
#define GIB_SPLIT_H

#include <stddef.h>
#include <stdint.h>

#include "assets/pack_gibs.h"
#include "assets/pack_model.h"
#include "motech/scene.h"
#include "motech/vec3.h"

/* The surface of a triangle that closes a cut. */
#define GIB_CAP UINT32_MAX

typedef struct GibMesh {
    const MoTechSceneVertex *vertices; /* three for each triangle, where the pose puts them */
    const MoTechVec3 *standing;        /* the place of each vertex in the standing space of the sheet, where the cuts are */
    const uint8_t *parts;              /* of each vertex */
    const uint32_t *surfaces;          /* of each triangle, the game's own number */
    uint32_t triangle_count;
    const GibRegion *regions; /* GIB_PARTS of them */
} GibMesh;

/* The box around one part, turned to where it is the smallest. A box along the axes of the world holds much empty room
 * around a slanted limb, and a body of that size comes to rest on it and not on the limb. */
typedef struct GibBox {
    MoTechVec3 center, half; /* half counts along the axes of the box */
    MoTechQuat rotation;     /* from the axes of the box to those of the world */
    bool drawn; /* it has a triangle */
} GibBox;

/* The smallest box found around the places of some vertices, in the space they are in. None gives a box that is not drawn. */
GibBox Gib_BoxAround(const MoTechSceneVertex *vertices, size_t count);

/* The vertices of a part are in the space of its box, so a body with the place and turn of the box carries it. */
typedef struct GibPart {
    uint32_t first_triangle, triangle_count;
    GibBox box;
    MoTechVec3 wound; /* the middle of its largest cut in the space of its box, zero for a part without one */
} GibPart;

typedef struct GibSplit {
    MoTechSceneVertex *vertices; /* three for each triangle, the parts one after another */
    uint32_t *surfaces;          /* GIB_CAP for a cap */
    GibPart parts[GIB_PARTS];
} GibSplit;

/* Allocates the arrays of the result. A refused call leaves it empty. */
int Gib_Split(const GibMesh *mesh, GibSplit *out);
void Gib_SplitFree(GibSplit *split);

/* A fighter at the moment it comes apart. The matrices are column major, one for each bone. */
typedef struct GibSource {
    const Pack_Model *model;
    const bool *drawn;           /* for each part of the model. One that is not drawn is left out */
    const float (*posed)[16];    /* from the model into world units */
    const float (*standing)[16]; /* from the model into the standing space of the sheet */
    uint32_t bone_count;
    float units; /* world units in a metre */
    const GibSheet *sheet;
    float color[3]; /* of the flesh: where the picture of the skin is black */
} GibSource;

/* One model for each part with a triangle: one bone, the materials of the source and one for the caps. Its vertices are world
 * units in the space of the box of the part, so the record of a draw is the turn and place of the body. Every model is freed with
 * Pack_ModelFree or handed to the game. */
typedef struct GibCut {
    Pack_Model models[GIB_PARTS];
    GibBox boxes[GIB_PARTS];      /* in metres in the world */
    MoTechVec3 wounds[GIB_PARTS]; /* where a part bleeds, in metres in the space of its box */
} GibCut;

int Gib_Cut(const GibSource *source, GibCut *out);

#endif
