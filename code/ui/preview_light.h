/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PREVIEW_LIGHT_H
#define PREVIEW_LIGHT_H
/* The one light of every 3D preview: a warm key from the lower left front, 33 degrees below the horizon and 29 degrees left
 * of the viewer, over a cool fill. The ambient and the diffuse add up to less than 1, so no face of a white model clips.
 *
 * The axes are those of the viewer: +x is the right of the picture, +y is up and +z points out of the picture at the viewer.
 * PORT/PREVIEW_STAGE.H turns it into the light record of the game. */
#include "motech/vec3.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    MoTechVec3 to_light; /* unit length, points at the light */
    MoTechVec3 ambient;  /* colours from 0 to 1 */
    MoTechVec3 diffuse;
} PreviewLight;

static inline PreviewLight preview_light(void)
{
    const float full = 255.0f;
    PreviewLight light;
    light.to_light = motech_vec3_normalize(motech_vec3(-0.40f, -0.55f, 0.73f));
    light.ambient = motech_vec3(96.0f / full, 102.0f / full, 112.0f / full);
    light.diffuse = motech_vec3(156.0f / full, 148.0f / full, 136.0f / full);
    return light;
}

#ifdef __cplusplus
}
#endif
#endif
