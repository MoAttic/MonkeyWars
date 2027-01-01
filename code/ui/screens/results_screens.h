/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Row ids and the game snapshot of the match results and trial results screens.
 */
#ifndef RESULTS_SCREENS_H
#define RESULTS_SCREENS_H

#include "qcommon/com_seat.h"
#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Owner id in ui/screens.h of the post match results screen. */
#define RESULTS_OWNER_RESULTS 17
/** Owner id in ui/screens.h of the trial results screen. */
#define RESULTS_OWNER_PREVIEW 18

/** Focusable row ids of both results screens, the ids G_MenuResultsAction receives. Each names the place it leads to. */
enum {
    RESULTS_ROW_CONTINUE = 1701, /* the map of the Trials */
    RESULTS_ROW_QUIT = 1703,     /* the main menu, or after a Trial of two players their map */
    RESULTS_ROW_REMATCH = 1704,  /* the same match again */
    RESULTS_ROW_NEXT = 1705,     /* the next arena of a rotation or the next Quickmatch */
    RESULTS_ROW_ARENAS = 1706    /* the map page of Create Match */
};

/** The most rows a results screen shows. */
enum { RESULTS_MAX_ROWS = 3 };

/** Room of the words of a trial reward. */
enum { RESULTS_REWARD_CAPACITY = 64 };

/** Limits of the snapshot, which holds every seat of a match, humans and bots. The table has RESULTS_TABLE_MOST rows that one can
 * read. In a larger match they show the best, and the people of this machine who rank below them in the last rows. */
enum { RESULTS_MAX_SEATS = COM_SEAT_MAX, RESULTS_TABLE_MOST = 16, RESULTS_NAME_CAPACITY = 20, RESULTS_TITLE_CAPACITY = 32, RESULTS_LEVEL_CAPACITY = 64,
       RESULTS_SAVE_CAPACITY = 32, RESULTS_MAX_MEDALS = 2, RESULTS_AWARD_CAPACITY = 24 };

/** Draw alphas of the cartridge results page, of 255, as ScenarioSetup_FillResultRows sets them. */
enum { RESULTS_ALPHA_STATUS = 175, RESULTS_ALPHA_VALUE = 175, RESULTS_ALPHA_TITLE = 115, RESULTS_ALPHA_PORTRAIT = 150,
       RESULTS_ALPHA_BADGE = 0x96, RESULTS_ALPHA_MEDAL = 150 };

/** The character portraits of the menu archive, first and last record. */
enum { RESULTS_PORTRAIT_FIRST = 20, RESULTS_PORTRAIT_LAST = 36 };

/** The medal pictures of the menu archive, first and last record. */
enum { RESULTS_MEDAL_FIRST = 102, RESULTS_MEDAL_LAST = 151 };

/** The teams a badge names, and the team of a seat whose badge stays hidden. */
enum { RESULTS_TEAM_COUNT = 5, RESULTS_TEAM_NONE = -1 };

/** The goal of the finished match, numbered as g_currentResultMode.kind. It picks the last two columns of the table. */
typedef enum ResultsGoal {
    RESULTS_GOAL_FLAGS = 0,      /* TEAM and FLAGS */
    RESULTS_GOAL_FRAG_TAG = 1,   /* HIT% and TAGS */
    RESULTS_GOAL_DEATHMATCH = 2, /* HIT% and TAGS */
    RESULTS_GOAL_TEAM_FRAGS = 3, /* HIT% and TEAM */
    RESULTS_GOAL_COUNT = 4
} ResultsGoal;

