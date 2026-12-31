/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_SMOKE_H
#define R_SMOKE_H
/**
 * @module Per-weapon smoke, muzzle wisps, impact dust and energy vapors: data-driven plumes of soft lumpy puffs gated by
 * the r_particles setting. All places and sizes are in game units; profile lengths are in metres and times in seconds.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    R_SMOKE_PLUMES = 64,
    R_SMOKE_PUFFS = 6, /* most puffs of one plume */
    R_SMOKE_MASK_SIZE = 64
};

/** The r_particles setting: Original draws only cartridge particles, Enhanced adds per-weapon smoke, wisps, dust and vapors. */
enum { R_PARTICLES_ORIGINAL = 0, R_PARTICLES_ENHANCED = 1 };

/** The visual category of a weapon effect plume. */
typedef enum R_SmokeStyle {
    R_SMOKE_STYLE_BLAST = 0, /* multi-puff expanding blast cloud */
    R_SMOKE_STYLE_WISP = 1,  /* light drifting muzzle wisp */
    R_SMOKE_STYLE_DUST = 2,  /* crisp short impact dust puff */
    R_SMOKE_STYLE_VAPOR = 3, /* tinted energy or bio vapor */
    R_SMOKE_STYLES
} R_SmokeStyle;

/** Data-driven profile describing one weapon smoke, wisp, impact dust or vapor signature. */
typedef struct R_SmokeProfile {
    R_SmokeStyle style;
    uint32_t puffs;       /* 1 to R_SMOKE_PUFFS */
    float scale;          /* size multiplier, above 0 */
    float alpha;          /* peak opacity, 0 to 1 */
    float life_min;       /* shortest puff life in seconds, above 0 */
    float life_max;       /* longest puff life in seconds, at least life_min */
    float swell;          /* fade-in time in seconds, above 0 */
    float spread;         /* radial spread in metres, at least 0 */
    float rise;           /* vertical drift in metres (negative sinks) */
    float start_light[3]; /* initial highlight colour, 0 to 1 */
    float start_dark[3];  /* initial shadow colour, 0 to 1 */
    float mid_light[3];   /* mid-life highlight colour, 0 to 1 */
    float mid_dark[3];    /* mid-life shadow colour, 0 to 1 */
    float end_light[3];   /* late highlight colour, 0 to 1 */
    float end_dark[3];    /* late shadow colour, 0 to 1 */
    float cool_seconds;   /* start to mid colour ramp, at least 0 */
    float settle_seconds; /* mid to end colour ramp, at least 0 */
    float dedup_metres;   /* same-style spatial coalescing radius, at least 0 */
    float dedup_seconds;  /* same-style temporal coalescing window, at least 0 */
} R_SmokeProfile;

/** The pictures of the smoke, R_SMOKE_MASK_SIZE squared intensity bytes each, zero along the border. */
typedef enum R_SmokeMask {
    R_SMOKE_MASK_BILLOW, /* a lumpy cloud, bright on its lumps */
    R_SMOKE_MASK_STROKE, /* a round one, whose middle row is the profile of a soft line */
    R_SMOKE_MASKS
} R_SmokeMask;

typedef struct R_SmokePuff {
    float position[3];
    float radius;
    float alpha; /* 0 to 1 */
    float turn;  /* radians around the view direction */
} R_SmokePuff;

/** What one plume shows. */
typedef struct R_SmokeCloud {
    float origin[3];
    float light[3], dark[3]; /* its colour where the picture is full and where it ends, 0 to 1 */
    size_t puff_count;       /* at least 1 */
    R_SmokePuff puffs[R_SMOKE_PUFFS];
} R_SmokeCloud;

/** Sets the particles level, one of R_PARTICLES_*. Values outside the range are refused and leave the level unchanged. */
bool R_Smoke_SetLevel(int level);
/** Returns the particles level in force (R_PARTICLES_ORIGINAL or R_PARTICLES_ENHANCED). */
int R_Smoke_GetLevel(void);
/** Drops every plume. */
void R_Smoke_Reset(void);
/** Checks whether every field of a smoke profile is finite and within its valid range. */
bool R_Smoke_ValidateProfile(const R_SmokeProfile *profile);
/** Returns the spawn smoke, wisp, dust or vapor profile for a cartridge effect type, or nullptr when it emits none. */
const R_SmokeProfile *R_Smoke_ProfileFor(unsigned type);
/** Returns the wall-impact dust or vapor profile for a cartridge shot type, or nullptr when it emits none. */
const R_SmokeProfile *R_Smoke_ImpactProfileFor(unsigned type);
/**
 * Starts a plume using a validated profile.
 * @return False when particles are Original, any input is invalid, a young plume of the same style already covers the spot,
 * or the pool is full: a live plume is never cut off to make room.
 */
bool R_Smoke_SpawnProfile(const float position[3], const R_SmokeProfile *profile);
/** Passes time. A step that is not above 0 does nothing. */
void R_Smoke_Advance(float seconds);
/** Writes the plumes that show, up to capacity, and returns their number. Returns 0 when particles are Original. */
size_t R_Smoke_Clouds(R_SmokeCloud *out, size_t capacity);
/** The alpha of a blast puff of an age and a life in seconds: it swells from 0, then falls smoothly back to 0 at its life. */
float R_Smoke_Alpha(float age, float life);
/** The alpha of a puff using an explicit swell duration and peak opacity. */
float R_Smoke_AlphaWith(float age, float life, float swell, float peak_alpha);
/** The share of its alpha a puff keeps at a depth before the eye: none up close, so no puff is cut off by the near plane or
 * covers the whole view, and all of it from a few steps away. */
float R_Smoke_NearShare(float depth);
/** How far a puff is drawn toward the eye, by its depth and that of its blast: a puff behind the blast would stand in the
 * wall or the floor that was hit, so it is shown just before that. */
float R_Smoke_Pull(float depth, float blast_depth);
/** The corners of a puff that faces a view with the unit vectors right and up, from the top left, clockwise. */
void R_Smoke_Corners(const R_SmokePuff *puff, const float right[3], const float up[3], float corners[4][3]);
/** A picture of the smoke, made once. */
const uint8_t *R_Smoke_Mask(R_SmokeMask kind);

#endif
