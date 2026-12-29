/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The words of the game modes and of their rules.
 */
#include "mode_words.h"

#include <stddef.h>
#include <string.h>

static const struct {
    const char *key, *words;
} k_words[] = {
    {"mode_blood_lust", "BLOOD LUST"},
    {"mode_team_blood_lust", "TEAM BLOOD LUST"},
    {"mode_frag_tag", "FRAG TAG"},
    {"mode_capture_the_flag", "CAPTURE THE FLAG"},
    {"mode_golden_arrow", "GOLDEN ARROW"},
    {"mode_last_stand", "LAST STAND"},
    {"mode_color_tag", "COLOR TAG"},
    {"mode_arsenal_of_war", "ARSENAL OF WAR"},
    {"mode_rule_frags", "FRAG LIMIT:"},
    {"mode_rule_tags", "TAG LIMIT:"},
    {"mode_rule_flags", "FLAG LIMIT:"},
    {"mode_rule_rounds", "ROUNDS:"},
    {"mode_rule_round_time", "ROUND TIME:"},
    {"mode_rule_hold_time", "HOLD TIME:"},
    {"mode_rule_match_time", "TIME LIMIT:"},
    {"mode_rule_start_score", "LIVES:"},
};

/** How to win each mode. A line has room for about twelve letters. */
static const struct {
    const char *key, *line[MODE_GOAL_LINES];
} k_goals[] = {
    {"mode_blood_lust", {"KILL YOUR", "RIVALS TO", "REACH THE", "FRAG LIMIT"}},
    {"mode_team_blood_lust", {"YOUR TEAM", "KILLS TO", "REACH THE", "FRAG LIMIT"}},
    {"mode_frag_tag", {"KILL THE", "MONKEY TO", "REACH THE", "TAG LIMIT"}},
    {"mode_capture_the_flag", {"CARRY THE", "FLAG TO A", "BASE FOR", "YOUR TEAM"}},
    {"mode_golden_arrow", {"HOLD THE", "ARROW FOR", "THE HOLD", "TIME"}},
    {"mode_last_stand", {"STAY ALIVE", "THE LONGEST", "TO WIN THE", "ROUND"}},
    {"mode_color_tag", {"KILL RIVALS", "TO TURN", "THEM TO", "YOUR TEAM"}},
    {"mode_arsenal_of_war", {"EACH DEATH", "COSTS A", "LIFE. STAY", "ABOVE ZERO"}},
};

const char *ModeGoal(const char *key, int line) {
    if (!key || line < 0 || line >= MODE_GOAL_LINES) {
        return nullptr;
    }
    for (size_t i = 0; i < sizeof k_goals / sizeof k_goals[0]; i++) {
        if (strcmp(key, k_goals[i].key) == 0) {
            return k_goals[i].line[line];
        }
    }
    return nullptr;
}

const char *ModeTypeTitle(int type) {
    static const char *const titles[] = {"mode_capture_the_flag", "mode_frag_tag", "mode_blood_lust", "mode_team_blood_lust"};
    return type >= 0 && type < (int)(sizeof titles / sizeof titles[0]) ? titles[type] : nullptr;
}

/**
 * Gives the words of a key.
 * @param key The title of a mode or the label of a rule.
 * @return The words, or nullptr.
 */
const char *ModeWords(const char *key) {
    for (size_t i = 0; key && i < sizeof k_words / sizeof k_words[0]; i++) {
        if (strcmp(key, k_words[i].key) == 0) {
            return k_words[i].words;
        }
    }
    return nullptr;
}
