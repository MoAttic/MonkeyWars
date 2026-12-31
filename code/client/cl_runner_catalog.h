/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The scenario runner's catalog: the cartridge's levels and attract demos, and every scenario the runner runs. A scenario
 * is a script of steps the runner pads play, each step waiting on the game's own state (the screen owner, a match running)
 * rather than on a count of frames. Pure data and lookups, so a unit test reads it without the game. */
#ifndef RAGE_RUNNER_CATALOG_H
#define RAGE_RUNNER_CATALOG_H
#include "../game/include/PORT/CHICKEN_COUNT.H"
#include "../game/include/PORT/RUNNER_MATCH.H"
#include "../qcommon/com_matchspec.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    RUNNER_LEVELS = 36,      /* level ids 0 to 35 */
    RUNNER_PADS = COM_SEAT_LOCAL_MAX,
    RUNNER_CHARACTERS = 19,  /* character ids 0 to 18, as Random_AddStageOpponent seats them (19 is its random pick) */
    RUNNER_LEVEL_CROSSROADS = 2,
    RUNNER_LEVEL_CATHEDRAL = 4, /* trial row 4: a first win shows a reward model and badge 45 on the trial results */
    RUNNER_LEVEL_WAREHOUSE = 9,      /* trial row 9: the Mantid boss trial */
    RUNNER_LEVEL_AMPHITHEATER = 22,  /* trial row 22: the boss trial */
    RUNNER_LEVEL_STARLIGHT = 35,     /* trial row 35: the Tal Set escort trial */
    RUNNER_LEVEL_HOPELESS = 27,
    /* The cartridge's idle demo (Random_SetupRandomTeams): 2 to 4 bots from these characters on these levels. */
    RUNNER_DEMO_BOTS_MIN = 2,
    RUNNER_DEMO_BOTS_MAX = 4,
    RUNNER_DEMO_LEVELS = 4,
    RUNNER_DEMO_CHARACTERS = 4,
    RUNNER_DEMO_KIND = 2,
    RUNNER_DEMO_SECONDS = 45,         /* 675 ticks of 15 a second: the round timeout that ends the demo */
};

/* The stage opponent kinds of a trial preset that make a boss encounter (Stage_PlaceStageOpponents): the Bastille shield
 * opponent, the Mantid, the boss and the Tal Set escort. */
enum {
    RUNNER_BOSS_KIND_FIRST = 12,
    RUNNER_BOSS_BASTILLE = 12,
    RUNNER_BOSS_MANTID = 13,
    RUNNER_BOSS_BOSS = 14,
    RUNNER_BOSS_TALSET = 15,
    RUNNER_BOSS_KINDS = 4,
};

/* Owners of the screen registry (code/ui/screens.h) the scripts wait on. */
enum {
    RUNNER_OWNER_NONE = -1,
    RUNNER_OWNER_PAUSE_ROOT = 1,
    RUNNER_OWNER_MAIN_MENU = 3,
    RUNNER_OWNER_CHARACTER_SELECT = 7,
    RUNNER_OWNER_CHOICE = 9,
    RUNNER_OWNER_TRIAL_CATALOG = 10,
    RUNNER_OWNER_PLAYER_SELECT = 19,
    RUNNER_OWNER_WEAPON_SELECT = 8,
    RUNNER_OWNER_RESULTS = 17,
    RUNNER_OWNER_TRIAL_RESULTS = 18, /* the trial results */
    RUNNER_OWNER_MODE_SELECT = 20,
    RUNNER_OWNER_MAP_SELECT = 20048,
    RUNNER_OWNER_MATCH_OPTIONS = 21,
    RUNNER_OWNER_PRESS_ANY_BUTTON = 24,
    RUNNER_OWNER_OPTIONS_TRANSITION = 25,
    RUNNER_OWNER_WARRIORS = 26,
    RUNNER_OWNER_CONFIRM = 31,
    RUNNER_OWNER_OPTIONS = 20001,
    RUNNER_OWNER_VIDEO = 20002,
    RUNNER_OWNER_CONTROLS = 5,
    RUNNER_OWNER_BINDINGS = 20003,
    RUNNER_OWNER_RESET_BINDINGS = 20013,
    RUNNER_OWNER_CONTROLLERS = 20022,
    RUNNER_OWNER_KEYBOARD = 20023,
    RUNNER_OWNER_GAMEPAD = 20024,
    RUNNER_OWNER_GAME = 20005,
    RUNNER_OWNER_MULTIPLAYER = 20018,
    RUNNER_OWNER_TRIALS = 20020,
    RUNNER_OWNER_AUDIO = 20028,
    RUNNER_OWNER_CHEATS = 20032,
    RUNNER_OWNER_CONTENT = 20035,
    RUNNER_OWNER_N64_RESET = 20046,
    RUNNER_OWNER_HONORS = 20053,
    RUNNER_OWNER_AWARDS = 20054,
    RUNNER_OWNER_CAREER = 20055,
};

