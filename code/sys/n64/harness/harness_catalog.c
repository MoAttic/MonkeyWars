/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "harness_catalog.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The arena, weapon and demo tables and the seed parsers are the engine's (code/qcommon/com_matchspec.h): the harness
 * and the console commands read one source. */
_Static_assert((int)HARNESS_LEVELS == (int)COM_MATCH_LEVELS && (int)HARNESS_CHARACTERS == (int)COM_MATCH_CHARACTERS &&
                   (int)HARNESS_WEAPONS == (int)COM_MATCH_WEAPONS && (int)HARNESS_PADS == (int)COM_MATCH_SEATS &&
                   (int)HARNESS_DEMO_BOTS_MIN == (int)COM_MATCH_BOTS_MIN &&
                   (int)HARNESS_DEMO_LEVELS == (int)COM_MATCH_DEMO_LEVELS &&
                   (int)HARNESS_DEMO_CHARACTERS == (int)COM_MATCH_DEMO_CHARACTERS &&
                   (int)HARNESS_DEMO_KIND == (int)COM_MATCH_MODE_INDIVIDUAL &&
                   (int)NATIVE_HARNESS_SEATS == (int)COM_MATCH_SEATS,
               "the harness catalog and the engine's match spec agree on the cartridge's counts");

const char *harness_level_name(int level)
{
    return Com_MatchLevelName(level);
}

int harness_demo_level(int index)
{
    Com_MatchSpec spec;
    return index >= 0 && index < HARNESS_DEMO_LEVELS && Com_MatchSpecDemo((size_t)index, &spec) ? spec.map : -1;
}
int harness_demo_character(int index)
{
    return Com_MatchDemoCharacter(index);
}

/* The spec and match conversion is match_bridge.h's (NativeMatch_FromSpec), shared with the console loader. */

/* Every demo the cartridge can draw, by bot count then by its level list. */
static const HarnessDemo demos[] = {
    {0, "demo-2bot-proving-grounds", 2, 0}, {1, "demo-2bot-grim-retreat", 2, 3},
    {2, "demo-2bot-hopeless", 2, 27},       {3, "demo-2bot-basic-training", 2, 1},
    {4, "demo-3bot-proving-grounds", 3, 0}, {5, "demo-3bot-grim-retreat", 3, 3},
    {6, "demo-3bot-hopeless", 3, 27},       {7, "demo-3bot-basic-training", 3, 1},
    {8, "demo-4bot-proving-grounds", 4, 0}, {9, "demo-4bot-grim-retreat", 4, 3},
    {10, "demo-4bot-hopeless", 4, 27},      {11, "demo-4bot-basic-training", 4, 1},
};

size_t harness_demo_count(void) { return sizeof demos / sizeof demos[0]; }
const HarnessDemo *harness_demo(size_t index) { return index < harness_demo_count() ? &demos[index] : NULL; }

/* ---- scripts. Timeouts are generous bounds in controller polls; a step ends as soon as its condition holds. */
#define P1 0x1
#define ALL 0xF
#define WAIT 2400 /* the longest a screen may take to come up, polls */
#define LOAD 6000 /* a level load, polls */
#define PRESS(mask, button, note) {HARNESS_STEP_PRESS, mask, button, 12, 4, note}
#define OWNER(owner, note) {HARNESS_STEP_OWNER, P1, 0, owner, WAIT, note}
#define MATCH_ON(note) {HARNESS_STEP_MATCH, P1, 0, 1, LOAD, note}
#define MATCH_OFF(note) {HARNESS_STEP_MATCH, P1, 0, 0, LOAD, note}
#define IDLE(polls) {HARNESS_STEP_IDLE, P1, 0, 0, polls, "settle"}
#define COMBAT(mask, polls, note) {HARNESS_STEP_COMBAT, mask, 0, 0, polls, note}
#define MEASURE(combat, polls) {HARNESS_STEP_MEASURE, ALL, 0, combat, polls, "frame times"}
#define START_MATCH(note) {HARNESS_STEP_START, P1, 0, 0, 0, note}
#define CHEATS {HARNESS_STEP_CHEATS, P1, 0, 0, 0, "every cartridge cheat code"}
#define END {HARNESS_STEP_END, 0, 0, 0, 0, "end"}
/* A line typed at the in game console as a player types it (the grave key, the line, Enter), and the check that the match the
 * game seated is the scenario's. The console takes the place of the harness's own START request. */
#define CONSOLE(line) {HARNESS_STEP_CONSOLE, P1, 0, 0, 600, line}
#define SEATED {HARNESS_STEP_SEATED, P1, 0, 0, LOAD, "the seated match is what the console asked for"}
/* The size of the game's screen, remembered and then required again. The cartridge has a video mode switch of 20 frames,
 * so a screen that restores the mode through it has that long and a settle to be back. */
#define SCREEN_MARK(note) {HARNESS_STEP_SCREEN_MARK, P1, 0, 0, 0, note}
#define SCREEN_SAME(note) {HARNESS_STEP_SCREEN_SAME, P1, 0, 0, 240, note}

/* The skipped intro boots straight to the main menu; its rows take input once its whoosh has played. */
#define TO_MAIN_MENU                                                              \
    OWNER(HARNESS_OWNER_MAIN_MENU, "Main Menu"),                                  \
    IDLE(60)

