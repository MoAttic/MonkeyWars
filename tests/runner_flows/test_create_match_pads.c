/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The create-match-2p scenario of the runner, played by its script player on the real menus with no cartridge. Each pad press
 * reaches the page on top as a press of that player, so a step the menus do not follow fails here with the words of the runner. */
#include <stdio.h>
#include <stdlib.h>

#include "../fuzz/headless_game.h"
#include "COMMON/SCENERECAT10C0.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "PORT/MENU_SEAM.H"
#include "client/cl_runner_script.h"
#include "motech/status.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "ui/screens/players_state.h"
#include "ui/screens/select_state.h"
#include "ui/ui_screen.h"

extern int UI_MatchMapStep(double seconds);

/* WEAPON_BASE is the model id of the first weapon. POLLS_MOST is far past what the whole script takes. */
enum { WEAPON_BASE = 1219, POLLS_MOST = 60000 };

static constexpr double TICK = 1.0 / 60.0;

static const struct {
    uint16_t button;
    MwuiInput input;
} k_inputs[] = {{RUNNER_A, MWUI_IN_ACCEPT}, {RUNNER_B, MWUI_IN_BACK},  {RUNNER_DU, MWUI_IN_UP},
                {RUNNER_DD, MWUI_IN_DOWN},  {RUNNER_DL, MWUI_IN_LEFT}, {RUNNER_DR, MWUI_IN_RIGHT}};

/* The pages take their state from the level cache, which only a booted game has. The C heap stands in for it. */
void *Cache_AllocateMemory(s32 size) { return calloc(1, (size_t)size); }
void Cache_FreeMemory(void *allocation) { free(allocation); }

/* The busts of the fighter bays are cartridge models. A bay holds its fighter here without one. */
void *Preview_InitModelPreview(ModelPreview *self, s32 id, s32 modelKind, s32 previewModelId, s32 animation, CVector3 position,
                               CVector3 facing, f32 scale, s32 pitchDegrees)
{
    (void)id, (void)previewModelId, (void)animation, (void)position, (void)facing, (void)scale, (void)pitchDegrees;
    self->actorKind = modelKind;
    return self;
}

static int play_nothing(uint32_t cue)
{
    (void)cue;
    return MOTECH_OK;
}

/* The menu steps of one tick of the game, in its order. */
static void tick(void)
{
    G_MenuFrameTick(TICK, false); /* no picture is built, so no arena is drawn behind the map page */
    Test_Check(UI_ScreenStep(TICK, play_nothing) == MOTECH_OK, "the menus step");
    Test_Check(UI_SelectStep(TICK) == MOTECH_OK, "the fighter bays step");
    Test_Check(G_MenuReadyStep(TICK) == MOTECH_OK, "the page after character select opens");
    Test_Check(G_EquipReadyStep(TICK) == MOTECH_OK, "the page after weapon select opens");
    Test_Check(Players_Step() == MOTECH_OK, "the controllers step");
    Test_Check(UI_MatchMapStep(TICK) == MOTECH_OK, "the map page steps");
}

/* What the runner turns on before it plays: everything is open to every player. */
static void unlock_all(void)
{
    static const char *const switches[] = {"g_enableAllCheats", "g_unlockAllCharacters", "g_unlockAllWeapons"};
    for (size_t i = 0; i < sizeof switches / sizeof switches[0]; ++i)
        Test_Check(motech_cvar_set(motech_engine_cvars(Sys_Engine()), switches[i], "1") == MOTECH_OK, "the runner's unlocks");
}

int main(void)
{
    static struct Model fighter = {.slots = {WEAPON_BASE, WEAPON_BASE + 5, WEAPON_BASE + 3, 0, WEAPON_BASE + 10, WEAPON_BASE + 1,
                                             WEAPON_BASE + 13, 0}};
    const RunnerScenario *scenario = runner_scenario_find("create-match-2p");
    Test_Check(scenario != nullptr, "the catalog has create-match-2p");

    static struct SceneModelIdTable no_models; /* every model a page looks up is missing, so none is drawn */
    g_world.modelIds = &no_models;
    Fuzz_GameFighter(&fighter);
    Fuzz_GameOpen();
    unlock_all();
    Test_Check(UI_ScreenOpen(RUNNER_OWNER_MAIN_MENU) == MOTECH_OK, "the Main Menu opens");

    static RunnerScript script;
    runner_script_begin(&script, scenario);
    uint16_t held[RUNNER_PADS] = {0};
    for (int poll = 0; script.status == RUNNER_RUNNING && poll < POLLS_MOST; ++poll) {
        const int notice = UI_ScreenTop(UI_LAYER_NOTICE);
        const RunnerView view = {.owner = notice >= 0 ? notice : UI_ScreenTop(UI_LAYER_MENU), .level = -1};
        RunnerPad pads[RUNNER_PADS] = {0};
        runner_script_poll(&script, &view, pads);
        for (int pad = 0; pad < RUNNER_PADS; ++pad) {
            const uint16_t pressed = (uint16_t)(pads[pad].buttons & ~held[pad]);
            held[pad] = pads[pad].buttons;
            for (size_t i = 0; i < sizeof k_inputs / sizeof k_inputs[0]; ++i)
                if (pressed & k_inputs[i].button) {
                    const int status = UI_ScreenInput(k_inputs[i].input, pad, 0.0f, 0.0f);
                    /* The game names a refusal and plays on, and the script then shows what it cost. */
                    if (status != MOTECH_OK)
                        (void)fprintf(stderr, "step %zu: the menu refused input %d of player %d: %s\n", script.step + 1,
                                      (int)k_inputs[i].input, pad + 1, motech_status_name(status));
                }
        }
        tick();
    }
    if (script.status != RUNNER_PASSED)
        (void)fprintf(stderr, "%s\n", script.failure);
    Test_Check(script.status == RUNNER_PASSED, "create-match-2p passes on the real menus");
    Fuzz_GameClose();
    return 0;
}