/* A rest is long enough for the live view of Level Select to load and show the arena under the cursor. */
enum { RUNNER_MEASURE_NEUTRAL = 0, RUNNER_MEASURE_COMBAT = 1, RUNNER_MEASURE_TAP = 2, RUNNER_MEASURE_REST = 3,
       RUNNER_MEASURE_FLICK = 4, RUNNER_MEASURE_SHOW = 5,
       RUNNER_TAP_POLLS = 16, RUNNER_REST_POLLS = 120 };
/* The polls a flick leaves the cursor on a preview, about as long as a fast hand does, and the polls a show leaves it there
 * once its picture stands. */
enum { RUNNER_FLICK_POLLS = 4, RUNNER_SHOW_POLLS = 12 };

/* The polls a match has to stand its chickens up: they come with the level. */
enum { RUNNER_CHICKENS_POLLS = 30 };

/* The cartridge pad word bits, as IN_PadFrame.buttons holds them (input/in_pad.h). */
enum {
    RUNNER_A = 0x8000, RUNNER_B = 0x4000, RUNNER_Z = 0x2000, RUNNER_START = 0x1000,
    RUNNER_DU = 0x0800, RUNNER_DD = 0x0400, RUNNER_DL = 0x0200, RUNNER_DR = 0x0100,
    RUNNER_L = 0x0020, RUNNER_R = 0x0010,
    RUNNER_CU = 0x0008, RUNNER_CD = 0x0004, RUNNER_CL = 0x0002, RUNNER_CR = 0x0001,
};

typedef enum {
    RUNNER_STEP_END,       /* the scenario passed */
    RUNNER_STEP_OWNER,     /* wait until the screen owner is arg, at most polls */
    RUNNER_STEP_MATCH,     /* wait until a match is running (arg 1) or not (arg 0), at most polls */
    RUNNER_STEP_PRESS,     /* press buttons on the pads of the mask for polls, then release them for arg polls */
    RUNNER_STEP_STICK,     /* hold the stick at (x, y) = (arg >> 8, arg & 0xff as signed) on the masked pads for polls */
    RUNNER_STEP_IDLE,      /* neutral pads for polls */
    RUNNER_STEP_COMBAT,    /* every masked pad plays active combat for polls: run, turn, strafe, fire, jump, switch. In a
                               one human match the pads stay neutral and the bot AI plays */
    RUNNER_STEP_MEASURE,   /* while the frame times count for polls: neutral pads (arg 0), active combat (arg 1), or the
                               step's buttons tapped every RUNNER_TAP_POLLS on the masked pads (arg 2), or every
                               RUNNER_REST_POLLS (arg 3). A flick (arg 4) moves the cursor over every preview of the page,
                               RUNNER_FLICK_POLLS on each, and a show (arg 5) stays on each until its picture stands. Both
                               end after the last preview and fail when polls run out before it */
    RUNNER_STEP_START,     /* ask the frontend for the scenario's match (attract demo or Quickmatch) */
    RUNNER_STEP_CHEATS,    /* ask the frontend to enter every cartridge cheat code */
    RUNNER_STEP_END_ROUND, /* ask the round to end (arg RUNNER_END_TIME_UP or _WIN) through its own path */
    RUNNER_STEP_ADVANCE,   /* tap the buttons every RUNNER_TAP_POLLS until the owner is arg, at most polls: the
                               prompts a saved profile or an empty Controller Pak adds on the way are answered */
    RUNNER_STEP_LEVEL,     /* wait until a match is running on level id arg, at most polls */
    RUNNER_STEP_SCREEN_MARK, /* remember the size of the game's screen (its video mode) as the view shows it */
    RUNNER_STEP_SCREEN_SAME, /* wait until the game's screen has the remembered size again, at most polls: a menu that
                                 leaves another video mode behind draws everything after it at another scale */
    RUNNER_STEP_CONSOLE,   /* type the step's note at the in game console, as a player does: the grave key, the line, Enter,
                               the grave key again, all as window key and text events. Waits until the runner took it */
    RUNNER_STEP_SEATED,    /* wait until the game says it seated a match (at most polls), then require that match to be the
                               scenario's (level, humans, bots, and the mode of a Quickmatch match) or fail naming both */
    RUNNER_STEP_BOSS,      /* wait until the running match placed a stage opponent of kind arg (12 to 15), at most polls */
    RUNNER_STEP_ARMS,      /* start a weapon check in condition arg (RUNNER_ARMS_*): neutral pads while the last shot ends, until
                               every pinned weapon was ready once, at most polls, then the counts start. RUNNER_ARMS_NONE ends the
                               check */
    RUNNER_STEP_ARMS_PRIMARY,   /* require of every seat what the primary mode of its weapon does in the check's condition */
    RUNNER_STEP_ARMS_ALTERNATE, /* the same of its alternate mode */
    RUNNER_STEP_BOTS,      /* require the running match to seat arg bots */
    RUNNER_STEP_CHICKENS,  /* require arg living chickens on the loaded level, each on a place of its own, within polls. Behind the menus
                               there are none */
    RUNNER_STEP_SHOT,      /* leave the picture on the screen as still number arg in cl_shotDir, and wait until it is taken */
} RunnerStepKind;