/* A press that opens a screen: the press, the screen it must bring, and the time the screen's whoosh takes to settle. */
#define OPEN(button, owner, note) PRESS(P1, button, note), OWNER(owner, note), IDLE(40)
#define DOWN PRESS(P1, HARNESS_DD, "next row")

/* Quickplay opens its match notice (screen 25) from the main menu; a press there starts the match, as a player's does. */
#define START_QUICKPLAY(note)                                                     \
    START_MATCH(note),                                                            \
    OWNER(HARNESS_OWNER_OPTIONS_TRANSITION, "Quickplay match notice"),            \
    IDLE(20),                                                                     \
    PRESS(P1, HARNESS_A, "start the match"),                                      \
    MATCH_ON("match in play")

/* A demo is watched with neutral pads: any press returns the cartridge's demo to the menu. */
static const HarnessStep demo_steps[] = {
    OWNER(HARNESS_OWNER_MAIN_MENU, "Main Menu"),
    START_MATCH("attract demo, no idle wait"),
    MATCH_ON("demo in play"),
    IDLE(30),
    MEASURE(0, 600),
    END,
};

/* A split screen match of the scenario's humans in active combat, from the main menu with no menu wait. */
static const HarnessStep split_steps[] = {
    TO_MAIN_MENU,
    START_QUICKPLAY("Quickplay match"),
    COMBAT(ALL, 60, "warm up"),
    MEASURE(1, 600),
    END,
};

/* Active combat, then the clock runs out through the cartridge's own time limit path, then the results and player stats
 * screens and back to the menu. */
static const HarnessStep results_steps[] = {
    TO_MAIN_MENU,
    START_QUICKPLAY("Quickplay match with a time limit"),
    COMBAT(ALL, 300, "active combat"),
    {HARNESS_STEP_END_ROUND, P1, 0, NATIVE_HARNESS_END_TIME_UP, 0, "the clock runs out"},
    {HARNESS_STEP_COMBAT, ALL, 0, HARNESS_OWNER_RESULTS, LOAD, "until the time up ends the match"},
    OWNER(HARNESS_OWNER_RESULTS, "Match Results"),
    IDLE(60),
    PRESS(P1, HARNESS_A, "leave the results"),
    MATCH_OFF("back to the frontend"),
    OWNER(HARNESS_OWNER_MAIN_MENU, "a Quickplay match returns to the Main Menu"),
    IDLE(60),
    PRESS(P1, HARNESS_DD, "to Multiplayer"),
    PRESS(P1, HARNESS_DD, "to Player Stats"),
    PRESS(P1, HARNESS_A, "open Player Stats"),
    OWNER(HARNESS_OWNER_PLAYER_STATS, "Player Stats with this match counted"),
    IDLE(60),
    PRESS(P1, HARNESS_B, "leave the player stats"),
    OWNER(HARNESS_OWNER_MAIN_MENU, "Main Menu"),
    END,
};

/* Pause, resume from the pause menu, pause again into its tabbed options and back, then the confirmation it guards, whose
 * default answer keeps the match. The pause rows are Resume, Options, Next Match (the Skip Map row) and the confirmation,
 * because the Quickplay match is a Quickmatch match and keeps that row. The tabbed options run in the
 * frontend's small video mode: the Pause Menu they return to, the match resumed from it and the next pause must all be
 * back at the match's screen size, or the pause panel and the match are drawn blown up. */
static const HarnessStep pause_steps[] = {
    TO_MAIN_MENU,
    START_QUICKPLAY("Quickplay match"),
    COMBAT(ALL, 300, "active combat"),
    PRESS(P1, HARNESS_START, "pause"),
    OWNER(HARNESS_OWNER_PAUSE_ROOT, "Pause Menu"),
    IDLE(40),
    MEASURE(0, 300),
    SCREEN_MARK("the match's screen size under the first Pause Menu"),
    PRESS(P1, HARNESS_A, "Resume"),
    MATCH_ON("play resumes"),
    COMBAT(ALL, 200, "active combat after resume"),
    PRESS(P1, HARNESS_START, "pause again"),
    OWNER(HARNESS_OWNER_PAUSE_ROOT, "Pause Menu"),
    IDLE(40),
    DOWN,
    OPEN(HARNESS_A, HARNESS_OWNER_TABBED_OPTIONS, "Pause Tabbed Options"),
    PRESS(P1, HARNESS_R, "next tab"),
    IDLE(30),
    PRESS(P1, HARNESS_R, "next tab"),
    IDLE(30),
    OPEN(HARNESS_B, HARNESS_OWNER_PAUSE_ROOT, "back to the Pause Menu"),
    SCREEN_SAME("the Pause Menu after its tabbed options, at the match's screen size"),
    PRESS(P1, HARNESS_A, "Resume"),
    OWNER(HARNESS_OWNER_NONE, "play resumes after the tabbed options"),
    COMBAT(ALL, 200, "active combat after the tabbed options"),
    SCREEN_SAME("the resumed match, at its own screen size"),
    PRESS(P1, HARNESS_START, "pause a third time"),
    OWNER(HARNESS_OWNER_PAUSE_ROOT, "Pause Menu"),
    IDLE(40),
    SCREEN_SAME("the next Pause Menu, at the match's screen size"),
    DOWN, DOWN, DOWN,
    OPEN(HARNESS_A, HARNESS_OWNER_CONFIRM, "the pause menu confirmation"),
    PRESS(P1, HARNESS_A, "its default answer keeps the match"),
    MATCH_ON("still in the match"),
    COMBAT(ALL, 200, "active combat after the pause menu"),
    END,
};

