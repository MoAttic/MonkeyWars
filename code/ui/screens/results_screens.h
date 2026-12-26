/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Row ids, the game snapshot and the opening sweep of the match results and results model preview screens.
 */
#ifndef RESULTS_SCREENS_H
#define RESULTS_SCREENS_H

#include "qcommon/com_seat.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Owner id in ui/screens.h of the post match results screen. */
#define RESULTS_OWNER_RESULTS 17
/** Owner id in ui/screens.h of the results model preview screen. */
#define RESULTS_OWNER_PREVIEW 18
/** The sweep over the finished match before either results screen opens. */
#define RESULTS_OWNER_WIPE 20038

/** Focusable row and viewport ids of the results screens, the ids G_MenuResultsAction receives. */
enum {
    RESULTS_ROW_CONTINUE = 1701,
    RESULTS_ROW_SAVE = 1702,
    RESULTS_ROW_QUIT = 1703,
    RESULTS_PREVIEW_ROW_CONTINUE = 1801,
    RESULTS_PREVIEW_ROW_BACK = 1802,
    RESULTS_PREVIEW_VIEW_MODEL = 1803
};

/** Limits of the snapshot. The table has a row for every seat of a match, humans and bots. */
enum { RESULTS_MAX_SEATS = COM_SEAT_MAX,RESULTS_NAME_CAPACITY = 16, RESULTS_TITLE_CAPACITY = 32, RESULTS_LEVEL_CAPACITY = 64,
       RESULTS_SAVE_CAPACITY = 32, RESULTS_MAX_MEDALS = 2 };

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

/** Ticks of the image 103 sweep, the solid last one too: the match sweep of menu_motion.h. */
enum { RESULTS_SWEEP_FRAMES = 12 };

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
} ResultsSeat;

/** The game state screens 17 and 18 show, copied by G_ResultsSnapshot. */
typedef struct ResultsView {
    ResultsGoal goal;
    int seats;                              /* 1 to RESULTS_MAX_SEATS, or 0 for a match the table cannot show */
    ResultsSeat seat[RESULTS_MAX_SEATS];    /* best first */
    char level[RESULTS_LEVEL_CAPACITY];     /* the level name as the pack holds it */
    char save[RESULTS_SAVE_CAPACITY];       /* how the save of the players went, empty for no player of a card */
    int can_save;                           /* 1 when a player came from a card, which SAVE writes back to */
    int quick;                              /* 1 for a Quickmatch match, whose SAVE stays greyed */
} ResultsView;

/**
 * Copies the game state screens 17 and 18 show.
 * @param view Receives the snapshot.
 */
void G_ResultsSnapshot(ResultsView *view);

/**
 * Names the badge picture of a team.
 * @param team A team from 0 to RESULTS_TEAM_COUNT - 1.
 * @return The menu archive record of the badge, or -1 for a team outside the range.
 */
int Results_BadgeRecord(int team);

/** Starts the image 103 sweep over the finished match on its first frame. */
void ResultsSweep_Start(void);

/** Stops the sweep and forgets its frame. */
void ResultsSweep_Reset(void);

/**
 * Advances the sweep one built frame.
 * @return 1 while the sweep still covers the page, 0 on the tick it ends and on every tick with no sweep.
 */
int ResultsSweep_Step(void);

/**
 * Reports whether the sweep covers screen 17.
 * @return 1 while it runs, else 0.
 */
int ResultsSweep_Active(void);

/**
 * The frame the sweep shows.
 * @return 0 to RESULTS_SWEEP_FRAMES - 1.
 */
int ResultsSweep_Frame(void);

#ifdef __cplusplus
}
#endif

#endif
