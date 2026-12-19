/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The scenario harness's catalog: the cartridge's levels and attract demos, and every scenario the harness runs. A scenario
 * is a script of steps the harness pads play, each step waiting on the game's own state (the screen owner, a match running)
 * rather than on a count of frames. Pure data and lookups, so a unit test reads it without the game. */
#ifndef RAGE_HARNESS_CATALOG_H
#define RAGE_HARNESS_CATALOG_H
#include "../../../game/include/PORT/NATIVE_HARNESS.H"
#include "../../../qcommon/com_matchspec.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    HARNESS_LEVELS = 36,      /* level ids 0 to 35 */
    HARNESS_PADS = 4,
    HARNESS_CHARACTERS = 19,  /* character ids 0 to 18, as Random_AddStageOpponent seats them (19 is its random pick) */
    HARNESS_LEVEL_CATHEDRAL = 4, /* trial row 4: a first win shows a reward model and badge 45 on the results preview */
    HARNESS_LEVEL_WAREHOUSE = 9,      /* trial row 9: the Mantid boss trial */
    HARNESS_LEVEL_AMPHITHEATER = 22,  /* trial row 22: the boss trial */
    HARNESS_LEVEL_STARLIGHT = 35,     /* trial row 35: the Tal Set escort trial */
    HARNESS_LEVEL_HOPELESS = 27,
    /* The cartridge's idle demo (Random_SetupRandomTeams): 2 to 4 bots from these characters on these levels. */
    HARNESS_DEMO_BOTS_MIN = 2,
    HARNESS_DEMO_BOTS_MAX = 4,
    HARNESS_DEMO_LEVELS = 4,
    HARNESS_DEMO_CHARACTERS = 4,
    HARNESS_DEMO_KIND = 2,
    HARNESS_DEMO_IDLE_MAIN_MENU = 300, /* idle seconds on the main menu (owner 3) before the demo, as the cartridge counts */
    HARNESS_DEMO_IDLE_TITLE = 20,      /* idle seconds on Press Any Button (owner 24) */
    HARNESS_DEMO_SECONDS = 45,         /* 675 ticks of 15 a second: the round timeout that ends the demo */
};

/* The stage opponent kinds of a trial preset that make a boss encounter (Stage_PlaceStageOpponents): the Bastille shield
 * opponent, the Mantid, the boss and the Tal Set escort. */
enum {
    HARNESS_BOSS_KIND_FIRST = 12,
    HARNESS_BOSS_BASTILLE = 12,
    HARNESS_BOSS_MANTID = 13,
    HARNESS_BOSS_BOSS = 14,
    HARNESS_BOSS_TALSET = 15,
    HARNESS_BOSS_KINDS = 4,
};

/* Owners of the screen registry (code/ui/n64c_screens.h) the scripts wait on. */
enum {
    HARNESS_OWNER_NONE = -1,
    HARNESS_OWNER_PAUSE_ROOT = 1,
    HARNESS_OWNER_MAIN_MENU = 3,
    HARNESS_OWNER_CHARACTER_SELECT = 7,
    HARNESS_OWNER_CHOICE = 9,
    HARNESS_OWNER_TRIAL_CATALOG = 10,
    HARNESS_OWNER_PROFILE = 19,
    HARNESS_OWNER_WEAPON_SELECT = 8,
    HARNESS_OWNER_PLAYER_STATS = 16,
    HARNESS_OWNER_RESULTS = 17,
    HARNESS_OWNER_TRIAL_RESULTS = 18, /* a trial's results open on the results model preview */
    HARNESS_OWNER_SCENARIO_SETUP = 20,
    HARNESS_OWNER_MATCH_OPTIONS = 21,
    HARNESS_OWNER_TABBED_OPTIONS = 22,
    HARNESS_OWNER_PRESS_ANY_BUTTON = 24,
    HARNESS_OWNER_OPTIONS_TRANSITION = 25,
    HARNESS_OWNER_PLAYER_COUNT = 26,
    HARNESS_OWNER_CHEATS = 28,
    HARNESS_OWNER_CONFIRM = 31,
    HARNESS_OWNER_OPTIONS = 20001,
    HARNESS_OWNER_VIDEO = 20002,
    HARNESS_OWNER_CONTROLS = 20004,
    HARNESS_OWNER_GAME = 20005,
    HARNESS_OWNER_ADVANCED_VIDEO = 20007,
    HARNESS_OWNER_MULTIPLAYER = 20018,
    HARNESS_OWNER_TRIALS = 20020,
    HARNESS_OWNER_QUICKPLAY_COUNT = 20027,
    HARNESS_OWNER_SOUND = 20028,
};

