#include "COMMON/RUNTIME_GLOBALS.H"
#include "RENDER/render_controller_input.H"
#include "COMMON/TRIPLE.H"
#include "include_asm.h"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/THREAD_IDENTIFIER_VIEW.H"
#include "TYPES.H"
#include "COMMON/CONTROLLER_READ_IMPORTS.H"
#include "COMMON/CONTROLLER_STATUS.H"
#include "COMMON/FIXED_STEP.H"
#include "input/in_plugin.h"
#include "motech/engine.h"
#include "sys/sys_thread.h"
/* Reads every controller once per frame and folds them into the combined input record g_combinedControllerProfile.
 * State 0 starts a read through the message queue, converts the pads to the four per-player input
 * records (Control_UpdateControllerInput), ORs their button words into the combined record, adds the stick
 * bytes, and rescales the combined sticks by g_controllerInputScale. States 1 and 3 restart or query the
 * controllers, state 2 does nothing. */
extern u8 g_controllerPakFrontendState;
extern ContPad g_controllerPadData[IN_PLAYERS];

/* A pad is assigned to a player in a menu while the game runs, so the ports that answer change after the one status
 * request the cartridge makes at start. Read the status again and let each profile follow it, as the query state does,
 * keeping the profile's mode: a pad that appears in a menu keeps that menu's context. Without it the player count page
 * and the character select see only the ports present at start. */
extern s8 Control_CombineStick(s32 sum);

/* ORs button bits into a signed button word. */
static inline void or_word(s32 *into, s32 bits) {
    *into = (s32)((u32)*into | (u32)bits);
}

static void Control_FollowPortPresence(void) {
    s32 i;

    IN_PadStatusAll(g_controllerQueryStatus);
    for (i = 0; i < IN_PLAYERS; i++) {
        s32 mode = g_controllerProfiles[i].mode;

        Control_RefreshControllerConnection(&g_controllerProfiles[i]);
        g_controllerProfiles[i].mode = mode;
    }
}
void Control_ReadControllerStates(void) {
    ControllerProfile *summary;
    s32 i;

    switch (g_controllerPakFrontendState) {
    case 0:
        IN_PadReadAll((IN_ContPad *)g_controllerPadData);
        Control_FollowPortPresence();
        g_combinedControllerProfile.port = -1;
        g_combinedControllerProfile.connected = 0;
        g_combinedControllerProfile.stickX = 0;
        g_combinedControllerProfile.stickY = 0;
        g_combinedControllerProfile.previousStickX = 0;
        g_combinedControllerProfile.previousStickY = 0;
        g_combinedControllerProfile.buttons = 0;
        g_combinedControllerProfile.previousButtons = 0;
        g_combinedControllerProfile.pressedButtons = 0;
        g_combinedControllerProfile.history[0] = 0;
        g_combinedControllerProfile.history[1] = 0;
        g_combinedControllerProfile.buttonState = 0;
        g_combinedControllerProfile.inputButtons = 0;
        g_combinedControllerProfile.inputPreviousButtons = 0;
        g_combinedControllerProfile.inputHistory[0] = 0;
        g_combinedControllerProfile.inputHistory[1] = 0;
        g_combinedControllerProfile.inputHistory[2] = 0;
        summary = &g_combinedControllerProfile;
        /* Sum in words. A sum in the signed bytes of the record can reverse the direction of two deflected sticks. */
        s32 stickX = 0, stickY = 0, previousStickX = 0, previousStickY = 0;
        for (i = 0; i < IN_PLAYERS; i++) {
            Control_UpdateControllerInput(&g_controllerProfiles[i], g_controllerPadData[i].stick_x, g_controllerPadData[i].stick_y,
                             g_controllerPadData[i].button);
            or_word(&summary->connected, g_controllerProfiles[i].connected);
            stickX += g_controllerProfiles[i].stickX;
            stickY += g_controllerProfiles[i].stickY;
            previousStickX += g_controllerProfiles[i].previousStickX;
            previousStickY += g_controllerProfiles[i].previousStickY;
            or_word(&summary->buttons, g_controllerProfiles[i].buttons);
            summary->pressedButtons |= g_controllerProfiles[i].pressedButtons;
            or_word(&summary->history[0], g_controllerProfiles[i].history[0]);
            or_word(&summary->history[1], g_controllerProfiles[i].history[1]);
            summary->buttonState |= g_controllerProfiles[i].buttonState;
            or_word(&summary->inputButtons, g_controllerProfiles[i].inputButtons);
            or_word(&summary->inputPreviousButtons, g_controllerProfiles[i].inputPreviousButtons);
            or_word(&summary->inputHistory[0], g_controllerProfiles[i].inputHistory[0]);
            or_word(&summary->inputHistory[1], g_controllerProfiles[i].inputHistory[1]);
            or_word(&summary->inputHistory[2], g_controllerProfiles[i].inputHistory[2]);
        }
        summary->stickX = Control_CombineStick(stickX);
        summary->stickY = Control_CombineStick(stickY);
        summary->previousStickX = Control_CombineStick(previousStickX);
        summary->previousStickY = Control_CombineStick(previousStickY);
        break;
    case 1:
        IN_PadStatusAll(g_controllerQueryStatus);
        for (i = 0; i < IN_PLAYERS; i++) {
            Control_RefreshControllerConnection(&g_controllerProfiles[i]);
        }
        break;
    case 2:
        break;
    case 3:
        IN_PadStatusAll(g_controllerQueryStatus);
        break;
    default:
        break;
    }
}

