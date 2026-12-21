/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Art-directed per-use-case dynamic light profiles across particles, held weapons, pickups, and pool light kinds. */
#ifndef R_PARTICLE_LIGHTS_H
#define R_PARTICLE_LIGHTS_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct R_ParticleLight {
    unsigned type;      /* effect or pickup actor type id */
    float radius;       /* sphere of reach in world units before Dynamic Lighting boost */
    float intensity;    /* peak strength at full opacity before Dynamic Lighting boost */
    float falloff;      /* attenuation curve exponent (lower = broader corridor/wall wash, higher = tight pool) */
    float wrap;         /* grazing/wall-wrap diffuse floor (higher illuminates walls at shallow angles) */
    float spec_scale;   /* specular highlight weight on held weapons and metallic surfaces */
    float tint[3];      /* artistic color temperature / RGB tint (0..1) */
    float tint_mix;     /* blend weight toward tint (0 = pure particle color, 1 = pure artistic tint) */
    unsigned flags;     /* R_LIGHT_* kind and shadow casting flags */
    unsigned upgrades_own; /* 1 when the profile also upgrades an existing original pool light at the same position */
} R_ParticleLight;

/* The light the particle effect of this type shines, or NULL when it shines none. */
const R_ParticleLight *R_ParticleLightFor(unsigned type);
/* The sorted particle light table, for unit tests. */
const R_ParticleLight *R_ParticleLightTable(unsigned *count);

/* Non-zero for an effect type that shines no dynamic light at all, not even the game's own pool light: deployed
 * mines, traps, turrets and napalm gel that has not been set off. R_ParticleLightFor returns NULL for each. */
int R_ParticleLightDark(unsigned type);
/* The sorted dark type list, for unit tests. */
const unsigned *R_ParticleLightDarkTable(unsigned *count);

/* The extra flash a shot of this effect type shines on the shooter's own first person viewmodel
 * (R_LIGHT_VIEWMODEL, never the world), or NULL. Added only for the view that owns the weapon. */
const R_ParticleLight *R_ViewmodelFlashLight(unsigned type);
/* The sorted viewmodel flash table, for unit tests. */
const R_ParticleLight *R_ViewmodelFlashLightTable(unsigned *count);

/* The subtle jewel-like glow for a spinning arena pickup actor type, or NULL if not a glowing pickup. */
const R_ParticleLight *R_PickupLight(unsigned actor_type);
/* The sorted pickup light table, for unit tests. */
const R_ParticleLight *R_PickupLightTable(unsigned *count);

/* The light a held weapon shines, named per weapon. It glows on the first person weapon viewmodel alone
 * (R_LIGHT_VIEWMODEL): the player model holding the weapon, other characters and the world are never lit or tinted
 * by it, in any view. */
typedef struct R_HeldWeaponLight {
    int weapon_id;            /* g_weaponInfoByType index the player has selected (Shared_ActorView selectedAction) */
    int attack_state_first;   /* first and last weapon actor state (LevelActor motionState) in which it swings */
    int attack_state_last;
    float grip_eye_fraction;  /* height of the light in the first person view, as a fraction of the eye height */
    R_ParticleLight view_idle;  /* first person viewmodel, at rest and swinging */
    R_ParticleLight view_swing;
} R_HeldWeaponLight;

/* The light the held weapon of this g_weaponInfoByType index shines, or NULL when it shines none. */
const R_HeldWeaponLight *R_HeldWeaponLightFor(int weapon_id);
/* The viewmodel profile of a held weapon light for the weapon actor's motion state. */
const R_ParticleLight *R_HeldWeaponLightProfile(const R_HeldWeaponLight *weapon, int motion_state);

/* What a light of the game's g_dynamicLightPool is, read from the descriptor it was allocated with. */
typedef enum R_WorldLightKind {
    R_WORLD_LIGHT_EFFECT = 0,       /* a level light record an effect shines (Gdynlight_AllocateWorldLight) */
    R_WORLD_LIGHT_PLAYER_RANGE = 1, /* the player's two timed range lights (Player_UpdatePlayerEffectLights) */
    R_WORLD_LIGHT_PLAYER_MODE = 2,  /* the player's special mode light and its alternate pattern */
    R_WORLD_LIGHT_KIND_COUNT = 3
} R_WorldLightKind;

/* How a kind of pool light is shaped. Radius, colour and intensity are the game's own (the descriptor's falloff and
 * colour, the node's intensity), so only the curve, wall wrap, specular weight and flags are set per kind. */
typedef struct R_WorldLightProfile {
    float falloff;
    float wrap;
    float spec_scale;
    unsigned flags;
} R_WorldLightProfile;

/* The profile of a pool light kind, or NULL for a kind outside R_WorldLightKind. */
const R_WorldLightProfile *R_WorldLightProfileFor(unsigned kind);

/* Smooth lifetime decay curve for burning flares: maps elapsed / total world lifetime to smooth
 * intensity (1.0 -> 0.0) and radius (1.0 -> 0.25) decay scales without an abrupt cutoff. */
void R_FlareLifetimeDecay(float elapsed, float total,
                               float *intensity_scale, float *radius_scale);

#ifdef __cplusplus
}
#endif

#endif
