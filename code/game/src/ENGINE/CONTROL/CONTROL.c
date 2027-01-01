#include <math.h>
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LONE/CONTROLLER_RUMBLE_POOL.H"
#include "COMMON/WORLD.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/CONTROLLER_STATUS.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ACTORRECAT5E0.H"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/THREAD_IDENTIFIER_VIEW.H"
#include "COMMON/FIXED_STEP.H"
#include "PORT/GAME_FAIL.H"
#include "COMMON/RECORDRECATCV1.H"
#include "ENGINE/CONTROL/CONTROL.H"
extern float g_controllerInputScale;
#include "TYPES.H"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "input/in_pfs.h"
#include "input/in_plugin.h"
#include "motech/tick_input.h"
#include "sys/sys_public.h"
#include "sys/sys_thread.h"

/* 80263760_6.CPP */
extern void Rumble_FreeAllPoolNodes(void *);

/** The combined stick of all ports: the sum scaled, held within the reach of one stick. */
s8 Control_CombineStick(s32 sum);
s8 Control_CombineStick(s32 sum) {
    const s32 scaled = (s32)((f32)sum * g_controllerInputScale);
    if (scaled < -80)
        return -80;
    return (s8)(scaled > 80 ? 80 : scaled);
}

/* The rumble motor runs for this long after each tick that asks for it, so a lost tick lets it stop by itself. */
enum { CONTROL_RUMBLE_MILLISECONDS = 100 };

/* Whether the motor stays still: rumble is off for the pad, or the game is not being played. */
static bool rumble_silenced(const ControllerProfile *profile) {
    if (!profile->mode || g_gameSession.simFrozen || g_gameSession.rumbleHeld) {
        return true;
    }
    return g_world.frozen || g_gameSession.target != 13;
}

void Control_UpdateControllerRumble(ControllerProfile *profile) {
    if (!profile->pakActive) return;
    if (rumble_silenced(profile)) {
        profile->pakAmount = 0.0f;
        Rumble_FreeAllPoolNodes(&profile->effectPool);
    } else {
        CVector3 origin = {0.0f, 0.0f, 0.0f};
        Rumble_RecycleFinishedEffectNodes(&profile->effectPool);
        profile->pakAmount = Rumble_GetSpatialEffectLevel(&g_controllerRumblePool, profile->position)
                           + Rumble_GetSpatialEffectLevel(&profile->effectPool, origin);
    }
    f32 level = 0.0f;
    if (profile->pakAmount != 0.0f && g_controllerRumbleUpdateInterval > 0.0f) {
        profile->pakTimer += profile->pakAmount;
        if (profile->pakTimer >= g_controllerRumbleUpdateInterval)
            profile->pakTimer -= g_controllerRumbleUpdateInterval;
        level = profile->pakAmount / g_controllerRumbleUpdateInterval;
    }
    /* The controller without a rumble motor answers MOTECH_ERR_UNSUPPORTED and a missing one NOT_FOUND:
       a player without haptics is not a fault of the tick. */
    const float strength = level > 1.0f ? 1.0f : level;
    const int status = IN_Rumble(profile->port, strength,
                                 level > 0.0f ? CONTROL_RUMBLE_MILLISECONDS : 0u);
    if (status != MOTECH_OK && status != MOTECH_ERR_UNSUPPORTED && status != MOTECH_ERR_NOT_FOUND) {
        Sys_Warn("rumble: the motor request was refused");
    }
}

extern u8 g_controllerInputReady;

extern s8 g_controllerPakFrontendState;

extern void Rumble_InitPoolNodes(void *, void *, s32);

void Control_ResetControllerPak(ControllerProfile *profile) {
    if (!g_controllerInputReady || !profile->connected) return;
    if (!Control_AcquireControllerLock(1)) return;
    Control_ReadControllerStates();
    g_controllerPakFrontendState = 2;
    profile->mode = 0;
    profile->pakAmount = 0;
    profile->pakTimer = 0;
    Rumble_InitPoolNodes(&profile->effectPool, profile->effectNodes, 3);
    (void)IN_Rumble(profile->port, 0.0f, 0u); /* the motor stops */
    profile->pakActive = IN_PfsMotorProbe(profile->port) == 0;
    g_controllerPakFrontendState = 2;
    Control_ReleasePakLock();
}

/** Report whether flag 0x1000 is set in the word at offset 0xB4. */
int Control_IsStartPressed(struct ControllerProfile *object) {
    return (object->pressedButtons & 0x1000U) != 0U;
}

int Control_IsStartButtonSet(struct ControllerProfile *effect) {
    return (effect->pressedButtons & 0x1000U) != 0U;
}

/** Return the high bit of the byte at object offset 0xB6. */
unsigned int Control_IsAButtonPressed(struct ControllerProfile *profile) {
    return (profile->pressedButtons >> 15U) & 1U;
}

