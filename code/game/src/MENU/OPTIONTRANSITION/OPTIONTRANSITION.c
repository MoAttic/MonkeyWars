/**
 * @module The match start notice, screen 25, and the Quickmatch origin of a match.
 *
 * Every entry to the notice (Quickmatch, Trials and Multiplayer) shows the same UI_Scene tree. Accepting it releases the
 * setup scene under it, remembers whether Quickmatch built the match, and starts the configured match.
 */
#include "COMMON/ACCESS_S8_10F.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/MENU_INITIALIZEOPTIONSSCENE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NUMBERPADSCREEN.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "TYPES.H"
#include "audio/s_events.h"
#include "PORT/MENU_WHOOSH_SOUND.H"
#include "motech/status.h"
#include "ui/screens/pause_ids.h"
#include "ui/ui_screen.h"

extern void Tsmos_DeactivateControllerState(void);
extern void ScenarioSetup_ResetSelectionIndicators(void);
extern void Stage_StartConfiguredMatch(void);
extern void CL_QuickMatch_ClearIntroOverlay(void);

/** Set while the notice opens a Quickmatch match, which builds its match from the main menu with no setup scene open. */
static int s_quickmatch_start;

/** Set when the running match was started by Quickmatch, read once by the match exit and cleared by every match start. */
static int s_quickmatch_origin;

/**
 * Marks that the next match start comes from Quickmatch, or clears the mark.
 * @param active Nonzero for Quickmatch.
 */
void Menu_SetQuickmatchOptionsTransition(int active) {
    s_quickmatch_start = active != 0;
}

/**
 * Whether the running match was started by Quickmatch. The pause menu and the results screen read it.
 * @return 1 for a Quickmatch match.
 */
int Menu_IsQuickmatchMatch(void) {
    return s_quickmatch_origin != 0;
}

/**
 * Resolves the screen a match exit opens. Every exit that would open the multiplayer setup (screen 20) goes through here.
 * A Quickmatch match returns to the main menu and clears its origin, any other match keeps its screen.
 * @param screen The screen the exit would open.
 * @return The screen to open.
 */
int Menu_ResolveMatchExitScreen(int screen) {
    if (screen == PAUSE_EXIT_MULTIPLAYER_SETUP && s_quickmatch_origin) {
        s_quickmatch_origin = 0;
        return PAUSE_EXIT_MAIN_MENU;
    }
    return screen;
}

/**
 * Opens the match start notice. A Quickmatch entry plays the menu whoosh once.
 * @return The status of UI_ScreenOpen.
 */
int G_PauseOpenMatchStart(void) {
    if (s_quickmatch_start) {
        const S_EventSource source = {.gain = 1.0f, .pitch = 1.0f, .player = -1, .spatial = false};
        const int played = S_EventPlay(SOUND_MENU_WHOOSH, &source, nullptr);
        if (played != MOTECH_OK) {
            return played;
        }
    }
    return UI_ScreenOpen(PAUSE_SCREEN_START);
}

/**
 * Starts the configured match from the notice.
 * @return The status of UI_ScreenClose.
 */
static int pause_start_match(void) {
    const int setup_open = !s_quickmatch_start;

    Tsmos_DeactivateControllerState();
    if (g_gameSettings.controllerMode == 0 && setup_open) {
        Cinema_ReleaseSequenceContext();
        ScenarioSetup_ResetSelectionIndicators();
    }
    if (setup_open) {
        CL_QuickMatch_ClearIntroOverlay();
        Menu_ReleaseOptionsScene();
    }
    s_quickmatch_origin = s_quickmatch_start;
    s_quickmatch_start = 0;
    Stage_StartConfiguredMatch();
    Control_SetControllerMode(1);
    return UI_ScreenClose(PAUSE_SCREEN_START);
}

/**
 * Acts on a row of the match start notice, screen 25.
 * @param action The solved action.
 * @return MOTECH_OK or the status of the screen it closed.
 */
int G_PauseStartAction(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_ACTIVATE && action->id == PAUSE_ROW_NOTICE_START) {
        return pause_start_match();
    }
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == PAUSE_ROW_NOTICE_BACK)) {
        s_quickmatch_start = 0;
        return UI_ScreenClose(PAUSE_SCREEN_START);
    }
    return MOTECH_OK;
}
