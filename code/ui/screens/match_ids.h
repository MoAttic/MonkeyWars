/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Screen owners, row ids and shared state of the mode, map, match options and multiplayer screens.
 */
#ifndef UI_SCREENS_MATCH_IDS_H
#define UI_SCREENS_MATCH_IDS_H

#include <stdbool.h>
#include <stdint.h>

#include "ui/screens/headcount.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Screen owner identifiers of the match setup slice, as screens.h numbers them. */
enum {
    MATCH_SCREEN_MODE = 20, /* the mode and its teams, where every match that ends leads back to */
    MATCH_SCREEN_OPTIONS = 21,
    MATCH_SCREEN_MULTIPLAYER = 20018,
    MATCH_SCREEN_MAPS = 20048 /* the arenas of the mode */
};

/** Row identifiers the screens hand to G_MenuMatchAction. */
enum {
    MATCH_ROW_BACK = 1,
    MATCH_ROW_STRAP = 2, /* the strap of the mode page and of the map page, which opens the options */
    MATCH_ROW_CONTINUE = 3,
    MATCH_ROW_START = 7,
    MATCH_ROW_VERSUS = 8,
    MATCH_ROW_QUICKMATCH = 9,
    MATCH_ROW_LIMIT = 15, /* + a MatchLimit */
    MATCH_ROW_KILL_FRIEND = MATCH_ROW_LIMIT + 4,
    MATCH_ROW_MODE = MATCH_ROW_KILL_FRIEND + 1, /* the model and the name of the mode */
    MATCH_ROW_SIDES = MATCH_ROW_MODE + 1,       /* free for all or teams, for a mode that plays both */
    MATCH_ROW_ENTRY = 100  /* + a MatchEntry, or + MATCH_ENTRY_ARENA + the place of an arena */
};

/** What the map page offers beside the arenas: an arena drawn for each match, which is the question mark in the middle of the grid, or
 * all of them one after another. */
typedef enum MatchEntry { MATCH_ENTRY_RANDOM, MATCH_ENTRY_GAUNTLET, MATCH_ENTRY_ARENA } MatchEntry;

/** The modes the cartridge has a model for: Blood Lust, Team Blood Lust, Frag Tag and Capture the Flag. */
enum { MATCH_MODELS = 4 };

/** The limits of the match options screen, in the order it lists them. */
typedef enum MatchLimit { MATCH_LIMIT_FRAG, MATCH_LIMIT_TIME, MATCH_LIMIT_TAG, MATCH_LIMIT_FLAG, MATCH_LIMIT_COUNT } MatchLimit;

/** The most a limit holds. A limit of 0 is no limit. */
enum { MATCH_LIMIT_MAX = 100 };

/** Viewport ids of the bays of the left console on the arena and match options screens. */
enum { MATCH_VIEW_PROMPT = 2011, MATCH_VIEW_ARENA };

/** Longest arena name the map page shows, with its terminator. */
enum { MATCH_ARENA_NAME_CAPACITY = 64 };

/** The rules the match options screen shows, and the bots that were dealt. A mode past the four of the cartridge puts its own rules in
 * the first limit slots, each with its label. */
typedef struct MatchOptions {
    int limit[MATCH_LIMIT_COUNT];     /* 0 to MATCH_LIMIT_MAX */
    int limit_off[MATCH_LIMIT_COUNT]; /* 1 for a limit the match type does not use, which has no row */
    int kill_friend;                  /* 0 or 1 */
    int bots;
    int skill;                        /* how hard they were dealt, 0 to 4 */
    const char *mode;                 /* the word key of the mode, for ModeWords */
    int model;                        /* the model that stands for the mode, 0 to MATCH_MODELS - 1, or -1 for a mode with none */
    const char *rule[MATCH_LIMIT_COUNT];  /* the word key of the rule in a slot, nullptr for a limit of the cartridge */
    uint32_t rule_kind[MATCH_LIMIT_COUNT]; /* its MoTechGameRuleKind */
    bool friend_off;                  /* no teams play, so kill friend does not count and has no row */
    bool teamed;                      /* a mode of code/modes that is played in teams, whose name starts with TEAM */
} MatchOptions;

/** The mode of the match, as it plays with the teams chosen. */
typedef struct MatchMode {
    int type;          /* the match type of the game, or that of a mode of code/modes */
    const char *title; /* the word key of its name, the same alone and in teams, for ModeWords */
    const char *goal;  /* the word key of how to win it, for ModeGoal */
    int model;         /* the model that stands for it, 0 to MATCH_MODELS - 1, or -1 for a mode with none */
    bool sides;        /* it plays in teams */
    bool fixed;        /* it plays that way alone, so there is nothing to turn */
} MatchMode;

/** What a player has done in a mode, alone and in teams together. */
typedef struct MatchRecord {
    uint32_t matches, wins, kills, deaths;
} MatchRecord;

/** The fighters, the mode and the arena the setup screens show. The game side owns every change. */
typedef struct MatchState {
    MatchOptions options;
    Headcount count; /* the humans and bots of the last Quickmatch or Create Match */
    MatchMode mode;
    MatchRecord record;                    /* what the first player has done in it */
    int mode_place, mode_count;            /* its place among the modes, and how many there are, 0 before the first visit */
    bool teams_wanted;                     /* what was chosen last where a mode leaves the choice */
    int entry;                             /* the MatchEntry chosen, or MATCH_ENTRY_ARENA plus the place of an arena */
    int arenas;                            /* the arenas of the mode */
    int level;                             /* the level of the cartridge the entry names, -1 for any other entry */
    bool packed;                           /* the entry is a pack arena, whose window shows its plan */
    char arena[MATCH_ARENA_NAME_CAPACITY]; /* the name of the entry, set with it */
    char plan[16];                         /* the picture key of the plan, empty until it is drawn */
} MatchState;

/**
 * The one match setup state both the screen text and the game action read.
 * @return Process wide state, never null.
 */
MatchState *Match_StateGet(void);

/**
 * Sets the state to Blood Lust on its first arena on the first visit since Setup_Release, and reads what the first player has done in
 * the mode in force.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int Setup_Prepare(void);

/**
 * Names an arena of the mode in capitals.
 * @param place The place of the arena, 0 to one less than the arenas of the state.
 * @return The name, valid until the next call, empty for a level with no name.
 * @behavior Implemented by the game in code/game/src/FRONTEND/SETUP/SETUP.c, as the one above.
 */
const char *G_MatchArenaName(int place);

/**
 * Aims the grid of the map page some rows further, no further than its ends. The entry and the cursor stay. A grid that moves is heard.
 * @param rows How many rows down, below 0 for up.
 */
void UI_MatchMapScroll(int rows);

/**
 * Glides the grid of the map page to where it is aimed, fades in the emblem of RANDOM and of a Gauntlet, and builds the page again while
 * either moves.
 * @param seconds Length of the step.
 * @return MOTECH_OK, or the refusal of the refresh.
 */
int UI_MatchMapStep(double seconds);

#ifdef __cplusplus
}
#endif

#endif
