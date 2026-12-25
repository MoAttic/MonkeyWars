#include <math.h>
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHARED_MENUSELECTION.H"
#include "OVLGAME/SHAREDRECAT224.H"
#include "TYPES.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "MENU/PLAYERSETTINGS.H"
#include "MENU/MISC/CONFIRMING_SETMENUCONTROLLERPAKENABLED.H"


/* note: Clears eight status bytes and selects the first available profile. */
extern unsigned int Control_IsAButtonPressed(struct ControllerProfile *profile);










#include "COMMON/SESSIONHANDLERROW.H"
extern f32 g_confirmationDialogDefaultTimeLimit;

/* The rule flags a match starts with. */
typedef struct MatchRules {
    s32 mode;
    s32 fragTag;
    s32 teams;
    s32 captureTheFlag;
} MatchRules;

/* Clears the match counters for new rules. A duration that is zero or not finite takes the default time limit. */
void Confirming_InitMatchCounters(f32 duration, const MatchRules *rules) {
    s32 i;
    CGameStatus *state = &g_gameSettings.counters;
    state->m_bFragTagOn = rules->fragTag;
    state->teams = rules->teams;
    state->m_CTFPlayerWithFlag = 0;
    state->timeLimit = duration * g_confirmationDialogTimeScale;
    state->mask = 0xA00;
    state->mode = rules->mode;
    state->elapsed = 0;
    state->m_bCTFOn = rules->captureTheFlag;
    for (i = 0; i < 5; i++) {
        state->scores[i] = 0;
        state->counts[i] = 0;
    }
    state->round = 0;
    state->state = 0;
    if (!isfinite(state->timeLimit) || state->timeLimit == 0.0f) {
        state->timeLimit = g_confirmationDialogDefaultTimeLimit;
    }
}
