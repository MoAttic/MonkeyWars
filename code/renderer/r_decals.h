/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_DECALS_H
#define R_DECALS_H
/**
 * @module Impact marks wrapped onto the level: each mark is projected onto the triangles around its hit point with
 * MoTech's decal projector, so it follows corners and steps, and a ring fades the oldest mark out.
 * All places are in game units.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "motech/decal.h"

typedef enum R_DecalKind {
    R_DECAL_BULLET = 0,
    R_DECAL_BLOOD,
    R_DECAL_SCORCH,
    R_DECAL_KINDS
} R_DecalKind;

enum {
    R_DECAL_LIMIT = 100,     /* marks at full strength */
    R_DECAL_PLACES = 128,    /* those and the ones fading out */
    R_DECAL_FADE_TICKS = 60, /* two seconds of game frames */
    R_DECAL_VERTICES = 384,  /* the most one mark holds */
    R_DECAL_MASKS = 4,
    R_DECAL_MASK_SIZE = 32
};

/** Gives the solid triangles that meet a box, faces counter clockwise from outside. False when none do. */
typedef bool (*R_DecalGround)(const float low[3], const float high[3], MoTechLevelMesh *out);

/** One mark as it is drawn: a list of triangles with no index. */
typedef struct R_DecalMark {
    const MoTechSceneVertex *vertices;
    size_t vertex_count;
    float center[3];
    float color[4]; /* the alpha already carries the fade */
    uint32_t mask;  /* below R_DECAL_MASKS */
} R_DecalMark;

/** Drops every mark and takes the ground the following marks are laid on. */
void R_Decals_Reset(R_DecalGround ground);
/**
 * Lays one mark at a hit, turned at random. The scale counts from the usual size of its kind.
 * @return False, with nothing changed, without a ground, for a value that is not finite, a normal of no length, a scale
 * that is not above 0, a place that no surface takes and a mark of more than R_DECAL_VERTICES vertices.
 */
bool R_Decals_Add(const float point[3], const float normal[3], R_DecalKind kind, float scale, const float color[4]);
/** Passes one game frame, which moves the fades on. */
void R_Decals_Advance(void);
/** Reads the mark in a place below R_DECAL_PLACES. False for a place that shows nothing. */
bool R_Decals_Get(uint32_t place, R_DecalMark *out);
/** The intensity image of a mask, R_DECAL_MASK_SIZE squared bytes, zero along its border. NULL past the last mask. */
const uint8_t *R_Decals_Mask(uint32_t mask);

#endif