/* Polls the controller paks when they are enabled: after Rumble_RecycleFinishedEffectNodes it tries to take the pak lock
 * g_controllerReadLock without blocking and, holding it, refreshes the four pak entries through Control_UpdateControllerRumble and
 * advances the pak state (state 0 moves to state 1, the status query, once Control_IsAnyControllerPakEnabled detects a
 * pak; states 1 to 3 reset to 0), then releases the lock. */

extern u8 g_controllerInputReady;


extern void Control_UpdateControllerRumble(ControllerProfile *);

void Control_PollControllerPaks(void) {
    s32 locked;
    s32 i;

    if (g_controllerInputReady != 0) {
        Rumble_RecycleFinishedEffectNodes(&g_controllerRumblePool);
        bool expected = false;
        locked = atomic_compare_exchange_strong(&g_controllerReadLock, &expected, true);
        if (locked) {
            g_controllerAudioThreadId = (s32)Sys_ThreadCurrent();
        }
        if (locked) {
            Control_ReadControllerStates();
            for (i = 0; i < IN_PLAYERS; i++) {
                Control_UpdateControllerRumble(&g_controllerProfiles[i]);
            }
            switch (g_controllerPakFrontendState) {
            case 0:
                if (Control_IsAnyControllerPakEnabled() != 0) {
                    g_controllerPakFrontendState = 1;
                }
                break;
            case 1:
            case 2:
            case 3:
                g_controllerPakFrontendState = 0;
                break;
            default:
                break;
            }
            g_controllerAudioThreadId = -1;
            atomic_store(&g_controllerReadLock, false);
        }
    }
}

/* Updates the state of every controller port: a port whose device is gone clears all three flags; a port whose device responds is marked ready, turning a pending reconnection into a reconnect event; a ready port that stops responding is marked pending. */


void Control_TrackControllerPakChanges(void)
{
    s32 i;

    for (i = 0; i < IN_PLAYERS; i++) {
        if (Control_IsControllerPakEnabled(i) != 0) {
            if (Control_IsControllerPakPresent(i) != 0) {
                g_controllerPakProbePending[i] = 1;
                if (g_controllerPakReinitializePending[i] != 0) {
                    g_controllerPakState[i] = 1;
                    g_controllerPakReinitializePending[i] = 0;
                }
            } else if (g_controllerPakProbePending[i] != 0) {
                g_controllerPakReinitializePending[i] = 1;
            }
        } else {
            g_controllerPakState[i] = 0;
            g_controllerPakReinitializePending[i] = 0;
            g_controllerPakProbePending[i] = 0;
        }
    }
}

extern s32 Rumble_InitPoolNodes(void *effectPool, void *nodeStorage, s32 nodeCount);


void Control_RefreshControllerConnection(ControllerProfile *profile) {
    s32 type;
    s32 bit;
    s32 bit2;
    s32 i;

    type = (s32)profile->port;
    bit = Control_IsControllerConnected(type);
    if (bit != 0 && profile->connected == 0) {
        i = 0;
        profile->connected = 0;
        profile->pakActive = 0;
        profile->mode = 0;
        profile->reset = 0;
        profile->position = (CVector3){0.0f, 0.0f, 0.0f};
        profile->stickX = 0;
        profile->stickY = 0;
        profile->previousStickX = 0;
        profile->previousStickY = 0;
        profile->inputPreviousButtons = 0;
        profile->inputButtons = 0;
        profile->inputHistory[0] = 0;
        profile->inputHistory[1] = 0;
        profile->inputHistory[2] = 0;
        do {
            profile->buttonHistory[i].taps = 0;
            profile->buttonHistory[i].age = 0;
            profile->buttonHistory[i].repeat = 48;
            profile->buttonHistory[i].held = 0;
            i += 1;
        } while (i < 32);
        bit2 = Control_IsControllerConnected(type);
        profile->pakAmount = 0;
        profile->pakTimer = 0;
        profile->connected = bit2;
        Rumble_InitPoolNodes(&profile->effectPool, &profile->effectNodes, 3);
    }
    profile->connected = bit;
}

