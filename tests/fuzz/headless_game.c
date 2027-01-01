/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Starts the real game library for the gameplay fuzz programs. Only what a loaded arena gives is a stand in: the start and the
 * release of its level, the character models and the names of the levels. */
#include "headless_game.h"

#include <string.h>

#include "../test_no_mods.h"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/CHEATS.H"
#include "PORT/MATCH_ROLES.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/PAUSE_STATE.H"
#include "input/in_pak.h"
#include "input/in_tune.h"
#include "qcommon/com_format.h"
#include "qcommon/com_rng.h"
#include "quiet_engine.h"
#include "sys/sys_engine.h"
#include "ui/menu_transition.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/pause_ids.h"
#include "ui/ui_screen.h"

enum { BOOT_SEED = 7 };

extern void Player_InitializeProfiles(void);
extern int Menu_ResolveMatchExitScreen(int screen);

/* ---- the stand ins */

void Stage_StartConfiguredMatch(void) { G_FrontendRequestClose(); }

void G_PauseReleaseMatch(void) { G_PauseStateReset(); }

static struct Model *s_fighter;

void Fuzz_GameFighter(struct Model *model) { s_fighter = model; }

void *Scene_FindActorDefinition(Shared_World *world, s32 selection, s32 modelKind) {
    (void)world;
    (void)selection;
    (void)modelKind;
    return s_fighter;
}

void Scene_CopyLevelName(Shared_World *world, s32 type, void *levelName, s32 maximumBytes) {
    (void)world;
    Com_Text(levelName, (size_t)maximumBytes, "LEVEL %d", (int)type);
}

/* ---- the game */

static MoTechEngine *s_engine;

static void one_monitor(OptOutputs *out) {
    out->monitor_count = 1;
    Com_Text(out->monitor[0], sizeof out->monitor[0], "%s", "PANEL");
}

static MoTechAudioOptions *no_audio(void) { return nullptr; }

static bool keep_controls(void) { return true; }

static void bind_options(void) {
    static OptBinding binding;
    binding = (OptBinding){.cvars = motech_engine_cvars(s_engine),
                           .config = motech_engine_config(s_engine),
                           .cheat_is_on = Cheat_IsOn,
                           .cheat_set = Cheat_Set,
                           .cheat_is_locked = Cheat_Locked,
                           .mods = TEST_NO_MODS,
                           .outputs = one_monitor,
                           .credits_line = Credits_Line,
                           .audio = no_audio,
                           .controls_reset = keep_controls};
    if (Options_Bind(&binding) != MOTECH_OK) {
        abort();
    }
    for (int i = 0; i < Options_PageCount(); i++) {
        Options_TabReset(Options_PageAt(i));
    }
}

/** Registers the options of the pads and the cards, as the input plugin does. */
static void register_input(void) {
    MoTechCvarRegistry *cvars = motech_engine_cvars(s_engine);
    if (IN_TuneRegister(cvars) != MOTECH_OK || IN_PakInit(cvars, motech_engine_fs(s_engine)) != MOTECH_OK) {
        abort();
    }
}

void Fuzz_GameOpen(void) {
    static bool registered;
    s_engine = Fuzz_EngineCreate();
    Sys_EngineBind(s_engine);
    register_input();
    if (!registered) {
        UI_ScreensRegisterAll();
        registered = true;
    }
    Com_RngReseed(BOOT_SEED);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(Match_StateGet(), 0, sizeof *Match_StateGet());
    G_RolesEnd();
    G_PauseStateReset();
    Player_InitializeProfiles();
    bind_options();
}

void Fuzz_GameClear(void) {
    UI_ScreenReset();
    menu_sweep_reset(MENU_COVER_MAIN);
    menu_sweep_reset(MENU_COVER_MATCH);
    menu_sweep_reset(MENU_COVER_RESULTS);
    /* The black that a started match holds goes with the mode it was taken in. */
    g_gameSession.mode++;
    G_PauseStartTick(0.0);
    g_gameSession.mode = 0;
    (void)Menu_ResolveMatchExitScreen(PAUSE_EXIT_MULTIPLAYER_SETUP);
}

void Fuzz_GameClose(void) {
    Fuzz_GameClear();
    G_RolesEnd();
    (void)IN_PakShutdown();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(s_engine);
    s_engine = nullptr;
}
