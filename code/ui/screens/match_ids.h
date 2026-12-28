/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Screen owners, row ids and shared state of the scenario, arena, multiplayer and quickmatch setup screens.
 */
#ifndef UI_SCREENS_MATCH_IDS_H
#define UI_SCREENS_MATCH_IDS_H

#include <stdbool.h>
#include <stdint.h>

#include "motech/gamemode.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Screen owner identifiers of the match setup slice, as screens.h numbers them. */
enum {
    MATCH_SCREEN_SCENARIO = 20,
    MATCH_SCREEN_OPTIONS = 21,
    MATCH_SCREEN_PLAYERS = 26,
    MATCH_SCREEN_MULTIPLAYER = 20018,
    MATCH_SCREEN_QUICKMATCH = 20027,
    MATCH_SCREEN_MODES = 20048
};

/** Row identifiers the screens hand to G_MenuMatchAction. Player and humans rows run 1 to 4. FOUR BOTS follows the humans
 * rows and starts a Quickmatch with no human. */
enum {
    MATCH_ROW_BACK = 1,
    MATCH_ROW_CONFIRM = 2,
    MATCH_ROW_PLAYERS_1 = 3,
    MATCH_ROW_PLAYERS_2 = 4,
    MATCH_ROW_PLAYERS_3 = 5,
    MATCH_ROW_PLAYERS_4 = 6,
    MATCH_ROW_START = 7,
    MATCH_ROW_VERSUS = 8,
    MATCH_ROW_QUICKMATCH = 9,
    MATCH_ROW_HUMANS_1 = 10,
    MATCH_ROW_HUMANS_2 = 11,
    MATCH_ROW_HUMANS_3 = 12,
    MATCH_ROW_HUMANS_4 = 13,
    MATCH_ROW_FOUR_BOTS = 14,
    MATCH_ROW_LIMIT = 15, /* + a MatchLimit */
    MATCH_ROW_KILL_FRIEND = MATCH_ROW_LIMIT + 4,
    MATCH_ROW_BOTS = MATCH_ROW_KILL_FRIEND + 1,
    MATCH_ROW_BOT_SKILL = MATCH_ROW_KILL_FRIEND + 2,
    MATCH_ROW_BOT_CONFIG = MATCH_ROW_KILL_FRIEND + 3,
    MATCH_ROW_MODE = MATCH_ROW_KILL_FRIEND + 4,
    MATCH_ROW_TEAMS = MATCH_ROW_KILL_FRIEND + 5
};

/** The mode page of a pack arena: the row of the mode at place n is MATCH_ROW_KIND + n, and the page has room for so many. */
enum { MATCH_ROW_KIND = 40, MATCH_KIND_ROWS = 10 };

/**
 * The arenas of the scenario screen hang from four heads. Entry 0 of a category is its Gauntlet, the frame around the head,
 * and every other entry is one link of its chain. The row of an entry is MATCH_ROW_ENTRY + category * MATCH_ENTRY_STRIDE +
 * entry.
 */
enum { MATCH_CATEGORY_COUNT = 4, MATCH_ENTRY_STRIDE = 32, MATCH_ROW_ENTRY = 100 };

/** The fifth chain holds the arenas of the packs: the category of the state, and the row of pack arena n from 0. Its entry in
 * the state is n + 1, so entry 0 stays a Gauntlet. */
enum { MATCH_CATEGORY_PACK = 4, MATCH_ROW_PACK = 300 };

/** The limits of the match options screen, in the order it lists them. */
typedef enum MatchLimit { MATCH_LIMIT_FRAG, MATCH_LIMIT_TIME, MATCH_LIMIT_TAG, MATCH_LIMIT_FLAG, MATCH_LIMIT_COUNT } MatchLimit;

/** The most a limit holds, and the bot skills the cartridge names. A limit of 0 is no limit. */
enum { MATCH_LIMIT_MAX = 100, MATCH_SKILL_COUNT = 5 };

/** Viewport ids of the bays of the left console on the arena and match options screens. */
enum { MATCH_VIEW_PROMPT = 2011, MATCH_VIEW_ARENA };

/** Longest arena name the scenario screen shows, with its terminator. */
enum { MATCH_ARENA_NAME_CAPACITY = 64 };

/** The rules and bots the match options screen shows. A mode past the four of the cartridge puts its own rules in the first
 * limit slots, each with its label, and the TEAMS row in the last one. */
typedef struct MatchOptions {
    int limit[MATCH_LIMIT_COUNT];     /* 0 to MATCH_LIMIT_MAX */
    int limit_off[MATCH_LIMIT_COUNT]; /* 1 for a limit the match type does not use */
    int kill_friend;                  /* 0 or 1 */
    int bots, bots_min, bots_max;
    int skill;                        /* 0 to MATCH_SKILL_COUNT - 1 */
    const char *mode;                 /* the word key of the mode, for ModeWords */
    int modes;                        /* the modes the arena can play, 1 for a row that does not turn */
    const char *rule[MATCH_LIMIT_COUNT];  /* the word key of the rule in a slot, nullptr for a limit of the cartridge */
    uint32_t rule_kind[MATCH_LIMIT_COUNT]; /* its MoTechGameRuleKind */
    bool friend_off;                  /* nobody has a friend, so kill friend does not count */
    bool team_row;                    /* the mode lets teams be chosen */
    uint32_t teams;                   /* 0 for off */
    bool one_holds_all;               /* one team holds everyone, so the match may not start */
} MatchOptions;

/** One mode a pack arena can play. */
typedef struct MatchKind {
    int type;          /* the match type of the game, or that of a mode of code/modes */
    const char *title; /* its word key, for ModeWords */
} MatchKind;

/** The most modes one arena can play: the four of the cartridge and every mode of code/modes. */
enum { MATCH_KINDS_MAX = 4 + MOTECH_GAME_MODES_MAX };

/** The player count, arena category and arena entry the setup screens show. The game side owns every change. */
typedef struct MatchState {
    MatchOptions options;
    int players;
    int category;
    int category_count;
    int selection;
    int selection_count;
    char arena[MATCH_ARENA_NAME_CAPACITY]; /* the name of the entry, set with it */
    int packs;                             /* pack arenas installed */
    char plan[16];                         /* the picture key of the plan, empty until it is drawn */
    MatchKind kind[MATCH_KINDS_MAX];       /* the modes of the pack arena, in the order of its mode page */
    int kind_count;                        /* 0 for an arena of the cartridge, whose column is its mode */
    int kind_chosen;                       /* the place of the mode the match starts in */
} MatchState;

/**
 * The one match setup state both the screen text and the game action read.
 * @return Process wide state, never null.
 */
MatchState *Match_StateGet(void);

/**
 * Reads the arena catalogue sizes into the state when the scenario screen first builds, and plays its open cue.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int Setup_Prepare(void);

#ifdef __cplusplus
}
#endif

#endif