/* The buttons whose history a pad keeps: the 16 of the pad and the 4 directions of its stick. */
static constexpr u32 CONTROL_HISTORY_BUTTONS = 20U;

/**
 * Gives how many counts of the button history a read of a pad passes. The history counts sixtieths of a second, so a double
 * tap, a short hold and the repeat of a held button take as long at any tick rate.
 * @param port The port that was read, one of IN_PLAYERS.
 * @return The counts, 1 for each read at 60 ticks a second.
 */
static s32 historyCounts(s32 port) {
    static const double counts_per_second = 60.0;
    static const double slack = 1e-6; /* a sum of equal ticks can round to just short of a count */
    static double owed[IN_PLAYERS];
    owed[port] += g_tickSeconds * counts_per_second;
    const s32 counts = (s32)(owed[port] + slack);
    owed[port] -= counts;
    return counts;
}

/* The directions of a deflected stick, as button bits above the 16 of the pad. */
static u32 stick_buttons(s8 x, s8 y) {
    u32 buttons = 0U;
    if (x < -30) buttons |= 0x20000U;
    else if (x > 30) buttons |= 0x40000U;
    if (y < -30) buttons |= 0x80000U;
    else if (y > 30) buttons |= 0x10000U;
    return buttons;
}

/* Takes the dead zone of three counts out of one axis. */
static s8 without_dead_zone(s8 axis) {
    if (axis > 0) {
        const s8 moved = (s8)(axis - 3);
        return moved < 0 ? 0 : moved;
    }
    const s8 moved = (s8)(axis + 3);
    return moved > 0 ? 0 : moved;
}

/* Holds one axis within the reach of the stick. */
static s8 within_reach(s8 axis) {
    if (axis < -80) return -80;
    return axis > 80 ? 80 : axis;
}

/* A press: a second one soon after the first is a double tap. */
static void record_press(ControllerProfile *state, ControllerButtonHistory *button, u32 mask) {
    if ((s8)button->age >= 30) {
        button->taps = 1;
        button->age = 0;
        return;
    }
    button->age = 0;
    button->taps++;
    if (button->taps > 1) {
        or_word(&state->inputHistory[1], (s32)mask);
        button->taps = 0;
    }
}

/* A button still down grows older as held and repeats. */
static void record_held(ControllerProfile *state, ControllerButtonHistory *button, u32 mask, s32 counts) {
    for (s32 count = 0; count < counts; count++) {
        if ((s8)button->held >= 0) button->held += 2;
        button->repeat--;
        if ((s8)button->repeat < 0) {
            button->repeat += 5;
            or_word(&state->inputHistory[2], (s32)mask);
        }
    }
}

/* A button that is up: one let go after a short hold was tapped. */
static void record_up(ControllerProfile *state, ControllerButtonHistory *button, u32 mask) {
    if ((u8)button->held < 17 && ((u32)state->inputPreviousButtons & mask) != 0U) {
        or_word(&state->inputHistory[0], (s32)mask);
    }
    button->held = 0;
    state->inputHistory[2] = (s32)((u32)state->inputHistory[2] & ~mask);
    button->repeat = 48;
}

/* Moves the history of the 20 buttons of a pad on by the counts of this read. */
static void record_history(ControllerProfile *state, u32 buttons, u32 pressed, s32 counts) {
    for (u32 bit = 0U; bit < CONTROL_HISTORY_BUTTONS; bit++) {
        ControllerButtonHistory *button = &state->buttonHistory[bit];
        const u32 mask = 1U << bit;
        if ((pressed & mask) != 0U) record_press(state, button, mask);
        for (s32 count = 0; count < counts && (s8)button->age < 30; count++) button->age++;
        if ((buttons & mask) != 0U) {
            record_held(state, button, mask, counts);
        } else {
            record_up(state, button, mask);
        }
    }
}

void Control_UpdateControllerInput(ControllerProfile *state, s8 x, s8 y, u32 buttons) {
    if (state->connected == 0) return;
    buttons = (buttons & 0xFFFFU) | stick_buttons(x, y);
    const u32 old = (u32)state->inputButtons;
    state->stickX = within_reach(without_dead_zone(x));
    state->stickY = within_reach(without_dead_zone(y));
    state->inputButtons = (s32)buttons;
    state->inputPreviousButtons = (s32)old;
    const u32 pressed = (old ^ buttons) & buttons;
    Control_RecordButtons(state, old, buttons);
    or_word(&state->inputHistory[2], (s32)pressed);
    const s32 counts = historyCounts(state->port); /* the record above refused a port out of range */
    record_history(state, buttons, pressed, counts);
}
