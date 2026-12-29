/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The registry of the modes: which match type is a mode, and how the values of its rules turn. */
#include <string.h>

#include "modes/modes.h"
#include "qcommon/com_matchspec.h"
#include "test_check.h"

/** Every table passes the checks of MoTech and has its own kind behind the four of the cartridge. */
static void check_registry(void) {
    const MoTechGameModes *modes = Modes_All();

    Test_Check(modes->count > 0 && Modes_All() == modes, "the modes register once");
    for (int kind = -1; kind < MODES_KIND_FIRST; kind++) {
        Test_Check(Modes_OfKind(kind) == nullptr && Modes_Values(kind) == nullptr, "the cartridge kinds are no modes");
    }
    for (uint32_t i = 0; i < modes->count; i++) {
        const int kind = MODES_KIND_FIRST + (int)i;
        const MoTechGameModeDef *def = Modes_OfKind(kind);
        Test_Check(def == modes->defs[i] && motech_game_mode_check(def) == MOTECH_OK, "a kind gives its mode");
        Test_Check(Modes_KindOf(def->id) == kind, "an id gives its kind");
        Test_Check(def->participants_max == MOTECH_GAME_UNCAPPED && def->teams_max == MOTECH_GAME_UNCAPPED,
                   "no mode caps the players or the teams");
        Test_Check(motech_game_mode_fits(def, MOTECH_GAME_MARKER_SPAWN_FFA, 4, 0),
                   "an original arena with starts alone fits every mode");
    }
    Test_Check(Modes_OfKind(MODES_KIND_FIRST + (int)modes->count) == nullptr, "no mode past the last");
    Test_Check(Modes_KindOf("blood-lust") == -1, "an unknown id has no kind");
    Test_Check(strcmp(Modes_OfKind(Modes_KindOf("last-stand"))->id, "last-stand") == 0, "Last Stand is there");
}

/** Every match type of the cartridge has a table that MoTech takes, its own goal, and a time limit behind it. */
static void check_cartridge(void) {
    static const ModesGoal goals[] = {MODES_GOAL_FLAGS, MODES_GOAL_TAGS, MODES_GOAL_FRAGS, MODES_GOAL_FRAGS};
    for (int kind = 0; kind < MODES_KIND_FIRST; kind++) {
        const MoTechGameModeDef *def = Modes_Cartridge(kind);
        Test_Check(def != nullptr && motech_game_mode_check(def) == MOTECH_OK, "MoTech takes the table");
        Test_Check(Modes_GoalOf(kind) == goals[kind], "the first rule is the goal");
        Test_Check(def->rule_count == 2 && def->rules[1].kind == MOTECH_GAME_RULE_SECONDS, "the second rule is the time");
        Test_Check(Modes_KindOf(def->id) == -1, "the menus of the modes do not list it");
        const bool teams = kind == MODES_KIND_CAPTURE_THE_FLAG || kind == MODES_KIND_TEAM_BLOOD_LUST;
        Test_Check(((def->traits & MOTECH_GAME_TRAIT_TEAMS) != 0) == teams, "two of them are team matches");
    }
    static const int others[] = {-1, MODES_KIND_FIRST, INT32_MAX, INT32_MIN};
    for (size_t i = 0; i < sizeof others / sizeof others[0]; i++) {
        Test_Check(Modes_Cartridge(others[i]) == nullptr && Modes_GoalOf(others[i]) == MODES_GOAL_OWN,
                   "no other number is of the cartridge");
    }
}

/** The console names each mode by its id and gives it the same number. */
static void check_console(void) {
    const MoTechGameModes *modes = Modes_All();
    for (uint32_t i = 0; i < modes->count; i++) {
        const char *id = modes->defs[i]->id;
        const int kind = Modes_KindOf(id);
        Test_Check(Com_MatchModeFind(id) == kind && strcmp(Com_MatchModeName(kind), id) == 0, "the console has the mode");
    }
    Test_Check(Com_MatchModeName(MODES_KIND_FIRST + (int)modes->count) == nullptr, "the console has no mode more");
}

/** A rule turns through its range in steps, around both ends. */
static void check_values(void) {
    const int kind = Modes_KindOf("last-stand");
    const MoTechGameModeDef *def = Modes_OfKind(kind);
    const int32_t *values = Modes_Values(kind);

    for (uint32_t rule = 0; rule < def->rule_count; rule++) {
        const MoTechGameRule *range = &def->rules[rule];
        const int32_t turns = (range->max - range->min) / range->step + 1;
        Test_Check(values[rule] == range->initial, "a rule starts at its initial value");
        for (int32_t i = 0; i < turns; i++) {
            Test_Check(Modes_StepValue(kind, rule, 1) == MOTECH_OK, "a rule steps up");
            Test_Check(values[rule] >= range->min && values[rule] <= range->max, "a value stays in its range");
        }
        Test_Check(values[rule] == range->initial, "a whole turn up comes back");
        while (values[rule] != range->min) {
            Test_Check(Modes_StepValue(kind, rule, -1) == MOTECH_OK, "a rule steps down");
        }
        Test_Check(Modes_StepValue(kind, rule, -1) == MOTECH_OK && values[rule] == range->max, "below the least is the most");
        Test_Check(Modes_StepValue(kind, rule, 1) == MOTECH_OK && values[rule] == range->min, "above the most is the least");
    }
    Test_Check(Modes_StepValue(kind, def->rule_count, 1) == MOTECH_ERR_NOT_FOUND, "no rule past the last");
    Test_Check(Modes_StepValue(0, 0, 1) == MOTECH_ERR_NOT_FOUND, "a cartridge kind has no rules here");
}

int main(void) {
    check_registry();
    check_cartridge();
    check_console();
    check_values();
    return 0;
}
