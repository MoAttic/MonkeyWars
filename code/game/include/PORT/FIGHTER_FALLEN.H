/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_FIGHTER_FALLEN_H
#define PORT_FIGHTER_FALLEN_H
/**
 * @module The bodies of the dead. A fighter that dies leaves a body of its own behind: a ragdoll that starts in the death
 * animation, flies as the killing hit threw it and lies where it lands, while its player plays on. It holds for the base
 * characters and for pack characters. Bodies touch the level and each other, stop projectiles and take their push. A hit on a
 * body and a hard strike against the level draw blood, and at the g_gibs levels that split they can take it apart.
 *
 * Two settings rule it. g_ragdoll 0 leaves the death to the animation alone. g_corpsefade is the seconds a body lies, 0
 * takes it away when its player comes back, as the cartridge does, and -1 leaves it.
 */
#include <stdbool.h>
#include <stdint.h>

#include "COMMON/VECTOR3.H"
#include "fighter/fighter_doll.h"
#include "fighter/fighter_pose.h"

struct GameplayCamera;
struct LevelActor;
struct Shared_Particle;
struct SharedPlayer;

/* The table of the physics plugin. NULL ends every body and the world they lie in. */
void Fighter_FallenBind(const MoTechPhysicsApi *physics);
/* Takes every body and the ground under them away. Each level load calls it. */
void Fighter_LevelLeft(void);
/* Once for each frame the match runs, after its players and its projectiles moved. */
void Fighter_FallenStep(void);
/* How the death stage (PORT/DEATH_STAGE.H) plays the next deaths, in place of the settings. A body goes as its player
 * comes back. */
typedef struct FighterRehearsal {
    bool on;
    bool clip_alone; /* the death animation to its end, without a ragdoll */
} FighterRehearsal;
void Fighter_FallenRehearse(const FighterRehearsal *rehearsal);
/* True while a dead player is drawn and hit as a body of its own, so its actor is neither. */
bool Fighter_HasFallen(const struct SharedPlayer *player);
/* Tells that a player was placed. Its body stays behind, or goes with g_corpsefade 0. */
void Fighter_FallenLeave(struct SharedPlayer *player);

typedef struct FighterHit {
    const struct LevelActor *damager; /* the projectile, the blast or the weapon that strikes */
    CVector3 place;                   /* world units */
    float health;                     /* points of health it costs */
    float radius;                     /* world units it reaches */
    bool blast;                       /* it hurts less farther out */
} FighterHit;
/* A hit on a player who still stands. The one that kills throws the body. */
void Fighter_NoteHit(struct SharedPlayer *victim, const FighterHit *hit);
/* A hit that reaches every body around it. */
void Fighter_PushFallen(const FighterHit *hit);
/* A projectile flew between two places. True when a body stopped it, with the place. The body took its push. */
bool Fighter_FallenStops(const struct Shared_Particle *shot, CVector3 from, CVector3 to, CVector3 *place);
/* The wound of the body that stopped this projectile last: it bleeds at the place. health is the points the hit costs the
 * body, 0 when a blast of the same hit counts them. */
void Fighter_WoundFallen(const struct Shared_Particle *shot, CVector3 place, float health);
void Fighter_DrawFallen(struct GameplayCamera *view);
/* True for a fighter whose wounds run with dark oil: a machine by its gib skin, and everyone with CENSORED MODELS. */
bool Fighter_BleedsOil(struct SharedPlayer *player);

/* ---- between this module and the looks of pack characters (FIGHTER_BODY.c) ---- */

/* The world of the ragdolls, made on first use. */
FighterDolls *Fighter_FallenWorld(void);
/* Ends the bodies that wear a look, before the look leaves the memory. */
void Fighter_FallenDropLook(int number);
typedef struct FighterDeath {
    const Pack_Fighter *source;
    const FighterRig *rig;
    int number;
    const MoTechPose *previous, *current; /* world places in metres, which live until the next call */
} FighterDeath;
/* How a pack character stands as it dies. before is where its feet were a frame ago. False when its look does not load. */
bool Fighter_DeathOf(struct SharedPlayer *player, CVector3 before, FighterDeath *out);
/* False for a pack character without a gib sheet, which no weapon takes apart. */
bool Fighter_ComesApart(const struct SharedPlayer *player);
/* True for a player who wears the look of a pack character, with the gib sheet of that look or NULL without one. */
bool Fighter_LookSheet(const struct SharedPlayer *player, const struct GibSheet **sheet);
/* The packed bone records of a look from world places in metres. */
void Fighter_LookRecords(const FighterDeath *look, const MoTechPose *joints, uint32_t (*records)[16]);

#endif
