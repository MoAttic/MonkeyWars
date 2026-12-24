/* SPDX-License-Identifier: GPL-3.0-or-later */
/* START opens the pause menu wherever the player stands. The pause menu keeps the mode of every controller port and
 * gives each port its own mode back on resume. A restore that runs past the last port writes over the refresh rate the
 * frame time is divided by, and the first resumed frame then builds a camera projection that is not finite. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/FRAMETIMING_RATE.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern void Control_SaveControllerSetup(void);
extern void Control_RestoreControllerSetup(void);
extern void Control_UpdateControllerInput(ControllerProfile *state, s8 x, s8 y, u32 buttons);
extern void Control_CommitProfileInput(void *controllerProfile);
extern int Control_IsStartPressed(ControllerProfile *profile);
extern void ContPad_InitControllerInput(void *input, void *attributes);
extern void ContPad_PlaceController(void *input, CVector3 position);

enum { PORTS = 4, PAD_START = 0x1000 };

/** Pauses and resumes with the given port modes, and checks each port and the frame time after it. */
static void check_resume(const s32 modes[PORTS])
{
    f32 display[2] = {0.0f, 60.0f};
    memcpy(g_displayedFramebufferAndRefreshRate, display, sizeof display);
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
    Test_Check(memcmp(g_displayedFramebufferAndRefreshRate, display, sizeof display) == 0,
               "the resume leaves the refresh rate alone");
    Test_Check(isfinite(Game_FrameElapsedUnits(2, g_displayedFramebufferAndRefreshRate[1])),
               "the first resumed frame has a finite length");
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
    Test_Check(memcmp(&pad.position, &place, sizeof place) == 0, "the pad knows where its player stands");
    Test_Check(pad.inputPreviousButtons == 0 && pad.inputButtons == 0 && pad.inputPressedButtons == 0,
               "the place leaves the buttons alone");
    Control_UpdateControllerInput(&pad, 0, 0, PAD_START);
    Control_CommitProfileInput(&pad);
    Test_Check(Control_IsStartPressed(&pad) != 0, "START is seen as a new press");
}

int main(void)
{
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
