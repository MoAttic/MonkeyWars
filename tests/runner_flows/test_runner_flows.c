/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The screen and match invariants of the menu and gameplay flows over the real game library: which screen each action
 * leads to, what the match seats and records, and what stays untouched. The screen stack, the sounds, the wipes, the
 * match start and the video mode request are stand ins that note their use. */
#include <stdio.h>
#include <string.h>

#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "COMMON/BOSS_STATE.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/STATERECAT91.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "FRONTEND/STAGE_PLACESTAGEOPPONENTS.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/PAUSE_STATE.H"
#include "PORT/RUNNER_MATCH.H"
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/results_screens.h"
#include "ui/ui_screen.h"
#include <math.h>

/* The length of one built frame of the game, thirty a second. */
#define SWEEP_FRAME (1.0 / 30.0)
/* The built frame on which a sweep's screen changes: its darkening and its half second of black. */
#define SWEEP_STEPS(sweep) ((int)lround(menu_sweep_seconds(sweep) * 30.0))

#define g_profileSlotIndices ((s8 (*)[400])ProfilePlayerBytes())

extern void G_ResultsFrameTick(double seconds);
extern void Player_InitializeProfiles(void);
extern void ScenarioSetup_SetCupCategory(s32 value);
extern void Achieve_SelectPostResultScreen(void);
extern void Frontend_InitMatchResultsMenu(void);
extern s32 Frontend_GetMatchEndReason(void);
extern void Frontend_ContinueCupOrOpenResults(void);
extern int MatchOptions_Open(void);
extern int G_MenuMatchAction(int owner, const MwuiAction *action);

enum { SCREEN_CHARACTER_SELECT = 7, SCREEN_TRIAL_CATALOG = 10, SCREEN_PREVIEW = 18, STACK_MOST = 8 };

/* ---- the screen stack and the other stand ins */

static int s_stack[STACK_MOST], s_depth;
static int s_releases, s_starts, s_modes, s_refreshes, s_setup_releases, s_dealt_bots, s_dealt_slots;
static int s_records, s_wipe;
static int s_sweeping;
/* The wipes cover the pages from a layer of their own. */
static int s_cover = -1;

int UI_ScreenTop(int layer) { return layer == UI_LAYER_MENU && s_depth ? s_stack[s_depth - 1] : -1; }
/* A screen that is open already comes to the top. */
int UI_ScreenOpen(int owner)
{
    (void)UI_ScreenClose(owner);
    Test_Check(s_depth < STACK_MOST, "the screen stack has room");
    s_stack[s_depth++] = owner;
    return MOTECH_OK;
}
int UI_ScreenClose(int owner)
{
    if (owner == s_cover) {
        s_cover = -1;
        return MOTECH_OK;
    }
    for (int i = s_depth - 1; i >= 0; --i)
        if (s_stack[i] == owner) {
            memmove(&s_stack[i], &s_stack[i + 1], (size_t)(s_depth - i - 1) * sizeof s_stack[0]);
            --s_depth;
            return MOTECH_OK;
        }
    return MOTECH_ERR_NOT_FOUND;
}
int UI_ScreenRefresh(int owner)
{
    (void)owner;
    ++s_refreshes;
    return MOTECH_OK;
}
int UI_ScreenCut(int owner, UI_CutHow how)
{
    (void)how;
    s_cover = owner;
    return MOTECH_OK;
}
void UI_SceneClear(int layer) { (void)layer; }
bool UI_SceneChanging(int layer)
{
    (void)layer;
    return false;
}
int G_MenuOpenCharacterSelect(void) { return UI_ScreenOpen(SCREEN_CHARACTER_SELECT); }
int S_EventPlay(uint32_t cue, const void *source, uint32_t *voice)
{
    (void)cue, (void)source, (void)voice;
    return MOTECH_OK;
}
int S_GameplayHold(bool held)
{
    (void)held;
    return MOTECH_OK;
}
int S_MusicFade(float gain, uint32_t ms)
{
    (void)gain, (void)ms;
    return MOTECH_OK;
}
void ResultsSweep_Start(void) { s_sweeping = 1; }
int ResultsSweep_Active(void) { return s_sweeping; }
int ResultsSweep_Step(double seconds)
{
    (void)seconds;
    s_sweeping = 0;
    return 0;
}
void MatchWipe_Start(int sweep)
{
    (void)sweep;
    s_wipe = 1;
}
int MatchWipe_Active(void) { return s_wipe; }
int MatchWipe_Step(double seconds)
{
    (void)seconds;
    s_wipe = 0;
    return 1;
}
void G_PauseReleaseMatch(void) { ++s_releases; }
void Stage_StartConfiguredMatch(void) { ++s_starts; }
void Frontend_RequestScreenMode(s32 value)
{
    (void)value;
    ++s_modes;
}
void Control_SetControllerMode(s32 mode) { (void)mode; }
void Control_SaveControllerSetup(void) {}
void Control_RestoreControllerSetup(void) {}
void ConsoleFrame_Set(const ConsoleFrame *frame) { (void)frame; }
void Menu_ShowPauseFighter(const void *record) { (void)record; }
int UI_Options_GetPauseLoadout(const void *record, void *badges, int capacity)
{
    (void)record, (void)badges, (void)capacity;
    return 0;
}