/** Report whether any of the selected object flag bytes are set. */
int Control_IsLeftPressed(struct ControllerProfile *object) {
    return (object->buttonState & 0x20202U) != 0U;
}

/** Report whether any selected status bit is set. */
int Control_IsRightPressed(struct ControllerProfile *object) {
    return (object->buttonState & 0x40101U) != 0U;
}

int Control_IsNavUp(void *controllerProfile) {
    ControllerProfile *profile = controllerProfile;
    return (profile->buttonState & 0x10808U) != 0U;
}

int Control_IsNavDown(void *controllerProfile) {
    ControllerProfile *profile = controllerProfile;
    return (profile->buttonState & 0x80404U) != 0U;
}

int Control_IsButtonBSet(struct ControllerProfile *effect) {
    return (effect->pressedButtons & 0x4000U) != 0U;
}

int Control_IsButtonAPressed(struct ControllerProfile *controllerProfile) {
    return (int)((controllerProfile->pressedButtons >> 15U) & 1U);
}

static void Control_ClearInputSample(ControllerProfile *profile) {
    profile->stickX = profile->stickY = 0;
    profile->inputButtons = profile->inputPreviousButtons = 0;
    profile->inputHistory[0] = profile->inputHistory[1] = profile->inputHistory[2] = 0;
}

/* The buttons of a pad word: the 16 of the pad and the 4 directions of its stick. */
enum { CONTROL_BUTTONS = 20 };

/** The presses and releases of a port that wait for the next game frame. */
static MoTechTickAccumulator *port_window(const ControllerProfile *profile) {
    static MoTechTickAccumulator *windows[IN_PLAYERS];
    const unsigned port = (unsigned)profile->port;

    if (port >= IN_PLAYERS) G_Fatal("the pad record of port %d has no input window", (int)profile->port);
    if (windows[port] == nullptr) windows[port] = motech_tick_input_create();
    if (windows[port] == nullptr) G_Fatal("no memory for the input window of port %u", port);
    return windows[port];
}

/* The levels of the read before go in first. They are the recorded ones, unless the record was cleared since: then a button
 * still down is a new press. A window that is full keeps the level, so a later read records it. */
void Control_RecordButtons(const ControllerProfile *profile, u32 was, u32 now) {
    MoTechTickAccumulator *window = port_window(profile);
    int status = MOTECH_OK;

    for (u32 button = 0; button < CONTROL_BUTTONS && status == MOTECH_OK; button++) {
        status = motech_tick_input_record(window, button, (was >> button & 1U) != 0U);
        if (status == MOTECH_OK) status = motech_tick_input_record(window, button, (now >> button & 1U) != 0U);
    }
    if (status != MOTECH_OK) Sys_Warn("input: the presses since the last game frame do not fit their window");
}

/** Commits the window of a port as the buttons of this game frame. */
static MoTechTickInput commit_window(const ControllerProfile *profile) {
    const MoTechTickRate frames = {1, (uint64_t)llround(g_tickSeconds * (double)MOTECH_NS_PER_SECOND)};
    MoTechTickInput tick;

    if (motech_tick_input_commit(port_window(profile), frames, &tick) != MOTECH_OK)
        G_Fatal("the input window of port %d was not committed", (int)profile->port);
    return tick;
}

/** Hands a snapshot and the samples since the last game frame to this one and starts the next collection. A button is down
 * for every frame it was pressed in, also when it was let go before the last sample, so no reader misses a short press. */
static void hand_over(ControllerProfile *profile, const MoTechTickInput *tick) {
    const u32 pressed = (u32)tick->pressed_in_window;

    profile->previousStickX = profile->stickX;
    profile->previousStickY = profile->stickY;
    profile->previousButtons = profile->buttons;
    profile->buttons = (s32)(u32)tick->active_in_window;
    profile->pressedButtons = pressed;
    profile->history[0] = profile->inputHistory[0];
    profile->history[1] = profile->inputHistory[1];
    profile->buttonState = (u32)profile->inputHistory[2] | pressed;
    profile->inputHistory[0] = profile->inputHistory[1] = profile->inputHistory[2] = 0;
}

void Control_CommitControllerInputs(void) {
    if (g_controllerInputReady != 0) {
        static unsigned committed_context;
        const unsigned context = (unsigned)(UI_ScreenTop(UI_LAYER_MENU) + 1);
        const int changed_context = context != committed_context;
        MoTechTickInput all = {0};
        int x = 0, y = 0;
        committed_context = context;
        for (ControllerProfile *p = g_controllerProfiles; p < g_controllerProfiles + IN_PLAYERS; p++) {
            MoTechTickInput tick = commit_window(p);
            if (changed_context || !p->connected) {
                Control_ClearInputSample(p);
                tick = (MoTechTickInput){0};
            }
            hand_over(p, &tick);
            all.pressed_in_window |= tick.pressed_in_window;
            all.active_in_window |= tick.active_in_window;
            x += p->previousStickX;
            y += p->previousStickY;
        }
        if (changed_context) Control_ClearInputSample(&g_combinedControllerProfile);
        /* The cartridge sums into signed bytes before scaling. Sum in wide
           locals so two deflected sticks cannot reverse the combined direction. */
        g_combinedControllerProfile.stickX = Control_CombineStick(x);
        g_combinedControllerProfile.stickY = Control_CombineStick(y);
        hand_over(&g_combinedControllerProfile, &all);
    }
}

