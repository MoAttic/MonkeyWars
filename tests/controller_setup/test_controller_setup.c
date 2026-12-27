/* SPDX-License-Identifier: GPL-3.0-or-later */
/* START opens the pause menu wherever the player stands. The pause menu keeps the mode of every controller port and
 * gives each port its own mode back on resume. A click of any length reaches the game at every host rate. */
#include "COMMON/FIXED_STEP.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "test_check.h"

#include <stdint.h>
#include <string.h>

extern void Control_SaveControllerSetup(void);
extern void Control_RestoreControllerSetup(void);
extern void Control_UpdateControllerInput(ControllerProfile *state, s8 x, s8 y, u32 buttons);
extern void Control_CommitProfileInput(void *controllerProfile);
extern int Control_IsStartPressed(ControllerProfile *profile);
extern void Control_CommitControllerInputs(void);
extern u8 g_controllerInputReady;
extern void ContPad_InitControllerInput(void *input, void *attributes);
extern void ContPad_PlaceController(void *input, CVector3 position);

enum { PORTS = 4, PAD_START = 0x1000 };

/** Pauses and resumes with the given port modes, and checks each port after it. */
static void check_resume(const s32 modes[PORTS])
{
    for (int port = 0; port < PORTS; port++)
        g_controllerProfiles[port].mode = modes[port];

    Control_SaveControllerSetup();
    Test_Check(g_controllerSetupSaved == 1, "the pause keeps the setup");
    for (int port = 0; port < PORTS; port++)
        g_controllerProfiles[port].mode = 0;

    Control_RestoreControllerSetup();
    Test_Check(g_controllerSetupSaved == 0, "the resume uses the kept setup up");
    for (int port = 0; port < PORTS; port++)
        Test_Check(g_controllerProfiles[port].mode == modes[port], "every port has its own mode back");
}

/** Presses START on a pad whose player stands at a place, and checks that the game sees the press. */
static void check_start_at(CVector3 place)
{
    static ControllerProfile pad;
    Shared_Input input;
    memset(&pad, 0, sizeof pad);
    pad.connected = 1;
    ContPad_InitControllerInput(&input, &pad);
    ContPad_PlaceController(&input, place);
    Test_Check(pad.position.x == place.x && pad.position.y == place.y && pad.position.z == place.z,
               "the pad knows where its player stands");
    Test_Check(pad.inputPreviousButtons == 0 && pad.inputButtons == 0, "the place leaves the buttons alone");
    Control_UpdateControllerInput(&pad, 0, 0, PAD_START);
    Control_CommitProfileInput(&pad);
    Test_Check(Control_IsStartPressed(&pad) != 0, "START is seen as a new press");
}

/** A held START is one press, a pad that is not plugged in gives none, and a stick at its extremes presses nothing. */
static void check_hostile_pad(void)
{
    static ControllerProfile pad;
    Shared_Input input;
    memset(&pad, 0, sizeof pad);
    pad.connected = 1;
    ContPad_InitControllerInput(&input, &pad);
    Control_UpdateControllerInput(&pad, 0, 0, PAD_START);
    Control_CommitProfileInput(&pad);
    Control_UpdateControllerInput(&pad, 0, 0, PAD_START);
    Control_CommitProfileInput(&pad);
    Test_Check(Control_IsStartPressed(&pad) == 0, "a held START is no new press");

    Control_UpdateControllerInput(&pad, INT8_MIN, INT8_MAX, 0);
    Control_CommitProfileInput(&pad);
    Test_Check(Control_IsStartPressed(&pad) == 0, "a stick at its extremes is not START");

    memset(&pad, 0, sizeof pad);
    Control_UpdateControllerInput(&pad, 0, 0, UINT32_MAX);
    Control_CommitProfileInput(&pad);
    Test_Check(Control_IsStartPressed(&pad) == 0, "a pad that is not plugged in presses nothing");
}

/** What the game frames of one click saw of its button. */
typedef struct Click {
    int pressed, down, navigated; /* frames that saw a new press, the button down and a step of a menu */
} Click;

/** Plays one click against a host rate. The host hands the pad to the 60 Hz steps of its frame, a click inside one frame
 * for one step, and every second step commits a game frame. */