static void reset(void)
{
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    Com_RngReseed(7);
    s_depth = s_releases = s_starts = s_modes = s_refreshes = s_setup_releases = s_records = s_wipe = s_sweeping = 0;
    s_dealt_bots = s_cover = -1;
    s_dealt_slots = 0;
    G_PauseStateReset();
}

static MwuiAction activate(int id)
{
    const MwuiAction action = {.kind = MWUI_ACT_ACTIVATE, .id = id};
    return action;
}

static const MwuiAction back = {.kind = MWUI_ACT_BACK};

/* ---- Create Match for one player: one bot dealt, each page's back leads to the one before it, results go to Arena Select */

int Join_CountUsedSlots(void) { return s_dealt_slots; }
int Join_CountOpenPlayerSlots(void) { return 15; } /* one person at the console */
int Join_GetJoinRequestRank(void) { return 1; }
void Join_ResetJoinRequestEntries(void) { s_dealt_slots = 0; }
void Join_RandomizeJoinRequestEntries(s32 count, s32 rank)
{
    (void)rank;
    s_dealt_bots = s_dealt_slots = count;
}
int TeamSelect_HoldOptions(int teams)
{
    (void)teams;
    return MOTECH_OK;
}
void G_TeamsFollow(void) {}
void Setup_Release(void) { ++s_setup_releases; }

static void create_match_one_bot(void)
{
    reset();
    g_currentResultMode.kind = 2;
    (void)UI_ScreenOpen(MATCH_SCREEN_SCENARIO);
    (void)MatchOptions_Open();
    Test_Check(s_dealt_bots == 1, "a single player is dealt one bot");
}

static void create_match_options_back(void)
{
    reset();
    (void)UI_ScreenOpen(MATCH_SCREEN_SCENARIO);
    (void)UI_ScreenOpen(MATCH_SCREEN_OPTIONS);
    (void)G_MenuMatchAction(MATCH_SCREEN_OPTIONS, &back);
    Test_Check(s_depth == 1 && UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_SCENARIO,
               "back leaves Match Options for Arena Select");
}

static void create_match_arena_back(void)
{
    reset();
    (void)UI_ScreenOpen(MATCH_SCREEN_SCENARIO);
    (void)G_MenuMatchAction(MATCH_SCREEN_SCENARIO, &back);
    Test_Check(s_setup_releases == 1 && s_depth == 1 && UI_ScreenTop(UI_LAYER_MENU) == SCREEN_CHARACTER_SELECT,
               "back releases a lone Arena Select and opens Character Select");
}

static void create_match_notice_back(void)
{
    reset();
    (void)UI_ScreenOpen(MATCH_SCREEN_OPTIONS);
    (void)UI_ScreenOpen(PAUSE_SCREEN_START);
    (void)G_PauseStartAction(&back);
    Test_Check(s_depth == 1 && UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_OPTIONS && !s_starts,
               "back on the start notice returns to Match Options and starts nothing");
}

