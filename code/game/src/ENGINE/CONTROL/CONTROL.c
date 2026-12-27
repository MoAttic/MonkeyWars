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
extern float g_controllerInputScale;
#include "TYPES.H"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "input/in_pfs.h"
#include "input/in_plugin.h"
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

void Control_UpdateControllerRumble(ControllerProfile *profile) {
    if (!profile->pakActive) return;
    if (!profile->mode || g_gameSession.clockPaused || g_world.frozen || g_gameSession.target != 13) {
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
        Sys_Log("rumble: the motor request was refused");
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
    profile->inputPressedButtons = 0U;
    profile->inputHistory[0] = profile->inputHistory[1] = profile->inputHistory[2] = 0;
}

void Control_CommitControllerInputs(void) {
    s32 i;
    ControllerProfile *p;

    if (g_controllerInputReady != 0) {
        static unsigned committed_context;
        const unsigned context = (unsigned)(UI_ScreenTop(UI_LAYER_MENU) + 1);
        const int changed_context = context != committed_context;
        int x = 0, y = 0;
        committed_context = context;
        i = 0;
        p = g_controllerProfiles;
        for (; i < 4; i++, p += 1) {
            if (changed_context || !p->connected) Control_ClearInputSample(p);
            Control_CommitProfileInput(p);
        if (changed_context) Control_ClearInputSample(&g_combinedControllerProfile);
            x += p->previousStickX;
            y += p->previousStickY;
        }
        /* The cartridge sums into signed bytes before scaling. Sum in wide
           locals so two deflected sticks cannot reverse the combined direction. */
        g_combinedControllerProfile.stickX = Control_CombineStick(x);
        g_combinedControllerProfile.stickY = Control_CombineStick(y);
        Control_CommitProfileInput(&g_combinedControllerProfile);
    }
}

/** Hands the pad samples since the last game frame to the game frame and starts the next collection.
 *
 * The Nintendo 64 collects every press between two game frames but keeps the held buttons of the last sample only. A press
 * let go before that sample is then pressed and not held, and a trigger, which reads the held buttons, misses it. A button
 * pressed since the last game frame therefore counts as held in this one, and is let go in the next unless it is still
 * down. */
void Control_CommitProfileInput(void *controllerProfile) {
    ControllerProfile *o = controllerProfile;
    s8 t_c4;
    s8 t_c5;
    s32 t_b0;
    s32 t_18;
    u32 t_1c;
    s32 t_20;
    s32 t_24;
    s32 t_28;

    t_c4 = o->stickX;
    t_c5 = o->stickY;
    t_b0 = o->buttons;
    t_18 = o->inputButtons;
    t_1c = o->inputPressedButtons;
    t_20 = o->inputHistory[0];
    t_24 = o->inputHistory[1];
    t_28 = o->inputHistory[2];
    o->inputPressedButtons = 0;
    o->inputHistory[0] = 0;
    o->inputHistory[1] = 0;
    o->inputHistory[2] = 0;
    o->previousStickX = t_c4;
    o->previousStickY = t_c5;
    o->previousButtons = t_b0;
    o->buttons = (s32)((u32)t_18 | t_1c);
    o->pressedButtons = t_1c;
    o->history[0] = t_20;
    o->history[1] = t_24;
    o->buttonState = t_28;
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
            if (i >= 4) {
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
    } while (i < 4);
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
        if (controllerPort >= 4) {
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
            if (i >= 4) {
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
    for (controllerIndex = 3; controllerIndex >= 0; --controllerIndex) {
        g_controllerPakEnabledBytes[controllerIndex] = 1;
    }
}

void Control_DisableAllControllerPaks(void) {
    s32 controllerIndex;
    for (controllerIndex = 3; controllerIndex >= 0; --controllerIndex) {
        g_controllerPakEnabledBytes[controllerIndex] = 0;
    }
}
