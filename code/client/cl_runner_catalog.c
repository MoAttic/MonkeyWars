/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cl_runner_catalog.h"
#include "qcommon/com_format.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The arena, weapon and demo tables and the seed parsers are the engine's (code/qcommon/com_matchspec.h): the runner
 * and the console commands read one source. */
static_assert((int)RUNNER_LEVELS == (int)COM_MATCH_LEVELS, "the levels of the match spec");
static_assert((int)RUNNER_CHARACTERS == (int)COM_MATCH_CHARACTERS, "the characters of the match spec");
static_assert((int)RUNNER_WEAPONS == (int)COM_MATCH_WEAPONS, "the weapons of the match spec");
static_assert((int)RUNNER_PADS == (int)COM_MATCH_HUMANS, "a pad for each human of the match spec");
static_assert((int)RUNNER_HUMANS == (int)COM_MATCH_HUMANS, "the humans of the match spec");
static_assert((int)RUNNER_DEMO_BOTS_MIN == (int)COM_MATCH_BOTS_MIN, "the fewest bots of the match spec");
static_assert((int)RUNNER_DEMO_LEVELS == (int)COM_MATCH_DEMO_LEVELS, "the demo levels of the match spec");
static_assert((int)RUNNER_DEMO_CHARACTERS == (int)COM_MATCH_DEMO_CHARACTERS, "the demo characters of the match spec");
static_assert((int)RUNNER_DEMO_KIND == (int)COM_MATCH_MODE_INDIVIDUAL, "the demo mode of the match spec");
static_assert((int)RUNNER_SEATS == (int)COM_MATCH_SEATS, "the seats of the match spec");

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
#define ALL 0xF   /* the four pads of the cartridge */
#define EIGHT 0xFF /* every pad of a full machine */
#define WAIT 2400 /* the longest a screen may take to come up, polls */
#define LOAD 6000 /* a level load, polls */
#define PRESS(mask, button, note) {RUNNER_STEP_PRESS, mask, button, 12, 4, note}
/* For immediate transitions, hold A for one game frame so the next menu sees its release. */
#define TAP_A(note) {RUNNER_STEP_PRESS, P1, RUNNER_A, 0, 2, note}
/* Player Select asks the players one after another: a press takes the first name nobody took, and on an empty pak it opens a name and the
 * next one makes it. Once everyone is ready a press of any player goes on. */
#define PICK_PLAYERS(mask, next, note)                                                            \
    OPEN(RUNNER_A, RUNNER_OWNER_PLAYER_SELECT, "Player Select"),                                  \
    {RUNNER_STEP_ADVANCE, mask, RUNNER_A, next, WAIT, note}, IDLE(30)
/* Create Match goes on from Player Select to the mode page, which opens on Blood Lust, and to the map page, which opens on the
 * question mark. A press on the mode turns it, so two rows down, past its teams, CONTINUE leads on. A press on the map page leads on. */
#define TO_MAPS                                                                                   \
    DOWN, DOWN, OPEN(RUNNER_A, RUNNER_OWNER_MAP_SELECT, "Map Select")
#define PICK_PLAYERS_AND_MAP(mask, note)                                                          \
    PICK_PLAYERS(mask, RUNNER_OWNER_MODE_SELECT, "Mode Select"),                                  \
    TO_MAPS,                                                                                      \
    OPEN(RUNNER_A, RUNNER_OWNER_CHARACTER_SELECT, note)
#define OWNER(owner, note) {RUNNER_STEP_OWNER, P1, 0, owner, WAIT, note}
#define MATCH_ON(note) {RUNNER_STEP_MATCH, P1, 0, 1, LOAD, note}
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
/* The skipped intro boots straight to the main menu; its rows take input once its whoosh has played. */
#define TO_MAIN_MENU                                                              \
    OWNER(RUNNER_OWNER_MAIN_MENU, "Main Menu"),                                  \
    IDLE(60)

/* A press that opens a screen: the press, the screen it must bring, and the time the screen's whoosh takes to settle. */
#define OPEN(button, owner, note) PRESS(P1, button, note), OWNER(owner, note), IDLE(40)
#define DOWN PRESS(P1, RUNNER_DD, "next row")
#define TURN PRESS(P1, RUNNER_DR, "next tab"), IDLE(10)

/* Controls from its row on the Options page through every page under it and back to Options: Controllers, the six tabs of Key
 * Bindings with the reset confirmation answered No, Mouse and Keyboard, and Gamepad. The bindings page opens on its player row
 * over the tabs, and the longest tab has six rows between the tabs and Reset to Defaults. */