static void create_match_continue(void)
{
    reset();
    Menu_SetQuickmatchOptionsTransition(0);
    ScenarioSetup_SetCupCategory(-1);
    Frontend_ContinueCupOrOpenResults();
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_SCENARIO && !s_starts,
               "Continue after a match set up by hand returns to Arena Select");
}

/* ---- the time limit ends the match, the results record it for Player Stats once, Quit goes to the Main Menu */

int Achieve_RecordTrialResult(void) { return MOTECH_OK; }
void Frontend_AwardResultAchievements(s32 awarded[][2]) { (void)awarded; }
void Match_UpdateMatchCounters(s32 player, s32 counter)
{
    (void)player, (void)counter;
    ++s_records;
}

/* One person in seat 0 who scored 5, one bot, 10 kills on record. */
static void finished_match(void)
{
    reset();
    Player_InitializeProfiles();
    g_selectedLevelId = 0;
    g_gameSettings.laps = 1; /* with the clock at 0 the match ended on time */
    g_gameSettings.counters.timeLimit = 0.0f;
    g_gameSettings.playerSettings[0].enabled = 1;
    g_gameSettings.playerSettings[0].score = 5;
    g_gameSettings.playerSettings[4].enabled = 1;
    g_gameSettings.playerSettings[4].locked = 1;
    for (int player = 0; player < 4; ++player) g_profileSlotIndices[player][0] = player ? -1 : 0;
    g_playerStatisticsAccumulatedKills[0][0] = 10;
}

static void match_time_up(void)
{
    reset();
    g_gameSettings.laps = 1;
    g_gameSettings.counters.timeLimit = 0.0f;
    Test_Check(Frontend_GetMatchEndReason() == MATCH_END_TIME_UP, "a clock at 0 ends the match as time up");
}

static void match_results_stats(void)
{
    finished_match();
    Frontend_InitMatchResultsMenu();
    Test_Check(g_playerStatisticsAccumulatedKills[0][0] == 15, "Player Stats counts this match once");
}

static void match_results_win(void)
{
    finished_match();
    Frontend_InitMatchResultsMenu();
    Test_Check(s_records == 1, "the leading person takes the win");
}

static void match_results_quit(void)
{
    reset();
    Menu_SetQuickmatchOptionsTransition(1);
    (void)UI_ScreenOpen(PAUSE_SCREEN_START);
    const MwuiAction start = activate(PAUSE_ROW_NOTICE_START), quit = activate(RESULTS_ROW_QUIT);
    (void)G_PauseStartAction(&start);
    G_PauseStartTick(SWEEP_FRAME);
    (void)UI_ScreenOpen(RESULTS_OWNER_RESULTS);
    (void)G_MenuResultsAction(RESULTS_OWNER_RESULTS, &quit);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == PAUSE_EXIT_MAIN_MENU && s_releases == 1,
               "Quit ends the match and returns a Quickmatch to the Main Menu");
}

/* ---- the Pause Menu: its options page holds the match, back and resume let it run, the video mode is never touched */

static void open_pause(void)
{
    reset();
    static Shared_PlayerSettingsRecord record;
    (void)G_PauseOpen(&record);
}

static void take(int owner, int row)
{
    const MwuiAction action = activate(row);
    (void)G_MenuPauseAction(owner, &action);
}

static void open_pause_options(void)
{
    take(PAUSE_SCREEN_ROOT, PAUSE_ROW_OPTIONS);
    G_PauseStartTick(SWEEP_FRAME);
    G_PauseStartTick(SWEEP_FRAME);
}

static void pause_options_opens(void)
{
    open_pause();
    open_pause_options();
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == PAUSE_PAGE_OPTIONS && G_MatchPaused(),
               "the Options page opens over the held match");
}

static void pause_resume(void)
{
    open_pause();
    take(PAUSE_SCREEN_ROOT, PAUSE_ROW_RESUME);
    Test_Check(!G_MatchPaused() && s_depth == 0, "Resume takes the bay down and play goes on");
}

