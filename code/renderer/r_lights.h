/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Per-frame dynamic point light sidecar. */
#ifndef R_LIGHTS_H
#define R_LIGHTS_H

#include "r_public.h"
#include "r_shots.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    R_MAX_DYNAMIC_LIGHTS = 16
};

#define R_LIGHT_WORLD (1u << 0u)
#define R_LIGHT_SPARK (1u << 1u)
#define R_LIGHT_ROCKET (1u << 2u)
#define R_LIGHT_MUZZLE (1u << 3u)
#define R_LIGHT_SHADOW (1u << 4u)
#define R_LIGHT_PICKUP (1u << 5u)
#define R_LIGHT_FLARE (1u << 6u)
#define R_LIGHT_MINE (1u << 7u)
/* Lights only the first person weapon viewmodel (the draws between the weapon markers), never the world, a
 * character or the player model holding the weapon. */
#define R_LIGHT_VIEWMODEL (1u << 9u)
/* A steady level glow (lava, r_lava_lights.h). It shows only under Dynamic level lighting. It is the first light a
 * full frame gives up, so it never takes a slot from a combat light. */
#define R_LIGHT_LAVA (1u << 10u)
/* A light by the spec (r_shots.h): its intensity is the light one metre away, its colour is linear and it has a size. */
#define R_LIGHT_SPEC (1u << 11u)
/* The steady light of an arena prop (r_prop_lights.h). It shows only under Dynamic level lighting, so Original lighting
 * never holds one, and a full frame gives it up as early as a level glow. */
#define R_LIGHT_PROP (1u << 12u)

/* Every dynamic light belongs to one of two switches. A light with any of these kinds comes from a weapon (muzzle
 * flashes, shots, blasts, mines and the first person viewmodel) and follows r_weaponDynamicLighting. Every other
 * light (pickups, hazard glows, arena props and the lights actors carry) follows r_propDynamicLighting. */
#define R_LIGHT_WEAPON_KINDS                                                                                          \
    (R_LIGHT_SPARK | R_LIGHT_ROCKET | R_LIGHT_MUZZLE | R_LIGHT_FLARE | R_LIGHT_MINE |                                 \
     R_LIGHT_VIEWMODEL)

/* Dramatic Dynamic Lighting: render only boost applied to every light as it is added, plus an afterglow that holds a
 * vanished light for TAIL x its observed age (age 1.0 + tail 0.3 = 1.3x duration). Nothing here reaches the game simulation. */
#define R_LIGHT_BOOST_INTENSITY 1.5f
#define R_LIGHT_BOOST_RADIUS 1.5f
#define R_LIGHT_TAIL_RATIO 0.3f
#define R_LIGHT_TAIL_MAX_FRAMES 12

/* The light budget. The renderer takes R_MAX_DYNAMIC_LIGHTS lights a frame, so a full frame keeps the lights
 * that matter most to the camera. A light's worth is its illuminance at the camera: its luminance times its
 * intensity, times R^2 / (R^2 + d^2) for its sphere radius R and its distance d. Only a level glow's kind enters the
 * worth (R_LIGHT_LEVEL_GLOW_WORTH): a muzzle flash outweighs a world light by its own intensity and radius. Lights of the
 * SPARK kind that sit closer than R_LIGHT_MERGE_FRACTION of the smaller radius are one impact and merge. Two
 * merged lights add in power, so the merged intensity is sqrt(a^2 + b^2). */
#define R_LIGHT_MERGE_FRACTION 0.25f
/* A level glow (R_LIGHT_LAVA) or the light of a prop (R_LIGHT_PROP) is worth this fraction of its illuminance when a full
 * frame ranks its lights, so a muzzle flash, blast or flare near it keeps its slot and the glow gives way. */
#define R_LIGHT_LEVEL_GLOW_WORTH 0.2f
/* A light that moves no 8 bit colour channel by one step shows nothing, so it is dropped. */
#define R_LIGHT_VISIBLE_STEP (1.0f / 255.0f)
/* The spans the renderer takes. A value outside a span is clamped to it. */
#define R_LIGHT_RADIUS_MIN 8.0f
#define R_LIGHT_RADIUS_MAX 1600.0f
#define R_LIGHT_INTENSITY_MAX 6.0f
#define R_LIGHT_FALLOFF_DEFAULT 2.0f
#define R_LIGHT_FALLOFF_MIN 0.75f
#define R_LIGHT_FALLOFF_MAX 4.0f
#define R_LIGHT_WRAP_DEFAULT 0.22f
#define R_LIGHT_WRAP_MIN 0.0f
#define R_LIGHT_WRAP_MAX 0.85f
#define R_LIGHT_SPEC_DEFAULT 0.42f
#define R_LIGHT_SPEC_MIN 0.0f
#define R_LIGHT_SPEC_MAX 1.5f

/* The level lighting setting (r_levelDynamicLighting). Authentic keeps the game's own baked lighting. Dynamic lights the
 * level by its rig (r_rig.h). The weapon and prop lights have their own switches and show in both, but
 * R_LIGHT_PROP and R_LIGHT_LAVA show in Dynamic alone. */