#define CONTROLS_TREE                                                               \
    OPEN(RUNNER_A, RUNNER_OWNER_CONTROLS, "Controls"),                             \
    OPEN(RUNNER_A, RUNNER_OWNER_CONTROLLERS, "Controllers"),                       \
    OPEN(RUNNER_B, RUNNER_OWNER_CONTROLS, "back to Controls"),                     \
    DOWN,                                                                         \
    OPEN(RUNNER_A, RUNNER_OWNER_BINDINGS, "Key Bindings"),                         \
    DOWN, TURN, TURN, TURN, TURN, TURN, TURN,                                     \
    DOWN, DOWN, DOWN, DOWN, DOWN, DOWN, DOWN,                                     \
    OPEN(RUNNER_A, RUNNER_OWNER_RESET_BINDINGS, "Reset Bindings"),                 \
    OPEN(RUNNER_A, RUNNER_OWNER_BINDINGS, "No keeps the binds"),                   \
    OPEN(RUNNER_B, RUNNER_OWNER_CONTROLS, "back to Controls"),                     \
    DOWN, DOWN,                                                                   \
    OPEN(RUNNER_A, RUNNER_OWNER_KEYBOARD, "Mouse and Keyboard"),                   \
    OPEN(RUNNER_B, RUNNER_OWNER_CONTROLS, "back to Controls"),                     \
    DOWN, DOWN, DOWN,                                                             \
    OPEN(RUNNER_A, RUNNER_OWNER_GAMEPAD, "Gamepad"),                               \
    OPEN(RUNNER_B, RUNNER_OWNER_CONTROLS, "back to Controls"),                     \
    OPEN(RUNNER_B, RUNNER_OWNER_OPTIONS, "back to Options")

/* Game from its row on the Options page, its N64 Options tab down past the five settings to the reset, answered with the Cancel
 * the question opens on. */
#define GAME_TREE                                                                   \
    OPEN(RUNNER_A, RUNNER_OWNER_GAME, "Game"),                                     \
    PRESS(P1, RUNNER_DU, "up to the tabs"), TURN, TURN,                           \
    DOWN, DOWN, DOWN, DOWN, DOWN, DOWN,                                           \
    OPEN(RUNNER_A, RUNNER_OWNER_N64_RESET, "Are you sure"),                        \
    OPEN(RUNNER_A, RUNNER_OWNER_GAME, "Cancel keeps the settings"),                \
    OPEN(RUNNER_B, RUNNER_OWNER_OPTIONS, "back to Options")

/* The screen every match asks for its players on. It opens on one human, with the bots one row down, CONTINUE or ENTER MATCH under them
 * and GO BACK at the foot. Right and a press each add a warrior to the row under the cursor, and back leaves the screen. */
#define WHO_PLAYS(note) OPEN(RUNNER_A, RUNNER_OWNER_WARRIORS, note)
#define TO_BOTS PRESS(P1, RUNNER_DD, "down to the bots")
#define TO_WAY_ON PRESS(P1, RUNNER_DD, "down to the way on")
#define PRESS_BOTH_ROWS                                                             \
    PRESS(P1, RUNNER_A, "a press adds a human"), IDLE(10),                         \
    TO_BOTS, PRESS(P1, RUNNER_A, "a press adds a bot"), IDLE(10),                  \
    OWNER(RUNNER_OWNER_WARRIORS, "still who plays")
#define ONE_MORE PRESS(P1, RUNNER_DR, "one more warrior"), IDLE(10)

/* The Arena from the list of the Trials to one human and no bot, to Player Select and back, on over New game or continue to
 * Character Select and back over every page to the list. A saved player is asked there, and the page opens on CONTINUE, so
 * NEW GAME is one row up. */
#define TRIALS_TREE                                                                 \
    WHO_PLAYS("who plays The Arena"),                                              \
    OPEN(RUNNER_B, RUNNER_OWNER_TRIALS, "back to Trials"),                         \
    WHO_PLAYS("who plays it again"), TO_BOTS, TO_WAY_ON,                           \
    OPEN(RUNNER_A, RUNNER_OWNER_PLAYER_SELECT, "Player Select for the human"),     \
    OPEN(RUNNER_B, RUNNER_OWNER_WARRIORS, "back to the human and the bots"),        \
    TO_BOTS, TO_WAY_ON,                                                           \
    PICK_PLAYERS(P1, RUNNER_OWNER_CHOICE, "New game or continue"),                 \
    PRESS(P1, RUNNER_DU, "up to NEW GAME"),                                       \
    OPEN(RUNNER_A, RUNNER_OWNER_CHARACTER_SELECT, "Character Select of the human"), \
    OPEN(RUNNER_B, RUNNER_OWNER_PLAYER_SELECT, "back to Player Select"),           \
    OPEN(RUNNER_B, RUNNER_OWNER_WARRIORS, "back to the human and the bots"),        \
    OPEN(RUNNER_B, RUNNER_OWNER_TRIALS, "back to Trials")

