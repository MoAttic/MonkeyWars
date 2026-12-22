#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/SHARED_MENUREPLY.H"
#include "COMMON/ACTIVE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "TYPES.H"

/* Marks the pair ending at g_selectionMessageReply.ready as set by storing one there, and stores its argument in the
   word before it; Random_SetSelectedStage fills the pair ending at g_selectedLevelId. */

void Random_SetMenuChoiceResult(s32 value) {
    s32 *pair = &g_selectionMessageReply.ready;

    pair[0] = 1;
    pair[-1] = value;
}

/* Stores a pair of words: the second argument in g_selectedLevelId and the first in the word before
   it; Random_SetMenuChoiceResult does the same for the pair ending at g_selectionMessageReply.ready. */

void Random_SetSelectedStage(s32 first, s32 second) {
    s32 *pair = &g_selectedLevelId;

    pair[0] = second;
    pair[-1] = first;
}

/** Longest text the replacement builds, with its terminator. */
static constexpr size_t REPLACE_TEXT_BYTES = 200;

/**
 * Replaces every occurrence of the second string in the first with the third, in place.
 * @param text Text edited in place.
 * @param find Text to look for.
 * @param replacement Text put in its place.
 * @behavior A result longer than the working buffer is reported to stderr and stops the run.
 */
void Random_ReplaceTextOccurrences(char *text, char *find, char *replacement) {
    char buffer[REPLACE_TEXT_BYTES];
    const size_t findLength = strlen(find);
    const size_t replacementLength = strlen(replacement);
    char *match;

    if (findLength == 0) {
        return;
    }
    while ((match = strstr(text, find)) != NULL) {
        const size_t before = (size_t)(match - text);
        const size_t after = strlen(match + findLength);

        if (before + replacementLength + after >= REPLACE_TEXT_BYTES) {
            (void)fprintf(stderr, "replace text: result of %zu bytes does not fit\n", before + replacementLength + after);
            abort();
        }
        memcpy(buffer, text, before);
        memcpy(buffer + before, replacement, replacementLength);
        memcpy(buffer + before + replacementLength, match + findLength, after + 1);
        strcpy(text, buffer);
    }
}

/* Applies the selected rule settings and refreshes the menu state. */


extern void *g_currentStagePreset;
#include "COMMON/GAME_SESSION.H"
extern void Random_InitGameStatus(f32,s32,s32,s32,s32,s32,s32);
extern s32 Random_GetStageTransitionResource(void);
extern void Match_StartMatchTransition(GameSession *, s32);
void Random_StartFragTagMatch(void) {
 Shared_Game *g=&g_gameSettings;
 if(g->controllerMode != 0) Random_InitGameStatus((f32)((Active *)(g_currentStagePreset))->time,0,((Active *)(g_currentStagePreset))->score,((Active *)(g_currentStagePreset))->other,1,0,0);
 else Random_InitGameStatus((f32)g->laps,0,g->trialScore,g->trialOther,1,0,0);
 Match_StartMatchTransition(&g_gameSession,Random_GetStageTransitionResource());
}

/* Applies the selected rule settings and refreshes the menu state. */


void Random_StartCaptureTheFlagMatch(void) {
 Shared_Game *g=&g_gameSettings;
 if(g->controllerMode != 0) Random_InitGameStatus((f32)((Active *)(g_currentStagePreset))->time,0,((Active *)(g_currentStagePreset))->score,((Active *)(g_currentStagePreset))->other,0,1,1);
 else Random_InitGameStatus((f32)g->laps,0,g->trialScore,g->trialOther,0,1,1);
 Match_StartMatchTransition(&g_gameSession,Random_GetStageTransitionResource());
}

/* Applies the selected rule settings and refreshes the menu state. */


void Random_StartTeamMatch(void) {
 Shared_Game *g=&g_gameSettings;
 if(g->controllerMode != 0) Random_InitGameStatus((f32)((Active *)(g_currentStagePreset))->time,((Active *)(g_currentStagePreset))->limit,((Active *)(g_currentStagePreset))->score,((Active *)(g_currentStagePreset))->other,0,1,0);
 else Random_InitGameStatus((f32)g->laps,g_gameSettings.players,g->trialScore,g->trialOther,0,1,0);
 Match_StartMatchTransition(&g_gameSession,Random_GetStageTransitionResource());
}

/* Applies the selected rule settings and refreshes the menu state. */


void Random_StartIndividualMatch(void) {
 Shared_Game *g=&g_gameSettings;
 if(g->controllerMode != 0) Random_InitGameStatus((f32)((Active *)(g_currentStagePreset))->time,((Active *)(g_currentStagePreset))->score,((Active *)(g_currentStagePreset))->score,((Active *)(g_currentStagePreset))->other,0,0,0);
 else Random_InitGameStatus((f32)g->laps,g_gameSettings.players,g->trialScore,g->trialOther,0,0,0);
 Match_StartMatchTransition(&g_gameSession,Random_GetStageTransitionResource());
}

/* Starts the match status block: the frag tag limit, the second score limit, the frag tag, team and
 * capture-the-flag switches and the mode, the time limit scaled by 900 (15 in controller modes 2 and 3,
 * -1 when there is no limit), then clears the score and count rows. */
static inline CGameStatus *GameCounters(void) { return &g_gameSettings.counters; }
void Random_InitGameStatus(f32 duration, s32 mode, s32 fragTagLimit, s32 otherLimit,
                     s32 fragTagOn, s32 teams, s32 ctfOn) {
    s32 i;
    GameCounters()->m_FragTagLimit = fragTagLimit;
    GameCounters()->m_CTFPlayerWithFlag = 0;
    GameCounters()->otherLimit = otherLimit;
    GameCounters()->m_bFragTagOn = fragTagOn;
    GameCounters()->teams = teams;
    GameCounters()->m_bCTFOn = ctfOn;
    if ((u32)(g_gameSettings.controllerMode - 2) < 2) {
        GameCounters()->timeLimit = duration * 15.0f;
    } else {
        GameCounters()->timeLimit = duration * 900.0f;
    }
    GameCounters()->mask = 0xA00;
    GameCounters()->mode = mode;
    GameCounters()->elapsed = 0;
    for (i = 0; i < 5; i++) {
        GameCounters()->scores[i] = 0;
        GameCounters()->counts[i] = 0;
    }
    GameCounters()->round = 0;
    if (GameCounters()->timeLimit == 0.0f) {
        GameCounters()->timeLimit = -1.0f;
    }
}
