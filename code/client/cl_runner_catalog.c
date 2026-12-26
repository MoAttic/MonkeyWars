/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cl_runner_catalog.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* The arena, weapon and demo tables and the seed parsers are the engine's (code/qcommon/com_matchspec.h): the runner
 * and the console commands read one source. */
_Static_assert((int)RUNNER_LEVELS == (int)COM_MATCH_LEVELS && (int)RUNNER_CHARACTERS == (int)COM_MATCH_CHARACTERS &&
                   (int)RUNNER_WEAPONS == (int)COM_MATCH_WEAPONS && (int)RUNNER_PADS == (int)COM_MATCH_HUMANS &&
                   (int)RUNNER_HUMANS == (int)COM_MATCH_HUMANS &&
                   (int)RUNNER_DEMO_BOTS_MIN == (int)COM_MATCH_BOTS_MIN &&
                   (int)RUNNER_DEMO_LEVELS == (int)COM_MATCH_DEMO_LEVELS &&
                   (int)RUNNER_DEMO_CHARACTERS == (int)COM_MATCH_DEMO_CHARACTERS &&
                   (int)RUNNER_DEMO_KIND == (int)COM_MATCH_MODE_INDIVIDUAL &&
                   (int)RUNNER_SEATS == (int)COM_MATCH_SEATS,
               "the runner catalog and the engine's match spec agree on the cartridge's counts");

const char *runner_level_name(int level)
{
    return Com_MatchLevelName(level);
}

int runner_demo_level(int index)
{
    Com_MatchSpec spec;
    return index >= 0 && index < RUNNER_DEMO_LEVELS && Com_MatchSpecDemo((size_t)index, &spec) ? spec.map : -1;
}
int runner_demo_character(int index)
{
    return Com_MatchDemoCharacter(index);
}

/* The spec and match conversion is cl_runner.h's (Runner_MatchFromSpec), shared with the console request. */

/* Every demo the cartridge can draw, by bot count then by its level list. */
static const RunnerDemo demos[] = {
    {0, "demo-2bot-proving-grounds", 2, 0}, {1, "demo-2bot-grim-retreat", 2, 3},
    {2, "demo-2bot-hopeless", 2, 27},       {3, "demo-2bot-basic-training", 2, 1},
    {4, "demo-3bot-proving-grounds", 3, 0}, {5, "demo-3bot-grim-retreat", 3, 3},
    {6, "demo-3bot-hopeless", 3, 27},       {7, "demo-3bot-basic-training", 3, 1},
    {8, "demo-4bot-proving-grounds", 4, 0}, {9, "demo-4bot-grim-retreat", 4, 3},
    {10, "4bot-demo-hopeless", 4, 27},     {11, "demo-4bot-basic-training", 4, 1},
};

size_t runner_demo_count(void) { return sizeof demos / sizeof demos[0]; }
const RunnerDemo *runner_demo(size_t index) { return index < runner_demo_count() ? &demos[index] : NULL; }

/* ---- scripts. Timeouts are generous bounds in controller polls; a step ends as soon as its condition holds. */
#define P1 0x1
#define ALL 0xF
#define WAIT 2400 /* the longest a screen may take to come up, polls */
#define LOAD 6000 /* a level load, polls */
#define PRESS(mask, button, note) {RUNNER_STEP_PRESS, mask, button, 12, 4, note}
/* For immediate transitions, hold A for one game frame so the next menu sees its release. */
#define TAP_A(note) {RUNNER_STEP_PRESS, P1, RUNNER_A, 0, 2, note}
#define OWNER(owner, note) {RUNNER_STEP_OWNER, P1, 0, owner, WAIT, note}
#define MATCH_ON(note) {RUNNER_STEP_MATCH, P1, 0, 1, LOAD, note}
#define MATCH_OFF(note) {RUNNER_STEP_MATCH, P1, 0, 0, LOAD, note}
#define IDLE(polls) {RUNNER_STEP_IDLE, P1, 0, 0, polls, "settle"}
#define COMBAT(mask, polls, note) {RUNNER_STEP_COMBAT, mask, 0, 0, polls, note}
#define MEASURE(combat, polls) {RUNNER_STEP_MEASURE, ALL, 0, combat, polls, "frame times"}
#define START_MATCH(note) {RUNNER_STEP_START, P1, 0, 0, 0, note}
#define CHEATS {RUNNER_STEP_CHEATS, P1, 0, 0, 0, "every cartridge cheat code"}
#define END {RUNNER_STEP_END, 0, 0, 0, 0, "end"}
/* A line typed at the in game console as a player types it (the grave key, the line, Enter), and the check that the match the
 * game seated is the scenario's. The console takes the place of the runner's own START request. */
#define CONSOLE(line) {RUNNER_STEP_CONSOLE, P1, 0, 0, 600, line}
#define SEATED {RUNNER_STEP_SEATED, P1, 0, 0, LOAD, "the seated match is what the console asked for"}
/* The size of the game's screen, remembered and then required again. The cartridge has a video mode switch of 20 frames,
 * so a screen that restores the mode through it has that long and a settle to be back. */
#define SCREEN_MARK(note) {RUNNER_STEP_SCREEN_MARK, P1, 0, 0, 0, note}
#define SCREEN_SAME(note) {RUNNER_STEP_SCREEN_SAME, P1, 0, 0, 240, note}

/* The skipped intro boots straight to the main menu; its rows take input once its whoosh has played. */
#define TO_MAIN_MENU                                                              \
    OWNER(RUNNER_OWNER_MAIN_MENU, "Main Menu"),                                  \
    IDLE(60)

/* A press that opens a screen: the press, the screen it must bring, and the time the screen's whoosh takes to settle. */
#define OPEN(button, owner, note) PRESS(P1, button, note), OWNER(owner, note), IDLE(40)
#define DOWN PRESS(P1, RUNNER_DD, "next row")
#define TURN PRESS(P1, RUNNER_DR, "next tab"), IDLE(10)

/* Player Options from its row on the Options page through every page under it and back to Options: Select Players, the six
 * tabs of Game Bindings with the reset confirmation answered No, and Input Devices. The bindings page opens on its player
 * row over the tabs, and the longest tab has six rows between the tabs and Reset Defaults. */
#define PLAYER_OPTIONS_TREE                                                         \
    OPEN(RUNNER_A, RUNNER_OWNER_PLAYER_OPTIONS, "Player Options"),                 \
    OPEN(RUNNER_A, RUNNER_OWNER_SELECT_PLAYERS, "Select Players"),                 \
    OPEN(RUNNER_B, RUNNER_OWNER_PLAYER_OPTIONS, "back to Player Options"),         \
    DOWN,                                                                         \
    OPEN(RUNNER_A, RUNNER_OWNER_BINDINGS, "Game Bindings"),                        \
    DOWN, TURN, TURN, TURN, TURN, TURN, TURN,                                     \
    DOWN, DOWN, DOWN, DOWN, DOWN, DOWN, DOWN,                                     \
    OPEN(RUNNER_A, RUNNER_OWNER_RESET_BINDINGS, "Reset Bindings"),                 \
    OPEN(RUNNER_A, RUNNER_OWNER_BINDINGS, "No keeps the binds"),                   \
    OPEN(RUNNER_B, RUNNER_OWNER_PLAYER_OPTIONS, "back to Player Options"),         \
    DOWN, DOWN,                                                                   \
    OPEN(RUNNER_A, RUNNER_OWNER_INPUT_DEVICES, "Input Devices"),                   \
    OPEN(RUNNER_B, RUNNER_OWNER_PLAYER_OPTIONS, "back to Player Options"),         \
    OPEN(RUNNER_B, RUNNER_OWNER_OPTIONS, "back to Options")