/* Quickmatch from the main menu, which sweeps to black and starts with no notice before it. */
#define START_QUICKMATCH(note)                                                     \
    START_MATCH(note),                                                            \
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

/* Eight people on one machine, each on a pad of its own, beside the bots of a full match. */
static const RunnerStep full_split_steps[] = {
    TO_MAIN_MENU,
    START_QUICKMATCH("Quickmatch match"),
    SEATED,
    COMBAT(EIGHT, 60, "warm up"),
    {RUNNER_STEP_MEASURE, EIGHT, 0, 1, 600, "frame times"},
    END,
};

/* Four players on Character Select, every cursor sweeping the roster: each move loads the next preview model. */
static const RunnerStep charselect_steps[] = {
    TO_MAIN_MENU,
    DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_MULTIPLAYER, "Multiplayer"),
    DOWN,
    WHO_PLAYS("four humans"),
    ONE_MORE, ONE_MORE, ONE_MORE, TO_BOTS, TO_WAY_ON,
    PICK_PLAYERS_AND_MAP(ALL, "4 player Character Select"),
    {RUNNER_STEP_MEASURE, ALL, RUNNER_DR, RUNNER_MEASURE_TAP, 600, "every cursor sweeps the roster"},
    OWNER(RUNNER_OWNER_CHARACTER_SELECT, "still on Character Select"),
    END,
};

/* The previews of a page, all of them four times: a flick and a show on a fresh page, then both again, which must read, decode
 * and upload nothing anew. */
#define SWEEP(arg, polls, note) {RUNNER_STEP_MEASURE, P1, 0, arg, polls, note}
#define SWEEP_PAGE                                                                  \
    SWEEP(RUNNER_MEASURE_FLICK, SWEEP_MOST, "flick over every preview"),           \
    SWEEP(RUNNER_MEASURE_SHOW, SWEEP_MOST, "show every preview"),                  \
    SWEEP(RUNNER_MEASURE_FLICK, SWEEP_MOST, "flick over every preview again"),     \
    SWEEP(RUNNER_MEASURE_SHOW, SWEEP_MOST, "show every preview again")
#define SWEEP_MOST 216000 /* an hour of polls: a slow machine shows fifty arenas twice */
#define TO_MAP_SELECT                                                               \
    TO_MAIN_MENU,                                                                  \
    DOWN,                                                                         \
    OPEN(RUNNER_A, RUNNER_OWNER_MULTIPLAYER, "Multiplayer"),                       \
    DOWN,                                                                         \
    WHO_PLAYS("a human and three bots"),                                           \
    TO_BOTS, ONE_MORE, ONE_MORE, TO_WAY_ON,                                       \
    PICK_PLAYERS(P1, RUNNER_OWNER_MODE_SELECT, "Mode Select"),                     \
    TO_MAPS
static const RunnerStep character_sweep_steps[] = {
    TO_MAP_SELECT,
    OPEN(RUNNER_A, RUNNER_OWNER_CHARACTER_SELECT, "Character Select"),
    SWEEP_PAGE,
    OWNER(RUNNER_OWNER_CHARACTER_SELECT, "still on Character Select"),
    END,
};
static const RunnerStep arena_sweep_steps[] = {
    TO_MAP_SELECT,
    SWEEP_PAGE,
    OWNER(RUNNER_OWNER_MAP_SELECT, "still on Map Select"),
    END,
};

/* Create Match for two players, each on the own pad. On Character Select both cursors move at once, each player confirms the own
 * character, and a back press takes back the confirm of its own player alone. On Weapon Select the players choose one after
 * another, and the pad of the one who waits does nothing. */
#define P2 0x2
#define P1_P2 0x3
/* OK stands under the melee weapon and the five guns of a rack, five presses below the second slot. A fixed kit is on it already. */
#define DOWN_TO_OK(mask)                                                                                                \
    PRESS(mask, RUNNER_DD, "down"), PRESS(mask, RUNNER_DD, "down"), PRESS(mask, RUNNER_DD, "down"),                     \
    PRESS(mask, RUNNER_DD, "down"), PRESS(mask, RUNNER_DD, "down to OK"), IDLE(30)
