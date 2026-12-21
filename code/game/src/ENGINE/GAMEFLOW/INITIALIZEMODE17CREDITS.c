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
void InitializeMode16Credits(s32 sessionAddress) {
    g_creditsReturnToFrontend = 0;
    g_creditsCurrentLine = 0;
    g_creditsScrollPosition = (f32)g_hudReferenceViewportHeight;
    g_creditsSkipRequested = 0;
    Playerai_GetFirstPlayer(&g_playerViewRenderContext);
    g_creditsSelectSpawnOnExit = 0;
    Scene_ResetTransitionViewport();
    ResetPlayerItems(sessionAddress, 130);
}

void HandleMode16CreditsInput(s32 session) {
    s32 *p;

    if (g_creditsReturnToFrontend != 0) {
#if __SIZEOF_POINTER__ > 4
        HandleSessionTransitionInput(GUEST_PTR(session, GameSession *), 1, 1);
#else
#line 64
        HandleSessionTransitionInput(GUEST_PTR(session, void *), 1, 1);
#endif
#line 65
        return;
    }
    p = (s32 *)&g_combinedControllerProfile.pressedButtons;
    if ((*p & 0x1000) && (g_creditsSkipRequested == 0)) {
        g_creditsSkipRequested = 1;
        *p = 0;
        g_creditsLineTimer = g_creditsInitialLineTimer;
    }
}

void DrawMode16Credits(s32 session) {
#if __SIZEOF_POINTER__ > 4
    DrawSessionWithAttractTimeout(GUEST_PTR(session, void *));
#else
#line 76
    DrawSessionWithAttractTimeout((void *)session);
#endif
#line 77
    DrawCreditsLines();
    CCredits_UpdateScroll(GUEST_PTR(session, void *));
}

/* Initializes the game state for a new game phase with sessionAddress and updates the game state flag. */
void InitializeMode17Credits(s32 sessionAddress) {
    Shared_Game *game = &g_playerViewRenderContext.game;

    game->local = 0;
    g_creditsReturnToFrontend = 0;
    g_creditsCurrentLine = 0;
    g_creditsScrollPosition = (f32)g_hudReferenceViewportHeight;
    g_creditsSkipRequested = 0;
    Playerai_GetFirstPlayer(&g_playerViewRenderContext);
    g_creditsSelectSpawnOnExit = 0;
    Scene_ResetTransitionViewport();
    ResetPlayerItems(sessionAddress, 130);
    g_creditsReturnToFrontend = 1;
    g_creditsSelectSpawnOnExit = 0;
}

void HandleMode17CreditsInput(s32 session) {
    if (g_creditsReturnToFrontend != 0) {
#if __SIZEOF_POINTER__ > 4
        HandleSessionTransitionInput(GUEST_PTR(session, GameSession *), 1, 1);
#else
#line 100
        HandleSessionTransitionInput(GUEST_PTR(session, void *), 1, 1);
#endif
#line 101
        return;
    }
    if ((g_creditsControllerButtons & 0x1000) && (g_creditsSkipRequested == 0)) {
        g_creditsSkipRequested = 1;
        g_creditsControllerButtons = 0;
        g_creditsLineTimer = (15.0f);
    }
}

void DrawMode17Credits(s32 session) {
#if __SIZEOF_POINTER__ > 4
    DrawSessionWithAttractTimeout(GUEST_PTR(session, void *));
#else
#line 111
    DrawSessionWithAttractTimeout((void *)session);
#endif
#line 112
    DrawCreditsLines();
    CCredits_UpdateScroll(GUEST_PTR(session, void *));
}

#if defined(VERSION_US)
const float g_GameFlowInitializemode17creditsWords1 = 1.0f;
#endif

#if defined(VERSION_DE)
unsigned int k_GameFlowInitializemode17creditsEncodedWords[3] = {
    0x75726500, 0x0029523C, 0x002954A0,
};
#endif