/* Quickmatch opens its match notice (screen 25) from the main menu; a press there starts the match, as a player's does. */
#define START_QUICKMATCH(note)                                                     \
    START_MATCH(note),                                                            \
    OWNER(RUNNER_OWNER_OPTIONS_TRANSITION, "Quickmatch match notice"),            \
    IDLE(20),                                                                     \
    PRESS(P1, RUNNER_A, "start the match"),                                      \
    MATCH_ON("match in play")

/* A demo is watched with neutral pads: any press returns the cartridge's demo to the menu. */
static const RunnerStep demo_steps[] = {
    OWNER(RUNNER_OWNER_MAIN_MENU, "Main Menu"),
    START_MATCH("attract demo, no idle wait"),
    MATCH_ON("demo in play"),
    IDLE(30),
    MEASURE(0, 600),
    END,
};

/* A split screen match of the scenario's humans in active combat, from the main menu with no menu wait. */
static const RunnerStep split_steps[] = {
    TO_MAIN_MENU,
    START_QUICKMATCH("Quickmatch match"),
    COMBAT(ALL, 60, "warm up"),
    MEASURE(1, 600),
    END,
};

/* Active combat, then the clock runs out through the cartridge's own time limit path, then the results and player stats
 * screens and back to the menu. */
static const RunnerStep results_steps[] = {
    TO_MAIN_MENU,
    START_QUICKMATCH("Quickmatch match with a time limit"),
    COMBAT(ALL, 300, "active combat"),
    {RUNNER_STEP_END_ROUND, P1, 0, RUNNER_END_TIME_UP, 0, "the clock runs out"},
    {RUNNER_STEP_COMBAT, ALL, 0, RUNNER_OWNER_RESULTS, LOAD, "until the time up ends the match"},
    OWNER(RUNNER_OWNER_RESULTS, "Match Results"),
    IDLE(60),
    /* The focus starts on CONTINUE, which opens another match. QUIT stands to its right and returns immediately, so
     * release A before the main menu takes input. */
    PRESS(P1, RUNNER_DR, "from Continue to Quit"),
    TAP_A("leave the results"),
    MATCH_OFF("back to the frontend"),
    OWNER(RUNNER_OWNER_MAIN_MENU, "a Quickmatch match returns to the Main Menu"),
    IDLE(60),
    PRESS(P1, RUNNER_DD, "to Multiplayer"),
    PRESS(P1, RUNNER_DD, "to Player Stats"),
    PRESS(P1, RUNNER_A, "open Player Stats"),
    OWNER(RUNNER_OWNER_PLAYER_STATS, "Player Stats with this match counted"),
    IDLE(60),
    PRESS(P1, RUNNER_B, "leave the player stats"),
    OWNER(RUNNER_OWNER_MAIN_MENU, "Main Menu"),
    END,
};

/* Pause, resume from the pause menu, pause again into its options and back, then the confirmation it guards, whose
 * default answer keeps the match. The pause rows are Resume, Options, Next Match (the Skip Map row) and the confirmation,
 * because the Quickmatch match is a Quickmatch match and keeps that row. The options run in the
 * frontend's small video mode: the Pause Menu they return to, the match resumed from it and the next pause must all be
 * back at the match's screen size, or the pause panel and the match are drawn blown up. */
static const RunnerStep pause_steps[] = {
    TO_MAIN_MENU,
    START_QUICKMATCH("Quickmatch match"),
    COMBAT(ALL, 300, "active combat"),
    PRESS(P1, RUNNER_START, "pause"),
    OWNER(RUNNER_OWNER_PAUSE_ROOT, "Pause Menu"),
    IDLE(40),
    MEASURE(0, 300),
    SCREEN_MARK("the match's screen size under the first Pause Menu"),
    PRESS(P1, RUNNER_A, "Resume"),
    MATCH_ON("play resumes"),
    COMBAT(ALL, 200, "active combat after resume"),
    PRESS(P1, RUNNER_START, "pause again"),
    OWNER(RUNNER_OWNER_PAUSE_ROOT, "Pause Menu"),
    IDLE(40),
    DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_OPTIONS, "Pause Options"),
    IDLE(30),
    OPEN(RUNNER_B, RUNNER_OWNER_PAUSE_ROOT, "back to the Pause Menu"),
    SCREEN_SAME("the Pause Menu after its options, at the match's screen size"),
    PRESS(P1, RUNNER_A, "Resume"),
    OWNER(RUNNER_OWNER_NONE, "play resumes after the options"),
    COMBAT(ALL, 200, "active combat after the options"),
    SCREEN_SAME("the resumed match, at its own screen size"),
    PRESS(P1, RUNNER_START, "pause a third time"),
    OWNER(RUNNER_OWNER_PAUSE_ROOT, "Pause Menu"),
    IDLE(40),
    SCREEN_SAME("the next Pause Menu, at the match's screen size"),
    DOWN, DOWN, DOWN,
    TAP_A("open the pause menu confirmation"),
    OWNER(RUNNER_OWNER_CONFIRM, "the pause menu confirmation"),
    IDLE(40),
    PRESS(P1, RUNNER_A, "its default answer keeps the match"),
    MATCH_ON("still in the match"),
    COMBAT(ALL, 200, "active combat after the pause menu"),
    END,
};

/* One player Trials from the main menu through the profile (played without saving) and Character Select to the trial
 * catalog, whose rows are the level ids. */
#define TO_TRIAL_CHARACTER_SELECT                                                                                  \
    TO_MAIN_MENU,                                                                                                  \
    IDLE(30),                                                                                                      \
    OPEN(RUNNER_A, RUNNER_OWNER_TRIALS, "Trials"),                                                               \
    OPEN(RUNNER_A, RUNNER_OWNER_PROFILE, "1 Player Trials profile"),                                             \
    IDLE(60),                                                                                                      \
    DOWN, IDLE(10), DOWN, IDLE(10), DOWN, IDLE(10), DOWN, IDLE(10), /* past the four slots to Continue */          \
    PRESS(P1, RUNNER_A, "play without saving"),                                                                    \
    OWNER(RUNNER_OWNER_CHARACTER_SELECT, "Trials Character Select"),                                              \
    IDLE(40)
#define TO_TRIAL_CATALOG                                                                                           \
    TO_TRIAL_CHARACTER_SELECT,                                                                                     \
    OPEN(RUNNER_A, RUNNER_OWNER_TRIAL_CATALOG, "Trial catalog")
/* The presets of a trial differ by character, and the first character of the roster meets no boss on rows 9 and 22. The
 * second one meets every boss but the one of row 22, which the third one meets. The cursor starts on the portrait of the
 * first one. The second stands to its left and one down, the third above it. */
#define TO_BOSS_CATALOG                                                                                            \
    TO_TRIAL_CHARACTER_SELECT,                                                                                     \
    PRESS(P1, RUNNER_DL, "left of the first character"), IDLE(20),                                                 \
    PRESS(P1, RUNNER_DD, "down to the second character"), IDLE(20),                                                \
    OPEN(RUNNER_A, RUNNER_OWNER_TRIAL_CATALOG, "Trial catalog")
