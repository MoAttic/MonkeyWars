/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The lights of the arena props that a player looks for: the Monkey Tag platform, the teleporter and the flag
 * of Capture the Flag. The places here also name what takes a sunbeam glow (r_prop_glow.h), which adds the lava.
 *
 * Each light is a small steady pool in the colour of its kind, weaker than the weakest gun. A camera takes at most
 * R_PROP_MAX_LIGHTS of them, the nearest ones, and each fades to nothing before the end of its sight. They are
 * R_LIGHT_PROP, which a full frame gives up before a light of combat and which shows only under Dynamic level lighting
 * with the prop lights on. The flag's light alone casts shadows, as the shadow quality setting allows.
 */
#ifndef R_PROP_LIGHTS_H
#define R_PROP_LIGHTS_H

#include <stdint.h>

#include "r_shots.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { R_PROP_MAX_LIGHTS = 4 }; /* prop lights one camera adds a frame */
/** World units from the camera at which a prop light is gone, and at which it starts to fade. */
#define R_PROP_SIGHT 1500.0f
#define R_PROP_FADE 1100.0f

/* The lava takes the glow alone here: its light is r_lava_lights.h. */
typedef enum R_PropKind {
    R_PROP_TAG_PLATFORM,
    R_PROP_TELEPORTER,
    R_PROP_FLAG,
    R_PROP_LAVA,
    R_PROP_KINDS
} R_PropKind;

/** A prop of the level that shines now. */
typedef struct R_PropPlace {
    R_PropKind kind;
    float base[3];    /* where it stands */
    uintptr_t source; /* names it, never 0 */
    float color[3];   /* the hue of lava. A kind with a light takes the hue of its row. */
} R_PropPlace;

/**
 * Finds the light of a kind of prop.
 * @param kind Kind of the prop.
 * @return Its row, whose lead is how many metres the light stands over the base, or null for a kind with no light.
 */
const R_Shot *R_PropLightFor(R_PropKind kind);

/**
 * Adds the lights of the props nearest to a camera to the frame.
 * @param eye Place of the camera.
 * @param places The props that shine now.
 * @param count How many there are.
 * @return How many lights it gave to the frame, 0 under Original lighting and with the prop lights off.
 */
int R_PropLightsEmit(const float eye[3], const R_PropPlace *places, int count);

#ifdef __cplusplus
}
#endif

#endif