/* One player Trials from the main menu through the profile (played without saving) and Character Select to the trial
 * catalog, whose rows are the level ids. */
#define TO_TRIAL_CHARACTER_SELECT                                                                                  \
    TO_MAIN_MENU,                                                                                                  \
    IDLE(30),                                                                                                      \
    OPEN(HARNESS_A, HARNESS_OWNER_TRIALS, "Trials"),                                                               \
    OPEN(HARNESS_A, HARNESS_OWNER_PROFILE, "1 Player Trials profile"),                                             \
    IDLE(60),                                                                                                      \
    PRESS(P1, HARNESS_DR, "Done"),                                                                                 \
    IDLE(20),                                                                                                      \
    PRESS(P1, HARNESS_A, "play without saving"),                                                                   \
    IDLE(200),                                                                                                     \
    PRESS(P1, HARNESS_DL, "OK"),                                                                                   \
    IDLE(20),                                                                                                      \
    {HARNESS_STEP_ADVANCE, P1, HARNESS_A, HARNESS_OWNER_CHARACTER_SELECT, WAIT,                                    \
     "accept, and New Game when the Controller Pak holds a profile"},                                              \
    OWNER(HARNESS_OWNER_CHARACTER_SELECT, "Trials Character Select"),                                              \
    IDLE(40)
#define TO_TRIAL_CATALOG                                                                                           \
    TO_TRIAL_CHARACTER_SELECT,                                                                                     \
    OPEN(HARNESS_A, HARNESS_OWNER_TRIAL_CATALOG, "Trial catalog")
/* The boss trials are the presets of the second character on Trials Character Select: with the first character the
 * rows 9 and 22 place no boss, so a boss scenario moves the cursor once before it accepts. */
#define TO_BOSS_CATALOG                                                                                            \
    TO_TRIAL_CHARACTER_SELECT,                                                                                     \
    PRESS(P1, HARNESS_DR, "the second character"),                                                                 \
    IDLE(20),                                                                                                      \
    OPEN(HARNESS_A, HARNESS_OWNER_TRIAL_CATALOG, "Trial catalog")
/* A step on the catalog map from one row to its neighbour (g_trialCatalogueStages): up, or the side of index 0 (right)
 * or index 1 (left). */
#define MAP(button, note) PRESS(P1, button, note), IDLE(20)
/* A boss trial: the level starts, the preset's boss opponent kind is placed, the boss fight runs in measured combat,
 * the first human wins through the score limit path and the trial results open, then the results are left. */
#define BOSS_FIGHT(level, kind)                                                                                    \
    {HARNESS_STEP_LEVEL, P1, 0, level, LOAD, "the boss trial in play"},                                            \
    {HARNESS_STEP_BOSS, P1, 0, kind, WAIT, "the boss encounter's opponent was placed"},                            \
    COMBAT(P1, 200, "active combat against the boss"),                                                             \
    {HARNESS_STEP_MEASURE, P1, 0, HARNESS_MEASURE_COMBAT, 300, "frame times against the boss"},                    \
    {HARNESS_STEP_END_ROUND, P1, 0, NATIVE_HARNESS_END_WIN, 0, "the first human reaches the score limit"},        \
    {HARNESS_STEP_COMBAT, P1, 0, HARNESS_OWNER_TRIAL_RESULTS, LOAD, "until the win ends the trial"},               \
    OWNER(HARNESS_OWNER_TRIAL_RESULTS, "Trial Results"),                                                           \
    IDLE(60),                                                                                                      \
    PRESS(P1, HARNESS_A, "leave the results"),                                                                     \
    MATCH_OFF("back to the frontend"),                                                                             \
    IDLE(120),                                                                                                     \
    END

/* CATHEDRAL (row 4): the Bastille shield opponent, kind 12. */
static const HarnessStep boss_bastille_steps[] = {
    TO_BOSS_CATALOG,
    MAP(HARNESS_DU, "up to CROSSROADS"),
    MAP(HARNESS_DU, "up to CATHEDRAL"),
    PRESS(P1, HARNESS_A, "the CATHEDRAL trial"),
    BOSS_FIGHT(HARNESS_LEVEL_CATHEDRAL, HARNESS_BOSS_BASTILLE),
};

/* WAREHOUSE (row 9): the Mantid, kind 13, five steps up from the first row. */
static const HarnessStep boss_mantid_steps[] = {
    TO_BOSS_CATALOG,
    MAP(HARNESS_DU, "up"), MAP(HARNESS_DU, "up"), MAP(HARNESS_DU, "up"), MAP(HARNESS_DU, "up"),
    MAP(HARNESS_DU, "up to WAREHOUSE"),
    PRESS(P1, HARNESS_A, "the WAREHOUSE trial"),
    BOSS_FIGHT(HARNESS_LEVEL_WAREHOUSE, HARNESS_BOSS_MANTID),
};

/* AMPHITHEATER (row 22): the boss, kind 14. The map leads up, up, left, up, right, up, up, left, up. */
static const HarnessStep boss_boss_steps[] = {
    TO_BOSS_CATALOG,
    MAP(HARNESS_DU, "up"), MAP(HARNESS_DU, "up"), MAP(HARNESS_DL, "left"), MAP(HARNESS_DU, "up"),
    MAP(HARNESS_DR, "right"), MAP(HARNESS_DU, "up"), MAP(HARNESS_DU, "up"), MAP(HARNESS_DL, "left"),
    MAP(HARNESS_DU, "up to AMPHITHEATER"),
    PRESS(P1, HARNESS_A, "the AMPHITHEATER trial"),
    BOSS_FIGHT(HARNESS_LEVEL_AMPHITHEATER, HARNESS_BOSS_BOSS),
};