#define TO_AMPHITHEATER_CATALOG                                                                                    \
    TO_TRIAL_CHARACTER_SELECT,                                                                                     \
    PRESS(P1, RUNNER_DU, "up to the third character"), IDLE(20),                                                   \
    OPEN(RUNNER_A, RUNNER_OWNER_TRIAL_CATALOG, "Trial catalog")
/* The chosen trial opens its match notice (screen 25), and a press there starts it. */
#define START_TRIAL(note)                                                                                          \
    PRESS(P1, RUNNER_A, note),                                                                                     \
    OWNER(RUNNER_OWNER_OPTIONS_TRANSITION, "Trial match notice"),                                                  \
    IDLE(40),                                                                                                      \
    PRESS(P1, RUNNER_A, "start the match")
/* A step on the mission tree, whose cursor follows the links between the trials from the first one at the bottom. */
#define TREE_UP PRESS(P1, RUNNER_DU, "the trial above"), IDLE(20)
#define TREE_LEFT PRESS(P1, RUNNER_DL, "the trial on the left"), IDLE(20)
#define TREE_RIGHT PRESS(P1, RUNNER_DR, "the trial on the right"), IDLE(20)
/* The way to trial 9 up the middle of the tree: trials 2, 4, 13, 14 and 9. */
#define TREE_TO_WAREHOUSE TREE_UP, TREE_UP, TREE_UP, TREE_UP, TREE_UP
/* A boss trial: the level starts, the preset's boss opponent kind is placed, the boss fight runs in measured combat,
 * the first human wins the boss trial and the trial results open, then the results are left. */
#define BOSS_FIGHT(level, kind)                                                                                    \
    {RUNNER_STEP_LEVEL, P1, 0, level, LOAD, "the boss trial in play"},                                            \
    {RUNNER_STEP_BOSS, P1, 0, kind, WAIT, "the boss encounter's opponent was placed"},                            \
    COMBAT(P1, 200, "active combat against the boss"),                                                             \
    {RUNNER_STEP_MEASURE, P1, 0, RUNNER_MEASURE_COMBAT, 300, "frame times against the boss"},                    \
    {RUNNER_STEP_END_ROUND, P1, 0, RUNNER_END_WIN, 0, "the first human wins the trial"},        \
    {RUNNER_STEP_COMBAT, P1, 0, RUNNER_OWNER_TRIAL_RESULTS, LOAD, "until the win ends the trial"},               \
    OWNER(RUNNER_OWNER_TRIAL_RESULTS, "Trial Results"),                                                           \
    IDLE(60),                                                                                                      \
    PRESS(P1, RUNNER_A, "leave the results"),                                                                     \
    MATCH_OFF("back to the frontend"),                                                                             \
    IDLE(120),                                                                                                     \
    END

/* CATHEDRAL (row 4): the Bastille shield opponent, kind 12. */
static const RunnerStep boss_bastille_steps[] = {
    TO_BOSS_CATALOG,
    TREE_UP, TREE_UP,
    START_TRIAL("the CATHEDRAL trial"),
    BOSS_FIGHT(RUNNER_LEVEL_CATHEDRAL, RUNNER_BOSS_BASTILLE),
};

/* WAREHOUSE (row 9): the Mantid, kind 13. */
static const RunnerStep boss_mantid_steps[] = {
    TO_BOSS_CATALOG,
    TREE_TO_WAREHOUSE,
    START_TRIAL("the WAREHOUSE trial"),
    BOSS_FIGHT(RUNNER_LEVEL_WAREHOUSE, RUNNER_BOSS_MANTID),
};

/* AMPHITHEATER (row 22): the boss, kind 14. */
static const RunnerStep boss_boss_steps[] = {
    TO_AMPHITHEATER_CATALOG,
    TREE_TO_WAREHOUSE, TREE_RIGHT, TREE_UP, TREE_UP, TREE_UP, TREE_LEFT,
    START_TRIAL("the AMPHITHEATER trial"),
    BOSS_FIGHT(RUNNER_LEVEL_AMPHITHEATER, RUNNER_BOSS_BOSS),
};

/* STARLIGHT (row 35): the Tal Set escort, kind 15. */
static const RunnerStep boss_talset_steps[] = {
    TO_BOSS_CATALOG,
    TREE_TO_WAREHOUSE, TREE_LEFT, TREE_LEFT, TREE_UP, TREE_UP, TREE_UP, TREE_UP,
    START_TRIAL("the STARLIGHT trial"),
    BOSS_FIGHT(RUNNER_LEVEL_STARLIGHT, RUNNER_BOSS_TALSET),
};

/* The trial match, which the first human wins through the cartridge's score limit path, and the trial results. */
static const RunnerStep trials_steps[] = {
    TO_TRIAL_CATALOG,
    START_TRIAL("the first trial"),
    MATCH_ON("trial in play"),
    COMBAT(P1, 200, "active combat"),
    {RUNNER_STEP_END_ROUND, P1, 0, RUNNER_END_WIN, 0, "the first human wins the trial"},
    {RUNNER_STEP_COMBAT, P1, 0, RUNNER_OWNER_TRIAL_RESULTS, LOAD, "until the win ends the trial"},
    OWNER(RUNNER_OWNER_TRIAL_RESULTS, "Trial Results"),
    IDLE(60),
    PRESS(P1, RUNNER_A, "leave the results"),
    MATCH_OFF("back to the frontend"),
    OWNER(RUNNER_OWNER_TRIAL_CATALOG, "back on the trial map"),
    IDLE(120),
    END,
};

/* The CATHEDRAL trial on a fresh profile: its results open on the Results model preview (screen 18), which stays up until
 * it is left. Leaving it ends the match. Continue is already focused. */
static const RunnerStep trials_cathedral_steps[] = {
    TO_TRIAL_CATALOG,
    TREE_UP, TREE_UP,
    START_TRIAL("the CATHEDRAL trial"),
    {RUNNER_STEP_LEVEL, P1, 0, RUNNER_LEVEL_CATHEDRAL, LOAD, "CATHEDRAL in play"},
    COMBAT(P1, 200, "active combat"),
    {RUNNER_STEP_END_ROUND, P1, 0, RUNNER_END_WIN, 0, "the first human wins the trial"},
    {RUNNER_STEP_COMBAT, P1, 0, RUNNER_OWNER_TRIAL_RESULTS, LOAD, "until the win ends the trial"},
    OWNER(RUNNER_OWNER_TRIAL_RESULTS, "Results model preview"),
    IDLE(600),
    OWNER(RUNNER_OWNER_TRIAL_RESULTS, "the reward model preview still drawn"),
    TAP_A("continue to the trial catalog"),
    MATCH_OFF("the match ends with its results"),
    OWNER(RUNNER_OWNER_TRIAL_CATALOG, "back to the trial catalog"),
    END,
};

/* Four players on Character Select, every cursor sweeping the roster: each move loads the next preview model. */
static const RunnerStep charselect_steps[] = {
    TO_MAIN_MENU,
    DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_MULTIPLAYER, "Multiplayer"),
    DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_PLAYER_COUNT, "Create Match player count"),
    DOWN, DOWN, DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_CHARACTER_SELECT, "4 player Character Select"),
    {RUNNER_STEP_MEASURE, ALL, RUNNER_DR, RUNNER_MEASURE_TAP, 600, "every cursor sweeps the roster"},
    OWNER(RUNNER_OWNER_CHARACTER_SELECT, "still on Character Select"),
    END,
};