static void pause_confirm_no(void)
{
    open_pause();
    take(PAUSE_SCREEN_ROOT, PAUSE_ROW_SKIP);
    take(PAUSE_SCREEN_SKIP, PAUSE_ROW_NO);
    Test_Check(s_depth == 1 && UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_ROOT && !s_releases && !s_starts,
               "No closes the confirmation and keeps the match");
}

static void pause_video_mode(void)
{
    open_pause();
    open_pause_options();
    (void)UI_ScreenClose(PAUSE_PAGE_OPTIONS);
    take(PAUSE_SCREEN_ROOT, PAUSE_ROW_RESUME);
    Test_Check(s_modes == 0, "pause, options and resume never ask for another video mode");
}

/* ---- a won trial returns to the trial catalog, its results hold until they are left */

static void trial_won(int level)
{
    reset();
    g_gameSettings.controllerMode = 1;
    g_gameSettings.counters.humanWon = 1;
    g_selectedLevelId = level;
    (void)UI_ScreenOpen(SCREEN_PREVIEW);
}

static void trial_win_catalog(void)
{
    trial_won(0);
    Achieve_SelectPostResultScreen();
    Test_Check(s_depth == 1 && UI_ScreenTop(UI_LAYER_MENU) == SCREEN_TRIAL_CATALOG,
               "a won trial below the end of the ladder returns to the trial catalog");
}

static void trial_final_win(void)
{
    trial_won(35);
    Achieve_SelectPostResultScreen();
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == SCREEN_CHARACTER_SELECT, "the final trial leads to Character Select");
}

static void trial_preview_holds(void)
{
    trial_won(4);
    const MwuiAction idle = {.kind = MWUI_ACT_NONE}, focus = {.kind = MWUI_ACT_FOCUS, .id = RESULTS_ROW_CONTINUE};
    (void)G_MenuResultsAction(RESULTS_OWNER_PREVIEW, &idle);
    (void)G_MenuResultsAction(RESULTS_OWNER_PREVIEW, &focus);
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == SCREEN_PREVIEW && !s_releases,
               "the preview stays up and the match stays under it until it is left");
}

static void trial_preview_leave(void)
{
    trial_won(4);
    const MwuiAction next = activate(RESULTS_ROW_CONTINUE);
    (void)G_MenuResultsAction(RESULTS_OWNER_PREVIEW, &next);
    Test_Check(s_releases == 1 && s_depth == 1 && UI_ScreenTop(UI_LAYER_MENU) == SCREEN_TRIAL_CATALOG,
               "leaving the preview ends the match and opens the trial catalog");
}

/* ---- a boss trial: the launch seats the trial of its arena and the stage places that arena's boss */

static Preset s_preset;
static int s_boss_kind, s_seated;

Preset *Achieve_CopyPreset(s32 key, s32 row, s32 column)
{
    (void)row, (void)column;
    memset(&s_preset, 0, sizeof s_preset);
    s_preset.opponents[0][0] = (u8)s_boss_kind;
    if (key == 0) {
        static const u8 bosses[] = {4 + 1, 9 + 1, 22 + 1, 35 + 1};
        memcpy(s_preset.header, bosses, sizeof bosses);
    }
    return &s_preset;
}

int Stage_SeatOpponent(void) { return ++s_seated; }

static void boss(int level, int kind)
{
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the options a launch reads");
    Sys_EngineBind(engine);
    reset();
    Player_InitializeProfiles();
    s_boss_kind = kind;
    const int started = Frontend_StartTrial(level, -1, 1) == 1 && s_starts == 1 && g_selectedLevelId == level;
    g_currentStagePreset = &s_preset;
    g_gameSettings.counters.m_nTalsetLives = 2;
    Stage_PlaceStageOpponents();
    Test_Check(Boss_KindOfLevel(level) == kind && started && g_gameSettings.counters.enabled == 1,
               "the trial of the arena starts and places its own boss");
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
}

/* ---- Arena Select: the cursor's row chooses each arena of the cartridge in turn */

static s32 s_named[64];
static int s_names;

void Scene_CopyLevelName(void *world, s32 level, void *name, s32 capacity)
{
    (void)world;
    Test_Check(s_names < 64, "names fit");
    s_named[s_names++] = level;
    const int length = snprintf(name, (size_t)capacity, "L%d", (int)level);
    Test_Check(length >= 0 && length < capacity, "the level name fits");
}

