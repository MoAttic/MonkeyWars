#include "COMMON/RENDERCOUNTERS.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include <stddef.h>
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/GAMEPLAY_REACTION_RULES.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/ACTORREC.H"
#include "TYPES.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "AI/NAV/NAV_EVALUATECAPTUREFLAGMARKERSEARCH.H"
#include "include_asm.h"

extern f32 Scaled_GetScaledAggression(void *controller);

s32 Nav_ShouldSeekUnclaimedTeamMarker(void **controller) {
    CGameStatus *counters;
    f32 seekThreshold;

    counters = &g_gameSettings.counters;
    if (counters->m_bCTFOn == 0) {
        return 0;
    }
    if (((Shared_PlayerSettingsRecord *)(((SharedPlayer *)(*(void **)controller))->record))->fragTagEnabled != 0) {
        return 0;
    }
    if (Playerai_FindPlayerWithMarker((char *)&g_gameSession.menu[0]) != 0) {
        return 0;
    }
    seekThreshold = Scaled_GetScaledAggression((void *)controller) *g_teamMarkerAggressionScale + g_teamMarkerSeekBaseThreshold;
    if (seekThreshold < Graphu64_RandomBetween(0.0f, g_teamMarkerSeekRandomRange)) {
        return 1;
    }
    return 0;
}

s32 Nav_ShouldSeekUnclaimedTeamMarker(void **controller);
s32 Nav_EvaluateCaptureFlagMarkerSearch(void **controller) {
    if (g_gameSettings.counters.m_bCTFOn != 0) {
        Nav_ShouldSeekUnclaimedTeamMarker(controller);
    }
    return 1;
}

/* ROM-grounded data: src/Nav_ShouldSeekUnclaimedTeamMarkerConstantWords.c */
const float g_Nav_ShouldSeekUnclaimedTeamMarkerConstantWords[3] = {
    0.6f, 0.2f, 1.0f,
};



