#include "RENDER/TIMED_SESSION_TRANSITIONS.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "include_asm.h"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/OBJRECAT26DD8.H"
#include "COMMON/SHARED_WORLDFUNC.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/WORLD.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "TYPES.H"
#include "RENDER/INITIALIZEMODE17CREDITS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SESSIONHANDLERROW.H"
extern s32 g_hudReferenceViewportWidth;








extern void *Playerai_GetFirstPlayer(void *world);


extern void HandleSessionTransitionInput(GameSession *session, s32 cancelTarget, s32 target);


void DrawCreditsLines(void);

void CCredits_UpdateScroll(void *);


void SelectSpawnAfterCredits(void *scene, s32 spawnIndex) {
    GameSession *object = scene;
    Shared_Placed spawn;
    s32 selectionValues;

    selectionValues = spawnIndex;
    if (Scene_FindPlacedObjectsByKey(&g_world, -1, selectionValues, &spawn, 1) == 0) {
        selectionValues = 0;
    }
    object->phase = 2;
    object->selector = selectionValues;
    object->target = 14;
}

/* Initializes the game state for a new game phase with sessionAddress as the phase identifier. */
void Session_InitializeMode16Credits(struct GameSession *sessionAddress) {
    g_creditsReturnToFrontend = 0;
    g_creditsCurrentLine = 0;
    g_creditsScrollPosition = (f32)g_hudReferenceViewportHeight;
    g_creditsSkipRequested = 0;
    Playerai_GetFirstPlayer(&g_gameSession.menu[0]);
    g_creditsSelectSpawnOnExit = 0;
    Scene_ResetTransitionViewport();
    ResetPlayerItems(sessionAddress, 130);
}

void Session_HandleMode16CreditsInput(struct GameSession *session) {
    s32 *p;

    if (g_creditsReturnToFrontend != 0) {
        HandleSessionTransitionInput(((GameSession *)(session)), 1, 1);
#line 65
        return;
    }
    p = (s32 *)&g_combinedControllerProfile.pressedButtons;
    if (((u32)*p & 0x1000U) && (g_creditsSkipRequested == 0)) {
        g_creditsSkipRequested = 1;
        *p = 0;
        g_creditsLineTimer = g_creditsInitialLineTimer;
    }
}

void Session_DrawMode16Credits(struct GameSession *session) {
    DrawSessionWithAttractTimeout(((void *)(session)));
#line 77
    DrawCreditsLines();
    CCredits_UpdateScroll(((void *)(session)));
}

/* Initializes the game state for a new game phase with sessionAddress and updates the game state flag. */
void Session_InitializeMode17Credits(struct GameSession *sessionAddress) {
    Shared_Game *game = &g_gameSettings;

    game->local = 0;
    g_creditsReturnToFrontend = 0;
    g_creditsCurrentLine = 0;
    g_creditsScrollPosition = (f32)g_hudReferenceViewportHeight;
    g_creditsSkipRequested = 0;
    Playerai_GetFirstPlayer(&g_gameSession.menu[0]);
    g_creditsSelectSpawnOnExit = 0;
    Scene_ResetTransitionViewport();
    ResetPlayerItems(sessionAddress, 130);
    g_creditsReturnToFrontend = 1;
    g_creditsSelectSpawnOnExit = 0;
}

void Session_HandleMode17CreditsInput(struct GameSession *session) {
    if (g_creditsReturnToFrontend != 0) {
        HandleSessionTransitionInput(((GameSession *)(session)), 1, 1);
#line 101
        return;
    }
    if (((u32)g_creditsControllerButtons & 0x1000U) && (g_creditsSkipRequested == 0)) {
        g_creditsSkipRequested = 1;
        g_creditsControllerButtons = 0;
        g_creditsLineTimer = (15.0f);
    }
}

void Session_DrawMode17Credits(struct GameSession *session) {
    DrawSessionWithAttractTimeout(((void *)(session)));
#line 112
    DrawCreditsLines();
    CCredits_UpdateScroll(((void *)(session)));
}

#if defined(VERSION_US)
const float g_GameFlowInitializemode17creditsWords1 = 1.0f;
#endif

#if defined(VERSION_DE)
unsigned int k_GameFlowInitializemode17creditsEncodedWords[3] = {
    0x75726500, 0x0029523C, 0x002954A0,
};
#endif