/* One player on Arena Select: the cursor flicks through every arena, then rests on each one until its live view shows. */
static const RunnerStep arenaselect_steps[] = {
    TO_MAIN_MENU,
    DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_MULTIPLAYER, "Multiplayer"),
    DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_PLAYER_COUNT, "Create Match player count"),
    OPEN(RUNNER_A, RUNNER_OWNER_CHARACTER_SELECT, "1 player Character Select"),
    IDLE(60),
    OPEN(RUNNER_A, RUNNER_OWNER_WEAPON_SELECT, "Weapon Select"),
    IDLE(60),
    DOWN, IDLE(30), DOWN, IDLE(30), DOWN, IDLE(30), DOWN, IDLE(30), DOWN, IDLE(30), /* the five items, then OK */
    OPEN(RUNNER_A, RUNNER_OWNER_SCENARIO_SETUP, "Arena Select on the Gauntlet"),
    IDLE(60),
    DOWN, IDLE(30),
    {RUNNER_STEP_MEASURE, P1, RUNNER_DD, RUNNER_MEASURE_TAP, 36 * RUNNER_TAP_POLLS, "the cursor flicks through the arenas"},
    {RUNNER_STEP_MEASURE, P1, RUNNER_DD, RUNNER_MEASURE_REST, 36 * RUNNER_REST_POLLS, "the cursor rests on every arena"},
    OWNER(RUNNER_OWNER_SCENARIO_SETUP, "still on Arena Select"),
    END,
};

/* Player Options and every page under it from the Pause Menu, then play goes on. The first press of Start may land in the
 * flight over the arena, which it only cuts short, so Start is tapped until the Pause Menu is up. */
static const RunnerStep pause_player_options_steps[] = {
    TO_MAIN_MENU,
    START_QUICKMATCH("Quickmatch match"),
    {RUNNER_STEP_ADVANCE, P1, RUNNER_START, RUNNER_OWNER_PAUSE_ROOT, WAIT, "Pause Menu"},
    IDLE(40),
    DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_OPTIONS, "Pause Options"),
    DOWN, DOWN,
    PLAYER_OPTIONS_TREE,
    OPEN(RUNNER_B, RUNNER_OWNER_PAUSE_ROOT, "back to the Pause Menu"),
    PRESS(P1, RUNNER_A, "Resume"),
    OWNER(RUNNER_OWNER_NONE, "play resumes"),
    COMBAT(P1, 120, "active combat after Player Options"),
    END,
};

/* Create Match for one player from the player count to a running match and back: a character, the weapons with the cursor on
 * each item, a Gauntlet head and then an arena with its live view, the options with the one bot made better, the Rumble Pak
 * notice, the match with that one bot, its results, and Continue to Arena Select, which leads back to the main menu. */
static const RunnerStep create_match_steps[] = {
    TO_MAIN_MENU,
    DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_MULTIPLAYER, "Multiplayer"),
    DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_PLAYER_COUNT, "Create Match player count"),
    OPEN(RUNNER_A, RUNNER_OWNER_CHARACTER_SELECT, "1 player Character Select"),
    PRESS(P1, RUNNER_DL, "another character"), IDLE(60),
    OPEN(RUNNER_A, RUNNER_OWNER_WEAPON_SELECT, "Weapon Select"),
    PRESS(P1, RUNNER_DR, "another item"), IDLE(60),
    DOWN, IDLE(30), DOWN, IDLE(30), DOWN, IDLE(30), DOWN, IDLE(30), DOWN, IDLE(30), /* the four other items, then OK */
    OPEN(RUNNER_A, RUNNER_OWNER_SCENARIO_SETUP, "Arena Select on the Gauntlet"),
    IDLE(60),
    DOWN, IDLE(30),
    PRESS(P1, RUNNER_DD, "the second arena"),
    IDLE(300), /* the live view loads its arena once the cursor rests */
    OPEN(RUNNER_A, RUNNER_OWNER_MATCH_OPTIONS, "Match Options"),
    PRESS(P1, RUNNER_DU, "to Bot Configuration"), IDLE(10),
    PRESS(P1, RUNNER_DU, "to Bot Skill"), IDLE(10),
    PRESS(P1, RUNNER_DR, "a better bot"), IDLE(30),
    DOWN, IDLE(10), DOWN, IDLE(10),
    OPEN(RUNNER_A, RUNNER_OWNER_OPTIONS_TRANSITION, "the Rumble Pak notice over Match Options"),
    OPEN(RUNNER_B, RUNNER_OWNER_MATCH_OPTIONS, "back to Match Options"),
    OPEN(RUNNER_A, RUNNER_OWNER_OPTIONS_TRANSITION, "the notice again"),
    PRESS(P1, RUNNER_A, "start the match"),
    MATCH_ON("the created match in play"),
    {RUNNER_STEP_BOTS, P1, 0, 1, 0, "one bot, as Create Match deals it"},
    COMBAT(P1, 200, "active combat"),
    {RUNNER_STEP_END_ROUND, P1, 0, RUNNER_END_TIME_UP, 0, "the clock runs out"},
    {RUNNER_STEP_COMBAT, P1, 0, RUNNER_OWNER_RESULTS, LOAD, "until the time up ends the match"},
    OWNER(RUNNER_OWNER_RESULTS, "Match Results"),
    IDLE(60),
    TAP_A("Continue"),
    MATCH_OFF("back to the frontend"),
    OWNER(RUNNER_OWNER_SCENARIO_SETUP, "Continue returns to Arena Select"),
    IDLE(120),
    OPEN(RUNNER_B, RUNNER_OWNER_CHARACTER_SELECT, "back to Character Select"),
    OPEN(RUNNER_B, RUNNER_OWNER_MAIN_MENU, "back to the Main Menu"),
    END,
};

/* Create Match for two players, each on the own pad: both cursors move at once, each player confirms the own character and
 * the own weapons, and a back press takes back the confirm of its own player alone. */
#define P2 0x2
#define P1_P2 0x3
static const RunnerStep create_match_2p_steps[] = {
    TO_MAIN_MENU,
    DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_MULTIPLAYER, "Multiplayer"),
    DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_PLAYER_COUNT, "Create Match player count"),
    DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_CHARACTER_SELECT, "2 player Character Select"),
    PRESS(P1, RUNNER_DL, "player 1 to the left"),
    /* The character one step down keeps its own weapons. The next one turns every slot. */
    PRESS(P2, RUNNER_DD, "player 2 down"), PRESS(P2, RUNNER_DD, "player 2 down again"), IDLE(60),
    PRESS(P2, RUNNER_A, "player 2 confirms first"), IDLE(30),
    PRESS(P2, RUNNER_B, "player 2 takes the confirm back"), IDLE(30),
    OWNER(RUNNER_OWNER_CHARACTER_SELECT, "still on Character Select"),
    PRESS(P2, RUNNER_A, "player 2 confirms again"), IDLE(30),
    OPEN(RUNNER_A, RUNNER_OWNER_WEAPON_SELECT, "Weapon Select once player 1 confirms"),
    {RUNNER_STEP_PRESS, P2, RUNNER_DU, 12, 4, "player 2 has no slot above the first"},
    PRESS(P1, RUNNER_DD, "player 1 down one slot"),
    PRESS(P2, RUNNER_DR, "player 2 turns the first item"), IDLE(60),
    PRESS(P1_P2, RUNNER_DD, "both down"), PRESS(P1_P2, RUNNER_DD, "both down"), PRESS(P1_P2, RUNNER_DD, "both down"),
    PRESS(P1_P2, RUNNER_DD, "both down, player 1 on OK"),
    PRESS(P2, RUNNER_DD, "player 2 on OK"), IDLE(30),
    PRESS(P1, RUNNER_A, "player 1 is done"), IDLE(30),
    OWNER(RUNNER_OWNER_WEAPON_SELECT, "still on Weapon Select"),
    PRESS(P2, RUNNER_A, "player 2 is done"),
    OWNER(RUNNER_OWNER_SCENARIO_SETUP, "Arena Select once both are done"),
    IDLE(60),
    END,
};

