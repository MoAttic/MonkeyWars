/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PREVIEW_LIGHT_H
#define PREVIEW_LIGHT_H
/* The one light of every 3D preview: a warm key from above, 50 degrees over the horizon and 26 degrees left of the viewer, over
 * a cool fill. So a lip or a brow casts its shadow down onto the model under it. The ambient and the diffuse add up to less than
 * 1, so no face of a white model clips.
 *
 * It has two strengths. A notice shows one thing by itself and is calm. A bay shows a fighter or an item to choose and is
 * brighter, since the calm light would take a third off a face that looks at the viewer.
 *
 * The axes are those of the viewer: +x is the right of the picture, +y is up and +z points out of the picture at the viewer.
 * PORT/PREVIEW_STAGE.H turns it into the light record of the game. */
#include "motech/vec3.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { PREVIEW_LIGHT_BAY, PREVIEW_LIGHT_NOTICE, PREVIEW_LIGHT_COUNT } PreviewLightKind;

typedef struct {
    MoTechVec3 to_light; /* unit length, points at the light */
    MoTechVec3 ambient;  /* colours from 0 to 1 */
    MoTechVec3 diffuse;
} PreviewLight;

static inline PreviewLight preview_light(PreviewLightKind kind)
{
    const float full = 255.0f;
    PreviewLight light;
    light.to_light = motech_vec3_normalize(motech_vec3(-0.28f, 0.76f, 0.58f));
    if (kind == PREVIEW_LIGHT_NOTICE) {
        light.ambient = motech_vec3(44.0f / full, 50.0f / full, 62.0f / full);
        light.diffuse = motech_vec3(132.0f / full, 128.0f / full, 122.0f / full);
    } else {
        light.ambient = motech_vec3(96.0f / full, 102.0f / full, 112.0f / full);
        light.diffuse = motech_vec3(156.0f / full, 148.0f / full, 136.0f / full);
    }
    return light;
}

#ifdef __cplusplus
}
#endif
#endif
