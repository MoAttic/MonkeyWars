/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A boss that a pack brings: data/<pack>/bosses/<id>.json (monkeywars.boss/1). It names the body, the arena, the
 * camera of the intro, the weak points, the attacks and the phases. The file is found by the name "<pack>:<id>" alone, so no
 * list of bosses exists anywhere. docs/PackBosses.md describes every member.
 *
 * A file states places of the arena in metres of the arena and places on the body in metres of the body. A spec holds both in
 * game units, angles in radians and times in seconds.
 */
#ifndef BOSS_SPEC_H
#define BOSS_SPEC_H

#include <stddef.h>
#include <stdint.h>

#include "assets/pack_additive.h"
#include "level/level_tour.h"
#include "motech/pack.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    BOSS_WEAK_MOST = 16,
    BOSS_ATTACKS_MOST = 16,
    BOSS_PHASES_MOST = 8,
    BOSS_MARKS_MOST = 16,
    BOSS_TITLE_BYTES = 25,
    BOSS_CUE_BYTES = 33,
    BOSS_UNITS_PER_METRE = 100 /* of a body, as for every pack character */
};

/** A place on the floor plan of the arena. */
typedef struct BossPlace {
    float position[3];
    float yaw; /* radians, 0 looks along -z and a quarter turn along -x */
} BossPlace;

/** A ball on the body that takes more damage than the rest of it. */
typedef struct BossWeakPoint {
    char id[PACK_ID_BYTES];
    float at[3];  /* from the feet: to the right of the boss, up and to its front */
    float radius;
    float scale;  /* a hit counts this many times */
    float health; /* points until it breaks, 0 for one that never does */
    float stun;   /* seconds the boss stands still once it breaks */
    bool mends;   /* it is whole again after that stun */
} BossWeakPoint;

typedef enum BossAttackKind { BOSS_SHOT, BOSS_BURST } BossAttackKind;

/** One attack. A shot fires a Rage Wars weapon, which sets its damage. A burst hurts all enemies around a place. */
typedef struct BossAttack {
    char id[PACK_ID_BYTES];
    char cue[BOSS_CUE_BYTES]; /* the character cue of its warning, empty for none */
    BossAttackKind kind;
    float warn, rest; /* seconds before its first strike and after its last */
    int count;        /* strikes */
    float gap;        /* seconds between two of them, 0 for all at once */
    int weapon;       /* shot: the weapon id */
    float from[3];    /* shot: the muzzle on the body */
    float spread;     /* shot: the angle from the first strike to the last */
    bool on_target;   /* burst: around the nearest enemy as the warning began, else around the boss */
    float radius;     /* burst */
    float damage;     /* burst: points at its middle */
} BossAttack;

typedef enum BossMoveKind { BOSS_HUNT, BOSS_HOLD, BOSS_PATH, BOSS_TELEPORT, BOSS_LEAP } BossMoveKind;

/** How the boss moves in a phase. In a hunt the bot of Rage Wars plays the body. */
typedef struct BossMove {
    BossMoveKind kind;
    float turn;   /* radians in a second, all but a hunt */
    float speed;  /* units in a second: path and leap */
    float every;  /* seconds between two moves: teleport and leap */
    float height; /* leap: the top of the arc over its ends */
    float radius, damage; /* leap: the burst where it lands */
    int marks;    /* path and teleport */
    float mark[BOSS_MARKS_MOST][3];
} BossMove;

typedef struct BossPhase {
    char id[PACK_ID_BYTES];
    float until_health;    /* the share of the health that ends it, 0 when health does not */
    uint32_t until_broken; /* one bit for each weak point that has to be broken to end it, 0 for none */
    float body;            /* the share of a hit on the body that counts */
    uint32_t weak;         /* one bit for each weak point that is open */
    uint32_t attacks;      /* one bit for each attack */
    BossMove move;
} BossPhase;

/** What a boss is to a map: the boss of a story, or a mini-boss that shares its arena with the other rooms. */
typedef enum BossRank { BOSS_STORY, BOSS_MINI } BossRank;

/** One boss, whole and checked. */
typedef struct BossSpec {
    char pack[PACK_ID_BYTES], id[PACK_ID_BYTES];
    char name[PACK_NAME_BYTES];  /* "<pack>:<id>" */
    BossRank rank;
    char title[BOSS_TITLE_BYTES];
    char body[PACK_NAME_BYTES];  /* "<pack>:<character>" */
    char arena[PACK_NAME_BYTES]; /* "<pack>:<arena>" */
    float health;                /* points */
    float radius, height;        /* the hull that shots meet */
    BossPlace start;
    /* The intro. The file holds a place for the hero and no model: the fighter of player 1 stands there.
     * A mini-boss may have none: tour is null then, and hero and entrance hold nothing. */
    LevelTour *tour;
    BossPlace hero, entrance; /* where the hero and the boss stand in it */
    int weak_count, attack_count, phase_count;
    BossWeakPoint weak[BOSS_WEAK_MOST];
    BossAttack attack[BOSS_ATTACKS_MOST];
    BossPhase phase[BOSS_PHASES_MOST];
} BossSpec;

/**
 * Reads one boss.
 * @param vfs The mounted VFS.
 * @param name "<pack>:<id>".
 * @param out Receives the boss, which BossSpec_Free frees.
 * @param why Receives the file, the member and the reason of a refusal.
 * @param capacity Size of why.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a name without a file, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
int BossSpec_Load(MoTechVfs *vfs, const char *name, BossSpec **out, char *why, size_t capacity);

/**
 * Reads the text of one boss. For the loader and its test.
 * @param name "<pack>:<id>", which the id of the document must match.
 * @param text The document.
 * @param length Its bytes.
 * @param out Receives the boss.
 * @param why Receives the member and the reason of a refusal.
 * @param capacity Size of why.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a name of another form, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
int BossSpec_Read(const char *name, const char *text, size_t length, BossSpec **out, char *why, size_t capacity);

/**
 * Releases a boss.
 * @param spec The boss. Null does nothing.
 */
void BossSpec_Free(BossSpec *spec);

#ifdef __cplusplus
}
#endif

#endif
