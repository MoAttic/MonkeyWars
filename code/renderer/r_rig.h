/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The light rig and atmosphere of the level on screen, as the overlay contract names them (motech.lights/1 and
 * motech.atmosphere/1). Lengths here are world units, the overlays state them in metres. */
#ifndef R_RIG_H
#define R_RIG_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    R_RIG_MAX_LIGHTS = 64, /* the contract's limit for one rig */
    R_RIG_UNITS_PER_METRE = 50
};

/* The most light from all sides, as a brightness. */
#define R_RIG_AMBIENT_MOST 0.28f
/* The brightest that a surface shows under a rig. */
#define R_RIG_CEILING 0.82f
/* How far a lamp shines under an overcast sky, in world units. A lamp with a longer range is no stronger than one of this range. */
#define R_RIG_LAMP_POOL (12.0f * (float)R_RIG_UNITS_PER_METRE)

typedef enum {
    R_RIG_DIRECTIONAL,
    R_RIG_POINT,
    R_RIG_SPOT
} R_RigLightType;

typedef enum {
    R_RIG_THREE_POINT,
    R_RIG_BILINEAR,
    R_RIG_NEAREST
} R_RigSampling;

typedef struct R_RigLight {
    R_RigLightType type;
    float position[3];  /* point and spot */
    float direction[3]; /* directional and spot, the way the light travels, unit length */
    float color[3];
    float intensity;
    float range; /* point and spot */
    float cone;  /* spot: half angle in radians */
    bool shadow;
} R_RigLight;

typedef struct R_Rig {
    float ambient[3];
    uint32_t light_count;
    R_RigLight lights[R_RIG_MAX_LIGHTS];
    float fog_color[3];
    float fog_near;
    float fog_far;
    float sky_top[3];
    float sky_horizon[3];
    R_RigSampling sampling; /* stated by the overlay. The player's texture filter setting decides what is drawn. */
    bool underwater;        /* the overlay states an underwater fog, held in the three members below */
    float underwater_color[3];
    float underwater_near;
    float underwater_far;
} R_Rig;

/* Make rig the rig of the level on screen. The struct is copied. */
void R_RigSet(const R_Rig *rig);
/* The level on screen has no rig. */
void R_RigClear(void);
/* Copy the rig of the level on screen. False when it has none. */
bool R_RigSnapshot(R_Rig *out);
/* Bring the lights of a rig into balance with each other and with the sky, whatever level states them. The light from all
 * sides is held to R_RIG_AMBIENT_MOST, so a face that no light reaches stays a shadow. Under an overcast sky, one that is dull
 * and has little colour, the directional lights turn weak and take the hue of the sky, and a lamp shines no farther than
 * R_RIG_LAMP_POOL. A black sky states nothing, as that of a level indoors. */
void R_RigBalance(R_Rig *rig);
/* How overcast the sky of a rig is, 0 for a clear, coloured or black one to 1. */
float R_RigOvercast(const R_Rig *rig);
/* Copy the fog range of the level on screen. False when it has no rig. */
bool R_RigFog(float *near_at, float *far_at);

#ifdef __cplusplus
}
#endif

#endif /* R_RIG_H */