/* Every cartridge cheat code, then a four player match of random characters in active combat. */
static const RunnerStep cheat_steps[] = {
    TO_MAIN_MENU,
    CHEATS,
    START_QUICKMATCH("Quickmatch match with every cheat on"),
    COMBAT(ALL, 1200, "active combat with cheats"),
    END,
};

/* Every frontend screen from the main menu and back, on the d-pad, A and B a player uses. The main menu rows are Trials,
 * Multiplayer, Player Stats, Options and Quit Game. A page a child returns to focuses its first row again. */
static const RunnerStep menu_steps[] = {
    TO_MAIN_MENU,
    OPEN(RUNNER_A, RUNNER_OWNER_TRIALS, "Trials"),
    OPEN(RUNNER_B, RUNNER_OWNER_MAIN_MENU, "back to the Main Menu"),
    DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_MULTIPLAYER, "Multiplayer"),
    OPEN(RUNNER_A, RUNNER_OWNER_QUICKMATCH_COUNT, "Quickmatch player count"),
    OPEN(RUNNER_B, RUNNER_OWNER_MULTIPLAYER, "back to Multiplayer"),
    DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_PLAYER_COUNT, "Create Match player count"),
    OPEN(RUNNER_B, RUNNER_OWNER_MULTIPLAYER, "back to Multiplayer"),
    OPEN(RUNNER_B, RUNNER_OWNER_MAIN_MENU, "back to the Main Menu"),
    DOWN, DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_PLAYER_STATS, "Player Stats"),
    OPEN(RUNNER_B, RUNNER_OWNER_MAIN_MENU, "back to the Main Menu"),
    DOWN, DOWN, DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_OPTIONS, "Options"),
    OPEN(RUNNER_A, RUNNER_OWNER_VIDEO, "Video Options"),
    OPEN(RUNNER_B, RUNNER_OWNER_OPTIONS, "back to Options"),
    DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_SOUND, "Sound Options"),
    OPEN(RUNNER_B, RUNNER_OWNER_OPTIONS, "back to Options"),
    DOWN, DOWN,
    PLAYER_OPTIONS_TREE,
    DOWN, DOWN, DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_GAME, "Game Options"),
    OPEN(RUNNER_B, RUNNER_OWNER_OPTIONS, "back to Options"),
    DOWN, DOWN, DOWN, DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_CHEATS, "Cheats"),
    OPEN(RUNNER_B, RUNNER_OWNER_OPTIONS, "back to Options"),
    OPEN(RUNNER_B, RUNNER_OWNER_MAIN_MENU, "back to the Main Menu"),
    END,
};

/* Quickmatch seated by console commands: mode, players, then map, which starts the match. Its notice screen takes the press
 * a player's Quickmatch takes. The seated match must be the scenario's, and the level the running match shows too. */
#define CONSOLE_QUICKMATCH(mode_line, players_line, map_line, level)                             \
    TO_MAIN_MENU,                                                                               \
    CONSOLE(mode_line),                                                                         \
    CONSOLE(players_line),                                                                      \
    CONSOLE(map_line),                                                                          \
    OWNER(RUNNER_OWNER_OPTIONS_TRANSITION, "Quickmatch match notice"),                          \
    IDLE(20),                                                                                   \
    PRESS(P1, RUNNER_A, "start the match"),                                                    \
    MATCH_ON("match in play"),                                                                  \
    SEATED,                                                                                     \
    {RUNNER_STEP_LEVEL, P1, 0, level, LOAD, "the console's arena is the one in play"},        \
    COMBAT(ALL, 60, "warm up"),                                                                 \
    END
static const RunnerStep console_2p_steps[] = {
    CONSOLE_QUICKMATCH("mode bloodlust", "players 2", "map hopeless", 27)};
static const RunnerStep console_3p_steps[] = {
    CONSOLE_QUICKMATCH("mode fragtag", "players 3", "map cathedral", 4)};
/* A demo from the console: no humans, three bots, then map starts it from the main menu with no idle wait. */
static const RunnerStep console_demo_steps[] = {
    OWNER(RUNNER_OWNER_MAIN_MENU, "Main Menu"),
    CONSOLE("players 0"),
    CONSOLE("bots 3"),
    CONSOLE("map stronghold"),
    MATCH_ON("demo in play"),
    SEATED,
    {RUNNER_STEP_LEVEL, P1, 0, 33, LOAD, "the console's arena is the one in play"},
    IDLE(30),
    END,
};

#define NO_LIMIT 0
/* The four seats a scenario names, then the ones past them left to the cartridge. */
#define SEATS(a, b, c, d) {a, b, c, d, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1}
static_assert(sizeof((int[])SEATS(0, 0, 0, 0)) == sizeof(int[RUNNER_SEATS]), "SEATS gives every seat a value");
#define ATTRACT(bots, level) {RUNNER_ATTRACT, 0, bots, level, RUNNER_DEMO_KIND, 0, 0, 0, 2, SEATS(-1, -1, -1, -1), 0, SEATS(-1, -1, -1, -1), 0}
#define QUICK(humans, level, minutes, chars) {RUNNER_QUICKMATCH, humans, 4 - (humans), level, 2, minutes, 0, 0, 2, chars, 0, SEATS(-1, -1, -1, -1), 0}
#define QUICK_KIND(humans, level, kind) {RUNNER_QUICKMATCH, humans, 4 - (humans), level, kind, 0, 0, 0, 2, SEATS(-1, -1, -1, -1), 0, SEATS(-1, -1, -1, -1), 0}