/** One player of the finished match, human or bot. */
typedef struct ResultsSeat {
    char name[RESULTS_NAME_CAPACITY];
    char title[RESULTS_TITLE_CAPACITY]; /* the profile rank of a human, the difficulty of a bot */
    int portrait;    /* RESULTS_PORTRAIT_FIRST to RESULTS_PORTRAIT_LAST, or PACK_PORTRAIT_FIRST plus a pack number */
    int team;        /* 0 to RESULTS_TEAM_COUNT - 1, or RESULTS_TEAM_NONE */
    int frags;
    int deaths;
    int hit_percent; /* hits per hundred counted shots, 0 for a player who fired none */
    int objective;   /* captured flags or tags, 0 for a goal without either */
    int medals;      /* medals this match gave the player, 0 to RESULTS_MAX_MEDALS */
    int medal[RESULTS_MAX_MEDALS]; /* menu archive records, RESULTS_MEDAL_FIRST to RESULTS_MEDAL_LAST */
    int awards;      /* new awards of the port and the mods under them. Medals and awards are RESULTS_MAX_MEDALS at most */
    char award[RESULTS_MAX_MEDALS][RESULTS_AWARD_CAPACITY]; /* the image keys of their badges */
} ResultsSeat;

/** The line a trial result shows in the middle of its page. */
typedef enum ResultsNotice {
    RESULTS_NOTICE_NONE = 0,
    RESULTS_NOTICE_FAILED,          /* the trial was lost */
    RESULTS_NOTICE_UNLOCKED,        /* the last trial of the ladder unlocked a character */
    RESULTS_NOTICE_FRAG_FEST_DONE,  /* the last trial of the campaign was won */
    RESULTS_NOTICE_TIME_TRIAL_DONE, /* the last timed trial was won */
    RESULTS_NOTICE_COUNT
} ResultsNotice;

/**
 * The game state screens 17 and 18 show. G_ResultsSnapshot copies the match of screen 17, G_ResultsTrialSnapshot the one
 * player of screen 18 and what the trial gave.
 */
typedef struct ResultsView {
    ResultsGoal goal;
    int seats;                              /* 1 to RESULTS_MAX_SEATS, or 0 for a match the table cannot show */
    bool person[RESULTS_MAX_SEATS];         /* a person of this machine holds the seat of this place */
    ResultsSeat seat[RESULTS_MAX_SEATS];    /* best first */
    char level[RESULTS_LEVEL_CAPACITY];     /* the level name as the pack holds it */
    char save[RESULTS_SAVE_CAPACITY];       /* how the save of the players went, empty for no player of a card */
    int rows;                               /* 1 to RESULTS_MAX_ROWS */
    int row[RESULTS_MAX_ROWS];              /* the RESULTS_ROW_ ids from left to right. The page starts on the first */
    int trial_flags;                        /* screen 18: 1 when the last column counts flags and not tags */
    ResultsNotice notice;                   /* how the trial ended. Screen 17 shows a lost one under its table */
    char unlocked[RESULTS_NAME_CAPACITY];   /* screen 18: the unlocked character, for RESULTS_NOTICE_UNLOCKED */
    int repeated;                           /* screen 18: 1 when the reward of the trial was taken before */
    char reward[RESULTS_REWARD_CAPACITY];   /* screen 18: the words of a new reward, empty for none */
} ResultsView;

/**
 * Copies the game state screen 17 shows.
 * @param view Receives the snapshot.
 */
void G_ResultsSnapshot(ResultsView *view);

/**
 * Copies the game state screen 18 shows: the player of the finished trial and what the trial gave. A player the page cannot
 * show leaves no seat.
 * @param view Receives the snapshot, one seat.
 */
void G_ResultsTrialSnapshot(ResultsView *view);

/**
 * Finds the box of the picture of the menu camera that draws the reward model of screen 18.
 * @param target_w Width of the target in pixels.
 * @param target_h Height of the target in pixels.
 * @param out Receives the box.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null box or a target with no pixels.
 */
int UI_ResultsModelPicture(float target_w, float target_h, MwuiRect *out);

/**
 * Names the badge picture of a team.
 * @param team A team from 0 to RESULTS_TEAM_COUNT - 1.
 * @return The menu archive record of the badge, or -1 for a team outside the range.
 */
int Results_BadgeRecord(int team);

#ifdef __cplusplus
}
#endif

#endif