static const RunnerStep create_match_2p_steps[] = {
    TO_MAIN_MENU,
    DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_MULTIPLAYER, "Multiplayer"),
    DOWN,
    WHO_PLAYS("two humans and two bots"),
    ONE_MORE, TO_BOTS, ONE_MORE, TO_WAY_ON,
    PICK_PLAYERS_AND_MAP(P1_P2, "2 player Character Select"),
    PRESS(P1, RUNNER_DL, "player 1 to the left"),
    /* The character one step down keeps its own weapons. The next one turns every slot. */
    PRESS(P2, RUNNER_DD, "player 2 down"), PRESS(P2, RUNNER_DD, "player 2 down again"), IDLE(60),
    PRESS(P2, RUNNER_A, "player 2 confirms first"), IDLE(30),
    PRESS(P2, RUNNER_B, "player 2 takes the confirm back"), IDLE(30),
    OWNER(RUNNER_OWNER_CHARACTER_SELECT, "still on Character Select"),
    PRESS(P2, RUNNER_A, "player 2 confirms again"), IDLE(30),
    PRESS(P2, RUNNER_A, "player 2 takes the first bot"), IDLE(30),
    /* A player who is done takes the next free bot, so player 1 confirms while player 2 still has the first one. */
    PRESS(P1, RUNNER_A, "player 1 confirms"), IDLE(30),
    PRESS(P2, RUNNER_A, "player 2 takes the level of the first bot"), IDLE(30),
    PRESS(P1, RUNNER_A, "player 1 takes the second bot"), IDLE(30),
    OPEN(RUNNER_A, RUNNER_OWNER_WEAPON_SELECT, "Weapon Select once player 1 takes its level"),
    PRESS(P2, RUNNER_B, "player 2 waits for the turn and cannot leave"), IDLE(30),
    OWNER(RUNNER_OWNER_WEAPON_SELECT, "still on Weapon Select"),
    PRESS(P1, RUNNER_DD, "player 1 down one slot"),
    PRESS(P1, RUNNER_DR, "player 1 turns that item"), IDLE(60),
    DOWN_TO_OK(P1),
    PRESS(P1, RUNNER_A, "player 1 is done"), IDLE(30),
    OWNER(RUNNER_OWNER_WEAPON_SELECT, "still on Weapon Select"),
    {RUNNER_STEP_PRESS, P2, RUNNER_DU, 12, 4, "player 2 has no slot above the first"},
    PRESS(P2, RUNNER_DD, "player 2 down one slot"),
    PRESS(P2, RUNNER_DR, "player 2 turns that item"), IDLE(60),
    DOWN_TO_OK(P2),
    PRESS(P2, RUNNER_A, "player 2 is done"),
    OWNER(RUNNER_OWNER_MATCH_OPTIONS, "Match Options once both are done"),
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
 * Multiplayer, Honors, Options and Quit Game. A page a child returns to focuses its first row again. */
static const RunnerStep menu_steps[] = {
    TO_MAIN_MENU,
    OPEN(RUNNER_A, RUNNER_OWNER_TRIALS, "Trials"),
    TRIALS_TREE,
    OPEN(RUNNER_B, RUNNER_OWNER_MAIN_MENU, "back to the Main Menu"),
    DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_MULTIPLAYER, "Multiplayer"),
    WHO_PLAYS("who plays a Quickmatch"),
    PRESS_BOTH_ROWS,
    OPEN(RUNNER_B, RUNNER_OWNER_MULTIPLAYER, "back to Multiplayer"),
    DOWN,
    WHO_PLAYS("who plays a Create Match"),
    PRESS_BOTH_ROWS,
    OPEN(RUNNER_B, RUNNER_OWNER_MULTIPLAYER, "back to Multiplayer"),
    OPEN(RUNNER_B, RUNNER_OWNER_MAIN_MENU, "back to the Main Menu"),
    DOWN, DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_HONORS, "Honors"),
    OPEN(RUNNER_A, RUNNER_OWNER_AWARDS, "Player Awards"),
    OPEN(RUNNER_B, RUNNER_OWNER_HONORS, "back to Honors"),
    DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_CAREER, "Career Stats"),
    OPEN(RUNNER_B, RUNNER_OWNER_HONORS, "back to Honors"),
    OPEN(RUNNER_B, RUNNER_OWNER_MAIN_MENU, "back to the Main Menu"),
    DOWN, DOWN, DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_OPTIONS, "Options"),
    OPEN(RUNNER_A, RUNNER_OWNER_VIDEO, "Video"),
    OPEN(RUNNER_B, RUNNER_OWNER_OPTIONS, "back to Options"),
    DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_AUDIO, "Audio"),
    OPEN(RUNNER_B, RUNNER_OWNER_OPTIONS, "back to Options"),
    DOWN, DOWN,
    CONTROLS_TREE,
    DOWN, DOWN, DOWN,
    GAME_TREE,
    DOWN, DOWN, DOWN, DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_CONTENT, "Content Options"),
    OPEN(RUNNER_B, RUNNER_OWNER_OPTIONS, "back to Options"),
    DOWN, DOWN, DOWN, DOWN, DOWN,
    OPEN(RUNNER_A, RUNNER_OWNER_CHEATS, "Cheats"),
    OPEN(RUNNER_B, RUNNER_OWNER_OPTIONS, "back to Options"),
    OPEN(RUNNER_B, RUNNER_OWNER_MAIN_MENU, "back to the Main Menu"),
    END,
};

