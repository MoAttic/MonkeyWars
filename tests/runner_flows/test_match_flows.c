/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What a match seats and what the menu pages do on back, over the real game library: Quickmatch and the attract demo as
 * a request seats them, the cursor and confirm of each seat on Character Select, the Options and Controls pages, the
 * cheats and the division of a window into two views. The screen stack, the sounds, the request queue, the match start and
 * the character previews are stand ins that note their use. One behaviour a case. */
#include <math.h>
#include <string.h>

#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "client/cl_runner_script.h"
#include "PORT/CHEATS.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/NET_SEAM.H"
#include "PORT/RUNNER_MATCH.H"
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "qcommon/com_split.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "test_menu_steps.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/players_state.h"
#include "ui/screens/select_state.h"
#include "ui/ui_screen.h"

extern void Player_InitializeProfiles(void);
extern int G_MenuOptionsAction(int owner, const MwuiAction *action);
extern int G_MenuPlayersAction(int owner, const MwuiAction *action);
extern int G_MenuSelectAction(int owner, const MwuiAction *action);

enum { LEVELS = 36 };

/* ---- the stand ins */

static int s_top = -1, s_opened = -1, s_closed = -1;
static RunnerMatch s_request, s_seated;
static int s_pending, s_noted, s_started, s_cheats, s_cheats_matched;
static int s_chosen[UI_SELECT_PLAYERS];

int UI_ScreenTop(int layer) { return layer == UI_LAYER_MENU ? s_top : -1; }
int UI_ScreenOpen(int owner)
{
    s_opened = owner;
    return MOTECH_OK;
}
int UI_ScreenClose(int owner)
{
    s_closed = owner;
    return MOTECH_OK;
}
int UI_ScreenCut(int owner, UI_CutHow how)
{
    (void)owner, (void)how;
    return MOTECH_OK;
}
int UI_ScreenRefresh(int owner)
{
    (void)owner;
    return MOTECH_OK;
}
int S_EventPlay(uint32_t cue, const void *source, uint32_t *voice)
{
    (void)cue, (void)source, (void)voice;
    return MOTECH_OK;
}
int Runner_TakeCheats(void) { return s_cheats; }
void Runner_NoteCheats(int matched, int flags)
{
    (void)flags;
    s_cheats_matched = matched;
}
int Runner_TakeMatch(int owner, RunnerMatch *match)
{
    (void)owner;
    if (!s_pending) return 0;
    s_pending = 0;
    *match = s_request;
    return 1;
}
void Runner_NoteMatch(const RunnerMatch *seated)
{
    s_seated = *seated;
    ++s_noted;
}
void Stage_StartConfiguredMatch(void) { ++s_started; }
int Options_Save(void) { return MOTECH_OK; }
/* No level is loaded, so no character model stands in the world. */
void *Scene_FindActorDefinition(void *world, int selection, int kind)
{
    (void)world, (void)selection, (void)kind;
    return NULL;
}
void Players_CaptureCancel(void) {}
int Menu_ChoosePlayerCharacter(s32 player, s32 character)
{
    s_chosen[player] = character;
    return MOTECH_OK;
}

/* ---- a request for a match, seated as the frontend seats it */

static void game_up(void)
{
    static MoTechEngine *engine;
    engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the options a match reads");
    Sys_EngineBind(engine);
    Com_RngReseed(7);
    Player_InitializeProfiles();
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
}

/* A request for humans people and the rest of four bots. A character of -1 is left to the draw. */
static RunnerMatch quickmatch(int humans, int level, int kind)
{
    RunnerMatch match = {.start = RUNNER_QUICKMATCH, .humans = humans, .bots = 4 - humans, .level = level, .kind = kind, .skill = 2};
    for (int i = 0; i < RUNNER_SEATS; ++i) match.characters[i] = match.loadouts[i] = -1;
    return match;
}

static void request(const RunnerMatch *match)
{
    s_request = *match;
    s_pending = 1;
    s_noted = 0;
    (void)Frontend_RunRunnerRequest(3);
}

