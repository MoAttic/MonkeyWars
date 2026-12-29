/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The game modes, which all play through the match of MoTech: the four match types of the cartridge and the modes of
 * the menus.
 *
 * A mode is one file with one constant table. The game numbers its match types in g_currentResultMode.kind: 0 to 3 are those
 * of the cartridge, and the modes follow from MODES_KIND_FIRST in the order of the registry.
 */
#ifndef MODES_MODES_H
#define MODES_MODES_H

#include <stdint.h>

#include "motech/gamemode.h"

/** The kinds of the match types of the cartridge, and the kind of the first mode of the menus. */
enum {
    MODES_KIND_CAPTURE_THE_FLAG = 0,
    MODES_KIND_FRAG_TAG = 1,
    MODES_KIND_BLOOD_LUST = 2,
    MODES_KIND_TEAM_BLOOD_LUST = 3,
    MODES_KIND_FIRST = 4
};

/** The objects of Capture the Flag. A carrier that dies touches the ground, before the game knows who killed it. */
enum { CAPTURE_FLAG = 0, CAPTURE_BASE = 1, CAPTURE_GROUND = 2 };

/** What a match type is played for. A mode of the menus shows points of its own. */
typedef enum ModesGoal { MODES_GOAL_OWN, MODES_GOAL_FRAGS, MODES_GOAL_TAGS, MODES_GOAL_FLAGS } ModesGoal;

/** Blood Lust of the cartridge: everybody hunts frags alone. The tables of the cartridge are not in the registry. */
extern const MoTechGameModeDef g_mode_blood_lust;

/** Team Blood Lust of the cartridge: a team hunts frags. */
extern const MoTechGameModeDef g_mode_team_blood_lust;

/** Frag Tag of the cartridge: the marked seat is the monkey. */
extern const MoTechGameModeDef g_mode_frag_tag;

/** Capture the Flag of the cartridge: one seat at a time carries the flag. */
extern const MoTechGameModeDef g_mode_capture_the_flag;

/** Golden Arrow: the side that holds the arrow for the chosen time first wins, and its holder cannot shoot. */
extern const MoTechGameModeDef g_mode_golden_arrow;

/** Last Stand: a fighter that falls stays out until the next round, and the last side left wins the round. */
extern const MoTechGameModeDef g_mode_last_stand;

/** Color Tag: a fallen fighter returns on the team of its rival, and the last team left wins the round. */
extern const MoTechGameModeDef g_mode_color_tag;

/** Arsenal of War: a fall takes a point and gives a better weapon, and the last side with points wins. */
extern const MoTechGameModeDef g_mode_arsenal_of_war;

/** Gives the modes in the order of the menus. */
const MoTechGameModes *Modes_All(void);

/** Gives the mode of a match type, or nullptr for a type of the cartridge and for a number without a mode. */
const MoTechGameModeDef *Modes_OfKind(int kind);

/** Gives the table of a match type of the cartridge, or nullptr for any other number. */
const MoTechGameModeDef *Modes_Cartridge(int kind);

/** Gives what a match type is played for, and MODES_GOAL_OWN for any number that is none of the cartridge. */
ModesGoal Modes_GoalOf(int kind);

/** Tells whether a mode needs nothing of an arena but places to start from, which every arena has. */
static inline bool Modes_PlaysAnywhere(const MoTechGameModeDef *mode) {
    return (mode->markers & ~(uint32_t)MOTECH_GAME_MARKER_SPAWN_FFA) == 0;
}

/** Gives the kind of a mode by its id, or -1 when no mode has it. */
int Modes_KindOf(const char *id);

/**
 * Gives the chosen values of the rules of a mode, one for each rule of its table and in that order. They start at the initial
 * values and last until the game ends.
 * @return The values, or nullptr for a kind without a mode.
 */
const int32_t *Modes_Values(int kind);

/**
 * Steps the value of a rule by its step and turns around both ends of its range.
 * @param kind The match type.
 * @param rule The place of the rule in the table of the mode.
 * @param delta Below zero steps down, any other step up.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a kind without a mode or a place without a rule.
 */
int Modes_StepValue(int kind, uint32_t rule, int delta);

#endif
