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
#include "n64c_guest_os.h"
#if RAGE_NATIVE_SETTINGS
extern float g_controllerInputScale;
extern unsigned n64c_menu_input_serial(void);
extern int n64c_cont_rumble_level(int channel, float level);
#endif
#include "TYPES.H"
#include "n64c_guest_os.h"

/* 80263760_6.CPP */
extern void Rumble_FreeAllPoolNodes(s32 *);
extern void n64c_cont_consume_buttons(int port, u16 buttons);

#if defined(VERSION_EU)
#elif defined(VERSION_EU_X) || defined(VERSION_US_REV1)
extern unsigned int Control_StartMotorEuX(void *motorContext);
#elif defined(VERSION_US)
extern unsigned int osMotorStart(void *motorContext);
#else
extern unsigned int osMotorStart(void *motorContext);
#endif
#if defined(VERSION_EU)

#elif defined(VERSION_EU_X) || defined(VERSION_US_REV1)

#elif defined(VERSION_US)

#else

#endif

void Control_UpdateControllerRumble(ControllerRumbleView *profile) {
    void *object;
    s32 *global;
    f32 first;

    if (profile->active != 0) {
        if (profile->state == 0) {
            goto reset;
        }
        global = &g_gameSession.clockPaused;
        if ((*global != 0) || (g_world.frozen != 0) || (global[-6] != 13)) {
reset:
            profile->amount = 0.0f;
            Rumble_FreeAllPoolNodes(profile->object);
        } else {
            object = profile->object;
            Rumble_RecycleFinishedEffectNodes(object);
            {
                /* x, y and z hold f32 bits: the position goes by value as the CVector3 the callee takes in XMM registers. */
                CVector3 at;
                CVector3 origin = {0.0f, 0.0f, 0.0f};
                __builtin_memcpy(&at, &profile->x, sizeof(at));
                first = Rumble_GetSpatialEffectLevel(&g_controllerRumblePool, at);
                profile->amount = first + Rumble_GetSpatialEffectLevel(object, origin);
            }
#line 67
        }
        if (profile->active != 0) {
#if RAGE_NATIVE_SETTINGS
            {
                f32 level = 0.0f;
                if (profile->amount != 0.0f) {
                    profile->timer += profile->amount;
                    if (profile->timer >= g_controllerRumbleUpdateInterval) {
                        profile->timer -= g_controllerRumbleUpdateInterval;
                    }
                    if (g_controllerRumbleUpdateInterval > 0.0f) {
                        level = profile->amount / g_controllerRumbleUpdateInterval;
                    }
                }
                n64c_cont_rumble_level(((OSPfs *)profile->status)->channel, level);
                return;
            }
#endif
            if (profile->amount != 0.0f) {
                profile->timer += profile->amount;
                if (profile->timer >= g_controllerRumbleUpdateInterval) {
                    profile->timer -= g_controllerRumbleUpdateInterval;

#if defined(VERSION_EU)
Control_StartMotorEu
#elif defined(VERSION_EU_X) || defined(VERSION_US_REV1)
Control_StartMotorEuX
#elif defined(VERSION_US)
osMotorStart
#else
osMotorStart
#endif
((void *)profile->status);
                    return;
                }
            }

#if defined(VERSION_EU)
Control_StopMotorEu
#elif defined(VERSION_EU_X) || defined(VERSION_US_REV1)
#if defined(VERSION_EU) || defined(VERSION_US)
Control_StopMotorEuX
#elif defined(VERSION_EU_X) || defined(VERSION_US_REV1)
((unsigned int (*)(void *))Control_StopMotorEuX)
#endif
#elif defined(VERSION_US)
#if defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US_REV1)
osMotorStop
#elif defined(VERSION_US)
((unsigned int (*)(void *))osMotorStop)
#endif
#else
#if defined(VERSION_DE)
((unsigned int (*)(void *))Control_StopMotorDe)
#elif defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US) || defined(VERSION_US_REV1)
Control_StopMotorDe
#endif
#endif
((void *)profile->status);
        }
    }
}