/* Quickmatch seated by console commands: mode, players, then map, which starts it. The seated match must be the scenario's, and the
 * level the running match shows too. */
#define CONSOLE_QUICKMATCH(mode_line, players_line, map_line, level)                             \
    TO_MAIN_MENU,                                                                               \
    CONSOLE(mode_line),                                                                         \
    CONSOLE(players_line),                                                                      \
    CONSOLE(map_line),                                                                          \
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

#define CHICKENS(count, note) {RUNNER_STEP_CHICKENS, P1, 0, count, RUNNER_CHICKENS_POLLS, note}
/* Chickens In The Mist: eight chickens wander a demo of three bots, long enough to record them. */
static const RunnerStep chicken_demo_steps[] = {
    OWNER(RUNNER_OWNER_MAIN_MENU, "Main Menu"),
    CONSOLE("set g_chickens 8"),
    CONSOLE("players 0"),
    CONSOLE("bots 3"),
    CONSOLE("map stronghold"),
    MATCH_ON("demo in play"),
    SEATED,
    CHICKENS(8, "every chicken stands in the arena"),
    IDLE(900),
    END,
};
/* A match that must start with every chicken, then fights among them. */
static const RunnerStep chicken_arena_steps[] = {
    TO_MAIN_MENU,
    CONSOLE("set g_chickens 8"),
    START_QUICKMATCH("Quickmatch match"),
    SEATED,
    CHICKENS(8, "every chicken stands in the arena"),
    COMBAT(ALL, 300, "active combat among the chickens"),
    END,
};
/* Character Select from Map Select, whose arena view leaves an empty level behind the page. No chicken belongs there. */
static const RunnerStep chicken_select_steps[] = {
    OWNER(RUNNER_OWNER_MAIN_MENU, "Main Menu"),
    CONSOLE("set g_chickens 8"),
    CHICKENS(0, "no chicken behind the title"),
    TO_MAP_SELECT,
    OPEN(RUNNER_A, RUNNER_OWNER_CHARACTER_SELECT, "Character Select"),
    IDLE(120),
    CHICKENS(0, "no chicken behind Character Select"),
    OWNER(RUNNER_OWNER_CHARACTER_SELECT, "still on Character Select"),
    END,
};

#define NO_LIMIT 0
/* The four seats a scenario names. leave_others gives the ones past them to the cartridge. */
enum { SEATS_NAMED = 4 };
#define SEATS(a, b, c, d) {a, b, c, d}
#define ATTRACT(bots, level) \
    {RUNNER_ATTRACT, 0, bots, level, RUNNER_DEMO_KIND, 0, 0, 0, 2, SEATS(-1, -1, -1, -1), 0, SEATS(-1, -1, -1, -1), 0}
#define QUICK(humans, level, minutes, chars) \
    {RUNNER_QUICKMATCH, humans, 4 - (humans), level, 2, minutes, 0, 0, 2, chars, 0, SEATS(-1, -1, -1, -1), 0}
#define QUICK_KIND(humans, level, kind) \
    {RUNNER_QUICKMATCH, humans, 4 - (humans), level, kind, 0, 0, 0, 2, SEATS(-1, -1, -1, -1), 0, SEATS(-1, -1, -1, -1), 0}

