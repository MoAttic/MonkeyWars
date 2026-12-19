/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Per-frame dynamic point light and shadow caster sidecar. */
#ifndef N64C_LIGHTS_H
#define N64C_LIGHTS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    N64C_MAX_DYNAMIC_LIGHTS = 16,
    N64C_MAX_SHADOW_CASTERS = 4
};

enum {
    N64C_LIGHT_WORLD = 1u << 0,
    N64C_LIGHT_SPARK = 1u << 1,
    N64C_LIGHT_ROCKET = 1u << 2,
    N64C_LIGHT_MUZZLE = 1u << 3,
    N64C_LIGHT_SHADOW = 1u << 4,
    N64C_LIGHT_PICKUP = 1u << 5,
    N64C_LIGHT_FLARE = 1u << 6,
    N64C_LIGHT_MINE = 1u << 7,
    N64C_LIGHT_MELEE = 1u << 8,
    /* Lights only the first person weapon viewmodel (the draws between the weapon markers), never the world, a
     * character or the player model holding the weapon. */
    N64C_LIGHT_VIEWMODEL = 1u << 9,
    /* A steady level glow (lava, n64c_lava_lights.h). It is the first light a full frame gives up, so it never
     * takes a slot from a combat light. */
    N64C_LIGHT_LAVA = 1u << 10
};

/* Dramatic Dynamic Lighting: render only boost applied to every light as it is added, plus an afterglow that holds a
 * vanished light for TAIL x its observed age (age 1.0 + tail 0.3 = 1.3x duration). Nothing here reaches the game simulation. */
#define N64C_LIGHT_BOOST_INTENSITY 1.5f
#define N64C_LIGHT_BOOST_RADIUS 1.5f
#define N64C_LIGHT_TAIL_RATIO 0.3f
#define N64C_LIGHT_TAIL_MAX_FRAMES 12

/* The light budget. The renderer takes N64C_MAX_DYNAMIC_LIGHTS lights a frame, so a full frame keeps the lights
 * that matter most to the camera. A light's worth is its illuminance at the camera: its luminance times its
 * intensity, times R^2 / (R^2 + d^2) for its sphere radius R and its distance d. Only a level glow's kind enters the
 * worth (N64C_LIGHT_LEVEL_GLOW_WORTH): a muzzle flash outweighs a world light by its own intensity and radius. Lights of the
 * SPARK kind that sit closer than N64C_LIGHT_MERGE_FRACTION of the smaller radius are one impact and merge. Two
 * merged lights add in power, so the merged intensity is sqrt(a^2 + b^2). */
#define N64C_LIGHT_MERGE_FRACTION 0.25f
/* A level glow (N64C_LIGHT_LAVA) is worth this fraction of its illuminance when a full frame ranks its lights, so a
 * muzzle flash, blast or flare near it keeps its slot and the glow gives way. */
#define N64C_LIGHT_LEVEL_GLOW_WORTH 0.2f
/* A light that moves no 8 bit colour channel by one step shows nothing, so it is dropped. */
#define N64C_LIGHT_VISIBLE_STEP (1.0f / 255.0f)
/* The spans the renderer takes. A value outside a span is clamped to it. */
#define N64C_LIGHT_RADIUS_MIN 8.0f
#define N64C_LIGHT_RADIUS_MAX 1600.0f
#define N64C_LIGHT_INTENSITY_MAX 6.0f
#define N64C_LIGHT_FALLOFF_DEFAULT 2.0f
#define N64C_LIGHT_FALLOFF_MIN 0.75f
#define N64C_LIGHT_FALLOFF_MAX 4.0f
#define N64C_LIGHT_WRAP_DEFAULT 0.22f
#define N64C_LIGHT_WRAP_MIN 0.0f
#define N64C_LIGHT_WRAP_MAX 0.85f
#define N64C_LIGHT_SPEC_DEFAULT 0.42f
#define N64C_LIGHT_SPEC_MIN 0.0f
#define N64C_LIGHT_SPEC_MAX 1.5f
#define N64C_CASTER_RADIUS_MIN 6.0f
#define N64C_CASTER_RADIUS_MAX 128.0f
/* Two casters of one body (it was drawn in two passes) lie closer than half the smaller radius. */
#define N64C_CASTER_MERGE_FRACTION 0.5f