static const RunnerScenario scenarios[] = {
    /* Default set: the trouble level first, the heaviest load of each player count. */
    {"4bot-demo-hopeless", "Attract Demo with 4 Bots on Hopeless", "Cartridge attract demo, 4 bots on HOPELESS", RUNNER_SUITE_DEMO, 1, 1, 1,
     ATTRACT(4, RUNNER_LEVEL_HOPELESS), demo_steps, "Main Menu, attract demo"},
    {"1p-hopeless", "1 Player Fullscreen on Hopeless", "1 player and 3 bots on HOPELESS, active combat", RUNNER_SUITE_DEMO, 1, 1, 1,
     QUICK(1, RUNNER_LEVEL_HOPELESS, NO_LIMIT, SEATS(0, 3, 8, 5)), split_steps, "Main Menu, 1 view"},
    {"2p-splitscreen-hopeless", "2 Player Split Screen on Hopeless", "2 players and 2 bots on HOPELESS, active combat", RUNNER_SUITE_DEMO, 1, 1, 1,
     QUICK(2, RUNNER_LEVEL_HOPELESS, NO_LIMIT, SEATS(0, 3, 8, 5)), split_steps, "Main Menu, 2 views"},
    {"3p-splitscreen-hopeless", "3 Player Split Screen on Hopeless", "3 players and 1 bot on HOPELESS, active combat", RUNNER_SUITE_DEMO, 1, 1, 1,
     QUICK(3, RUNNER_LEVEL_HOPELESS, NO_LIMIT, SEATS(0, 3, 8, 5)), split_steps, "Main Menu, 3 views"},
    {"4p-splitscreen-hopeless", "4 Player Split Screen on Hopeless", "4 players on HOPELESS, active combat", RUNNER_SUITE_DEMO, 1, 1, 1,
     QUICK(4, RUNNER_LEVEL_HOPELESS, NO_LIMIT, SEATS(0, 3, 8, 5)), split_steps, "Main Menu, 4 views"},
    {"4p-splitscreen-stronghold", "4 Player Split Screen on Stronghold", "4 players on STRONGHOLD, active combat", RUNNER_SUITE_DEMO, 1, 1, 1,
     QUICK(4, 33, NO_LIMIT, SEATS(1, 2, 4, 6)), split_steps, "Main Menu, 4 views"},
    {"menus", "Every Menu Screen", "Every frontend screen", RUNNER_SUITE_MENU, 0, 0, 1,
     QUICK(1, 0, NO_LIMIT, SEATS(-1, -1, -1, -1)), menu_steps,
     "Main Menu, Trials, Multiplayer, Quickmatch player count, Create Match player count, Player Stats, Options, "
     "Video, Sound, Player Options, Select Players, Game Bindings, Reset Bindings, Input Devices, Game, "
     "Cheats"},
    {"charselect-4p-sweep", "Character Select with 4 Players", "4 players sweeping Character Select", RUNNER_SUITE_MENU, 1, 1, 1,
     QUICK(4, 0, NO_LIMIT, SEATS(-1, -1, -1, -1)), charselect_steps,
     "Multiplayer, Create Match player count, Character Select previews"},
    {"arenaselect-1p-sweep", "Arena Select with 1 Player", "1 player sweeping Arena Select", RUNNER_SUITE_MENU, 1, 0, 1,
     QUICK(1, 0, NO_LIMIT, SEATS(-1, -1, -1, -1)), arenaselect_steps,
     "Create Match player count, Character Select, Weapon Select, Arena Select live views"},
    {"create-match-1p", "Create Match with 1 Player", "1 player creating a match page by page", RUNNER_SUITE_MENU, 0, 0, 1,
     QUICK(1, 0, NO_LIMIT, SEATS(-1, -1, -1, -1)), create_match_steps,
     "Create Match player count, Character Select, Weapon Select, Arena Select, Match Options, Rumble Pak notice, the match "
     "with one bot, Match Results, Arena Select"},
    {"create-match-2p", "Create Match with 2 Players", "2 players choosing at once, each with the own cursor", RUNNER_SUITE_MENU, 0, 0, 1,
     QUICK(2, 0, NO_LIMIT, SEATS(-1, -1, -1, -1)), create_match_2p_steps,
     "2 player Character Select and Weapon Select, Arena Select"},
    {"match-results-1p", "Match Results and Player Stats", "1 player match to its time limit, Results and Player Stats", RUNNER_SUITE_GAMEPLAY, 0, 0, 1,
     QUICK(1, 0, 1, SEATS(-1, -1, -1, -1)), results_steps, "time up, Match Results, Player Stats"},
    {"trials-1p-win", "1 Player Trials Win", "1 Player Trials won through the score limit", RUNNER_SUITE_GAMEPLAY, 0, 0, 1,
     QUICK(1, 0, NO_LIMIT, SEATS(-1, -1, -1, -1)), trials_steps,
     "Trials, profile, Trials Character Select, trial catalog, trial win, Trial Results"},
    {"trials-1p-cathedral-preview", "1 Player Trials Win on Cathedral with Results Model",
     "1 Player Trials won on CATHEDRAL, its Results model preview", RUNNER_SUITE_GAMEPLAY,
     0, 0, 1, QUICK(1, RUNNER_LEVEL_CATHEDRAL, NO_LIMIT, SEATS(-1, -1, -1, -1)), trials_cathedral_steps,
     "trial catalog row 4, CATHEDRAL win, Results model preview with its reward model and badge after the match ends"},
    {"trials-1p-boss-bastille", "1 Player Trials Boss Battle with the Bastille Shield on Cathedral",
     "1 Player Trials CATHEDRAL, Bastille shield opponent (kind 12), boss combat and win", RUNNER_SUITE_GAMEPLAY, 1, 1, 1,
     QUICK(1, RUNNER_LEVEL_CATHEDRAL, NO_LIMIT, SEATS(-1, -1, -1, -1)), boss_bastille_steps,
     "trial catalog row 4, Bastille shield opponent, boss combat, trial win, Trial Results"},
    {"trials-1p-boss-mantid", "1 Player Trials Boss Battle with the Mantid on Warehouse",
     "1 Player Trials WAREHOUSE, Mantid opponent (kind 13), boss combat and win", RUNNER_SUITE_GAMEPLAY, 1, 1, 1,
     QUICK(1, RUNNER_LEVEL_WAREHOUSE, NO_LIMIT, SEATS(-1, -1, -1, -1)), boss_mantid_steps,
     "trial catalog row 9, Mantid opponent, boss combat, trial win, Trial Results"},
    {"trials-1p-boss-fight", "1 Player Trials Boss Battle on Amphitheater",
     "1 Player Trials AMPHITHEATER, boss opponent (kind 14), boss combat and win", RUNNER_SUITE_GAMEPLAY, 1, 1, 1,
     QUICK(1, RUNNER_LEVEL_AMPHITHEATER, NO_LIMIT, SEATS(-1, -1, -1, -1)), boss_boss_steps,
     "trial catalog row 22, boss opponent, boss combat, trial win, Trial Results"},
    {"trials-1p-boss-talset", "1 Player Trials Boss Battle with the Tal Set Escort on Starlight",
     "1 Player Trials STARLIGHT, Tal Set escort (kind 15), boss combat and win", RUNNER_SUITE_GAMEPLAY, 1, 1, 1,
     QUICK(1, RUNNER_LEVEL_STARLIGHT, NO_LIMIT, SEATS(-1, -1, -1, -1)), boss_talset_steps,
     "trial catalog row 35, Tal Set escort, boss combat, trial win, Trial Results"},
    {"pause-4p", "Pause Menu and Pause Options with 4 Players", "4 player match, pause, resume, options and the confirmation", RUNNER_SUITE_GAMEPLAY, 1, 0, 1,
     QUICK(4, 3, NO_LIMIT, SEATS(-1, -1, -1, -1)), pause_steps, "Pause Menu, Pause Options, confirmation"},
    {"pause-player-options", "Player Options from the Pause Menu", "1 player match, pause, every page under Player Options",
     RUNNER_SUITE_MENU, 0, 0, 1, QUICK(1, 3, NO_LIMIT, SEATS(-1, -1, -1, -1)), pause_player_options_steps,
     "Pause Menu, Pause Options, Player Options, Select Players, Game Bindings, Reset Bindings, Input Devices"},
    {"cheats-4p-random", "Every Cheat Code with 4 Random Characters", "Every cheat code, 4 random characters", RUNNER_SUITE_GAMEPLAY, 1, 0, 1,
     QUICK(4, RUNNER_LEVEL_HOPELESS, NO_LIMIT, SEATS(-1, -1, -1, -1)), cheat_steps,
     "every cheat code, random characters, active combat"},
    /* The in game console starts the match: its commands are typed as key events, and the game must seat what they asked for. */
    {"console-quickmatch-2p-hopeless", "Console Quickmatch with 2 Players on Hopeless",
     "mode bloodlust, players 2, map hopeless typed at the console", RUNNER_SUITE_GAMEPLAY, 0, 0, 1,
     QUICK_KIND(2, RUNNER_LEVEL_HOPELESS, 2), console_2p_steps, "Main Menu, console, Quickmatch notice, 2 views"},
    {"console-quickmatch-3p-cathedral", "Console Quickmatch with 3 Players on Cathedral",
     "mode fragtag, players 3, map cathedral typed at the console", RUNNER_SUITE_GAMEPLAY, 0, 0, 1,
     QUICK_KIND(3, RUNNER_LEVEL_CATHEDRAL, 1), console_3p_steps, "Main Menu, console, Quickmatch notice, 3 views"},
    {"console-demo-3bot-stronghold", "Console Demo with 3 Bots on Stronghold",
     "players 0, bots 3, map stronghold typed at the console", RUNNER_SUITE_DEMO, 0, 0, 1,
     ATTRACT(3, 33), console_demo_steps, "Main Menu, console, attract demo"},
    /* The rest of the cartridge's demo space. */
    {"demo-2bot-proving-grounds", "Attract Demo with 2 Bots on Proving Grounds", "Cartridge attract demo, 2 bots on PROVING GROUNDS", RUNNER_SUITE_DEMO, 1, 1, 2,
     ATTRACT(2, 0), demo_steps, "attract demo"},
    {"demo-3bot-grim-retreat", "Attract Demo with 3 Bots on Grim Retreat", "Cartridge attract demo, 3 bots on GRIM RETREAT", RUNNER_SUITE_DEMO, 1, 1, 2,
     ATTRACT(3, 3), demo_steps, "attract demo"},
    {"demo-4bot-basic-training", "Attract Demo with 4 Bots on Basic Training", "Cartridge attract demo, 4 bots on BASIC TRAINING", RUNNER_SUITE_DEMO, 1, 1, 2,
     ATTRACT(4, 1), demo_steps, "attract demo"},
    /* Levels with open sky, for the native sky parity runs. */
    {"demo-4bot-crossroads", "Attract Demo with 4 Bots on Crossroads", "Cartridge attract demo, 4 bots on CROSSROADS", RUNNER_SUITE_DEMO, 1, 1, 2,
     ATTRACT(4, 2), demo_steps, "attract demo"},
    {"demo-4bot-fallout", "Attract Demo with 4 Bots on Fallout", "Cartridge attract demo, 4 bots on FALLOUT", RUNNER_SUITE_DEMO, 1, 1, 2,
     ATTRACT(4, 5), demo_steps, "attract demo"},
    {"demo-4bot-dire-straight", "Attract Demo with 4 Bots on Dire Straight", "Cartridge attract demo, 4 bots on DIRE STRAIGHT", RUNNER_SUITE_DEMO, 1, 1, 2,
     ATTRACT(4, 7), demo_steps, "attract demo"},
    {"demo-4bot-prey", "Attract Demo with 4 Bots on Prey", "Cartridge attract demo, 4 bots on PREY", RUNNER_SUITE_DEMO, 1, 1, 2,
     ATTRACT(4, 8), demo_steps, "attract demo"},
};