static Click play_click(int hz, int64_t down_us, int64_t up_us, u32 button)
{
    static ControllerProfile pad;
    Click seen = {0};
    uint32_t since = 0;
    int64_t steps = 0, last = -1;
    bool waiting = false;
    memset(&pad, 0, sizeof pad);
    pad.connected = 1;
    for (int64_t host = 1; host <= hz / 4; ++host) {
        const int64_t now = host * 1000000 / hz;
        const bool held = down_us <= now && now < up_us;
        waiting = waiting || (last < down_us && down_us <= now);
        last = now;
        for (; steps < host * (int64_t)GAME_TICK_HZ / hz; ++steps) {
            Control_UpdateControllerInput(&pad, 0, 0, held || waiting ? button : 0U);
            waiting = false;
            if (!Game_StepFrame(&since)) continue;
            Control_CommitProfileInput(&pad);
            seen.pressed += (pad.pressedButtons & button) != 0U;
            seen.down += ((u32)pad.buttons & button) != 0U;
            seen.navigated += (pad.buttonState & button) != 0U;
        }
    }
    Test_Check(pad.buttons == 0, "a button let go is up in the end");
    return seen;
}

/** A click shorter than a game frame is one press at any host rate and in any part of a frame, and is down with it. */
static void check_short_clicks(void)
{
    static const int rates[] = {30, 60, 144, 165, 240, 1000};
    static const int lengths_ms[] = {1, 8, 16, 25, 32};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r)
        for (size_t l = 0; l < sizeof lengths_ms / sizeof lengths_ms[0]; ++l)
            for (int64_t down = 40000; down < 80000; down += 1700) {
                const Click seen = play_click(rates[r], down, down + (int64_t)lengths_ms[l] * 1000, 0x2000U);
                Test_Check(seen.pressed == 1, "a short click is one press");
                Test_Check(seen.down >= 1 && seen.down <= 2, "a short click is down where it is pressed");
                Test_Check(seen.navigated >= 1, "a short click steps a menu");
            }
}

/** A tap between two game frames reaches the port and the record of all ports once. A pad pulled out drops the presses that
 * wait, and a button down when it comes back is a new press. */
static void check_port_windows(void)
{
    const u8 ready = g_controllerInputReady;
    ControllerProfile *pad = &g_controllerProfiles[1];
    g_controllerInputReady = 1;
    for (int port = 0; port < PORTS; port++) {
        memset(&g_controllerProfiles[port], 0, sizeof g_controllerProfiles[port]);
        g_controllerProfiles[port].port = (s8)port;
    }
    pad->connected = 1;
    Control_CommitControllerInputs();
    Control_UpdateControllerInput(pad, 0, 0, PAD_START);
    Control_UpdateControllerInput(pad, 0, 0, 0);
    Control_CommitControllerInputs();
    Test_Check(pad->pressedButtons == PAD_START && pad->buttons == PAD_START, "a tap between two frames is down in one");
    Test_Check(g_combinedControllerProfile.pressedButtons == PAD_START && g_combinedControllerProfile.buttons == PAD_START,
               "the record of all ports has it too");
    Control_CommitControllerInputs();
    Test_Check(pad->pressedButtons == 0 && pad->buttons == 0 && g_combinedControllerProfile.buttons == 0, "and in no other");
    Control_UpdateControllerInput(pad, 0, 0, PAD_START);
    pad->connected = 0;
    Control_CommitControllerInputs();
    Test_Check(pad->pressedButtons == 0 && pad->buttons == 0, "a pad pulled out presses nothing");
    pad->connected = 1;
    Control_UpdateControllerInput(pad, 0, 0, PAD_START);
    Control_CommitControllerInputs();
    Test_Check(pad->pressedButtons == PAD_START, "a button down on a pad that came back is a new press");
    pad->connected = 0;
    Control_CommitControllerInputs();
    g_controllerInputReady = ready;
}

int main(void)
{
    check_short_clicks();
    check_port_windows();
    check_hostile_pad();
    /* The bits of -1228.8 hold the START bit, so a place written over the buttons would hide the press. */
    check_start_at((CVector3){0.0f, 0.0f, 0.0f});
    check_start_at((CVector3){-1228.8f, -1228.8f, -1228.8f});

    check_resume((const s32[PORTS]){1, 2, 3, 4});
    check_resume((const s32[PORTS]){1, 0, 0, 0});
    check_resume((const s32[PORTS]){1, 1, 1, 1});
    check_resume((const s32[PORTS]){0, 0, 0, 0});

    /* A resume with no pause before it restores nothing. */
    g_controllerProfiles[0].mode = 7;
    Control_RestoreControllerSetup();
    Test_Check(g_controllerProfiles[0].mode == 7, "a resume with nothing kept changes no port");
    puts("controller_setup: ok");
    return 0;
}