static int seats(int locked)
{
    int count = 0;
    for (int i = 0; i < RUNNER_SLOTS; ++i) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        count += seat->enabled == 1 && (seat->locked != 0) == locked;
    }
    return count;
}

static int seated_as(int humans, int bots, int level, int kind)
{
    return s_noted == 1 && seats(0) == humans && seats(1) == bots && g_selectedLevelId == level && g_currentResultMode.kind == kind;
}

static void seats_quickmatch(int humans, int level, int kind, const char *what)
{
    game_up();
    const RunnerMatch match = quickmatch(humans, level, kind);
    request(&match);
    Test_Check(seated_as(humans, 4 - humans, level, kind), what);
}

static void match_1p_hopeless(void) { seats_quickmatch(1, 27, 2, "one person and three bots on Hopeless"); }
static void match_2p_hopeless(void) { seats_quickmatch(2, 27, 2, "two people and two bots on Hopeless"); }
static void match_3p_hopeless(void) { seats_quickmatch(3, 27, 2, "three people and one bot on Hopeless"); }
static void match_4p_hopeless(void) { seats_quickmatch(4, 27, 2, "four people on Hopeless"); }
static void console_2p_hopeless(void) { seats_quickmatch(2, 27, 2, "the Blood Lust match the console asked for"); }
static void console_3p_cathedral(void) { seats_quickmatch(3, 4, 1, "the Frag Tag match the console asked for"); }

static void match_4p_stronghold(void)
{
    game_up();
    static const int cast[] = {1, 2, 4, 6};
    RunnerMatch match = quickmatch(4, 33, 2);
    memcpy(match.characters, cast, sizeof cast);
    request(&match);
    int right = seated_as(4, 0, 33, 2);
    for (int i = 0; i < 4; ++i) right = right && Fighter_Number(&g_gameSettings.playerSettings[i]) == cast[i];
    Test_Check(right, "four people on Stronghold as the characters asked for");
}

static void demo_3bot_stronghold(void)
{
    game_up();
    RunnerMatch match = quickmatch(0, 33, 2);
    match.start = RUNNER_ATTRACT;
    match.bots = 3;
    request(&match);
    Test_Check(seats(0) + seats(1) == 3 && g_selectedLevelId == 33 && s_started == 1, "a three bot demo starts on Stronghold");
}

static int s_net_seated;
static void net_seat(void) { ++s_net_seated; }

/* A network match opens its arena at once. Any other one sweeps to black first, and no notice stands before it. */
static void match_of_the_net_starts(void)
{
    game_up();
    static const NetSeam seam = {.seed = 7, .seat = net_seat};
    RunnerMatch match = quickmatch(0, 27, 2);
    match.bots = 9;
    request(&match);
    Test_Check(s_started == 0 && s_opened == -1, "a match of this machine opens no notice");
    G_PauseStartTick(SWEEP_WHOLE);
    Test_Check(s_started == 1 && s_opened == -1, "it starts behind the black of its sweep");
    s_started = 0;
    g_netSeam = &seam;
    request(&match);
    g_netSeam = NULL;
    Test_Check(s_net_seated == 1 && s_started == 1 && s_opened == -1, "a network match is seated and starts at once");
}

static void match_random_cast(void)
{
    game_up();
    const RunnerMatch match = quickmatch(4, 27, 2);
    request(&match);
    int twins = 0;
    for (int i = 0; i < 4; ++i)
        for (int j = i + 1; j < 4; ++j) twins += s_seated.characters[i] == s_seated.characters[j];
    Test_Check(s_noted == 1 && twins == 0, "four drawn characters are all different");
}

static void cheats_all_open(void)
{
    game_up();
    s_cheats = 1;
    (void)Frontend_RunRunnerRequest(3);
    Test_Check(s_cheats_matched == CHEAT_COUNT, "every cheat of the game opens");
}

/* The runner's console step waits on this answer, so it must follow the real console of the engine. */
static void console_open_is_told(void)
{
    game_up();
    MoTechConsole *console = motech_engine_console(Sys_Engine());
    Test_Check(!Runner_ConsoleOpen(), "the console starts closed");
    motech_console_set_open(console, true);
    Test_Check(Runner_ConsoleOpen(), "an open console is told");
    motech_console_set_open(console, false);
    Test_Check(!Runner_ConsoleOpen(), "and a closed one");
}