/* STARLIGHT (row 35): the Tal Set escort, kind 15. The map leads up, up, left, then up five times. */
static const HarnessStep boss_talset_steps[] = {
    TO_BOSS_CATALOG,
    MAP(HARNESS_DU, "up"), MAP(HARNESS_DU, "up"), MAP(HARNESS_DL, "left"), MAP(HARNESS_DU, "up"),
    MAP(HARNESS_DU, "up"), MAP(HARNESS_DU, "up"), MAP(HARNESS_DU, "up"), MAP(HARNESS_DU, "up to STARLIGHT"),
    PRESS(P1, HARNESS_A, "the STARLIGHT trial"),
    BOSS_FIGHT(HARNESS_LEVEL_STARLIGHT, HARNESS_BOSS_TALSET),
};

/* The trial match, which the first human wins through the cartridge's score limit path, and the trial results. */
static const HarnessStep trials_steps[] = {
    TO_TRIAL_CATALOG,
    PRESS(P1, HARNESS_A, "the first trial"),
    MATCH_ON("trial in play"),
    COMBAT(P1, 200, "active combat"),
    {HARNESS_STEP_END_ROUND, P1, 0, NATIVE_HARNESS_END_WIN, 0, "the first human reaches the score limit"},
    {HARNESS_STEP_COMBAT, P1, 0, HARNESS_OWNER_TRIAL_RESULTS, LOAD, "until the win ends the trial"},
    OWNER(HARNESS_OWNER_TRIAL_RESULTS, "Trial Results"),
    IDLE(60),
    PRESS(P1, HARNESS_A, "leave the results"),
    MATCH_OFF("back to the frontend"),
    IDLE(120),
    END,
};

/* The CATHEDRAL trial on a fresh profile: its results open on the Results model preview (screen 18), the match ends
 * under it and the frontend keeps drawing the preview, then the node pair menu (screen 33) opens and cancels back to
 * Results before Continue leaves for the trial catalog. */
static const HarnessStep trials_cathedral_steps[] = {
    TO_TRIAL_CATALOG,
    /* The catalog is a map: each row names its neighbour per direction (g_trialCatalogueStages), and up leads from
     * PROVING GROUNDS (row 0) to CROSSROADS (row 2) and on to CATHEDRAL (row 4). */
    PRESS(P1, HARNESS_DU, "up to CROSSROADS"),
    IDLE(20),
    PRESS(P1, HARNESS_DU, "up to CATHEDRAL"),
    IDLE(20),
    PRESS(P1, HARNESS_A, "the CATHEDRAL trial"),
    {HARNESS_STEP_LEVEL, P1, 0, HARNESS_LEVEL_CATHEDRAL, LOAD, "CATHEDRAL in play"},
    COMBAT(P1, 200, "active combat"),
    {HARNESS_STEP_END_ROUND, P1, 0, NATIVE_HARNESS_END_WIN, 0, "the first human reaches the score limit"},
    {HARNESS_STEP_COMBAT, P1, 0, HARNESS_OWNER_TRIAL_RESULTS, LOAD, "until the win ends the trial"},
    OWNER(HARNESS_OWNER_TRIAL_RESULTS, "Results model preview"),
    MATCH_OFF("the match ends under the results preview"),
    IDLE(600),
    OWNER(HARNESS_OWNER_TRIAL_RESULTS, "the reward model preview still drawn"),
    PRESS(P1, HARNESS_A, "open and cancel the node pair menu from Results"),
    IDLE(20),
    PRESS(P1, HARNESS_DL, "focus Continue on Results"),
    IDLE(20),
    PRESS(P1, HARNESS_A, "leave the results"),
    OWNER(HARNESS_OWNER_TRIAL_CATALOG, "back to the trial catalog"),
    END,
};

/* Four players on Character Select, every cursor sweeping the roster: each move loads the next preview model. */
static const HarnessStep charselect_steps[] = {
    TO_MAIN_MENU,
    DOWN,
    OPEN(HARNESS_A, HARNESS_OWNER_MULTIPLAYER, "Multiplayer"),
    DOWN,
    OPEN(HARNESS_A, HARNESS_OWNER_PLAYER_COUNT, "Create Match player count"),
    DOWN, DOWN, DOWN,
    OPEN(HARNESS_A, HARNESS_OWNER_CHARACTER_SELECT, "4 player Character Select"),
    {HARNESS_STEP_MEASURE, ALL, HARNESS_DR, HARNESS_MEASURE_TAP, 600, "every cursor sweeps the roster"},
    OWNER(HARNESS_OWNER_CHARACTER_SELECT, "still on Character Select"),
    END,
};

/* Every cartridge cheat code, then a four player match of random characters in active combat. */
static const HarnessStep cheat_steps[] = {
    TO_MAIN_MENU,
    CHEATS,
    START_QUICKPLAY("Quickplay match with every cheat on"),
    COMBAT(ALL, 1200, "active combat with cheats"),
    END,
};

/* Every frontend screen from the main menu and back, on the d-pad, A and B a player uses. The main menu rows are Trials,
 * Multiplayer, Player Stats, Options and Quit Game. A page a child returns to focuses its first row again. */