static const RunnerScenario scenarios[] = {
    /* Default set: the trouble level first, the heaviest load of each player count. */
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
     "Main Menu, Trials, Trial local players, Trial humans and bots, Player Select, Character Select, Multiplayer, Quickmatch local players, Quickmatch humans and bots, Match Setup local players, Match Setup humans and bots, Honors, Player Awards, Career Stats, Options, "
     "Video, Audio, Controls, Controllers, Key Bindings, Reset Bindings, Mouse and Keyboard, Gamepad, Game, "
     "Content Options, Cheats"},
    {"charselect-4p-sweep", "Character Select with 4 Players", "4 players sweeping Character Select", RUNNER_SUITE_MENU, 1, 1, 1,
     QUICK(4, 0, NO_LIMIT, SEATS(-1, -1, -1, -1)), charselect_steps,
     "Multiplayer, Match Setup local players, Match Setup humans and bots, Player Select, Character Select previews"},
    {"character-previews", "Every Fighter Preview", "Every fighter of Character Select, flicked over and shown, twice",
     RUNNER_SUITE_MENU, 1, 0, 1, QUICK(1, 0, NO_LIMIT, SEATS(-1, -1, -1, -1)), character_sweep_steps,
     "Multiplayer, Match Setup local players, Match Setup humans and bots, every Character Select preview"},
    {"arena-previews", "Every Arena Preview", "Every arena of Level Select, flicked over and shown, twice", RUNNER_SUITE_MENU,
     1, 0, 1, QUICK(1, 0, NO_LIMIT, SEATS(-1, -1, -1, -1)), arena_sweep_steps,
     "Character Select, Weapon Select, every Level Select preview"},
    {"create-match-2p", "Create Match with 2 Players", "2 players on one Create Match, each on the own pad", RUNNER_SUITE_MENU, 0, 0, 1,
     QUICK(2, 0, NO_LIMIT, SEATS(-1, -1, -1, -1)), create_match_2p_steps,
     "2 player Character Select and Weapon Select, Level Select"},
    {"cheats-4p-random", "Every Cheat Code with 4 Random Characters", "Every cheat code, 4 random characters", RUNNER_SUITE_GAMEPLAY, 1, 0, 1,
     QUICK(4, RUNNER_LEVEL_HOPELESS, NO_LIMIT, SEATS(-1, -1, -1, -1)), cheat_steps,
     "every cheat code, random characters, active combat"},
    /* The in game console starts the match: its commands are typed as key events, and the game must seat what they asked for. */
    {"console-quickmatch-2p-hopeless", "Console Quickmatch with 2 Players on Hopeless",
     "mode bloodlust, players 2, map hopeless typed at the console", RUNNER_SUITE_GAMEPLAY, 0, 0, 1,
     QUICK_KIND(2, RUNNER_LEVEL_HOPELESS, 2), console_2p_steps, "Main Menu, console, 2 views"},
    {"console-quickmatch-3p-cathedral", "Console Quickmatch with 3 Players on Cathedral",
     "mode fragtag, players 3, map cathedral typed at the console", RUNNER_SUITE_GAMEPLAY, 0, 0, 1,
     QUICK_KIND(3, RUNNER_LEVEL_CATHEDRAL, 1), console_3p_steps, "Main Menu, console, 3 views"},
    {"console-demo-3bot-stronghold", "Console Demo with 3 Bots on Stronghold",
     "players 0, bots 3, map stronghold typed at the console", RUNNER_SUITE_DEMO, 0, 0, 1,
     ATTRACT(3, 33), console_demo_steps, "Main Menu, console, attract demo"},
    {"chickens-demo-stronghold", "Chickens In The Mist on Stronghold", "8 chickens wander a demo of 3 bots on STRONGHOLD",
     RUNNER_SUITE_DEMO, 0, 0, 1, ATTRACT(3, 33), chicken_demo_steps, "Main Menu, console, attract demo"},
    /* Crossroads and Hopeless have next to no region polygon under their graph and Cathedral has one everywhere. An empty level
     * stands behind Character Select. run_scenarios plays them in its standard set. */
    {"chickens-crossroads", "Chickens In The Mist on Crossroads", "8 chickens in a match on CROSSROADS", RUNNER_SUITE_GAMEPLAY,
     0, 0, 1, QUICK(1, RUNNER_LEVEL_CROSSROADS, NO_LIMIT, SEATS(0, 3, 8, 5)), chicken_arena_steps, "8 chickens, 1 view"},
    {"chickens-cathedral", "Chickens In The Mist on Cathedral", "8 chickens in a match on CATHEDRAL", RUNNER_SUITE_GAMEPLAY,
     0, 0, 1, QUICK(1, RUNNER_LEVEL_CATHEDRAL, NO_LIMIT, SEATS(0, 3, 8, 5)), chicken_arena_steps, "8 chickens, 1 view"},
    {"chickens-hopeless", "Chickens In The Mist on Hopeless", "8 chickens in a match on HOPELESS", RUNNER_SUITE_GAMEPLAY,
     0, 0, 1, QUICK(1, RUNNER_LEVEL_HOPELESS, NO_LIMIT, SEATS(0, 3, 8, 5)), chicken_arena_steps, "8 chickens, 1 view"},
    {"chickens-character-select", "Chickens In The Mist behind Character Select", "g_chickens 8 on the way to Character Select",
     RUNNER_SUITE_MENU, 0, 0, 1, QUICK(1, 0, NO_LIMIT, SEATS(-1, -1, -1, -1)), chicken_select_steps,
     "Map Select, Character Select"},
    /* The rest of the cartridge's demo space. The first one drives the frame oracle. */
    {"4bot-demo-hopeless", "Attract Demo with 4 Bots on Hopeless", "Cartridge attract demo, 4 bots on HOPELESS", RUNNER_SUITE_DEMO, 1, 0, 2,
     ATTRACT(4, RUNNER_LEVEL_HOPELESS), demo_steps, "Main Menu, attract demo"},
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
    {"8p-splitscreen-hopeless", "8 Player Split Screen on Hopeless", "8 players and 8 bots on HOPELESS, active combat", RUNNER_SUITE_DEMO, 1, 0, 2,
     {RUNNER_QUICKMATCH, RUNNER_HUMANS, 16 - RUNNER_HUMANS, RUNNER_LEVEL_HOPELESS, 2, NO_LIMIT, 0, 0, 2, SEATS(0, 3, 8, 5), 0,
      SEATS(-1, -1, -1, -1), 0}, full_split_steps, "Main Menu, 8 views, 16 fighters"},
};