/* The lighting mode setting (r_lightingMode). Classic keeps the game's baked vertex lighting alone and shows no dynamic
 * light. Hybrid adds the dynamic lights over the baked lighting. Enhanced also de-bakes the static fixtures
 * (n64c_light_infer.h) so their lights are dynamic. The values are the menu's N64C_LIGHTING_* values (frame.c checks). */
enum {
    N64C_LIGHT_MODE_CLASSIC,
    N64C_LIGHT_MODE_HYBRID,
    N64C_LIGHT_MODE_ENHANCED,
    N64C_LIGHT_MODES
};
/* The shadow quality setting (r_shadowQuality), the menu's N64C_SHADOW_QUALITY_* values. The atlas it sizes is
 * shim/render/native_shadow_atlas.h. */
enum {
    N64C_SHADOW_OFF,
    N64C_SHADOW_LOW,
    N64C_SHADOW_MEDIUM,
    N64C_SHADOW_HIGH,
    N64C_SHADOW_LEVELS
};

typedef struct N64cDynamicLight {
    float pos[3];
    float radius;
    float color[3];
    float intensity;
    float falloff;
    float wrap;
    float spec_scale;
    unsigned flags;
    unsigned source; /* the guest word of the game's g_dynamicLightPool node that shines it, 0 for a sidecar light */
} N64cDynamicLight;

typedef struct N64cShadowCaster {
    float pos[3];
    float radius;
} N64cShadowCaster;

typedef struct N64cLightFrame {
    int enabled;
    int count;
    N64cDynamicLight lights[N64C_MAX_DYNAMIC_LIGHTS];
    int caster_count;
    N64cShadowCaster casters[N64C_MAX_SHADOW_CASTERS];
    float camera_pos[3];
    float camera_fwd[3];
    int has_camera;
    int mode;           /* N64C_LIGHT_MODE_*, set in every snapshot */
    int shadow_quality; /* N64C_SHADOW_*, set in every snapshot */
} N64cLightFrame;

/* Pure helpers, exposed for the unit test. */
void n64c_lights_boost(float *radius, float *intensity);
int n64c_lights_tail_frames(int age_frames);

void n64c_lights_set_enabled(int enabled);
int n64c_lights_enabled(void);

/* A value outside its span clamps to the nearest end. */
int n64c_lights_clamp_mode(int mode);
int n64c_lights_clamp_shadow_quality(int quality);
/* Whether dynamic lights show: the Dynamic Lighting switch is on and the mode is not Classic. */
int n64c_lights_dynamic_active(int switch_on, int mode);
void n64c_lights_set_mode(int mode);
int n64c_lights_mode(void);
void n64c_lights_set_shadow_quality(int quality);
int n64c_lights_shadow_quality(void);

void n64c_lights_begin_frame(void);
void n64c_lights_set_camera(float x, float y, float z, float fx, float fy, float fz);
void n64c_lights_add(float x, float y, float z, float radius,
                     float r, float g, float b, float intensity, unsigned flags);
void n64c_lights_add_ex(float x, float y, float z, float radius,
                        float r, float g, float b, float intensity,
                        float falloff, float wrap, float spec_scale, unsigned flags);
/* Add the light of one game g_dynamicLightPool node. source is the node's guest word, the same word a particle
 * holds as its light handle, so the particle can find this light again. A zero source adds a sidecar light. */
void n64c_lights_add_world(unsigned source, float x, float y, float z, float radius,
                           float r, float g, float b, float intensity,
                           float falloff, float wrap, float spec_scale, unsigned flags);
/* Replace the light added for source with a particle's own profile, so a particle that owns a pool light is lit once.
 * Adds the profile at (x, y, z) when no light of that source is in the frame, and removes the source's light when the
 * profile has decayed to invisible. A zero source matches nothing. */
void n64c_lights_upgrade_source(unsigned source, float x, float y, float z, float radius,
                                float r, float g, float b, float intensity,
                                float falloff, float wrap, float spec_scale, unsigned flags);
/* Remove the light added for source from this frame, for a pool node whose owner shines no sidecar light (a deployed
 * mine or trap, untriggered napalm). A zero source matches nothing. */
void n64c_lights_drop_source(unsigned source);
void n64c_lights_add_caster(float x, float y, float z, float radius);
void n64c_lights_commit_frame(void);
/* Commit an empty build frame when no gameplay camera ran (for example on menus), clearing stale gameplay lights. */
void n64c_lights_finish_frame(void);

void n64c_lights_snapshot(N64cLightFrame *out);
void n64c_lights_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* N64C_LIGHTS_H */