static const HarnessStep menu_steps[] = {
    TO_MAIN_MENU,
    OPEN(HARNESS_A, HARNESS_OWNER_TRIALS, "Trials"),
    OPEN(HARNESS_B, HARNESS_OWNER_MAIN_MENU, "back to the Main Menu"),
    DOWN,
    OPEN(HARNESS_A, HARNESS_OWNER_MULTIPLAYER, "Multiplayer"),
    OPEN(HARNESS_A, HARNESS_OWNER_QUICKPLAY_COUNT, "Quickplay player count"),
    OPEN(HARNESS_B, HARNESS_OWNER_MULTIPLAYER, "back to Multiplayer"),
    DOWN,
    OPEN(HARNESS_A, HARNESS_OWNER_PLAYER_COUNT, "Create Match player count"),
    OPEN(HARNESS_B, HARNESS_OWNER_MULTIPLAYER, "back to Multiplayer"),
    OPEN(HARNESS_B, HARNESS_OWNER_MAIN_MENU, "back to the Main Menu"),
    DOWN, DOWN,
    OPEN(HARNESS_A, HARNESS_OWNER_PLAYER_STATS, "Player Stats"),
    OPEN(HARNESS_B, HARNESS_OWNER_MAIN_MENU, "back to the Main Menu"),
    DOWN, DOWN, DOWN,
    OPEN(HARNESS_A, HARNESS_OWNER_OPTIONS, "Options"),
    OPEN(HARNESS_A, HARNESS_OWNER_VIDEO, "Video Options"),
    OPEN(HARNESS_B, HARNESS_OWNER_OPTIONS, "back to Options"),
    DOWN,
    OPEN(HARNESS_A, HARNESS_OWNER_SOUND, "Sound Options"),
    OPEN(HARNESS_B, HARNESS_OWNER_OPTIONS, "back to Options"),
    DOWN, DOWN,
    OPEN(HARNESS_A, HARNESS_OWNER_CONTROLS, "Control Options"),
    OPEN(HARNESS_B, HARNESS_OWNER_OPTIONS, "back to Options"),
    DOWN, DOWN, DOWN,
    OPEN(HARNESS_A, HARNESS_OWNER_GAME, "Game Options"),
    OPEN(HARNESS_B, HARNESS_OWNER_OPTIONS, "back to Options"),
    DOWN, DOWN, DOWN, DOWN,
    OPEN(HARNESS_A, HARNESS_OWNER_CHEATS, "Cheats"),
    OPEN(HARNESS_B, HARNESS_OWNER_OPTIONS, "back to Options"),
    OPEN(HARNESS_B, HARNESS_OWNER_MAIN_MENU, "back to the Main Menu"),
    END,
};

/* Quickplay seated by console commands: mode, players, then map, which starts the match. Its notice screen takes the press
 * a player's Quickplay takes. The seated match must be the scenario's, and the level the running match shows too. */
#define CONSOLE_QUICKPLAY(mode_line, players_line, map_line, level)                             \
    TO_MAIN_MENU,                                                                               \
    CONSOLE(mode_line),                                                                         \
    CONSOLE(players_line),                                                                      \
    CONSOLE(map_line),                                                                          \
    OWNER(HARNESS_OWNER_OPTIONS_TRANSITION, "Quickplay match notice"),                          \
    IDLE(20),                                                                                   \
    PRESS(P1, HARNESS_A, "start the match"),                                                    \
    MATCH_ON("match in play"),                                                                  \
    SEATED,                                                                                     \
    {HARNESS_STEP_LEVEL, P1, 0, level, LOAD, "the console's arena is the one in play"},        \
    COMBAT(ALL, 60, "warm up"),                                                                 \
    END
static const HarnessStep console_2p_steps[] = {
    CONSOLE_QUICKPLAY("mode bloodlust", "players 2", "map hopeless", 27)};
static const HarnessStep console_3p_steps[] = {
    CONSOLE_QUICKPLAY("mode fragtag", "players 3", "map cathedral", 4)};
/* A demo from the console: no humans, three bots, then map starts it from the main menu with no idle wait. */
static const HarnessStep console_demo_steps[] = {
    OWNER(HARNESS_OWNER_MAIN_MENU, "Main Menu"),
    CONSOLE("players 0"),
    CONSOLE("bots 3"),
    CONSOLE("map stronghold"),
    MATCH_ON("demo in play"),
    SEATED,
    {HARNESS_STEP_LEVEL, P1, 0, 33, LOAD, "the console's arena is the one in play"},
    IDLE(30),
    END,
};

#define NO_LIMIT 0
#define SEATS(a, b, c, d) {a, b, c, d}
#define ATTRACT(bots, level) {NATIVE_HARNESS_ATTRACT, 0, bots, level, HARNESS_DEMO_KIND, 0, 0, 0, 2, SEATS(-1, -1, -1, -1), 0, SEATS(-1, -1, -1, -1)}
#define QUICK(humans, level, minutes, chars) {NATIVE_HARNESS_QUICKPLAY, humans, 4 - (humans), level, 2, minutes, 0, 0, 2, chars, 0, SEATS(-1, -1, -1, -1)}
#define QUICK_KIND(humans, level, kind) {NATIVE_HARNESS_QUICKPLAY, humans, 4 - (humans), level, kind, 0, 0, 0, 2, SEATS(-1, -1, -1, -1), 0, SEATS(-1, -1, -1, -1)}