/* ---- Layer 3, permutation: every player count of the cartridge with every level and both Quickmatch kinds, built once from the level
 * list. The id reads match-<humans>p-<level>-<kind>, such as match-2p-hopeless-bloodlust. */
enum { PERM_KINDS = 2, PERM_PLAYERS = 4, PERM_TOTAL = RUNNER_LEVELS * PERM_KINDS * PERM_PLAYERS, PERM_TEXT = 128 };
static const RunnerStep perm_steps[] = {
    TO_MAIN_MENU,
    START_QUICKMATCH("Quickmatch match"),
    COMBAT(ALL, 120, "active combat"),
    END,
};
/* Leaves the character and the weapon of every seat past the named ones to the cartridge. */
static void leave_others(RunnerMatch *match)
{
    for (int seat = SEATS_NAMED; seat < RUNNER_SEATS; ++seat) match->characters[seat] = match->loadouts[seat] = -1;
}

#define BASE_COUNT (sizeof scenarios / sizeof scenarios[0])
static RunnerScenario base[BASE_COUNT];
static bool base_built;

static void build_base(void)
{
    if (base_built) return;
    base_built = true;
    for (size_t i = 0; i < BASE_COUNT; ++i) {
        base[i] = scenarios[i];
        leave_others(&base[i].match);
    }
}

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

