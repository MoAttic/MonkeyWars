#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "include_asm.h"
#include "COMMON/SHARED_MENUREPLY.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/ACTIVE.H"
#include "COMMON/STATERECAT91.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "TYPES.H"

/* Marks g_selectionMessageReply ready with its result value. */
void Random_SetMenuChoiceResult(s32 value) {
    g_selectionMessageReply.value = value;
    g_selectionMessageReply.ready = 1;
}

/* Sets the selected match mode and level id directly instead of indexing before g_selectedLevelId. */
void Random_SetSelectedStage(s32 first, s32 second) {
    g_currentResultMode.kind = first;
    g_currentResultMode.goal = second;
    g_selectedLevelId = second;
}

/** Longest text the replacement builds, with its terminator. */
static constexpr size_t REPLACE_TEXT_BYTES = 200;

/**
 * Appends bytes to the working buffer of a replacement, and stops the run when they do not fit with a terminator.
 * @param buffer The working buffer.
 * @param used Bytes held so far.
 * @param bytes What to append.
 * @param length How many bytes.
 * @return Bytes held now.
 */
static size_t replace_append(char buffer[REPLACE_TEXT_BYTES], size_t used, const char *bytes, size_t length) {
    if (length >= REPLACE_TEXT_BYTES - used) {
        (void)fprintf(stderr, "replace text: result of %zu bytes does not fit\n", used + length);
        abort();
    }
    memcpy(buffer + used, bytes, length);
    return used + length;
}

/**
 * Replaces every occurrence of the second string in the first with the third, in place. The text put in is not searched
 * again, so a replacement that holds the searched text ends.
 * @param text Text edited in place.
 * @param find Text to look for.
 * @param replacement Text put in its place.
 * @behavior A result longer than the working buffer is reported to stderr and stops the run.
 */
void Random_ReplaceTextOccurrences(char *text, char *find, char *replacement) {
    char buffer[REPLACE_TEXT_BYTES];
    const size_t findLength = strlen(find);
    const size_t replacementLength = strlen(replacement);
    const char *rest = text;
    const char *match;
    size_t used = 0;

    if (findLength == 0 || strstr(text, find) == nullptr) {
        return;
    }
    while ((match = strstr(rest, find)) != nullptr) {
        used = replace_append(buffer, used, rest, (size_t)(match - rest));
        used = replace_append(buffer, used, replacement, replacementLength);
        rest = match + findLength;
    }
    used = replace_append(buffer, used, rest, strlen(rest));
    buffer[used] = '\0';
    memcpy(text, buffer, used + 1);
}

/* Applies the selected rule settings and refreshes the menu state. */


#include "COMMON/LONE/g_currentStagePreset.H"
#include "COMMON/GAME_SESSION.H"
extern s32 Random_GetStageTransitionResource(void);
extern void Match_StartMatchTransition(GameSession *, s32);

/** The limits and switches of one match type. */
typedef struct MatchRules {
    s32 mode, fragTagLimit, otherLimit;
    bool fragTag, teams, ctf;
} MatchRules;

/**
 * Starts the match status block: the limits and switches, the time limit scaled by 900 (15 in controller modes 2 and 3,
 * -1 when there is no limit), and empty score and count rows.
 * @param duration Time limit in the units of the settings or of the stage.
 * @param rules The limits and switches.
 */
static void match_begin(f32 duration, const MatchRules *rules) {
    CGameStatus *status = &g_gameSettings.counters;
    const bool shortClock = g_gameSettings.controllerMode == 2 || g_gameSettings.controllerMode == 3;

    status->m_FragTagLimit = rules->fragTagLimit;
    status->m_CTFPlayerWithFlag = 0;
    status->otherLimit = rules->otherLimit;
    status->m_bFragTagOn = rules->fragTag;
    status->teams = rules->teams;
    status->m_bCTFOn = rules->ctf;
    status->timeLimit = duration * (shortClock ? 15.0f : 900.0f);
    status->mask = 0xA00;
    status->mode = rules->mode;
    status->elapsed = 0;
    for (s32 i = 0; i < 5; i++) {
        status->scores[i] = 0;
        status->counts[i] = 0;
    }
    status->round = 0;
    if (status->timeLimit == 0.0f) {
        status->timeLimit = -1.0f;
    }
    Match_StartMatchTransition(&g_gameSession, Random_GetStageTransitionResource());
}

/** Starts a frag tag match. Outside the custom match type the stage preset gives the limits. */
void Random_StartFragTagMatch(void) {
    const Shared_Game *g = &g_gameSettings;
    MatchRules rules = {0, g->trialScore, g->trialOther, true, false, false};
    f32 duration = (f32)g->laps;

    if (g->controllerMode != 0) {
        duration = (f32)g_currentStagePreset->time;
        rules.fragTagLimit = g_currentStagePreset->score;
        rules.otherLimit = g_currentStagePreset->other;
    }
    match_begin(duration, &rules);
}

/** Starts a capture the flag match. */
void Random_StartCaptureTheFlagMatch(void) {
    const Shared_Game *g = &g_gameSettings;
    MatchRules rules = {0, g->trialScore, g->trialOther, false, true, true};
    f32 duration = (f32)g->laps;

    if (g->controllerMode != 0) {
        duration = (f32)g_currentStagePreset->time;
        rules.fragTagLimit = g_currentStagePreset->score;
        rules.otherLimit = g_currentStagePreset->other;
    }
    match_begin(duration, &rules);
}

/** Starts a team match. */
void Random_StartTeamMatch(void) {
    const Shared_Game *g = &g_gameSettings;
    MatchRules rules = {(int)g->players, g->trialScore, g->trialOther, false, true, false};
    f32 duration = (f32)g->laps;

    if (g->controllerMode != 0) {
        duration = (f32)g_currentStagePreset->time;
        rules.mode = g_currentStagePreset->limit;
        rules.fragTagLimit = g_currentStagePreset->score;
        rules.otherLimit = g_currentStagePreset->other;
    }
    match_begin(duration, &rules);
}

/** Starts an individual match. */
void Random_StartIndividualMatch(void) {
    const Shared_Game *g = &g_gameSettings;
    MatchRules rules = {(int)g->players, g->trialScore, g->trialOther, false, false, false};
    f32 duration = (f32)g->laps;

    if (g->controllerMode != 0) {
        duration = (f32)g_currentStagePreset->time;
        rules.mode = g_currentStagePreset->score;
        rules.fragTagLimit = g_currentStagePreset->score;
        rules.otherLimit = g_currentStagePreset->other;
    }
    match_begin(duration, &rules);
}