static const HarnessScenario scenarios[] = {
    /* Default set: the trouble level first, the heaviest load of each player count. */
    {"demo-4bot-hopeless", "Attract Demo with 4 Bots on Hopeless", "Cartridge attract demo, 4 bots on HOPELESS", HARNESS_SUITE_DEMO, 1, 1, 1,
     ATTRACT(4, HARNESS_LEVEL_HOPELESS), demo_steps, "Main Menu, attract demo"},
    {"split-1p-hopeless", "1 Player Fullscreen on Hopeless", "1 player and 3 bots on HOPELESS, active combat", HARNESS_SUITE_DEMO, 1, 1, 1,
     QUICK(1, HARNESS_LEVEL_HOPELESS, NO_LIMIT, SEATS(0, 3, 8, 5)), split_steps, "Main Menu, 1 view"},
    {"split-2p-hopeless", "2 Player Split Screen on Hopeless", "2 players and 2 bots on HOPELESS, active combat", HARNESS_SUITE_DEMO, 1, 1, 1,
     QUICK(2, HARNESS_LEVEL_HOPELESS, NO_LIMIT, SEATS(0, 3, 8, 5)), split_steps, "Main Menu, 2 views"},
    {"split-3p-hopeless", "3 Player Split Screen on Hopeless", "3 players and 1 bot on HOPELESS, active combat", HARNESS_SUITE_DEMO, 1, 1, 1,
     QUICK(3, HARNESS_LEVEL_HOPELESS, NO_LIMIT, SEATS(0, 3, 8, 5)), split_steps, "Main Menu, 3 views"},
    {"split-4p-hopeless", "4 Player Split Screen on Hopeless", "4 players on HOPELESS, active combat", HARNESS_SUITE_DEMO, 1, 1, 1,
     QUICK(4, HARNESS_LEVEL_HOPELESS, NO_LIMIT, SEATS(0, 3, 8, 5)), split_steps, "Main Menu, 4 views"},
    {"split-4p-stronghold", "4 Player Split Screen on Stronghold", "4 players on STRONGHOLD, active combat", HARNESS_SUITE_DEMO, 1, 1, 1,
     QUICK(4, 33, NO_LIMIT, SEATS(1, 2, 4, 6)), split_steps, "Main Menu, 4 views"},
    {"menus", "Every Menu Screen", "Every frontend screen", HARNESS_SUITE_MENU, 0, 0, 1,
     QUICK(1, 0, NO_LIMIT, SEATS(-1, -1, -1, -1)), menu_steps,
     "Main Menu, Trials, Multiplayer, Quickplay player count, Create Match player count, Player Stats, Options, "
     "Video, Sound, Control, Game, Cheats"},
    {"charselect-4p-sweep", "Character Select with 4 Players", "4 players sweeping Character Select", HARNESS_SUITE_MENU, 1, 1, 1,
     QUICK(4, 0, NO_LIMIT, SEATS(-1, -1, -1, -1)), charselect_steps,
     "Multiplayer, Create Match player count, Character Select previews"},
    {"match-results-1p", "Match Results and Player Stats", "1 player match to its time limit, Results and Player Stats", HARNESS_SUITE_GAMEPLAY, 0, 0, 1,
     QUICK(1, 0, 1, SEATS(-1, -1, -1, -1)), results_steps, "time up, Match Results, Player Stats"},
    {"trials-1p-win", "1 Player Trials Win", "1 Player Trials won through the score limit", HARNESS_SUITE_GAMEPLAY, 0, 0, 1,
     QUICK(1, 0, NO_LIMIT, SEATS(-1, -1, -1, -1)), trials_steps,
     "Trials, profile, Trials Character Select, trial catalog, trial win, Trial Results"},
    {"trials-1p-cathedral-preview", "1 Player Trials Win on Cathedral with Results Model",
     "1 Player Trials won on CATHEDRAL, its Results model preview", HARNESS_SUITE_GAMEPLAY,
     0, 0, 1, QUICK(1, HARNESS_LEVEL_CATHEDRAL, NO_LIMIT, SEATS(-1, -1, -1, -1)), trials_cathedral_steps,
     "trial catalog row 4, CATHEDRAL win, Results model preview with its reward model and badge after the match ends"},
    {"trials-1p-boss-bastille", "1 Player Trials Boss Battle with the Bastille Shield on Cathedral",
     "1 Player Trials CATHEDRAL, Bastille shield opponent (kind 12), boss combat and win", HARNESS_SUITE_GAMEPLAY, 1, 1, 1,
     QUICK(1, HARNESS_LEVEL_CATHEDRAL, NO_LIMIT, SEATS(-1, -1, -1, -1)), boss_bastille_steps,
     "trial catalog row 4, Bastille shield opponent, boss combat, trial win, Trial Results"},
    {"trials-1p-boss-mantid", "1 Player Trials Boss Battle with the Mantid on Warehouse",
     "1 Player Trials WAREHOUSE, Mantid opponent (kind 13), boss combat and win", HARNESS_SUITE_GAMEPLAY, 1, 1, 1,
     QUICK(1, HARNESS_LEVEL_WAREHOUSE, NO_LIMIT, SEATS(-1, -1, -1, -1)), boss_mantid_steps,
     "trial catalog row 9, Mantid opponent, boss combat, trial win, Trial Results"},
    {"trials-1p-boss-fight", "1 Player Trials Boss Battle on Amphitheater",
     "1 Player Trials AMPHITHEATER, boss opponent (kind 14), boss combat and win", HARNESS_SUITE_GAMEPLAY, 1, 1, 1,
     QUICK(1, HARNESS_LEVEL_AMPHITHEATER, NO_LIMIT, SEATS(-1, -1, -1, -1)), boss_boss_steps,
     "trial catalog row 22, boss opponent, boss combat, trial win, Trial Results"},
    {"trials-1p-boss-talset", "1 Player Trials Boss Battle with the Tal Set Escort on Starlight",
     "1 Player Trials STARLIGHT, Tal Set escort (kind 15), boss combat and win", HARNESS_SUITE_GAMEPLAY, 1, 1, 1,
     QUICK(1, HARNESS_LEVEL_STARLIGHT, NO_LIMIT, SEATS(-1, -1, -1, -1)), boss_talset_steps,
     "trial catalog row 35, Tal Set escort, boss combat, trial win, Trial Results"},
    {"pause-4p", "Pause Menu and Pause Options with 4 Players", "4 player match, pause, resume, tabbed options and the confirmation", HARNESS_SUITE_GAMEPLAY, 1, 0, 1,
     QUICK(4, 3, NO_LIMIT, SEATS(-1, -1, -1, -1)), pause_steps, "Pause Menu, Pause Tabbed Options, confirmation"},
    {"cheats-4p-random", "Every Cheat Code with 4 Random Characters", "Every cheat code, 4 random characters", HARNESS_SUITE_GAMEPLAY, 0, 0, 1,
     QUICK(4, HARNESS_LEVEL_HOPELESS, NO_LIMIT, SEATS(-1, -1, -1, -1)), cheat_steps,
     "every cheat code, random characters, active combat"},
    /* The in game console starts the match: its commands are typed as key events, and the game must seat what they asked for. */
    {"console-quickplay-2p-hopeless", "Console Quickplay with 2 Players on Hopeless",
     "mode bloodlust, players 2, map hopeless typed at the console", HARNESS_SUITE_GAMEPLAY, 0, 0, 1,
     QUICK_KIND(2, HARNESS_LEVEL_HOPELESS, 2), console_2p_steps, "Main Menu, console, Quickplay notice, 2 views"},
    {"console-quickplay-3p-cathedral", "Console Quickplay with 3 Players on Cathedral",
     "mode fragtag, players 3, map cathedral typed at the console", HARNESS_SUITE_GAMEPLAY, 0, 0, 1,
     QUICK_KIND(3, HARNESS_LEVEL_CATHEDRAL, 1), console_3p_steps, "Main Menu, console, Quickplay notice, 3 views"},
    {"console-demo-3bot-stronghold", "Console Demo with 3 Bots on Stronghold",
     "players 0, bots 3, map stronghold typed at the console", HARNESS_SUITE_DEMO, 0, 0, 1,
     ATTRACT(3, 33), console_demo_steps, "Main Menu, console, attract demo"},
    /* The rest of the cartridge's demo space. */
    {"demo-2bot-proving-grounds", "Attract Demo with 2 Bots on Proving Grounds", "Cartridge attract demo, 2 bots on PROVING GROUNDS", HARNESS_SUITE_DEMO, 1, 1, 2,
     ATTRACT(2, 0), demo_steps, "attract demo"},
    {"demo-3bot-grim-retreat", "Attract Demo with 3 Bots on Grim Retreat", "Cartridge attract demo, 3 bots on GRIM RETREAT", HARNESS_SUITE_DEMO, 1, 1, 2,
     ATTRACT(3, 3), demo_steps, "attract demo"},
    {"demo-4bot-basic-training", "Attract Demo with 4 Bots on Basic Training", "Cartridge attract demo, 4 bots on BASIC TRAINING", HARNESS_SUITE_DEMO, 1, 1, 2,
     ATTRACT(4, 1), demo_steps, "attract demo"},
    /* Levels with open sky, for the native sky parity runs. */
    {"demo-4bot-crossroads", "Attract Demo with 4 Bots on Crossroads", "Cartridge attract demo, 4 bots on CROSSROADS", HARNESS_SUITE_DEMO, 1, 1, 2,
     ATTRACT(4, 2), demo_steps, "attract demo"},
    {"demo-4bot-fallout", "Attract Demo with 4 Bots on Fallout", "Cartridge attract demo, 4 bots on FALLOUT", HARNESS_SUITE_DEMO, 1, 1, 2,
     ATTRACT(4, 5), demo_steps, "attract demo"},
    {"demo-4bot-dire-straight", "Attract Demo with 4 Bots on Dire Straight", "Cartridge attract demo, 4 bots on DIRE STRAIGHT", HARNESS_SUITE_DEMO, 1, 1, 2,
     ATTRACT(4, 7), demo_steps, "attract demo"},
    {"demo-4bot-prey", "Attract Demo with 4 Bots on Prey", "Cartridge attract demo, 4 bots on PREY", HARNESS_SUITE_DEMO, 1, 1, 2,
     ATTRACT(4, 8), demo_steps, "attract demo"},
};