typedef struct {
    uint8_t kind;    /* RunnerStepKind */
    uint8_t pads;    /* bit p: pad p plays the step (0 means pad 1 alone) */
    uint16_t buttons;
    int32_t arg;
    int32_t polls;
    const char *note; /* what the step reaches, for the report. A RUNNER_STEP_CONSOLE step's note is the line it types: static
                         storage that outlives the run */
} RunnerStep;

/* The test layers a scenario belongs to. Layer 1 is the unit tests, which need no scenario. */
enum { RUNNER_LAYER_SLICE = 2, RUNNER_LAYER_PERMUTATION = 3 };

typedef enum { RUNNER_SUITE_DEMO, RUNNER_SUITE_MENU, RUNNER_SUITE_GAMEPLAY } RunnerSuite;

typedef struct {
    const char *id;       /* the stable key: file names, command lines and reports are keyed by it */
    const char *name;     /* the plain name a player or a reader sees, in title case */
    const char *title;
    RunnerSuite suite;
    int speed;            /* the run's pacing: 1 real time, 0 unpaced (as fast as the host runs it) */
    int gated;            /* 1: its minimum FPS is held to the floor policy */
    int priority;         /* 1 runs in the default set; 2 only with --runner all */
    RunnerMatch match;
    const RunnerStep *steps;
    const char *covers;   /* the screens and combinations it reaches, for the report */
} RunnerScenario;

typedef struct {
    int id;          /* demo index */
    const char *slug;
    int bots;        /* 2 to 4 */
    int level;
} RunnerDemo;

/* The level name of a level id (the cartridge's level order, then the arena source's), or NULL for none. */
const char *runner_level_name(int level);
/* The cartridge's idle demo space: every bot count with every level of its list, demo index order. */
size_t runner_demo_count(void);
const RunnerDemo *runner_demo(size_t index);
int runner_demo_level(int index);     /* the cartridge's demo level list, index 0..3 */
int runner_demo_character(int index); /* the cartridge's demo character list, index 0..3 */
/* The cartridge's weapons by id (the index of Shared_PlayerSettingsRecord.weapons, 0..21) and their command line names.
 * runner_weapon_find takes a slug ("minigun"), a name ("Cerebral Bore") or a decimal id; -1 when none matches. */
enum { RUNNER_WEAPONS = 22 };
const char *runner_weapon_name(int weapon);
int runner_weapon_find(const char *text);
/* What the modes of a weapon id need (RUNNER_PRIMARY_AMMO and its kin), 0 outside 0..21. The game reports the needs of a
 * pack weapon in its RunnerArms. */
unsigned runner_weapon_needs(int weapon);
/* The polls a weapon check rests at least, so shots in the air land before the next pass counts. */
enum { RUNNER_ARMS_SETTLE = 90 };
/* The times a pass of the weapon check begins again after a player was shot down in it. */
enum { RUNNER_ARMS_REPEATS = 5 };
/* The scenarios of the weapon check: four seats on one arena, each with the next weapon id, so every weapon is held once. */
enum { RUNNER_ARMS_SEATS = 4, RUNNER_ARMS_SCENARIOS = (RUNNER_WEAPONS + RUNNER_ARMS_SEATS - 1) / RUNNER_ARMS_SEATS };
/* The seed options, shared by every command line flag that seeds a match (--runner-bots, --runner-arena,
 * --runner-characters, --runner-loadouts, --runner-viewports, --runner-mode): each parses its value into the match. Lists are
 * comma separated, one entry per seat, and an entry of "-" or "random" keeps the cartridge's own pick. The arena is a
 * level id or name, and the mode is one that the mode command takes. Answers 0 and fills err (when given) with the reason for a value that is no seed. */
typedef enum {
    RUNNER_SEED_BOTS,
    RUNNER_SEED_ARENA,
    RUNNER_SEED_CHARACTERS,
    RUNNER_SEED_LOADOUTS,
    RUNNER_SEED_VIEWPORTS,
    RUNNER_SEED_MODE,
    RUNNER_SEED_KINDS
} RunnerSeedKind;
int runner_seed_apply(RunnerMatch *match, RunnerSeedKind kind, const char *value, char *err, size_t err_size);
/* The scenarios, default set first. */
size_t runner_scenario_count(void);
const RunnerScenario *runner_scenario(size_t index);
const RunnerScenario *runner_scenario_find(const char *id);
/* RUNNER_LAYER_SLICE for the default set, RUNNER_LAYER_PERMUTATION for the rest of the combination space. */
int runner_scenario_layer(const RunnerScenario *scenario);
/* Total steps of a scenario before its END step (the END step itself excluded). */
size_t runner_scenario_steps(const RunnerScenario *scenario);
/* 1 for a match with one human: the bot AI drives that seat, the script presses nothing in its combat. A match with two to
 * four humans keeps scripted pads, and the attract demo has no human seat. */
int runner_match_bot_pilot(const RunnerMatch *match);

#ifdef __cplusplus
}
#endif
#endif
