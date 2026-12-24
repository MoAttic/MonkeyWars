#include "PORT/GAME_AUDIO.H"
#include "COMMON/SESSION_CALLBACKS.H"
#include "include_asm.h"
#include "COMMON/OBJRECAT26DD8.H"
#include "RENDER/INITIALIZETRANSITIONMODE.H"
#include "TYPES.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/GROUP.H"
#include "RENDER/ENTERPENDINGSESSIONMODE.H"
#include "RENDER/CONFIGUREVIDEOANDENTERMODEUS.H"

/* 802944E8_5.CPP */
/** Perform the no-op callback at VRAM 0x80294ABC. */
void Session_InitializeTransitionMode(struct GameSession *unusedGameSession) {
}

#if defined(VERSION_US)
extern s32 g_frontendCurrentVideoModeIndex;
extern char g_videoModeDefaultLabel[], g_videoModeLabels[];
extern f32 g_GameFlowInitializemode17creditsWords1;
extern void *g_GameFlowConfigurevideoandentermodeusPointerWords1[];
extern void Cinema_EndSequence(void);
#define SCR_W(state, off) (*(s32 *)((char *)(state) + (off)))
/* Per-frame screen step: when the flag at 0x26DD0 is set it switches the video mode (label chosen by g_frontendCurrentVideoModeIndex, Y scale from a constant, mode 2); in state 2 of g_gameModeTransitionFrames with that flag clear it latches 0x26DBC into 0x26DB8, clears 0x26DB0, runs the reset calls and dispatches the 12-byte table row g_GameFlowConfigurevideoandentermodeusPointerWords1 for that value. */
void ConfigureVideoAndEnterModeUs(char *state) {
    void (*handler)(char *);
    s32 mode;
    if (g_gameModeTransitionFrames == 2 && SCR_W(state, 0x26DD0) == 0) {
        mode = SCR_W(state, 0x26DBC);
        SCR_W(state, 0x26DB0) = 0;
        SCR_W(state, 0x26DB8) = mode;
        Cinema_EndSequence();
        G_SoundStopExcept(SOUND_MODE_ENTRY_KEPT_KEY);
        Control_SetControllerMode(0);
        handler = (void (*)(char *))g_GameFlowConfigurevideoandentermodeusPointerWords1[SCR_W(state, 0x26DB8) * 3];
        if (handler != 0) {
            handler(state);
        }
    }
}
#endif

/* 802944E8_7.CPP */
#if !(defined(VERSION_US))


void Session_EnterPendingSessionMode(struct GameSession *gameSession) {
    SessionCallback *callback;
    s32 index;

    if ((g_gameModeTransitionFrames == 2) &&
        (((struct GameSession *)gameSession)->transitionBlocked == 0)) {
        index = ((struct GameSession *)gameSession)->target;
        ((struct GameSession *)gameSession)->transitionTime = 0;
        ((struct GameSession *)gameSession)->mode = index;
        Cinema_EndSequence();
        G_SoundStopExcept(SOUND_MODE_ENTRY_KEPT_KEY);
        Control_SetControllerMode(0);
        callback = g_sessionCallbacks[((struct GameSession *)gameSession)->mode].initialize;
#line 71
        if (callback != 0) {
            callback(gameSession);
        }
    }
}
#endif

/* 802944E8_9.CPP */
void Session_DrawTransitionMode(struct GameSession *unusedGameSession) {
}
#if defined(VERSION_DE) || defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US_REV1)
void Session_InitializeMode18(struct GameSession *unusedGameSession) {
}
#endif
#if defined(VERSION_DE) || defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US_REV1)
void Session_UpdateMode18(struct GameSession *unusedGameSession) {
}
#endif
#if defined(VERSION_DE) || defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US_REV1)
void Session_DrawMode18(struct GameSession *unusedGameSession) {
}
#endif
#if defined(VERSION_DE) || defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US_REV1)
void Session_InitializeMode19(struct GameSession *unusedGameSession) {
}
#endif
#if defined(VERSION_DE) || defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US_REV1)
void Session_UpdateMode19(struct GameSession *unusedGameSession) {
}
#endif
#if defined(VERSION_DE) || defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US_REV1)
void Session_DrawMode19(struct GameSession *unusedGameSession) {
}
#endif

#if defined(VERSION_US)
/** Perform no operation. */
void EmptyVideoModeHookUs(void) {
}
#endif