/* ---- Layer 3, permutation: every player count with every level and both Quickplay kinds, built once from the level
 * list. The id reads match-<humans>p-<level>-<kind>, such as match-2p-hopeless-bloodlust. */
enum { PERM_KINDS = 2, PERM_PLAYERS = 4, PERM_TOTAL = HARNESS_LEVELS * PERM_KINDS * PERM_PLAYERS, PERM_TEXT = 128 };
static const HarnessStep perm_steps[] = {
    TO_MAIN_MENU,
    START_QUICKPLAY("Quickplay match"),
    COMBAT(ALL, 120, "active combat"),
    END,
};
static HarnessScenario perm[PERM_TOTAL];
static char perm_text[PERM_TOTAL][3][PERM_TEXT];
static int perm_built;

static void level_words(int level, char *slug, char *title, size_t size)
{
    const char *name = Com_MatchLevelName(level);
    size_t n = 0;
    for (; name[n] && n + 1 < size; ++n) {
        const int first = n == 0 || name[n - 1] == ' ';
        slug[n] = name[n] == ' ' ? '-' : (char)tolower((unsigned char)name[n]);
        title[n] = first ? name[n] : (char)tolower((unsigned char)name[n]);
    }
    slug[n] = title[n] = 0;
}

static void build_permutations(void)
{
    if (perm_built) return;
    perm_built = 1;
    size_t at = 0;
    for (int level = 0; level < HARNESS_LEVELS; ++level) {
        char slug[48], title[48];
        level_words(level, slug, title, sizeof slug);
        for (int kind = 1; kind <= PERM_KINDS; ++kind) {
            const char *mode = kind == 1 ? "Frag Tag" : "Bloodlust";
            for (int humans = 1; humans <= PERM_PLAYERS; ++humans, ++at) {
                char(*t)[PERM_TEXT] = perm_text[at];
                snprintf(t[0], PERM_TEXT, "match-%dp-%s-%s", humans, slug, kind == 1 ? "fragtag" : "bloodlust");
                snprintf(t[1], PERM_TEXT, "%d Player %s on %s", humans, mode, title);
                snprintf(t[2], PERM_TEXT, "%d players and %d bots, %s on %s", humans, 4 - humans, mode, title);
                HarnessScenario *s = &perm[at];
                s->id = t[0];
                s->name = t[1];
                s->title = t[2];
                s->suite = HARNESS_SUITE_GAMEPLAY;
                s->speed = 0;
                s->gated = 0;
                s->priority = 2;
                s->match = (NativeHarnessMatch)QUICK(humans, level, NO_LIMIT, SEATS(-1, -1, -1, -1));
                s->match.kind = kind;
                s->steps = perm_steps;
                s->covers = "Quickplay match with this player count, mode and level";
            }
        }
    }
}

