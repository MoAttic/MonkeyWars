/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Screen owners, row ids and shared state of the scenario, arena, match options and multiplayer screens.
 */
#ifndef UI_SCREENS_MATCH_IDS_H
#define UI_SCREENS_MATCH_IDS_H

#include <stdbool.h>
#include <stdint.h>

#include "motech/gamemode.h"

#include "ui/screens/headcount.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Screen owner identifiers of the match setup slice, as screens.h numbers them. */
enum {
    MATCH_SCREEN_SCENARIO = 20,
    MATCH_SCREEN_OPTIONS = 21,
    MATCH_SCREEN_MULTIPLAYER = 20018,
    MATCH_SCREEN_MODES = 20048
};

/** Row identifiers the screens hand to G_MenuMatchAction. */
enum {
    MATCH_ROW_BACK = 1,
    MATCH_ROW_CONFIRM = 2,
    MATCH_ROW_START = 7,
    MATCH_ROW_VERSUS = 8,
    MATCH_ROW_QUICKMATCH = 9,
    MATCH_ROW_LIMIT = 15, /* + a MatchLimit */
    MATCH_ROW_KILL_FRIEND = MATCH_ROW_LIMIT + 4,
    MATCH_ROW_MODE = MATCH_ROW_KILL_FRIEND + 1, /* the name of the mode over the maps, which left and right turn */
    MATCH_ROW_HEAD = 60 /* + a category, or MATCH_CATEGORY_PACK: the head that stands for the mode */
};

/** The mode page of a pack arena: the row of the mode at place n is MATCH_ROW_KIND + n, and the page has room for so many. */
enum { MATCH_ROW_KIND = 40, MATCH_KIND_ROWS = 12 };

/**
 * The maps of the scenario screen belong to four heads, one for each mode of the cartridge. Entry 0 of a category is its Gauntlet
 * and every other entry is one of its maps. The row of an entry is MATCH_ROW_ENTRY + category * MATCH_ENTRY_STRIDE +
 * entry.
 */
enum { MATCH_CATEGORY_COUNT = 4, MATCH_ENTRY_STRIDE = 32, MATCH_ROW_ENTRY = 100 };

/** The fifth list holds the arenas of the packs: the category of the state, and the row of pack arena n from 0. Its entry in
 * the state is n + 1, so entry 0 stays a Gauntlet. */
enum { MATCH_CATEGORY_PACK = 4, MATCH_ROW_PACK = 300 };

/** The limits of the match options screen, in the order it lists them. */
typedef enum MatchLimit { MATCH_LIMIT_FRAG, MATCH_LIMIT_TIME, MATCH_LIMIT_TAG, MATCH_LIMIT_FLAG, MATCH_LIMIT_COUNT } MatchLimit;

/** The maps the scenario screen lists at once: two columns. */
enum { MATCH_MAP_ROWS = 9, MATCH_MAPS_SHOWN = 2 * MATCH_MAP_ROWS };

/** The most a limit holds. A limit of 0 is no limit. */
enum { MATCH_LIMIT_MAX = 100 };

/** Viewport ids of the bays of the left console on the arena and match options screens. */
enum { MATCH_VIEW_PROMPT = 2011, MATCH_VIEW_ARENA };

/** Longest arena name the scenario screen shows, with its terminator. */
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
    int head;                         /* the category whose head stands for the mode, or -1 for a mode with none */
    const char *rule[MATCH_LIMIT_COUNT];  /* the word key of the rule in a slot, nullptr for a limit of the cartridge */
    uint32_t rule_kind[MATCH_LIMIT_COUNT]; /* its MoTechGameRuleKind */
    bool friend_off;                  /* no teams play, so kill friend does not count and has no row */
    bool teamed;                      /* a mode of code/modes that is played in teams, whose name starts with TEAM */
    bool one_holds_all;               /* one team holds everyone, so the match may not start */
} MatchOptions;

/** One mode of a match. A mode of code/modes that plays with and without teams is there twice, as Blood Lust is on the cartridge. */
typedef struct MatchKind {
    int type;          /* the match type of the game, or that of a mode of code/modes */
    const char *title; /* its word key, for ModeWords */
    bool sides;        /* it plays in teams */
} MatchKind;

/** The most modes one arena can play: the four of the cartridge and every mode of code/modes, alone and in teams. */
enum { MATCH_KINDS_MAX = 4 + 2 * MOTECH_GAME_MODES_MAX };

/** The fighters, arena category and arena entry the setup screens show. The game side owns every change. */
typedef struct MatchState {
    MatchOptions options;
    Headcount count; /* the humans and bots of the last Quickmatch or Create Match */
    int category;
    int category_count;
    int selection;
    int selection_count;
    char arena[MATCH_ARENA_NAME_CAPACITY]; /* the name of the entry, set with it */
    MatchKind extra;                       /* a mode of code/modes on a map of the first category, no title for none */
    int packs;                             /* pack arenas installed */
    char map[MATCH_MAPS_SHOWN][MATCH_ARENA_NAME_CAPACITY]; /* the names of the maps on show */
    int map_first, map_count;              /* the entry of the first of them, and how many there are */
    int map_end;                           /* the entry after the last one of the list, on show or not */
    int last[MATCH_CATEGORY_COUNT + 1];    /* the entry each category was left on */
    char plan[16];                         /* the picture key of the plan, empty until it is drawn */
    MatchKind kind[MATCH_KINDS_MAX];       /* the modes of the pack arena, in the order of its mode page */
    int kind_count;                        /* 0 for an arena of the cartridge, whose column is its mode */
    int kind_chosen;                       /* the place of the mode the match starts in */
} MatchState;

/**
 * Tells whether the match being set up plays in teams.
 * @param match The state.
 * @return True for Team Blood Lust, Capture the Flag and a mode of code/modes chosen with teams.
 */
static inline bool Match_HasSides(const MatchState *match) {
    enum { TEAM_BLOOD_LUST = 1, CAPTURE_THE_FLAG = 3 }; /* the heads of the two */
    if (match->extra.title) {
        return match->extra.sides;
    }
    if (match->category == MATCH_CATEGORY_PACK) {
        return match->kind_chosen < match->kind_count && match->kind[match->kind_chosen].sides;
    }
    return match->category == TEAM_BLOOD_LUST || match->category == CAPTURE_THE_FLAG;
}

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
