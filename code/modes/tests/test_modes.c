/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The registry of the modes: which match type is a mode, and how the values of its rules turn. */
#include "mode_sample.h"
#include "modes/modes.h"
#include "qcommon/com_matchspec.h"
#include "test_check.h"

/** The game registers no mode of its own, so no number past the cartridge plays one. */
static void check_none(void) {
    Test_Check(Modes_All()->count == 0, "the game has the match types of the cartridge alone");
    for (int kind = -1; kind <= MODES_KIND_FIRST + (int)MOTECH_GAME_MODES_MAX; kind++) {
        Test_Check(Modes_OfKind(kind) == nullptr && Modes_Values(kind) == nullptr, "no number is a registered mode");
    }
}

/** A registered mode has its own kind behind the four of the cartridge. A table that MoTech refuses changes nothing. */
static void check_registry(void) {
    const MoTechGameModes *modes = Modes_All();
    const MoTechGameModeDef broken = {0};

    Test_Check(Modes_Register(&broken) != MOTECH_OK && modes->count == 0, "a table without a header is refused");
    Test_Check(Modes_Register(&k_mode_sample) == MOTECH_OK && modes->count == 1, "a mode registers");
    Test_Check(Modes_Register(&k_mode_sample) == MOTECH_ERR_EXISTS && modes->count == 1, "and does so once");
    Test_Check(Modes_KindOf(k_mode_sample.id) == MODES_KIND_FIRST, "an id gives its kind");
    Test_Check(Modes_OfKind(MODES_KIND_FIRST) == &k_mode_sample, "a kind gives its mode");
    for (int kind = -1; kind < MODES_KIND_FIRST; kind++) {
        Test_Check(Modes_OfKind(kind) == nullptr && Modes_Values(kind) == nullptr, "the cartridge kinds are no registered modes");
    }
    Test_Check(Modes_OfKind(MODES_KIND_FIRST + 1) == nullptr, "no mode past the last");
    Test_Check(Modes_KindOf("blood-lust") == -1, "an unknown id has no kind");
    Test_Check(Modes_PlaysAnywhere(&k_mode_sample), "a mode that needs start places alone plays on every arena");
}

/** Every match type of the cartridge has a table that MoTech takes, its own goal, and a time limit behind it. */
static void check_cartridge(void) {
    static const ModesGoal goals[] = {MODES_GOAL_FLAGS, MODES_GOAL_TAGS, MODES_GOAL_FRAGS, MODES_GOAL_FRAGS};
    for (int kind = 0; kind < MODES_KIND_FIRST; kind++) {
        const MoTechGameModeDef *def = Modes_Cartridge(kind);
        Test_Check(def != nullptr && motech_game_mode_check(def) == MOTECH_OK, "MoTech takes the table");
        Test_Check(Modes_GoalOf(kind) == goals[kind], "the first rule is the goal");
        Test_Check(def->rule_count == 2 && def->rules[1].kind == MOTECH_GAME_RULE_SECONDS, "the second rule is the time");
        Test_Check(Modes_KindOf(def->id) == -1, "the registry does not hold it");
        const bool teams = kind == MODES_KIND_CAPTURE_THE_FLAG || kind == MODES_KIND_TEAM_BLOOD_LUST;
        Test_Check(((def->traits & MOTECH_GAME_TRAIT_TEAMS) != 0) == teams, "two of them are team matches");
    }
    static const int others[] = {-1, MODES_KIND_FIRST, INT32_MAX, INT32_MIN};
    for (size_t i = 0; i < sizeof others / sizeof others[0]; i++) {
        Test_Check(Modes_Cartridge(others[i]) == nullptr && Modes_GoalOf(others[i]) == MODES_GOAL_OWN,
                   "no other number is of the cartridge");
    }
}

/** The console names no mode past those of the cartridge. */
static void check_console(void) {
    for (int kind = MODES_KIND_FIRST; kind <= MODES_KIND_FIRST + (int)MOTECH_GAME_MODES_MAX; kind++) {
        Test_Check(Com_MatchModeName(kind) == nullptr, "the console has no such mode");
    }
    Test_Check(Com_MatchModeFind(k_mode_sample.id) == 0, "and finds none by an id");
}

/** A rule turns through its range in steps, around both ends. */
static void check_values(void) {
    const int kind = Modes_KindOf(k_mode_sample.id);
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
    check_none();
    check_registry();
    check_cartridge();
    check_console();
    check_values();
    return 0;
}
