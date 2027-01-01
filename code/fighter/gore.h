/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Gore: what each level of the gib setting does, how a killing weapon throws the six parts of a fighter and where a
 * part leaves a splat. Every draw comes from the generator of the caller, so the same fight throws the same way. It
 * works in metres. A status is MOTECH_OK or a negative MoTechStatus.
 */
#ifndef GORE_H
#define GORE_H

#include <stdint.h>

#include "fighter/gib_split.h"
#include "motech/character_blend.h"
#include "motech/debris.h"
#include "motech/rng.h"

/* The levels of g_gibs, in the order of its row in the options. */
typedef enum GoreLevel { GORE_OFF, GORE_ORIGINAL, GORE_HIGH, GORE_EXTREME, GORE_LEVELS } GoreLevel;

typedef struct GoreTier {
    bool stock;          /* the burst of the cartridge stays */
    bool split;          /* a fighter comes apart */
    float overkill;      /* the damage past death that splits, as a share of full health */
    float spray_seconds; /* how long a severed joint sprays */
    uint32_t spray_every; /* authored frames from one puff of a trail to the next */
    float throw_scale;    /* how hard the parts fly */
    float mark_scale;     /* the size of the mark where a part strikes or lands. 0 leaves none */
    float drip_scale;     /* the size of a mark under a flying part */
    uint32_t drip_every;  /* puffs from one such mark to the next. 0 leaves none */
    float smash_speed;    /* metres in a second into the level that take a body apart. 0 takes none apart */
} GoreTier;

int Gore_Tier(int level, GoreTier *out);

/* How a killing weapon throws the parts. */
typedef enum GoreReaction {
    GORE_ALONG = 1,  /* a bullet or a bolt: the way it flew */
    GORE_SCATTER,    /* the shotgun: the way it flew, wide apart */
    GORE_SLASH,      /* a blade or a hammer: up and turning */
    GORE_BLAST,      /* an explosion: away from its middle */
    GORE_HEAD_FIRST, /* the Cerebral Bore: the head bursts away and the rest drops */
    GORE_SHATTER     /* the Freeze Gun: it breaks apart where it stands */
} GoreReaction;

/* effect is the number of the projectile, 0 without one. weapon is the index of the weapon, -1 when it is not known. */
GoreReaction Gore_ReactionOf(uint32_t effect, int32_t weapon, bool swing, bool blast);
/* An explosion and the Bore split a fighter at every level that splits. Any other kill splits once its damage past death
 * reaches the share of the tier. */
bool Gore_Splits(const GoreTier *tier, GoreReaction reaction, float overkill_share);

typedef struct GoreBlow {
    GoreReaction reaction;
    MoTechVec3 direction; /* of the hit. Zero when it had none */
    MoTechVec3 origin;    /* the middle of an explosion */
    float speed;          /* what it gives a part, in metres in a second */
} GoreBlow;

typedef struct GoreThrows {
    MoTechDebrisThrow list[GIB_PARTS];
    uint8_t part[GIB_PARTS];
    size_t count;
} GoreThrows;

/* The throws of the parts that have a triangle. body is a FREE box whose mass is that of the whole fighter and whose size is
 * the least half side of a part. A refused call writes nothing and draws nothing. */
int Gore_Plan(const GoreBlow *blow, const GibBox boxes[GIB_PARTS], const MoTechBodyDesc *body, MoTechRng *rng,
              GoreThrows *out);

typedef struct GoreBounce {
    MoTechVec3 before, after; /* the velocity on both sides of one step */
    MoTechVec3 position;
    float fall;       /* what gravity added to the velocity downward in the step */
    float min_speed;  /* the least change that marks */
    float reach;      /* how far the surface is looked for */
    uint32_t mask;    /* the collision group of the level */
} GoreBounce;

/* 1 and the point and normal of the surface when a part struck one in the step, 0 otherwise. */
int Gore_Splat(const MoTechCharacterWorld *world, const GoreBounce *bounce, MoTechRayHit *out);

/* As Gore_Splat, for a strike that stopped something on its way into the surface. speed receives how fast it went into it, so
 * a push off a surface and a slide along one are no strike. */
int Gore_Impact(const MoTechCharacterWorld *world, const GoreBounce *bounce, MoTechRayHit *out, float *speed);
/* Tells whether a strike at this speed takes a body apart. */
bool Gore_Smashes(const GoreTier *tier, float speed);

typedef struct GoreDrop {
    MoTechVec3 position;
    float reach;   /* how far down the surface is looked for */
    uint32_t mask; /* the collision group of the level */
} GoreDrop;

/* 1 and the point and normal of the surface under a place, 0 without one in reach. */
int Gore_Drip(const MoTechCharacterWorld *world, const GoreDrop *drop, MoTechRayHit *out);

/* Tells whether a puff of the trail, counted from 0, also leaves a mark under its part. */
bool Gore_Drips(const GoreTier *tier, uint32_t puff);

#endif