enum { HARNESS_MEASURE_NEUTRAL = 0, HARNESS_MEASURE_COMBAT = 1, HARNESS_MEASURE_TAP = 2, HARNESS_TAP_POLLS = 16 };

/* N64 pad buttons, as OSContPad.button holds them. */
enum {
    HARNESS_A = 0x8000, HARNESS_B = 0x4000, HARNESS_Z = 0x2000, HARNESS_START = 0x1000,
    HARNESS_DU = 0x0800, HARNESS_DD = 0x0400, HARNESS_DL = 0x0200, HARNESS_DR = 0x0100,
    HARNESS_L = 0x0020, HARNESS_R = 0x0010,
    HARNESS_CU = 0x0008, HARNESS_CD = 0x0004, HARNESS_CL = 0x0002, HARNESS_CR = 0x0001,
};

typedef enum {
    HARNESS_STEP_END,       /* the scenario passed */
    HARNESS_STEP_OWNER,     /* wait until the screen owner is arg, at most polls */
    HARNESS_STEP_MATCH,     /* wait until a match is running (arg 1) or not (arg 0), at most polls */
    HARNESS_STEP_PRESS,     /* press buttons on the pads of the mask for polls, then release them for arg polls */
    HARNESS_STEP_STICK,     /* hold the stick at (x, y) = (arg >> 8, arg & 0xff as signed) on the masked pads for polls */
    HARNESS_STEP_IDLE,      /* neutral pads for polls */
    HARNESS_STEP_COMBAT,    /* every masked pad plays active combat for polls: run, turn, strafe, fire, jump, switch */
    HARNESS_STEP_MEASURE,   /* while the frame times count for polls: neutral pads (arg 0), active combat (arg 1), or the
                               step's buttons tapped every HARNESS_TAP_POLLS on the masked pads (arg 2) */
    HARNESS_STEP_START,     /* ask the frontend for the scenario's match (attract demo or Quickplay) */
    HARNESS_STEP_CHEATS,    /* ask the frontend to enter every cartridge cheat code */
    HARNESS_STEP_END_ROUND, /* ask the round to end (arg NATIVE_HARNESS_END_TIME_UP or _WIN) through its own path */
    HARNESS_STEP_ADVANCE,   /* tap the buttons every HARNESS_TAP_POLLS until the owner is arg, at most polls: the
                               prompts a saved profile or an empty Controller Pak adds on the way are answered */
    HARNESS_STEP_LEVEL,     /* wait until a match is running on level id arg, at most polls */
    HARNESS_STEP_SCREEN_MARK, /* remember the size of the game's screen (its video mode) as the view shows it */
    HARNESS_STEP_SCREEN_SAME, /* wait until the game's screen has the remembered size again, at most polls: a menu that
                                 leaves another video mode behind draws everything after it at another scale */
    HARNESS_STEP_SHOT,      /* ask for the window's picture as shot number arg, and wait until it was taken */
    HARNESS_STEP_CONSOLE,   /* type the step's note at the in game console, as a player does: the grave key, the line, Enter,
                               the grave key again, all as window key and text events. Waits until the harness took it */
    HARNESS_STEP_SEATED,    /* wait until the game says it seated a match (at most polls), then require that match to be the
                               scenario's (level, humans, bots, and the mode of a Quickplay match) or fail naming both */
    HARNESS_STEP_BOSS,      /* wait until the running match placed a stage opponent of kind arg (12 to 15), at most polls */
} HarnessStepKind;

