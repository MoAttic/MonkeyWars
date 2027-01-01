/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Two players, the settings they play under and a record of what the damage units asked the engine
 * to do. */
#ifndef PLAYER_DAMAGE_HARNESS_H
#define PLAYER_DAMAGE_HARNESS_H
#include <stdint.h>
#include <string.h>

#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "test_check.h"

/* Health is in 256ths of a point. */
enum {
    VICTIM = 0,
    OTHER = 1,
    PLAYERS = 2,
    POINT = 256,
    FULL_POINTS = 100,
    FULL_HEALTH = FULL_POINTS * POINT,
    PLAYER_ACTOR = 0x300000,
    LETHAL_HIT = 0x3E700,
    DEATH_CUE = 530,
    STANDING = 2,
    ACTOR_HEIGHT = 200
};

typedef struct Log {
    int states, last_state;
    int deaths;
    int places, last_place_model, last_place_reset;
    int messages;
    int rumbles;
    f32 last_rumble;
    int flashes, last_intensity, last_delay;
    int hit_sounds;
    int departure_sounds, sparks, teleport_messages;
    CVector3 departure_sound_at, spark_at;
    f32 spark_size;
} Log;

/** The message whose posts the log counts apart, or NULL. */
extern const char *g_teleport_message;

extern Log g_log;
extern SharedPlayer g_players[PLAYERS];

/** Fill the players with a byte, then set every field the damage units read. */
void Harness_Reset(uint8_t fill);

/** A hit that reaches Player_ApplyPlayerDamage directly. */
void Harness_Hit(int player, s32 amount, s32 flags, s32 kind);

/** A hit through the damage packet path, which credits, scales and scores it. A null source is the
 * world. */
void Harness_Packet(int victim, void *source, s32 amount, s32 flags);

extern void Player_ApplyPlayerDamage(void *player, void *attacker, s32 amount, s32 damageFlags,
                                     s32 kind);

void Test_Protection(void);
void Test_Lethal(void);
void Test_Hazards(void);
void Test_Determinism(void);
void Test_Teleport(void);
#endif
