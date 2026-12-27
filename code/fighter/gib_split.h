/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Gib splitting: cuts a posed fighter into head, torso, two arms and two legs by the group of its bones and closes every
 * cut with a cap, so no model needs parts made by hand. It takes any skinned model of one bone for each vertex, which every
 * fighter is. A status is MOTECH_OK or a negative MoTechStatus.
 */
#ifndef GIB_SPLIT_H
#define GIB_SPLIT_H

#include <stddef.h>
#include <stdint.h>

#include "assets/pack_model.h"
#include "motech/scene.h"
#include "motech/vec3.h"

/* The torso is the middle that the others are cut from. It keeps the hips. */
typedef enum GibPartName {
    GIB_TORSO,
    GIB_HEAD,
    GIB_LEFT_ARM,
    GIB_RIGHT_ARM,
    GIB_LEFT_LEG,
    GIB_RIGHT_LEG,
    GIB_PARTS
} GibPartName;
/* The surface of a triangle that closes a cut. */
#define GIB_CAP UINT32_MAX

/* Where the parts of an upright figure lie: shares of its height and of half its width. */
typedef struct GibRig {
    MoTechVec3 up, right; /* unit axes */
    float head_from;      /* the height where the head starts */
    float legs_below;     /* the height where the legs end */
    float arm_beyond;     /* the reach from the middle where the arms start */
} GibRig;

/* The plane that cuts one outer part from the torso. */
typedef struct GibSeam {
    MoTechVec3 point;
    MoTechVec3 normal; /* from the torso into the part */
    float radius;      /* of the cap of a seam that no triangle crosses */
} GibSeam;

typedef struct GibSkeleton {
    const int32_t *parents;              /* each below its own index, or -1 */
    const MoTechVec3 *middles, *joints;  /* the middle of the skin of each bone, and its joint */
    uint32_t count;
} GibSkeleton;
/* Labels each bone by where its middle stands. A bone under an arm, the head or a leg keeps that part, so a hanging hand is an
 * arm and a foot that crosses over stays with its own leg. A low bone that carries the trunk or a leg on each side is the hips.
 * seams[p - 1] belongs to part p and lies at the joint where it leaves the torso, without a radius. */
int Gib_LabelBones(const GibSkeleton *skeleton, const GibRig *rig, uint8_t *parts, GibSeam seams[GIB_PARTS - 1]);

typedef struct GibMesh {
    const MoTechSceneVertex *vertices; /* three for each triangle */
    const uint8_t *parts;              /* of each vertex */
    const uint32_t *surfaces;          /* of each triangle, the game's own number */
    uint32_t triangle_count;
    GibSeam seams[GIB_PARTS - 1];
    float cap_color[4];
    float cap_recess; /* how deep a cap sinks */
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
} GibPart;

typedef struct GibSplit {
    MoTechSceneVertex *vertices; /* three for each triangle, the parts one after another */
    uint32_t *surfaces;          /* GIB_CAP for a cap */
    GibPart parts[GIB_PARTS];
} GibSplit;

/* Allocates the arrays of the result. A refused call leaves it empty. */
int Gib_Split(const GibMesh *mesh, GibSplit *out);
void Gib_SplitFree(GibSplit *split);

/* A fighter at the moment it comes apart. */
typedef struct GibSource {
    const Pack_Model *model;
    const bool *drawn;        /* for each part of the model. One that is not drawn is left out */
    const float (*posed)[16]; /* for each bone, from the model into world units, column major */
    const int32_t *parents;   /* of the bones */
    const MoTechVec3 *joints; /* world places in metres */
    uint32_t bone_count;
    float units; /* world units in a metre */
    MoTechVec3 right;
    float cap_color[4];
} GibSource;

/* One model for each part with a triangle: one bone, the materials of the source and one for the caps. Its vertices are world
 * units in the space of the box of the part, so the record of a draw is the turn and place of the body. Every model is freed with
 * Pack_ModelFree or handed to the game. */
typedef struct GibCut {
    Pack_Model models[GIB_PARTS];
    GibBox boxes[GIB_PARTS];      /* in metres in the world */
    MoTechVec3 wounds[GIB_PARTS]; /* where a part was cut, in metres in the space of its box. The torso has none */
} GibCut;

int Gib_Cut(const GibSource *source, GibCut *out);

#endif
