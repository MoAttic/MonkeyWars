/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One match of four seats on the real globals, and the record of the engine calls the units make.
 */
#ifndef TEST_WORLD_H
#define TEST_WORLD_H
#include <stdbool.h>
#include <stdint.h>

#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PLAYER_WHEELS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "match_roles.h"
#include "test_check.h"

enum { SEATS = 4, BODY_HEALTH = 100, FULL_HEALTH = BODY_HEALTH * 256, NO_TEAM = 0xFF };

typedef enum MatchMode { MODE_FLAG, MODE_TAG, MODE_TEAM, MODE_SOLO } MatchMode;

typedef enum EventKind {
    EVENT_SOUND,
    EVENT_MESSAGE,
    EVENT_ACTOR_STATE,
    EVENT_PLAYER_STATE,
    EVENT_BRAIN_STATE,
    EVENT_SPAWN,
    EVENT_PLACE,
    EVENT_MUSIC,
    EVENT_STEER,
    EVENT_ICON,
    EVENT_KINDS
} EventKind;

typedef struct World {
    SharedPlayer players[SEATS];
    AiController brains[SEATS];
    struct ControllerProfile pads[SEATS];
    GameplayCamera views[SEATS];
    LevelActor objective;
} World;

extern World g_w;

/* What the stubs answer. */
extern int g_cinema_active;
extern int g_behaviour_filter;
extern float g_random_between;

/** The flags of an object that is active and drawn. */
enum : uint32_t { OBJECT_SHOWN = 0x2100U };
/** Starts an object of a level as the arena does, and gives its flags. */
uint32_t World_StartObject(uint16_t kind);
/** Lets the links of an arena switch an object on and off. Gives how many requests got through. */
int World_LinkObject(uint16_t kind);
/** Tells whether an object takes the touch of the first player. */
bool World_ObjectTakesTouch(uint16_t kind);
/** Boots the four seats over storage filled with a byte, then starts a match of the mode through
 * the real match start. */
void World_Boot(uint8_t fill, MatchMode mode, uint32_t seed);
/** Starts another match on the same seats through the real match start. */
void World_StartMatch(MatchMode mode);
/** Runs the three world updates of one frame in the order of Player_UpdateWorldPlayers. */
void World_Tick(float frame_time);
void World_Release(void);
void World_Select(void);
CGameStatus *World_Rules(void);
Shared_PlayerSettingsRecord *World_Record(int seat);
CPlayerPool *World_Pool(void);
/** Puts the seats on teams. */
void World_Teams(u8 a, u8 b, u8 c, u8 d);
/** Takes a seat out of the list of active players. */
void World_Remove(int seat);
/** The seat that is flagged as it, or -1. More than one flagged seat fails the test. */
int World_OnlyIt(void);

void World_ClaimFlag(int seat, int expected);
void World_Retaliate(int seat, int expected);
/** Touches a flag base of an actor kind from a distance along x. */
void World_TouchBase(u16 kind, int carrier, float distance);
/** Kills a seat through the real death unit. */
void World_Kill(int seat);
/** Asks the flag spawner for a flag. */
void World_SpawnFlag(void);
/** Lets a spawner of the arena offer the item it names. */
void World_OfferItem(s32 item);

int World_Events(EventKind kind);
/** The value of the last event of a kind, or 0. */
uint32_t World_Last(EventKind kind);
void World_ForgetEvents(void);
uint64_t World_EventDigest(uint64_t hash);
uint32_t World_TextKey(const char *text);
uint64_t World_Hash(uint64_t hash, const void *bytes, size_t size);

void Test_Capture(void);
void Test_Tag(void);
void Test_TagArena(void);
void Test_TagWheelRate(void);
void Test_TagFlipRate(void);
void Test_TeamBot(void);
void Test_Determinism(void);

#endif
