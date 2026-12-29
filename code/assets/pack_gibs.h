/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The gib sheet of a character: where its head, its arms and its legs are cut from its torso, and what the cut
 * shows. Every place counts in the standing space of the sheet, in which no joint is turned as an animation turns it, so one
 * sheet holds in every pose. The base characters have theirs in fighter/gib_cast.c and a pack character in its gibs.json.
 */
#ifndef PACK_GIBS_H
#define PACK_GIBS_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include "assets/pack_fighter.h"
#include "motech/vec3.h"

#ifdef __cplusplus
extern "C" {
#endif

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

/* Where one part lies. */
typedef struct GibRegion {
    MoTechVec3 low, high;     /* the bounds of its skin */
    MoTechVec3 point, normal; /* the plane that cuts it from the torso. The unit normal points into the part. The torso has none */
} GibRegion;

/* What a cut shows: the picture runs from the colour where it is black to white where it is white. */
typedef struct GibSkin {
    char texture[PACK_IMAGE_PATH_BYTES];
    float color[3];
    bool colored; /* it has a colour of its own. Without one it takes the BLOOD COLOR of the match */
    bool oil;     /* a machine: its wounds run with dark oil */
} GibSkin;

/* A part is the skin beyond its cut that hangs together with the skin of its own joints. The rest is the torso. */
typedef struct GibSheet {
    uint8_t owners[MOTECH_SKELETON_MAX_JOINTS]; /* the part each joint belongs to */
    GibRegion regions[GIB_PARTS];
    GibSkin skin;
} GibSheet;

/* The skin of a character in the standing space of its sheet. */
typedef struct GibStand {
    const MoTechVec3 *places; /* of each vertex */
    const uint16_t *bones;    /* the joint of each vertex */
    uint32_t vertex_count;
    const uint16_t *corners; /* three vertices for each triangle that counts */
    uint32_t corner_count;
} GibStand;

typedef enum GibFault {
    GIB_SOUND,
    GIB_NO_SKIN,     /* no skin of its joints lies beyond the cut and inside the bounds */
    GIB_NO_CUT,      /* the cut meets no skin, so nothing would close it */
    GIB_PAST_BOUNDS, /* its skin goes on past its bounds */
    GIB_SHARED       /* its skin belongs to another part too */
} GibFault;

/**
 * Finds the part of each vertex.
 * @param stand The skin.
 * @param sheet The sheet.
 * @param parts Receives a GibPartName for each vertex.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a vertex or a joint out of range or MOTECH_ERR_NOMEM.
 */
int Pack_GibLabel(const GibStand *stand, const GibSheet *sheet, uint8_t *parts);
/**
 * Looks whether a sheet fits a skin: each part has skin, one cut and room in its bounds.
 * @param stand The skin.
 * @param sheet The sheet.
 * @param part Receives the first part that does not fit.
 * @param fault Receives what is wrong with it, GIB_SOUND when all fit.
 * @return The statuses of Pack_GibLabel.
 */
int Pack_GibCheck(const GibStand *stand, const GibSheet *sheet, GibPartName *part, GibFault *fault);
/**
 * Gives the matrices from the model of a pack character to its stance in rig.json, the standing space of its sheet.
 * @param fighter The character, with its stance.
 * @param model Its model, with the inverse bind matrices. The game takes it out of the character once it is loaded.
 * @param out Receives a column major matrix for each joint.
 */
void Pack_GibStance(const Pack_Fighter *fighter, const Pack_Model *model, float (*out)[16]);
/**
 * Moves a place by a column major matrix.
 * @param m The matrix.
 * @param p The place.
 * @return Where it goes.
 */
static inline MoTechVec3 Pack_GibPlace(const float m[16], const float p[3])
{
    return motech_vec3(m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12], m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13],
                       m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14]);
}
/**
 * Tells whether a place is one: a vertex of a torn pose may hold no number.
 * @param at The place.
 * @return True when every number of it is finite.
 */
static inline bool Pack_GibFinite(MoTechVec3 at)
{
    return isfinite(at.x) && isfinite(at.y) && isfinite(at.z);
}
/**
 * Tells how far a place lies beyond the cut of a part.
 * @param region The part.
 * @param place The place.
 * @return The distance, negative on the side of the torso.
 */
static inline float Pack_GibBeyond(const GibRegion *region, MoTechVec3 place)
{
    return motech_vec3_dot(motech_vec3_sub(place, region->point), region->normal);
}

#ifdef __cplusplus
}
#endif

#endif
