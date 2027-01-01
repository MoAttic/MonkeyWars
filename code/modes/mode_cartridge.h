/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What the four match types of the cartridge share: how a fall counts and when a limit ends the match. The cartridge
 * looks at its limits once a frame and not at the fall itself, so two falls of one frame both count. A table of the cartridge
 * therefore judges in a tick alone. Its first rule is its goal, and its other rule is the time.
 */
#ifndef MODES_MODE_CARTRIDGE_H
#define MODES_MODE_CARTRIDGE_H

#include "motech/gamemode.h"
#include "qcommon/com_seat.h"

/** The longest time that fits in the ticks of a match. */
#define CARTRIDGE_SECONDS_MAX (INT32_MAX / 60)

/** Who may end a match by reaching the goal. */
typedef enum CartridgeSides : uint32_t {
    CARTRIDGE_ANYONE = 0,  /* no trial: the highest side at the goal wins */
    CARTRIDGE_FIRST_SIDE,  /* a trial that opponents can win: the first side at the goal wins, in the order of the seats */
    CARTRIDGE_PEOPLE_ALONE /* a trial that goes on when opponents reach the goal */
} CartridgeSides;

/**
 * Sets who may end the match. The game calls it before each judgement, as people join and leave.
 * @param match The match.
 * @param sides Who may.
 * @param people One bit for each seat of the people. In a team match the first seat names their team.
 */
void Cartridge_SetSides(MoTechGameMatch *match, CartridgeSides sides, Com_SeatMask people);

/**
 * Sets the seats that count as one side in a match without teams. The game calls it before each fall and each judgement.
 * @param match The match.
 * @param seats One bit for each seat, 0 when everyone plays alone.
 */
void Cartridge_SetTogether(MoTechGameMatch *match, Com_SeatMask seats);

/** Tells whether two seats are one, or count as one side in a match without teams. */
bool Cartridge_AreTogether(const MoTechGameMatch *match, uint32_t one, uint32_t other);

/** Tells whether a side that may end the match is at the goal. */
bool Cartridge_Reached(const MoTechGameMatch *match);

/** Tells whether the people won a match that is over. */
bool Cartridge_PeopleWon(const MoTechGameMatch *match);

/** match_start of every table: the game deals the seats and the teams. */
int Cartridge_Start(MoTechGameStep *step);

/** tick of every table: the match may be judged now. */
int Cartridge_Tick(MoTechGameStep *step);

/** decide of every table: ends the match at the goal or without time, in a tick alone. */
int Cartridge_Decide(MoTechGameStep *step);

/** Counts a fall in a match without teams: one frag for the killer, and one less for a suicide or for one of its own side. */
int Cartridge_FallAlone(MoTechGameStep *step, uint32_t victim, uint32_t credited);

/** Counts a fall in a team match for the killer and its team. A teammate and a suicide cost a frag. */
int Cartridge_FallOfTeams(MoTechGameStep *step, uint32_t victim, uint32_t credited);

#endif