enum {
    R_LIGHT_MODE_AUTHENTIC,
    R_LIGHT_MODE_DYNAMIC
};
/* The shadow quality setting (r_shadowQuality), the menu's UI_SHADOW_QUALITY_* values. Off casts no dynamic shadow. Every
 * other tier draws the bodies into a shadow map. They differ in the size of the map, the number of shadows and the
 * texels an edge reads (r_model.c). */
enum {
    R_SHADOW_OFF,
    R_SHADOW_LOW,
    R_SHADOW_MEDIUM,
    R_SHADOW_HIGH,
    R_SHADOW_LEVELS
};

typedef struct R_DynamicLight {
    float pos[3];
    float radius;
    float color[3];
    float intensity;
    float falloff;
    float wrap;
    float spec_scale;
    float size; /* world units, of a light with R_LIGHT_SPEC */
    unsigned flags;
    uintptr_t source; /* the game's g_dynamicLightPool node that shines it, 0 for a sidecar light */
    uint64_t shooter; /* whose body takes only R_SHOT_SELF_SHARE of it (R_ModelShooter), 0 for nobody */
} R_DynamicLight;

typedef struct R_LightFrame {
    int weapon_lighting; /* r_weaponDynamicLighting, set in every snapshot */
    int prop_lighting;   /* r_propDynamicLighting, set in every snapshot */
    int count;
    R_DynamicLight lights[R_MAX_DYNAMIC_LIGHTS];
    float camera_pos[3];
    float camera_fwd[3];
    int has_camera;
    int mode;           /* R_LIGHT_MODE_*, set in every snapshot */
    int shadow_quality; /* R_SHADOW_*,set in every snapshot */
    int bump_maps;      /* r_bumpMaps, set in every snapshot */
} R_LightFrame;

/* Pure helpers, exposed for the unit test. */
void R_LightsBoost(float *radius, float *intensity);
int R_LightsTailFrames(int age_frames);

/* Each switch takes its lights out of the next snapshot at once and keeps them out of the frame's light budget. */
void R_LightsSetWeaponLighting(int on);
int R_LightsWeaponLighting(void);
void R_LightsSetPropLighting(int on);
int R_LightsPropLighting(void);
/* Non-zero when the lights and glows of level features show: Dynamic level lighting with the prop switch on. */
int R_LightsPropsShine(void);

/* A value outside its span clamps to the nearest end. */
int R_LightsClampMode(int mode);
int R_LightsClampShadowQuality(int quality);
void R_LightsSetBumpMaps(int on);
int R_LightsBumpMaps(void);
void R_LightsSetMode(int mode);
int R_LightsMode(void);
void R_LightsSetShadowQuality(int quality);
int R_LightsShadowQuality(void);

void R_LightsBeginFrame(void);
void R_LightsSetCamera(const float position[3], const float forward[3]);
void R_LightsAdd(float x, float y, float z, float radius,
                     float r, float g, float b, float intensity, unsigned flags);
void R_LightsAddEx(float x, float y, float z, float radius,
                        float r, float g, float b, float intensity,
                        float falloff, float wrap, float spec_scale, unsigned flags);
/* Add the light of one game g_dynamicLightPool node. source is the node's guest word, the same word a particle
 * holds as its light handle, so the particle can find this light again. A zero source adds a sidecar light. */
void R_LightsAddWorld(uintptr_t source, float x, float y, float z, float radius,
                           float r, float g, float b, float intensity,
                           float falloff, float wrap, float spec_scale, unsigned flags);
/* Replace the light added for source with a particle's own profile, so a particle that owns a pool light is lit once.
 * Adds the profile at (x, y, z) when no light of that source is in the frame, and removes the source's light when the
 * profile has decayed to invisible. A zero source matches nothing. */
void R_LightsUpgradeSource(uintptr_t source, float x, float y, float z, float radius,
                                float r, float g, float b, float intensity,
                                float falloff, float wrap, float spec_scale, unsigned flags);
/* Adds a shot by its row of the spec, or puts it in place of the light added for source. color is linear and share scales the
 * strength. A share that shows nothing removes the light of source. shooter names who fired it, or is 0. */
void R_LightsAddShot(uintptr_t source, uint64_t shooter, const float position[3], const R_Shot *shot, const float color[3],
                     float share);
/* Remove the light added for source from this frame, for a pool node whose owner shines no sidecar light (a deployed
 * mine or trap, untriggered napalm). A zero source matches nothing. */
void R_LightsDropSource(uintptr_t source);
void R_LightsCommitFrame(void);
/* Commit an empty build frame when no gameplay camera ran (for example on menus), clearing stale gameplay lights. */
void R_LightsFinishFrame(void);

void R_LightsSnapshot(R_LightFrame *out);
void R_LightsReset(void);

#ifdef __cplusplus
}
#endif

#endif /* R_LIGHTS_H */