/* ---- Layer 3, permutation: every player count with every level and both Quickmatch kinds, built once from the level
 * list. The id reads match-<humans>p-<level>-<kind>, such as match-2p-hopeless-bloodlust. */
enum { PERM_KINDS = 2, PERM_PLAYERS = 4, PERM_TOTAL = RUNNER_LEVELS * PERM_KINDS * PERM_PLAYERS, PERM_TEXT = 128 };
static const RunnerStep perm_steps[] = {
    TO_MAIN_MENU,
    START_QUICKMATCH("Quickmatch match"),
    COMBAT(ALL, 120, "active combat"),
    END,
};
static RunnerScenario perm[PERM_TOTAL];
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
    for (int level = 0; level < RUNNER_LEVELS; ++level) {
        char slug[48], title[48];
        level_words(level, slug, title, sizeof slug);
        for (int kind = 1; kind <= PERM_KINDS; ++kind) {
            const char *mode = kind == 1 ? "Frag Tag" : "Bloodlust";
            for (int humans = 1; humans <= PERM_PLAYERS; ++humans, ++at) {
                char(*t)[PERM_TEXT] = perm_text[at];
                (void)snprintf(t[0], PERM_TEXT, "match-%dp-%s-%s", humans, slug, kind == 1 ? "fragtag" : "bloodlust");
                (void)snprintf(t[1], PERM_TEXT, "%d Player %s on %s", humans, mode, title);
                (void)snprintf(t[2], PERM_TEXT, "%d players and %d bots, %s on %s", humans, 4 - humans, mode, title);
                RunnerScenario *s = &perm[at];
                s->id = t[0];
                s->name = t[1];
                s->title = t[2];
                s->suite = RUNNER_SUITE_GAMEPLAY;
                s->speed = 0;
                s->gated = 0;
                s->priority = 2;
                s->match = (RunnerMatch)QUICK(humans, level, NO_LIMIT, SEATS(-1, -1, -1, -1));
                s->match.kind = kind;
                s->steps = perm_steps;
                s->covers = "Quickmatch match with this player count, mode and level";
            }
        }
    }
}

/* ---- the weapon check: every weapon fires both modes, supplied, empty, one round short and locked. Fire is Z and weapon
 * mode is B. A mode is a toggle, a wind up, a held shot or a marker by weapon, so the alternate pass taps the mode and
 * fires, taps it back, then holds it alone and with fire. */
#define ARMS(condition, note) {RUNNER_STEP_ARMS, ALL, 0, condition, LOAD, note}
#define HOLD(button, polls, note) {RUNNER_STEP_PRESS, ALL, button, 30, polls, note}
#define PRIMARY_PASS(condition, note)                                                                             \
    ARMS(condition, note),                                                                                       \
    HOLD(RUNNER_Z, 150, "hold fire"),                                                                            \
    {RUNNER_STEP_ARMS_PRIMARY, ALL, 0, 0, 0, note}
#define ALTERNATE_PASS(condition, note)                                                                           \
    ARMS(condition, note),                                                                                       \
    HOLD(RUNNER_B, 6, "weapon mode"),                                                                            \
    HOLD(RUNNER_Z, 90, "fire in the mode"),                                                                      \
    HOLD(RUNNER_B, 6, "weapon mode back"),                                                                       \
    HOLD(RUNNER_B, 90, "hold weapon mode"),                                                                      \
    HOLD((unsigned)RUNNER_B | (unsigned)RUNNER_Z, 60, "hold weapon mode and fire"),                              \
    {RUNNER_STEP_ARMS_ALTERNATE, ALL, 0, 0, 0, note}
