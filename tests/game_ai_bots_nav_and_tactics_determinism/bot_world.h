/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A small arena for the real bot units: eight seats, a grid of navigation nodes, a wall and a
 * digest. */
#ifndef BOT_WORLD_H
#define BOT_WORLD_H

#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "qcommon/com_rng.h"
#include "test_check.h"
#include "match_roles.h"

#include <stdint.h>

enum {
    BOT_SEATS = 8,
    BOT_SIDE = 4,
    BOT_NODES = BOT_SIDE * BOT_SIDE,
    BOT_LINKS = 2 * BOT_SIDE * (BOT_SIDE - 1),
    BOT_SPACING = 200,
    BOT_HEALTH = 100,
    BOT_ALIVE = BOT_HEALTH * 256,
    BOT_NO_WALL = -1,
    LINK_TWO_WAY = 1,
    LINK_ONE_WAY = 2,
    LINK_TELEPORT = 9,
    LINK_CLOSED = 10,
    NODE_AVOID = 0x400,
    NODE_ROAM = 0x800,
    FLAG_CLOAKED = 0x20,
};

/* The two byte patterns that stand for two differently dirty heaps and stacks. */
#define BOT_FILL_A 0xA5
#define BOT_FILL_B 0x5A

extern CNavData g_navigationGraph;
extern s32 g_lightingBufferIndex;
extern s32 Graphu64_NextRandom(void);

extern SharedPlayer bot_players[BOT_SEATS];
extern AiController bot_brains[BOT_SEATS];
extern Shared_PlayerSettingsRecord *const bot_records; /* the settings records of the match */
extern NavigationSearchNode bot_nodes[BOT_NODES];

extern struct BotPointTable {
    s32 stride, count;
    NavigationPoint records[BOT_NODES];
} bot_points;
extern struct BotLinkTable {
    s32 stride, count;
    NavigationPortal records[BOT_LINKS];
} bot_links;

/** The wall the line of sight stub sees: a plane x = bot_wall_x, or BOT_NO_WALL. */
extern f32 bot_wall_x;
/** How often the respawn placement ran, and for whom. */
extern int bot_places;
extern SharedPlayer *bot_placed;

/** Fills every byte the game would not have cleared with fill, then builds the arena with seats
 * players. */
void Bot_WorldInit(int fill, int seats, uint64_t seed);
/** Links the grid again with every link of one kind, and resets the search state. */
void Bot_GridLinks(int kind);
/** Fills a stretch of the stack below the caller, so a read of an uninitialized local differs
 * between fills. */
void Bot_PoisonStack(int fill);
/** The character definition bytes of a seat. */
u8 *Bot_Definition(int seat);
void Bot_SetPosition(int seat, f32 x, f32 z);
CVector3 Bot_NodePosition(int node);
int Bot_SeatOf(const void *player);

typedef uint64_t BotDigest;
BotDigest Bot_DigestStart(void);
void Bot_DigestWord(BotDigest *digest, uint32_t word);
void Bot_DigestFloat(BotDigest *digest, f32 value);
/** Folds every decision a brain holds into the digest, pointers as seat numbers. */
void Bot_DigestBrain(BotDigest *digest, int seat);

/**
 * Runs a scenario over both fills, four resolutions and the odd tick rates. The digests agree
 * between the fills and between the resolutions, and differ between two seeds and two tick rates.
 */
void Bot_Matrix(const char *name, BotDigest (*scenario)(int fill, int hz, uint64_t seed));

#endif