/* Every level and both Quickmatch kinds seat the match asked for. Past the four of the cartridge, bots fill a match of sixteen. */
static void every_level(int humans)
{
    const int bots = (humans > 4 ? 16 : 4) - humans;
    game_up();
    int wrong = 0;
    for (int level = 0; level < LEVELS; ++level) {
        for (int kind = 1; kind <= 2; ++kind) {
            RunnerMatch match = quickmatch(humans, level, kind);
            match.bots = bots;
            request(&match);
            wrong += !seated_as(humans, bots, level, kind);
        }
    }
    Test_Check(wrong == 0, "every level and kind seats as asked");
}

/* Every count of people and bots up to a full match seats that many, each bot with a difficulty and no team color. */
static void match_every_count(void)
{
    game_up();
    int wrong = 0;
    for (int humans = 1; humans <= RUNNER_HUMANS; ++humans) {
        for (int bots = 0; bots <= RUNNER_SEATS - humans; ++bots) {
            RunnerMatch match = quickmatch(humans, 27, 1);
            match.bots = bots;
            request(&match);
            wrong += !seated_as(humans, bots, 27, 1);
            for (int i = 0; i < RUNNER_SLOTS; ++i) {
                const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
                wrong += seat->enabled == 1 && seat->locked != 0 && (seat->team > 2 || seat->rank != 4);
            }
        }
    }
    Test_Check(wrong == 0, "every count of people and bots seats as asked");
}

static void levels_1p(void) { every_level(1); }
static void levels_2p(void) { every_level(2); }
static void levels_3p(void) { every_level(3); }
static void levels_4p(void) { every_level(4); }
static void levels_5p(void) { every_level(5); }
static void levels_6p(void) { every_level(6); }
static void levels_7p(void) { every_level(7); }
static void levels_8p(void) { every_level(8); }

/* ---- Character Select with several seats */

static void select_up(void)
{
    static SelectionScreenState page;
    page = (SelectionScreenState){0};
    for (int player = 0; player < UI_SELECT_PLAYERS; ++player) page.players[player].selectionState = 1;
    g_characterSelectionMenu = &page;
    Menu_AssignPicks();
}

static void select_cursors(void)
{
    select_up();
    for (int seat = 0; seat < UI_SELECT_PLAYERS; ++seat) {
        const MwuiAction focus = {.kind = MWUI_ACT_FOCUS, .id = UI_SELECT_ID_CHARACTER_CELL + seat + 1, .seat = seat};
        (void)G_MenuSelectAction(UI_SELECT_OWNER_CHARACTER, &focus);
    }
    int right = 1;
    for (int seat = 0; seat < UI_SELECT_PLAYERS; ++seat) right = right && s_chosen[seat] == seat + 1;
    Test_Check(right, "each cursor chooses the character of its own seat");
}

static void select_take_back(void)
{
    select_up();
    SelectionScreenState *page = g_characterSelectionMenu;
    page->players[1].selectionState = 3;
    SelectCrew_Confirmed(&page->crew, 1, 1);
    const MwuiAction back = {.kind = MWUI_ACT_BACK, .seat = 1};
    (void)G_MenuSelectAction(UI_SELECT_OWNER_CHARACTER, &back);
    Test_Check(page->players[1].selectionState == 1 && s_closed == -1, "back takes back the confirm of its own seat and keeps the page");
}

/* ---- the Options and Controls pages */

static const MwuiAction back = {.kind = MWUI_ACT_BACK};

static void options_back(void)
{
    game_up();
    int pages = 0, wrong = 0;
    for (int owner = 0; owner < 30000; ++owner) {
        if (!Options_PageFind(owner)) continue;
        ++pages;
        s_closed = -1;
        wrong += G_MenuOptionsAction(owner, &back) != MOTECH_OK || s_closed != owner;
    }
    Test_Check(pages >= 5 && wrong == 0, "back closes every Options page");
}