#define BASE_COUNT (sizeof scenarios / sizeof scenarios[0])
size_t harness_scenario_count(void) { return BASE_COUNT + PERM_TOTAL; }
const HarnessScenario *harness_scenario(size_t index)
{
    build_permutations();
    if (index < BASE_COUNT) return &scenarios[index];
    return index < harness_scenario_count() ? &perm[index - BASE_COUNT] : NULL;
}
const HarnessScenario *harness_scenario_find(const char *id)
{
    for (size_t i = 0; id && i < harness_scenario_count(); ++i)
        if (!strcmp(harness_scenario(i)->id, id)) return harness_scenario(i);
    return NULL;
}
int harness_scenario_layer(const HarnessScenario *scenario)
{
    return scenario && scenario->priority == 1 ? HARNESS_LAYER_SLICE : HARNESS_LAYER_PERMUTATION;
}
size_t harness_scenario_steps(const HarnessScenario *scenario)
{
    size_t n = 0;
    while (scenario && scenario->steps[n].kind != HARNESS_STEP_END) ++n;
    return n;
}

/* ---- seeds: weapons by id and the flags that seed a match */

const char *harness_weapon_name(int weapon)
{
    return Com_MatchWeaponName(weapon);
}
int harness_weapon_find(const char *text)
{
    return Com_MatchWeaponFind(text);
}

static void seed_fail(char *err, size_t size, const char *what, const char *value)
{
    if (err && size) snprintf(err, size, "%s: \"%s\"", what, value);
}

int harness_seed_apply(NativeHarnessMatch *match, HarnessSeedKind kind, const char *value, char *err, size_t err_size)
{
    char *end;
    long n;
    if (!match || !value || !*value) {
        seed_fail(err, err_size, "empty seed", value ? value : "");
        return 0;
    }
    switch (kind) {
    case HARNESS_SEED_BOTS:
    case HARNESS_SEED_VIEWPORTS:
        n = strtol(value, &end, 10);
        if (*end || n < (kind == HARNESS_SEED_BOTS ? HARNESS_DEMO_BOTS_MIN : 0) || n > NATIVE_HARNESS_SEATS) {
            seed_fail(err, err_size, kind == HARNESS_SEED_BOTS ? "bots take 2 to 4" : "viewports take 0 to 4", value);
            return 0;
        }
        if (kind == HARNESS_SEED_BOTS) match->bots = (int)n;
        else match->viewports = (int)n;
        return 1;
    case HARNESS_SEED_ARENA:
        n = Com_MatchLevelFind(value);
        if (n < 0) {
            seed_fail(err, err_size, "no such arena", value);
            return 0;
        }
        match->level = (int)n;
        return 1;
    case HARNESS_SEED_CHARACTERS:
        return Com_MatchParseSeats(value, Com_MatchCharacterFind, match->characters, "no such character list", err,
                                   err_size);
    case HARNESS_SEED_LOADOUTS:
        return Com_MatchParseSeats(value, Com_MatchWeaponFind, match->loadouts, "no such weapon list", err, err_size);
    case HARNESS_SEED_KINDS:
        break;
    }
    return 0;
}