/** Commits the input of one port for this game frame. */
void Control_CommitProfileInput(void *controllerProfile) {
    ControllerProfile *profile = controllerProfile;
    const MoTechTickInput tick = commit_window(profile);

    hand_over(profile, &tick);
}

/** Takes the controller read lock if it is free and records the calling thread as its owner. The lock is not
 * recursive and never waits, so the result tells whether the caller now holds it. */
s32 Control_AcquireControllerLock(s32 block) {

    bool expected = false;
    s32 result;

    (void)block;
    result = atomic_compare_exchange_strong(&g_controllerReadLock, &expected, true);
    if (result != 0) {
        g_controllerAudioThreadId = (s32)Sys_ThreadCurrent();
    }
    return result;
}

/** Frees the controller read lock and clears its owner. */
void Control_ReleasePakLock(void) {

    g_controllerAudioThreadId = -1;
    atomic_store(&g_controllerReadLock, false);
}

/** Fetch-and-clear: return the old slot value, then zero it. */
s32 Control_TakePakChange(s32 controllerPort) {
    s32 old;

    if (Control_IsControllerPakEnabled(controllerPort) == 0) {
        return 0;
    }
    old = g_controllerPakState[controllerPort];
    g_controllerPakState[controllerPort] = 0;
    return old;
}

s32 Control_PeekPakChange(s32 controllerPort) {
    if (Control_IsControllerPakEnabled(controllerPort) == 0) {
        return 0;
    }
    return g_controllerPakState[controllerPort];
}

int Control_IsControllerConnected(int controllerPort) {
    return ((u32)g_controllerQueryStatus[controllerPort].errno_ & (u32)IN_CONT_NO_CONTROLLER) == 0U;
}

int Control_IsControllerPakPresent(int controllerPort) {
    return (int)((u32)g_controllerQueryStatus[controllerPort].status & (u32)IN_CONT_CARD_ON);
}

s32 Control_AnyControllerConnected(void) {
    s32 i = 0;
    while (1) {
        if (!Control_IsControllerConnected(i)) {
            i += 1;
            if (i >= IN_PLAYERS) {
                return 0;
            }
        } else {
            return 1;
        }
    }
}

s32 Control_CountConnectedControllers(void) {
    s32 count;
    s32 i;

    count = 0;
    i = 0;
    do {
        if (Control_IsControllerConnected(i)) {
            count += 1;
        }
        i += 1;
    } while (i < IN_PLAYERS);
    return count;
}

s32 Control_FindConnectedControllerPort(s32 connectedOrdinal) {
    s32 connectedCount;
    s32 controllerPort;

    connectedCount = 0;
    controllerPort = 0;
loop_1:
    if (Control_IsControllerConnected(controllerPort)) {
        connectedCount += 1;
    }
    if ((connectedCount - 1) != connectedOrdinal) {
        controllerPort += 1;
        if (controllerPort >= IN_PLAYERS) {
            return -1;
        }
        goto loop_1;
    }
    return controllerPort;
}

s32 Control_IsAnyControllerPakEnabled(void) {
    s32 i = 0;
    while (1) {
        if (g_controllerPakEnabledBytes[i] == 0) {
            i += 1;
            if (i >= IN_PLAYERS) {
                return 0;
            }
        } else {
            return 1;
        }
    }
}

int Control_IsControllerPakEnabled(int controllerPort) {
    return g_controllerPakEnabledBytes[controllerPort];
}

void Control_EnableControllerPak(int controllerPort) {
    g_controllerPakEnabledBytes[controllerPort] = 1;
}

void Control_DisableControllerPak(int controllerPort) {
    g_controllerPakEnabledBytes[controllerPort] = 0;
}

void Control_EnableAllControllerPaks(void) {
    s32 controllerIndex;
    for (controllerIndex = IN_PLAYERS - 1; controllerIndex >= 0; --controllerIndex) {
        g_controllerPakEnabledBytes[controllerIndex] = 1;
    }
}

void Control_DisableAllControllerPaks(void) {
    s32 controllerIndex;
    for (controllerIndex = IN_PLAYERS - 1; controllerIndex >= 0; --controllerIndex) {
        g_controllerPakEnabledBytes[controllerIndex] = 0;
    }
}