static void arena_select(void)
{
    reset();
    int seen[36] = {0};
    int arenas = 0;
    for (int category = 0; category < MATCH_CATEGORY_COUNT; ++category) {
        for (int entry = 0; entry < MATCH_ENTRY_STRIDE; ++entry) {
            const int before = s_names;
            const MwuiAction focus = {.kind = MWUI_ACT_FOCUS, .id = MATCH_ROW_ENTRY + category * MATCH_ENTRY_STRIDE + entry};
            const int status = G_MenuMatchAction(MATCH_SCREEN_SCENARIO, &focus);
            if (status != MOTECH_OK) break;
            Test_Check(Match_StateGet()->category == category && Match_StateGet()->selection == entry,
                       "the cursor chooses the arena it stands on");
            if (entry == 0) continue;
            Test_Check(s_names == before + 1, "each arena is named");
            const s32 level = s_named[s_names - 1];
            Test_Check(level >= 0 && level < 36 && !seen[level], "each arena of the cartridge once");
            seen[level] = 1;
            ++arenas;
        }
    }
    Test_Check(arenas == 36, "the four chains reach all 36 arenas");
}

/* ---- the four bot demo on Hopeless seats four locked bots on that arena */

static RunnerMatch seat_demo(void)
{
    reset();
    RunnerMatch match = {.start = RUNNER_ATTRACT, .bots = 4, .level = 27, .kind = 2}, seated;
    for (int i = 0; i < RUNNER_SEATS; ++i) match.characters[i] = match.loadouts[i] = -1;
    Random_SetupRunnerTeams(&match, &seated);
    return seated;
}

static void demo_4bot_seats(void)
{
    (void)seat_demo();
    int bots = 0;
    for (int i = 0; i < RUNNER_SLOTS; ++i) bots += g_gameSettings.playerSettings[i].enabled == 1;
    Test_Check(bots == 4, "four bots are seated");
}

static void demo_4bot_level(void)
{
    (void)seat_demo();
    Test_Check(g_selectedLevelId == 27, "the demo plays on Hopeless");
}

static void demo_4bot_cast(void)
{
    const RunnerMatch seated = seat_demo();
    int twins = 0;
    for (int i = 0; i < 4; ++i)
        for (int j = i + 1; j < 4; ++j) twins += seated.characters[i] == seated.characters[j];
    Test_Check(twins == 0, "no character is seated twice");
}

static void boss_bastille(void) { boss(4, BOSS_KIND_BASTILLE); }
static void boss_mantid(void) { boss(9, BOSS_KIND_MANTID); }
static void boss_fight(void) { boss(22, BOSS_KIND_SYMBIONT); }
static void boss_talset(void) { boss(35, BOSS_KIND_TALSET); }

static const struct {
    const char *name;
    void (*run)(void);
} flows[] = {
#define FLOW(name) {#name, name}
    FLOW(create_match_one_bot), FLOW(create_match_options_back), FLOW(create_match_arena_back),
    FLOW(create_match_notice_back), FLOW(create_match_continue), FLOW(match_time_up), FLOW(match_results_stats),
    FLOW(match_results_win), FLOW(match_results_quit), FLOW(pause_options_opens), FLOW(pause_resume),
    FLOW(pause_confirm_no), FLOW(pause_video_mode), FLOW(trial_win_catalog), FLOW(trial_final_win),
    FLOW(trial_preview_holds), FLOW(trial_preview_leave), FLOW(boss_bastille), FLOW(boss_mantid), FLOW(boss_fight),
    FLOW(boss_talset), FLOW(arena_select), FLOW(demo_4bot_seats), FLOW(demo_4bot_level), FLOW(demo_4bot_cast),
#undef FLOW
};

int main(int argc, char **argv)
{
    Test_Check(argc == 2, "one flow is named");
    for (size_t i = 0; i < sizeof flows / sizeof flows[0]; ++i) {
        if (!strcmp(argv[1], flows[i].name)) {
            flows[i].run();
            return 0;
        }
    }
    Test_Check(false, "no flow of that name");
    return 1;
}