/* 80263760_7.CPP */
/* Reinitializes a present controller pak entry under the pak queue lock, resets its counters and label, retries initialization, and releases the lock; an unsigned pointer local and a queue address relative to the adjacent status byte separate address lifetimes and preserve register scheduling. */

extern u8 g_controllerInputReady;

extern s8 g_controllerPakFrontendState;

extern char g_controllerSiMessageQueue;

extern s32 Rumble_InitPoolNodes(void *, void *, s32);

extern s32 osMotorInit(void *, void *, s32);

#if defined(VERSION_EU)

#elif defined(VERSION_EU_X) || defined(VERSION_US_REV1)

#elif defined(VERSION_US)

#else

#endif

extern void Controller_DispatchControllerProfileChanges(void *controllerProfile);

void Control_ResetControllerPak(ControllerProfile *pakProfile) {

#if __SIZEOF_POINTER__ > 4
    u32 address=GUEST_WORD(u32, pakProfile);
    char *o=GUEST_PTR(address, char *);

    if (g_controllerInputReady != 0 && (GUEST_PTR(address, ControllerRumbleView *))->flags != 0) {
#else
#line 141
    u32 address=(u32)pakProfile;
    char *o=(char *)address;

    if (g_controllerInputReady != 0 && ((ControllerRumbleView *)address)->flags != 0) {
#endif
#line 145
        if (osRecvMesg(&g_controllerReadMessageQueue, 0, 1) == 0) {
            g_controllerAudioThreadId = osGetThreadId(0);
        }
        Control_ReadControllerStates();
        g_controllerPakFrontendState = 2;
        ((ControllerRumbleView *)o)->state = 0;
        ((ControllerRumbleView *)o)->amount = 0;
        ((ControllerRumbleView *)o)->timer = 0;
        Rumble_InitPoolNodes(&((ControllerProfile *)o)->effectPool, &((ControllerProfile *)o)->effectNodes, 3);
        osMotorInit(&g_controllerSiMessageQueue, &((ControllerProfile *)o)->pak, pakProfile->port);

#if defined(VERSION_EU)
Control_StopMotorEu
#elif defined(VERSION_EU_X) || defined(VERSION_US_REV1)
#if defined(VERSION_EU) || defined(VERSION_US)
Control_StopMotorEuX
#elif defined(VERSION_EU_X) || defined(VERSION_US_REV1)
((u32 (*)(void *))Control_StopMotorEuX)
#endif
#elif defined(VERSION_US)
#if defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US_REV1)
osMotorStop
#elif defined(VERSION_US)
((u32 (*)(void *))osMotorStop)
#endif
#else
#if defined(VERSION_DE)
((u32 (*)(void *))Control_StopMotorDe)
#elif defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US) || defined(VERSION_US_REV1)
Control_StopMotorDe
#endif
#endif
(((ControllerRumbleView *)o)->status);

#if defined(VERSION_EU)
Control_StopMotorEu
#elif defined(VERSION_EU_X) || defined(VERSION_US_REV1)
#if defined(VERSION_EU) || defined(VERSION_US)
Control_StopMotorEuX
#elif defined(VERSION_EU_X) || defined(VERSION_US_REV1)
((u32 (*)(void *))Control_StopMotorEuX)
#endif
#elif defined(VERSION_US)
#if defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US_REV1)
osMotorStop
#elif defined(VERSION_US)
((u32 (*)(void *))osMotorStop)
#endif
#else
#if defined(VERSION_DE)
((u32 (*)(void *))Control_StopMotorDe)
#elif defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US) || defined(VERSION_US_REV1)
Control_StopMotorDe
#endif
#endif
(((ControllerRumbleView *)o)->status);
        if (osMotorInit(&g_controllerSiMessageQueue, &((ControllerProfile *)o)->pak, pakProfile->port) == 0) {
            ((ControllerRumbleView *)o)->active = 1;
        }
        g_controllerPakFrontendState = 2;
        g_controllerAudioThreadId = -1;
        osSendMesg(&((PakQueueState *)&g_controllerPakFrontendState)->queue, 0, 1);
    }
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

#if RAGE_NATIVE_SETTINGS
static void Control_ClearInputSample(ControllerProfile *profile) {
    profile->stickX = profile->stickY = 0;
    profile->inputButtons = profile->inputPreviousButtons = profile->inputPressedButtons = 0;
    profile->inputHistory[0] = profile->inputHistory[1] = profile->inputHistory[2] = 0;
}
#endif

void Control_CommitControllerInputs(void) {
    s32 i;
    ControllerProfile *p;
    s32 frontendActive;
    s32 one;

    if (g_controllerInputReady != 0) {
#if RAGE_NATIVE_SETTINGS
        static unsigned committed_context;
        const unsigned context = n64c_menu_input_serial();
        const int changed_context = context != committed_context;
        int x = 0, y = 0;
        committed_context = context;
#endif
        i = 0;
        one = 1;
        p = g_controllerProfiles;
        for (; i < 4; i++, p += 1) {
#if RAGE_NATIVE_SETTINGS
            if (changed_context || !p->connected) Control_ClearInputSample(p);
#endif
            Control_CommitProfileInput(p);
#if RAGE_NATIVE_SETTINGS
        if (changed_context) Control_ClearInputSample(&g_combinedControllerProfile);
            x += p->previousStickX;
            y += p->previousStickY;
#endif
            if (p->connected != 0) {
                n64c_cont_consume_buttons(i, (u16)p->buttons);
            }
            frontendActive = Tsmos_IsFrontendActive();
            if (frontendActive != one) {
                continue;
            }
            if (Tsmos_IsControllerStateActive() != frontendActive) {
                continue;
            }
            Controller_DispatchControllerProfileChanges(p);
        }
#if RAGE_NATIVE_SETTINGS
        /* The cartridge sums into signed bytes before scaling. Sum in wide
           locals so two deflected sticks cannot reverse the combined direction. */
        x = (int)(x * g_controllerInputScale);
        y = (int)(y * g_controllerInputScale);
        g_combinedControllerProfile.stickX = x < -80 ? -80 : x > 80 ? 80 : x;
        g_combinedControllerProfile.stickY = y < -80 ? -80 : y > 80 ? 80 : y;
#endif
        Control_CommitProfileInput(&g_combinedControllerProfile);
    }
}

/** Shift the trailing state-history slots down and clear the newest slot. */
void Control_CommitProfileInput(void *controllerProfile) {
    ControllerProfile *o = controllerProfile;
#if RAGE_NATIVE_SETTINGS
    s8 t_c4;
    s8 t_c5;
#else
    u8 t_c4;
    u8 t_c5;
#endif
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

s32 Control_AcquireControllerLock(s32 block) {

    s32 result;

    result = osRecvMesg(&g_controllerReadMessageQueue, 0, block) == 0;
    if (result != 0) {
        g_controllerAudioThreadId = osGetThreadId(0);
    }
    return result;
}

void Control_ReleasePakLock(void) {

    g_controllerAudioThreadId = -1;
    osSendMesg(&g_controllerReadMessageQueue, 0, 1);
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
    return ((g_controllerReadStatusBytes[controllerPort * 4] >> 3) ^ 1) & 1;
}

int Control_IsControllerPakPresent(int controllerPort) {
    return g_controllerPakStatusBytes[controllerPort * 4] & 1;
}

s32 Control_AnyControllerConnected(void) {
    s32 i = 0;
    while (1) {
        if (!(((g_controllerReadStatusBytes[i * 4] >> 3) ^ 1) & 1)) {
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
        if (((g_controllerReadStatusBytes[i * 4] >> 3) ^ 1) & 1) {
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
    if (((g_controllerReadStatusBytes[controllerPort * 4] >> 3) ^ 1) & 1) {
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