static const RunnerStep arms_steps[] = {
    TO_MAIN_MENU,
    START_QUICKMATCH("Quickmatch match"),
    PRIMARY_PASS(RUNNER_ARMS_SUPPLIED, "primary fire with ammunition"),
    PRIMARY_PASS(RUNNER_ARMS_EMPTY, "primary fire with no ammunition"),
    ALTERNATE_PASS(RUNNER_ARMS_SUPPLIED, "alternate fire, unlocked and supplied"),
    ALTERNATE_PASS(RUNNER_ARMS_SHORT, "alternate fire one round short"),
    ALTERNATE_PASS(RUNNER_ARMS_LOCKED, "alternate fire while locked"),
    ARMS(RUNNER_ARMS_NONE, "the check ends"),
    MATCH_ON("the match goes on"),
    END,
};
static RunnerScenario arms[RUNNER_ARMS_SCENARIOS];
static char arms_text[RUNNER_ARMS_SCENARIOS][3][PERM_TEXT];
static int arms_built;

static void build_arms(void)
{
    if (arms_built) return;
    arms_built = 1;
    for (int i = 0; i < RUNNER_ARMS_SCENARIOS; ++i) {
        const int first = i * RUNNER_HUMANS;
        const int last = first + RUNNER_HUMANS <= RUNNER_WEAPONS ? first + RUNNER_HUMANS - 1 : RUNNER_WEAPONS - 1;
        char(*t)[PERM_TEXT] = arms_text[i];
        (void)snprintf(t[0], PERM_TEXT, "weapon-fire-%d-%d", first, last);
        (void)snprintf(t[1], PERM_TEXT, "Weapon Fire of Weapons %d to %d", first, last);
        (void)snprintf(t[2], PERM_TEXT, "4 players on HOPELESS, both modes of weapons %d to %d in every condition", first,
                       last);
        RunnerScenario *s = &arms[i];
        s->id = t[0];
        s->name = t[1];
        s->title = t[2];
        s->suite = RUNNER_SUITE_GAMEPLAY;
        s->speed = 0;
        s->gated = 0;
        s->priority = 2;
        s->match = (RunnerMatch)QUICK(4, RUNNER_LEVEL_HOPELESS, NO_LIMIT, SEATS(0, 3, 8, 5));
        for (int seat = 0; seat < RUNNER_HUMANS; ++seat) s->match.loadouts[seat] = (first + seat) % RUNNER_WEAPONS;
        s->steps = arms_steps;
        s->covers = "primary and alternate fire of four weapons, supplied, empty, one round short and locked";
    }
}

#define BASE_COUNT (sizeof scenarios / sizeof scenarios[0])
size_t runner_scenario_count(void) { return BASE_COUNT + PERM_TOTAL + RUNNER_ARMS_SCENARIOS; }
const RunnerScenario *runner_scenario(size_t index)
{
    build_permutations();
    build_arms();
    if (index < BASE_COUNT) return &scenarios[index];
    if (index < BASE_COUNT + PERM_TOTAL) return &perm[index - BASE_COUNT];
    return index < runner_scenario_count() ? &arms[index - BASE_COUNT - PERM_TOTAL] : NULL;
}
const RunnerScenario *runner_scenario_find(const char *id)
{
    for (size_t i = 0; id && i < runner_scenario_count(); ++i)
        if (!strcmp(runner_scenario(i)->id, id)) return runner_scenario(i);
    return NULL;
}
int runner_scenario_layer(const RunnerScenario *scenario)
{
    return scenario && scenario->priority == 1 ? RUNNER_LAYER_SLICE : RUNNER_LAYER_PERMUTATION;
}
int runner_match_bot_pilot(const RunnerMatch *match)
{
    return match && match->humans == 1;
}
size_t runner_scenario_steps(const RunnerScenario *scenario)
{
    size_t n = 0;
    while (scenario && scenario->steps[n].kind != RUNNER_STEP_END) ++n;
    return n;
}

/* ---- seeds: weapons by id and the flags that seed a match */

const char *runner_weapon_name(int weapon)
{
    return Com_MatchWeaponName(weapon);
}
int runner_weapon_find(const char *text)
{
    return Com_MatchWeaponFind(text);
}

unsigned runner_weapon_needs(int weapon)
{
#define MARKER ((unsigned)RUNNER_PRIMARY_AMMO | (unsigned)RUNNER_ALTERNATE)
#define BOTH (MARKER | (unsigned)RUNNER_ALTERNATE_AMMO)
    static const uint8_t needs[RUNNER_WEAPONS] = {
        RUNNER_ALTERNATE, /* Warhammer: a charged swing */
        BOTH, BOTH, BOTH, BOTH, BOTH,
        BOTH, /* Minigun: its shield draws on energy rounds */
        BOTH, BOTH, BOTH, BOTH,
        MARKER,                                 /* Scorpion: its marker is free */
        RUNNER_PRIMARY_AMMO,                    /* Napalm Gel: weapon mode sets off its gel, which is no mode */
        BOTH, BOTH, BOTH,
        RUNNER_ALTERNATE, RUNNER_ALTERNATE, /* Raptor Claw and Mite Bite */
        (unsigned)RUNNER_PRIMARY_AMMO | (unsigned)RUNNER_PRIMARY_TARGET, /* Cerebral Bore */
        RUNNER_PRIMARY_AMMO, RUNNER_PRIMARY_AMMO, RUNNER_PRIMARY_AMMO,
    };
#undef BOTH
#undef MARKER
    return weapon >= 0 && weapon < RUNNER_WEAPONS ? needs[weapon] : 0;
}

static void seed_fail(char *err, size_t size, const char *what, const char *value)
{
    if (err && size) (void)snprintf(err, size, "%s: \"%s\"", what, value);
}

int runner_seed_apply(RunnerMatch *match, RunnerSeedKind kind, const char *value, char *err, size_t err_size)
{
    int n = 0;
    if (!match || !value || !*value) {
        seed_fail(err, err_size, "empty seed", value ? value : "");
        return 0;
    }
    switch (kind) {
    case RUNNER_SEED_BOTS:
    case RUNNER_SEED_VIEWPORTS: {
        const bool bots = kind == RUNNER_SEED_BOTS;
        const int min = bots ? RUNNER_DEMO_BOTS_MIN : 0;
        const int max = bots ? (int)RUNNER_SEATS : (int)COM_MATCH_VIEWS;
        if (!Com_MatchParseInt(value, min, max, &n)) {
            seed_fail(err, err_size,
                      bots ? "bots take 2 to " COM_SEAT_MAX_TEXT : "viewports take 0 to " COM_SEAT_MAX_TEXT, value);
            return 0;
        }
        if (kind == RUNNER_SEED_BOTS) match->bots = n;
        else match->viewports = n;
        return 1;
    }
    case RUNNER_SEED_ARENA:
        n = Com_MatchLevelFind(value);
        if (n < 0) {
            seed_fail(err, err_size, "no such arena", value);
            return 0;
        }
        match->level = n;
        return 1;
    case RUNNER_SEED_CHARACTERS:
        return Com_MatchParseSeats(value, Com_MatchCharacterFind, match->characters, "no such character list", err,
                                   err_size);
    case RUNNER_SEED_LOADOUTS:
        return Com_MatchParseSeats(value, Com_MatchWeaponFind, match->loadouts, "no such weapon list", err, err_size);
    case RUNNER_SEED_MODE:
        n = Com_MatchModeFind(value);
        if (!n) {
            seed_fail(err, err_size, "no such mode", value);
            return 0;
        }
        match->kind = n;
        return 1;
    case RUNNER_SEED_KINDS:
        break;
    }
    return 0;
}
