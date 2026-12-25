/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A fresh match of three players, set up by the game's own reset functions over poisoned fields. */
#ifndef FIXTURE_H
#define FIXTURE_H
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WEAPON_RECORD.H"
#include "det.h"

/* The time units of the game in one second of play (GAME_TIME_UNITS_PER_SECOND). */
#define FIX_UNITS_PER_SECOND 15.0f

enum { FIX_PLAYERS = 3, FIX_MAX_HEALTH = 100 * 256, FIX_CAPACITY = 200, FIX_STATE_ALIVE = 5 };

/* The weapons each player carries, one for each place of the wheel. Places 3 and 7 hold power
 * weapons. */
enum { FIX_WHEEL_PLACES = 8 };
extern const s32 g_fixLoadout[FIX_WHEEL_PLACES];

extern SharedPlayer g_fixPlayers[FIX_PLAYERS];
extern Shared_PlayerSettingsRecord g_fixRecords[FIX_PLAYERS];
extern struct ControllerProfile g_fixPads[FIX_PLAYERS];

/** Starts a match: the globals cleared, the reset-owned fields filled with fill and then reset by
 * the game. */
void Fixture_Begin(u8 fill, u32 hz);
/** Adds the state of one player that weapons, pickups and damage write. */
void Fixture_Digest(Det *det, const SharedPlayer *player);

#endif
