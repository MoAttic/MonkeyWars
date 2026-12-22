#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LONE/CONTROLLER_RUMBLE_POOL.H"
#include "COMMON/WORLD.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ACTORRECAT5E0.H"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/THREAD_IDENTIFIER_VIEW.H"
extern float g_controllerInputScale;
extern unsigned UI_MenuInputSerial(void);
#include "TYPES.H"
#include "input/in_pfs.h"
#include "input/in_plugin.h"
#include "sys/sys_public.h"
#include "sys/sys_thread.h"

/* 80263760_6.CPP */
extern void Rumble_FreeAllPoolNodes(void *);

/* The rumble motor runs for this long after each tick that asks for it, so a lost tick lets it stop by itself. */
enum { CONTROL_RUMBLE_MILLISECONDS = 100 };

void Control_UpdateControllerRumble(ControllerProfile *profile) {
    if (!profile->pakActive) return;
    if (!profile->mode || g_gameSession.clockPaused || g_world.frozen || g_gameSession.target != 13) {
        profile->pakAmount = 0.0f;
        Rumble_FreeAllPoolNodes(&profile->effectPool);
    } else {
        CVector3 at;
        CVector3 origin = {0.0f, 0.0f, 0.0f};
        __builtin_memcpy(&at, &profile->reservedWordA, sizeof(at));
        Rumble_RecycleFinishedEffectNodes(&profile->effectPool);
        profile->pakAmount = Rumble_GetSpatialEffectLevel(&g_controllerRumblePool, at)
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
    const int status = IN_Rumble(profile->port, level > 1.0f ? 1.0f : level,
                                 level > 0.0f ? CONTROL_RUMBLE_MILLISECONDS : 0u);
    if (status != MOTECH_OK && status != MOTECH_ERR_UNSUPPORTED && status != MOTECH_ERR_NOT_FOUND) {
        Sys_Log("rumble: the motor request was refused");
    }
}

extern u8 g_controllerInputReady;

extern s8 g_controllerPakFrontendState;

extern void Rumble_InitPoolNodes(void *, void *, s32);

extern void Controller_DispatchControllerProfileChanges(void *controllerProfile);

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
int Control_IsStartPressed(Shared_Effect *object) {
    int flags = object->state & 0x1000;
    return flags != 0;
}

int Control_IsStartButtonSet(Shared_Effect *effect) {
    int flag = effect->state & 0x1000;
    return flag != 0;
}

/** Return the high bit of the byte at object offset 0xB6. */
unsigned int Control_IsAButtonPressed(struct ControllerProfile *profile) {
    return ((u8)(profile->pressedButtons >> 8)) >> 7;
}

/** Report whether any of the selected object flag bytes are set. */
int Control_IsLeftPressed(struct ControllerProfile *object) {
    return (object->buttonState & 0x20202) != 0;
}

/** Report whether any selected status bit is set. */
int Control_IsRightPressed(struct ControllerProfile *object) {
    return (object->buttonState & 0x40101) != 0;
}

int Control_IsNavUp(void *controllerProfile) {
    ControllerProfile *profile = controllerProfile;
    int flag = profile->buttonState & 0x10808;
    return flag != 0;
}

int Control_IsNavDown(void *controllerProfile) {
    ControllerProfile *profile = controllerProfile;
    int flag = profile->buttonState & 0x80404;
    return flag != 0;
}

int Control_IsButtonBSet(Shared_Effect *effect) {
    int flag = effect->state & 0x4000;
    return flag != 0;
}

int Control_IsButtonAPressed(struct ControllerProfile *controllerProfile) {
    return ((u8)(controllerProfile->pressedButtons >> 8)) >> 7;
}

static void Control_ClearInputSample(ControllerProfile *profile) {
    profile->stickX = profile->stickY = 0;
    profile->inputButtons = profile->inputPreviousButtons = profile->inputPressedButtons = 0;
    profile->inputHistory[0] = profile->inputHistory[1] = profile->inputHistory[2] = 0;
}

void Control_CommitControllerInputs(void) {
    s32 i;
    ControllerProfile *p;
    s32 frontendActive;
    s32 one;

    if (g_controllerInputReady != 0) {
        static unsigned committed_context;
        const unsigned context = UI_MenuInputSerial();
        const int changed_context = context != committed_context;
        int x = 0, y = 0;
        committed_context = context;
        i = 0;
        one = 1;
        p = g_controllerProfiles;
        for (; i < 4; i++, p += 1) {
            if (changed_context || !p->connected) Control_ClearInputSample(p);
            Control_CommitProfileInput(p);
        if (changed_context) Control_ClearInputSample(&g_combinedControllerProfile);
            x += p->previousStickX;
            y += p->previousStickY;
            frontendActive = Tsmos_IsFrontendActive();
            if (frontendActive != one) {
                continue;
            }
            if (Tsmos_IsControllerStateActive() != frontendActive) {
                continue;
            }
            Controller_DispatchControllerProfileChanges(p);
        }
        /* The cartridge sums into signed bytes before scaling. Sum in wide
           locals so two deflected sticks cannot reverse the combined direction. */
        x = (int)(x * g_controllerInputScale);
        y = (int)(y * g_controllerInputScale);
        g_combinedControllerProfile.stickX = x < -80 ? -80 : x > 80 ? 80 : x;
        g_combinedControllerProfile.stickY = y < -80 ? -80 : y > 80 ? 80 : y;
        Control_CommitProfileInput(&g_combinedControllerProfile);
    }
}

/** Shift the trailing state-history slots down and clear the newest slot. */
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
    o->buttons = t_18;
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
    return ((g_controllerQueryStatus[controllerPort * 4 + 3] >> 3) ^ 1) & 1;
}

int Control_IsControllerPakPresent(int controllerPort) {
    return g_controllerPakStatusBytes[controllerPort * 4] & 1;
}

s32 Control_AnyControllerConnected(void) {
    s32 i = 0;
    while (1) {
        if (!(((g_controllerQueryStatus[i * 4 + 3] >> 3) ^ 1) & 1)) {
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
        if (((g_controllerQueryStatus[i * 4 + 3] >> 3) ^ 1) & 1) {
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
    if (((g_controllerQueryStatus[controllerPort * 4 + 3] >> 3) ^ 1) & 1) {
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