/* Stops the run on a scenario text that did not fit: the texts are made here, so one that is cut is a defect of the table. */
static void require_fit(bool whole)
{
    if (whole) return;
    (void)fputs("runner catalog: a scenario text is longer than PERM_TEXT\n", stderr);
    abort();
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
                require_fit(Com_Format(t[0], PERM_TEXT, "match-%dp-%s-%s", humans, slug, kind == 1 ? "fragtag" : "bloodlust"));
                require_fit(Com_Format(t[1], PERM_TEXT, "%d Player %s on %s", humans, mode, title));
                require_fit(Com_Format(t[2], PERM_TEXT, "%d players and %d bots, %s on %s", humans, 4 - humans, mode, title));
                RunnerScenario *s = &perm[at];
                s->id = t[0];
                s->name = t[1];
                s->title = t[2];
                s->suite = RUNNER_SUITE_GAMEPLAY;
                s->speed = 0;
                s->gated = 0;
                s->priority = 2;
                s->match = (RunnerMatch)QUICK(humans, level, NO_LIMIT, SEATS(-1, -1, -1, -1));
                leave_others(&s->match);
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
        const int first = i * RUNNER_ARMS_SEATS;
        const int last = first + RUNNER_ARMS_SEATS <= RUNNER_WEAPONS ? first + RUNNER_ARMS_SEATS - 1 : RUNNER_WEAPONS - 1;
        char(*t)[PERM_TEXT] = arms_text[i];
        require_fit(Com_Format(t[0], PERM_TEXT, "weapon-fire-%d-%d", first, last));
        require_fit(Com_Format(t[1], PERM_TEXT, "Weapon Fire of Weapons %d to %d", first, last));
        require_fit(Com_Format(t[2], PERM_TEXT, "4 players on HOPELESS, both modes of weapons %d to %d in every condition",
                               first, last));
        RunnerScenario *s = &arms[i];
        s->id = t[0];
        s->name = t[1];
        s->title = t[2];
        s->suite = RUNNER_SUITE_GAMEPLAY;
        s->speed = 0;
        s->gated = 0;
        s->priority = 2;
        s->match = (RunnerMatch)QUICK(4, RUNNER_LEVEL_HOPELESS, NO_LIMIT, SEATS(0, 3, 8, 5));
        leave_others(&s->match);
        for (int seat = 0; seat < RUNNER_ARMS_SEATS; ++seat) s->match.loadouts[seat] = (first + seat) % RUNNER_WEAPONS;
        s->steps = arms_steps;
        s->covers = "primary and alternate fire of four weapons, supplied, empty, one round short and locked";
    }
}

size_t runner_scenario_count(void) { return BASE_COUNT + PERM_TOTAL + RUNNER_ARMS_SCENARIOS; }
const RunnerScenario *runner_scenario(size_t index)
{
    build_base();
    build_permutations();
    build_arms();
    if (index < BASE_COUNT) return &base[index];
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
    if (err && size && !Com_Format(err, size, "%s: \"%s\"", what, value)) err[size - 1] = '\0'; /* a long value is cut */
}

/* The number of bots or of viewports of a seed. */
static int seed_count(RunnerMatch *match, RunnerSeedKind kind, const char *value, char *err, size_t err_size)
{
    const bool bots = kind == RUNNER_SEED_BOTS;
    const int min = bots ? RUNNER_DEMO_BOTS_MIN : 0;
    const int max = bots ? (int)RUNNER_SEATS : (int)COM_MATCH_VIEWS;
    int n = 0;
    if (!Com_MatchParseInt(value, min, max, &n)) {
        seed_fail(err, err_size, bots ? "bots take 2 to " COM_SEAT_MAX_TEXT : "viewports take 0 to " COM_SEAT_MAX_TEXT,
                  value);
        return 0;
    }
    if (bots) match->bots = n;
    else match->viewports = n;
    return 1;
}

static int seed_arena(RunnerMatch *match, const char *value, char *err, size_t err_size)
{
    const int level = Com_MatchLevelFind(value);
    if (level < 0) {
        seed_fail(err, err_size, "no such arena", value);
        return 0;
    }
    match->level = level;
    return 1;
}

static int seed_mode(RunnerMatch *match, const char *value, char *err, size_t err_size)
{
    const int mode = Com_MatchModeFind(value);
    if (!mode) {
        seed_fail(err, err_size, "no such mode", value);
        return 0;
    }
    match->kind = mode;
    return 1;
}

int runner_seed_apply(RunnerMatch *match, RunnerSeedKind kind, const char *value, char *err, size_t err_size)
{
    if (!match || !value || !*value) {
        seed_fail(err, err_size, "empty seed", value ? value : "");
        return 0;
    }
    switch (kind) {
    case RUNNER_SEED_BOTS:
    case RUNNER_SEED_VIEWPORTS:
        return seed_count(match, kind, value, err, err_size);
    case RUNNER_SEED_ARENA:
        return seed_arena(match, value, err, err_size);
    case RUNNER_SEED_CHARACTERS:
        return Com_MatchParseSeats(value, Com_MatchCharacterFind, match->characters, "no such character list", err,
                                   err_size);
    case RUNNER_SEED_LOADOUTS:
        return Com_MatchParseSeats(value, Com_MatchWeaponFind, match->loadouts, "no such weapon list", err, err_size);
    case RUNNER_SEED_MODE:
        return seed_mode(match, value, err, err_size);
    case RUNNER_SEED_KINDS:
        break;
    }
    return 0;
}
