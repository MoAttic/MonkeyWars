/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A small match of computer players for the bot combat tests. The players and their brains come
 * from the game's own player allocation, over memory the test poisons first, and are reset by the
 * game's own brain reset. */
#ifndef BOT_COMBAT_FIXTURE_H
#define BOT_COMBAT_FIXTURE_H

#include "COMMON/GAME_SESSION.H"
#include "COMMON/INTEGERSTATE2C.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_ACTOR_SEARCH_VIEWS.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

enum { BOTS = 4, WEAPONS = 22, EASY = 0, MEDIUM = 1, HARD = 2, PRIMARY = 1, ALTERNATE = 2 };
/* Health is fixed point. */
enum { HEALTH_UNIT = 256 };
/* The ammunition slots of the three weapon classes a difficulty tier filters by. */
enum { BULLETS = 0, ENERGY = 1, EXPLOSIVES = 2, FIRST_GUN = 1219 };

/* One definition record read through the four views the AI units take of it. */
typedef union BotDefinition {
    WeaponSelectionDefinition selection;
    struct Model model;
    u8 bytes[sizeof(WeaponSelectionDefinition)];
} BotDefinition;

/* What the stubs answer and record. */
typedef struct BotWorld {
    int effects;            /* effects a player owns in flight */
    int lineOfSightBlocked; /* every sweep hits the world */
    int routeRelation;      /* 1: the two route nodes are linked */
    f32 clearance;          /* ground found along a measured wheel ray */
    f32 foreignEffect;      /* distance of the nearest effect of another player */
    CVector3 effectCentre;  /* where the player's own effects are */
    int steeredAlongRoute;
    int sweeps;
    f32 farPlane; /* of every region, 0 in a world without regions */
    f32 fogRange; /* where the fog hides everything, 0 without fog */
    s32 maxHealth;
    s32 weaponAmmo;
    s32 ammoCapacity;
    f32 gravity, speed; /* of the launched projectile the pack describes */
} BotWorld;

extern BotWorld g_bots;
extern SharedPlayer *g_bot[BOTS];
extern AiController *g_brain[BOTS];
extern BotDefinition g_definition[BOTS];

/* How a match starts: the number of players, the byte their memory holds before the game's
 * allocation, the random seed and the difficulty of every bot. */
typedef struct BotSetup {
    int count, fill;
    uint64_t seed;
    int difficulty;
} BotSetup;

/** Builds the computer players of a match and reseeds the random streams. */
void Bots_Start(BotSetup setup);
#define Bots_Init(...) Bots_Start((BotSetup){__VA_ARGS__})
/** Places a player on the ground plane. */
void Bots_Place(int bot, f32 x, f32 z);
/** Makes one bot the target of another, with the target position the aim reads. */
void Bots_Engage(int bot, int target);
/** Fills stack memory below the caller, so a value read before it is written differs between the
 * two fills. */
void Bots_ScrubStack(int fill);
/** FNV-1a over bytes. */
uint64_t Bots_Hash(uint64_t hash, const void *data, size_t size);
/** Hashes what a brain decided and what it asks of its player. Pointers are left out. */
uint64_t Bots_Digest(uint64_t hash, int bot);

#define BOTS_HASH(hash, value) ((hash) = Bots_Hash((hash), &(value), sizeof(value)))
#define BOTS_DIGEST_START UINT64_C(0xCBF29CE484222325)

#endif
