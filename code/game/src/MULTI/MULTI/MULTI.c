#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/PLAYERRECAT64E.H"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "MULTI/MULTI_COMPLETEGAMEOVERDELAY.H"
#include "COMMON/GAME_SESSION.H"
#include "include_asm.h"

/* 8043E9A8_6.CPP */
/* When the timer m_GameOverTimer has run out, calls Match_ResetMatchControllerState on g_gameSession and returns one;
   otherwise returns zero. */
extern void Match_ResetMatchControllerState(void *);

s32 Multi_CompleteGameOverDelay(struct MenuBuildState *unusedMenu, struct MessageList *unusedList) {
    (void)unusedMenu;
    (void)unusedList;
    if (g_gameSettings.counters.m_GameOverTimer <= 0.0f) {
        Match_ResetMatchControllerState(&g_gameSession);
        return 1;
    }
    return 0;
}

/* Counts the timer m_GameOverTimer down by g_frameElapsedTime, stopping at zero. */

void Multi_DecreaseGameOverTimer(struct MenuBuildEntry *unusedEntry, struct MenuBuildState *unusedMenu, struct MessageList *unusedList) {
    (void)unusedEntry;
    (void)unusedMenu;
    (void)unusedList;
    CGameStatus *state = &g_gameSettings.counters;
    f32 timer = state->m_GameOverTimer - g_frameElapsedTime;

    state->m_GameOverTimer = timer;
    if (timer < 0.0f) {
        state->m_GameOverTimer = 0.0f;
    }
}

/* 8042FBEC_16.CPP */
#if defined(VERSION_EU)
unsigned char g_MultiTrailingBytesBlock1[4] = { 0x03, 0xE0, 0x00, 0x08 };
#endif
