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
    {"mode_rule_rounds", "ROUNDS:"},
    {"mode_rule_round_time", "ROUND TIME:"},
    {"mode_rule_hold_time", "HOLD TIME:"},
    {"mode_rule_match_time", "TIME LIMIT:"},
    {"mode_rule_start_score", "LIVES:"},
};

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