static void options_links(void)
{
    game_up();
    int links = 0, wrong = 0;
    for (int owner = 0; owner < 30000; ++owner) {
        const OptPage *page = Options_PageFind(owner);
        for (int i = 0; page && i < page->count; ++i) {
            if (page->rows[i].kind != OPT_ROW_LINK) continue;
            const MwuiAction open = {.kind = MWUI_ACT_ACTIVATE, .id = i + 1};
            ++links;
            s_opened = -1;
            wrong += G_MenuOptionsAction(owner, &open) != MOTECH_OK || s_opened != page->rows[i].target;
        }
    }
    Test_Check(links > 0 && wrong == 0, "every link row opens its page");
}

static void player_options_back(void)
{
    static const int owners[] = {PLAYERS_SCREEN_HUB, PLAYERS_SCREEN_SELECT, PLAYERS_SCREEN_BINDINGS, PLAYERS_SCREEN_RESET,
                                 PLAYERS_SCREEN_KEYBOARD, PLAYERS_SCREEN_GAMEPAD};
    int wrong = 0;
    for (size_t i = 0; i < sizeof owners / sizeof owners[0]; ++i) {
        s_closed = -1;
        wrong += G_MenuPlayersAction(owners[i], &back) != MOTECH_OK || s_closed != owners[i];
    }
    Test_Check(wrong == 0, "back closes every Controls page");
}

/* The menus scenario counts its way down the N64 Options tab of Game, so a row added there must move its presses. The first
 * press from the tabs lands on the first row of the tab. */
static void menus_reach_n64_reset(void)
{
    const OptPage *game = Options_PageFind(RUNNER_OWNER_GAME);
    Test_Check(game != NULL, "the Game page");
    int reset = 0;
    while (reset < game->count && (game->rows[reset].kind != OPT_ROW_LINK || game->rows[reset].target != OPT_PAGE_N64_RESET)) ++reset;
    Test_Check(reset < game->count, "Game links the reset");
    int presses = 1;
    for (int i = 0; i < reset; ++i) presses += game->rows[i].section == game->rows[reset].section;
    const RunnerScenario *menus = runner_scenario_find("menus");
    Test_Check(menus != NULL, "the menus scenario");
    const RunnerStep *open = menus->steps;
    while (open->kind != RUNNER_STEP_END && (open->kind != RUNNER_STEP_OWNER || open->arg != RUNNER_OWNER_N64_RESET)) ++open;
    Test_Check(open->kind == RUNNER_STEP_OWNER && open - menus->steps > presses, "the script opens the reset");
    int downs = 0;
    for (const RunnerStep *step = open - 2; step >= menus->steps && step->kind == RUNNER_STEP_PRESS && step->buttons == RUNNER_DD; --step)
        ++downs;
    Test_Check(downs == presses, "the script presses down as far as the reset row");
}

/* ---- two views share a window at every picture size */

static void split_views(void)
{
    static const int sizes[][2] = {{2560, 1080}, {5120, 1440}, {1024, 768}, {1000, 1000}, {800, 1280},
                                   {320, 240},   {1920, 1080}, {2560, 1440}, {3840, 2160}, {7680, 4320}};
    static const int ports[] = {0, 1};
    int wrong = 0;
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        const float w = (float)sizes[i][0], h = (float)sizes[i][1];
        Com_SplitSeatSurface surfaces[COM_SEAT_MAX] = {0};
        for (int seat = 0; seat < COM_SEAT_MAX; ++seat) surfaces[seat] = (Com_SplitSeatSurface){0, w, h};
        Com_SurfaceDivision division = {.width = w, .height = h, .ideal_cell_aspect = 4.0f / 3.0f, .count = 2};
        static Com_SplitRoute route;
        Com_SurfaceTarget a, b;
        if (Com_SplitApplyLayout(COM_SPLIT_LAYOUT_COLUMNS, 2, &division) != COM_SPLIT_OK ||
            Com_SplitRouteViews(&route, division, surfaces, ports, 2, w, h, 4.0f / 3.0f) != COM_SPLIT_OK ||
            Com_SplitTarget(&route, 0, &a) != COM_SPLIT_OK || Com_SplitTarget(&route, 1, &b) != COM_SPLIT_OK) {
            ++wrong;
            continue;
        }
        const float area = a.rect.width * a.rect.height + b.rect.width * b.rect.height;
        wrong += a.rect.left < 0.0f || a.rect.top < 0.0f || b.rect.left + b.rect.width > w + 1.0f ||
                 b.rect.top + b.rect.height > h + 1.0f || b.rect.left + 1.0f < a.rect.left + a.rect.width ||
                 fabsf(area - w * h) > w + h;
    }
    Test_Check(wrong == 0, "two columns fill every window without overlap");
}

