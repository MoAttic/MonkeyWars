/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Art-directed per-use-case dynamic light profiles across particles, held weapons, pickups, and pool light kinds.
 * Compiled only under RAGE_NATIVE_SETTINGS so Original builds stay byte-identical. */
#ifndef N64C_PARTICLE_LIGHTS_H
#define N64C_PARTICLE_LIGHTS_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct N64cParticleLight {
    unsigned type;      /* effect or pickup actor type id */
    float radius;       /* sphere of reach in world units before Dynamic Lighting boost */
    float intensity;    /* peak strength at full opacity before Dynamic Lighting boost */
    float falloff;      /* attenuation curve exponent (lower = broader corridor/wall wash, higher = tight pool) */
    float wrap;         /* grazing/wall-wrap diffuse floor (higher illuminates walls at shallow angles) */
    float spec_scale;   /* specular highlight weight on held weapons and metallic surfaces */
    float tint[3];      /* artistic color temperature / RGB tint (0..1) */
    float tint_mix;     /* blend weight toward tint (0 = pure particle color, 1 = pure artistic tint) */
    unsigned flags;     /* N64C_LIGHT_* kind and shadow casting flags */
    unsigned upgrades_own; /* 1 when the profile also upgrades an existing N64 pool light at the same position */
} N64cParticleLight;

/* The light the particle effect of this type shines, or NULL when it shines none. */
const N64cParticleLight *n64c_particle_light(unsigned type);
/* The sorted particle light table, for unit tests. */
const N64cParticleLight *n64c_particle_light_table(unsigned *count);

/* Non-zero for an effect type that shines no dynamic light at all, not even the game's own pool light: deployed
 * mines, traps, turrets and napalm gel that has not been set off. n64c_particle_light returns NULL for each. */
int n64c_particle_light_dark(unsigned type);
/* The sorted dark type list, for unit tests. */
const unsigned *n64c_particle_light_dark_table(unsigned *count);

/* The extra flash a shot of this effect type shines on the shooter's own first person viewmodel
 * (N64C_LIGHT_VIEWMODEL, never the world), or NULL. Added only for the view that owns the weapon. */
const N64cParticleLight *n64c_viewmodel_flash_light(unsigned type);
/* The sorted viewmodel flash table, for unit tests. */
const N64cParticleLight *n64c_viewmodel_flash_light_table(unsigned *count);

/* The subtle jewel-like glow for a spinning arena pickup actor type, or NULL if not a glowing pickup. */
const N64cParticleLight *n64c_pickup_light(unsigned actor_type);
/* The sorted pickup light table, for unit tests. */
const N64cParticleLight *n64c_pickup_light_table(unsigned *count);

/* The light a held weapon shines, named per weapon. It glows on the first person weapon viewmodel alone
 * (N64C_LIGHT_VIEWMODEL): the player model holding the weapon, other characters and the world are never lit or tinted
 * by it, in any view. */
typedef struct N64cHeldWeaponLight {
    int weapon_id;            /* g_weaponInfoByType index the player has selected (Shared_ActorView selectedAction) */
    int attack_state_first;   /* first and last weapon actor state (LevelActor motionState) in which it swings */
    int attack_state_last;
    float grip_eye_fraction;  /* height of the light in the first person view, as a fraction of the eye height */
    N64cParticleLight view_idle;  /* first person viewmodel, at rest and swinging */
    N64cParticleLight view_swing;
} N64cHeldWeaponLight;

/* The light the held weapon of this g_weaponInfoByType index shines, or NULL when it shines none. */
const N64cHeldWeaponLight *n64c_held_weapon_light(int weapon_id);
/* The viewmodel profile of a held weapon light for the weapon actor's motion state. */
const N64cParticleLight *n64c_held_weapon_light_profile(const N64cHeldWeaponLight *weapon, int motion_state);

/* What a light of the game's g_dynamicLightPool is, read from the descriptor it was allocated with. */
typedef enum N64cWorldLightKind {
    N64C_WORLD_LIGHT_EFFECT = 0,       /* a level light record an effect shines (Gdynlight_AllocateWorldLight) */
    N64C_WORLD_LIGHT_PLAYER_RANGE = 1, /* the player's two timed range lights (Player_UpdatePlayerEffectLights) */
    N64C_WORLD_LIGHT_PLAYER_MODE = 2,  /* the player's special mode light and its alternate pattern */
    N64C_WORLD_LIGHT_KIND_COUNT = 3
} N64cWorldLightKind;

/* How a kind of pool light is shaped. Radius, colour and intensity are the game's own (the descriptor's falloff and
 * colour, the node's intensity), so only the curve, wall wrap, specular weight and flags are set per kind. */
typedef struct N64cWorldLightProfile {
    float falloff;
    float wrap;
    float spec_scale;
    unsigned flags;
} N64cWorldLightProfile;

/* The profile of a pool light kind, or NULL for a kind outside N64cWorldLightKind. */
const N64cWorldLightProfile *n64c_world_light_profile(unsigned kind);

/* Smooth lifetime decay curve for burning flares: maps elapsed / total world lifetime to smooth
 * intensity (1.0 -> 0.0) and radius (1.0 -> 0.25) decay scales without an abrupt cutoff. */
void n64c_flare_lifetime_decay(float elapsed, float total,
                               float *intensity_scale, float *radius_scale);

#ifdef __cplusplus
}
#endif

#endif
