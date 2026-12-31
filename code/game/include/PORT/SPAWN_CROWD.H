/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_SPAWN_CROWD_H
#define PORT_SPAWN_CROWD_H
/**
 * @module Where a fighter of a crowded match stands, at the start and on every return: the match in play as the
 * question of PORT/SPAWN_CHOICE.H. A match that is no crowd keeps the place the cartridge picks. Each choice draws from the
 * authority stream, so a match of the same seed stands every fighter on the same place.
 */
#include "COMMON/LEVEL_PLACEMENT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "PORT/SPAWN_CHOICE.H"

#include "qcommon/com_seat.h"

/** More points than any graph has. */
enum { SPAWN_WALK_MOST = 512 };
/** A start place hangs this far above its floor, and a point of the graph lies right on it. A fighter set down on the floor
 * itself falls through it. */
static constexpr f32 SPAWN_LIFT = 51.2f;

/**
 * Lists the places over the points of the navigation graph that one walks to on dry floor, each SPAWN_LIFT above its floor, so a
 * floor lookup at the place finds the floor under it.
 *
 * @param out Room for SPAWN_WALK_MOST places.
 * @return How many.
 */
int G_SpawnWalkPoints(CVector3 *out);

/** The fighters that have their places while a match is set up. */
typedef struct SpawnSeated {
    const SharedPlayer *players[COM_SEAT_MAX];
    CVector3 places[COM_SEAT_MAX]; /* beside each entry of players */
    int count;
} SpawnSeated;

/**
 * Tells whether the match in play is a crowd. The fighters in play count, not the empty seats of the session.
 *
 * @param startCount How many start places its fighters share.
 * @return True for a crowded multiplayer match.
 */
bool G_SpawnCrowded(int startCount);

/**
 * Gives a fighter its place on a return into a crowded match.
 *
 * @param player The fighter.
 * @param starts The start places.
 * @param startCount How many, 1 to SPAWN_STARTS_MOST.
 * @return The place.
 */
SpawnPlace G_SpawnReturn(const SharedPlayer *player, const Shared_Placed *starts, int startCount);

/**
 * Gives a fighter its place while a crowded match is set up. The arena is not whole yet, so no sight line is asked for.
 *
 * @param player The fighter.
 * @param starts The start places.
 * @param startCount How many, 1 to SPAWN_STARTS_MOST.
 * @param seated The fighters that have their places, fewer than COM_SEAT_MAX. The fighter joins them.
 * @return The place.
 */
SpawnPlace G_SpawnStart(const SharedPlayer *player, const Shared_Placed *starts, int startCount, SpawnSeated *seated);
#endif