static bool inside(const Com_ViewRect *view, float width, float height)
{
    return view->width >= 1.0f && view->height >= 1.0f && view->left >= 0.0f && view->top >= 0.0f &&
           view->left + view->width <= width + 1.0f && view->top + view->height <= height + 1.0f;
}

static bool covers(const Com_ViewRect *a, const Com_ViewRect *b)
{
    const float across = fminf(a->left + a->width, b->left + b->width) - fmaxf(a->left, b->left);
    const float down = fminf(a->top + a->height, b->top + b->height) - fmaxf(a->top, b->top);
    return across > 1.0f && down > 1.0f;
}

/* Divides a window and counts the views that leave it, have no area or cover another one. */
static int split_faults(float width, float height, int views, int layout)
{
    static const Com_SplitSeatSurface surfaces[COM_SEAT_MAX];
    static const int ports[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
    Com_SurfaceDivision division = {.width = width, .height = height, .ideal_cell_aspect = 4.0f / 3.0f, .count = views};
    static Com_SplitRoute route;
    Com_SurfaceTarget at[sizeof ports / sizeof ports[0]];
    Test_Check(Com_SplitApplyLayout(layout, views, &division) == COM_SPLIT_OK &&
                   Com_SplitRouteViews(&route, division, surfaces, ports, views, width, height, 4.0f / 3.0f) == COM_SPLIT_OK,
               "the window is divided");
    int faults = 0;
    for (int i = 0; i < views; ++i) {
        Test_Check(Com_SplitTarget(&route, i, &at[i]) == COM_SPLIT_OK, "the view has a place");
        faults += !inside(&at[i].rect, width, height);
        for (int other = 0; other < i; ++other) faults += covers(&at[i].rect, &at[other].rect);
    }
    return faults;
}

/* One to sixteen views share every window in both layouts. */
static void split_to_sixteen(void)
{
    static const float sizes[][2] = {{640, 480},   {1920, 1080}, {3840, 2160}, {5120, 1440},
                                     {1000, 1000}, {800, 1280},  {1337, 777},  {419, 1999}};
    int faults = 0;
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i)
        for (int views = 1; views <= 16; ++views)
            for (int layout = 0; layout < COM_SPLIT_LAYOUT_COUNT; ++layout)
                faults += split_faults(sizes[i][0], sizes[i][1], views, layout);
    Test_Check(faults == 0, "every view has a part of the window of its own");
}

static const struct {
    const char *name;
    void (*run)(void);
} flows[] = {
#define FLOW(name) {#name, name}
    FLOW(match_1p_hopeless), FLOW(match_2p_hopeless), FLOW(match_3p_hopeless), FLOW(match_4p_hopeless),
    FLOW(match_4p_stronghold), FLOW(console_2p_hopeless), FLOW(console_3p_cathedral), FLOW(demo_3bot_stronghold),
    FLOW(match_random_cast), FLOW(match_every_count), FLOW(cheats_all_open), FLOW(levels_1p), FLOW(levels_2p), FLOW(levels_3p), FLOW(levels_4p),
    FLOW(levels_5p), FLOW(levels_6p), FLOW(levels_7p), FLOW(levels_8p), FLOW(split_to_sixteen),
    FLOW(select_cursors), FLOW(select_take_back), FLOW(options_back), FLOW(options_links), FLOW(player_options_back),
    FLOW(split_views), FLOW(match_of_the_net_starts), FLOW(menus_reach_n64_reset), FLOW(console_open_is_told),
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
