/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The sunbeam glow of level features: a soft halo and a faint upright shaft in the hue of the feature.
 *
 * It is drawn added to the picture and casts no light. It shows only where the prop lights may show
 * (R_LightsPropsShine), is full up to R_PROP_FADE and gone at R_PROP_SIGHT, fades where the camera is within a metre of
 * it and never pulses. Halo and both rays together stay far from white.
 */
#ifndef R_PROP_GLOW_H
#define R_PROP_GLOW_H

#include <stddef.h>
#include <stdint.h>

#include "r_prop_lights.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    R_GLOW_MASK_SIZE = 64,      /* texels along each side of a mask */
    R_GLOW_SHAPES_PER_PROP = 3, /* one halo and two rays */
    R_GLOW_MAX_PROPS = 32,      /* places one view keeps, the nearest ones */
    R_GLOW_MAX_SHAPES = R_GLOW_MAX_PROPS * R_GLOW_SHAPES_PER_PROP
};

typedef enum R_GlowKind { R_GLOW_HALO, R_GLOW_RAY, R_GLOW_KINDS } R_GlowKind;

/** One quad of a glow. */
typedef struct R_GlowShape {
    R_GlowKind kind;     /* names its mask */
    float center[3];     /* middle of the quad */
    float corners[4][3]; /* top left, top right, bottom right and bottom left as the camera sees them */
    float color[3];      /* the hue of its feature */
    float alpha;         /* what the brightest texel of the mask adds */
} R_GlowShape;

/**
 * Builds the glow of the features nearest a camera.
 * @param eye Place of the camera.
 * @param places The features that shine.
 * @param count How many there are.
 * @param out Receives the shapes, those of one feature together, the nearest feature first.
 * @param room How many shapes fit. A feature takes R_GLOW_SHAPES_PER_PROP or none.
 * @return How many shapes it wrote, 0 under Original lighting and with the prop lights off.
 */
size_t R_PropGlow_Shapes(const float eye[3], const R_PropPlace *places, int count, R_GlowShape *out, size_t room);

/**
 * Keeps the features of the view that is about to be drawn, in place of those of the view before. A view is set up and
 * drawn before the next one starts, so each draws its own.
 * @param eye Place of the camera, or null to keep nothing.
 * @param places The features that shine.
 * @param count How many there are.
 */
void R_PropGlow_Keep(const float eye[3], const R_PropPlace *places, int count);

/**
 * Builds the shapes of the features kept for the view being drawn.
 * @param out Receives the shapes.
 * @param room How many shapes fit.
 * @return As R_PropGlow_Shapes.
 */
size_t R_PropGlow_Kept(R_GlowShape *out, size_t room);

/**
 * The coverage image of a kind of shape, made once: R_GLOW_MASK_SIZE squared intensity bytes, row 0 on top. Its outer
 * texels are 0, so a quad shows no edge.
 * @param kind Halo or ray.
 * @return The image, or null for no kind.
 */
const uint8_t *R_PropGlow_Mask(R_GlowKind kind);

#ifdef __cplusplus
}
#endif

#endif