typedef struct {
    uint8_t kind;    /* HarnessStepKind */
    uint8_t pads;    /* bit p: pad p plays the step (0 means pad 1 alone) */
    uint16_t buttons;
    int32_t arg;
    int32_t polls;
    const char *note; /* what the step reaches, for the report. A HARNESS_STEP_CONSOLE step's note is the line it types: static
                         storage that outlives the run */
} HarnessStep;

/* The test layers a scenario belongs to. Layer 1 is the unit tests, which need no scenario. */
enum { HARNESS_LAYER_SLICE = 2, HARNESS_LAYER_PERMUTATION = 3 };

typedef enum { HARNESS_SUITE_DEMO, HARNESS_SUITE_MENU, HARNESS_SUITE_GAMEPLAY } HarnessSuite;

typedef struct {
    const char *id;       /* the stable key: file names, command lines and reports are keyed by it */
    const char *name;     /* the plain name a player or a reader sees, in title case */
    const char *title;
    HarnessSuite suite;
    int speed;            /* the run's pacing: 1 real time, 0 unpaced (as fast as the host runs it) */
    int gated;            /* 1: its minimum FPS is held to the floor policy */
    int priority;         /* 1 runs in the default set; 2 only with --harness all */
    NativeHarnessMatch match;
    const HarnessStep *steps;
    const char *covers;   /* the screens and combinations it reaches, for the report */
} HarnessScenario;

typedef struct {
    int id;          /* demo index */
    const char *slug;
    int bots;        /* 2 to 4 */
    int level;
} HarnessDemo;

/* The level name of a level id (the cartridge's level order), or NULL outside 0..35. */
const char *harness_level_name(int level);
/* The cartridge's idle demo space: every bot count with every level of its list, demo index order. */
size_t harness_demo_count(void);
const HarnessDemo *harness_demo(size_t index);
int harness_demo_level(int index);     /* the cartridge's demo level list, index 0..3 */
int harness_demo_character(int index); /* the cartridge's demo character list, index 0..3 */
/* The cartridge's weapons by id (the index of Shared_PlayerSettingsRecord.weapons, 0..21) and their command line names.
 * harness_weapon_find takes a slug ("minigun"), a name ("Cerebral Bore") or a decimal id; -1 when none matches. */
enum { HARNESS_WEAPONS = 22 };
const char *harness_weapon_name(int weapon);
int harness_weapon_find(const char *text);
/* The seed options, shared by every command line flag that seeds a match (--harness-bots, --harness-arena,
 * --harness-characters, --harness-loadouts, --harness-viewports): each parses its value into the match. Lists are
 * comma separated, one entry per seat, and an entry of "-" or "random" keeps the cartridge's own pick. The arena is a
 * level id or name. Answers 0 and fills err (when given) with the reason for a value that is no seed. */
typedef enum {
    HARNESS_SEED_BOTS,
    HARNESS_SEED_ARENA,
    HARNESS_SEED_CHARACTERS,
    HARNESS_SEED_LOADOUTS,
    HARNESS_SEED_VIEWPORTS,
    HARNESS_SEED_KINDS
} HarnessSeedKind;
int harness_seed_apply(NativeHarnessMatch *match, HarnessSeedKind kind, const char *value, char *err, size_t err_size);
/* The scenarios, default set first. */
size_t harness_scenario_count(void);
const HarnessScenario *harness_scenario(size_t index);
const HarnessScenario *harness_scenario_find(const char *id);
/* HARNESS_LAYER_SLICE for the default set, HARNESS_LAYER_PERMUTATION for the rest of the combination space. */
int harness_scenario_layer(const HarnessScenario *scenario);
/* Total steps of a scenario before its END step (the END step itself excluded). */
size_t harness_scenario_steps(const HarnessScenario *scenario);

#ifdef __cplusplus
}
#endif
#endif
