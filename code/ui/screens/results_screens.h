/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Row ids, the game snapshot and the opening sweep of the match results and results model preview screens.
 */
#ifndef RESULTS_SCREENS_H
#define RESULTS_SCREENS_H

#ifdef __cplusplus
extern "C" {
#endif

/** Screens.h owner id of the post match results screen. */
#define RESULTS_OWNER_RESULTS 17
/** Screens.h owner id of the results model preview screen. */
#define RESULTS_OWNER_PREVIEW 18

/** Focusable row and viewport ids of the results screens, the ids G_MenuResultsAction receives. */
enum {
    RESULTS_ROW_CONTINUE = 1701,
    RESULTS_ROW_PAK = 1702,
    RESULTS_VIEW_MODEL = 1704,
    RESULTS_PREVIEW_ROW_CONTINUE = 1801,
    RESULTS_PREVIEW_ROW_BACK = 1802,
    RESULTS_PREVIEW_VIEW_MODEL = 1803
};

/** Limits of the snapshot. A match seats at most four local players. */
enum { RESULTS_MAX_SEATS = 4, RESULTS_NAME_CAPACITY = 16, RESULTS_LEVEL_CAPACITY = 64, RESULTS_STATUS_CAPACITY = 64,
       RESULTS_SAVE_CAPACITY = 32 };

/**
 * Draw alphas of the cartridge results page, of 255. The status line and the rank badges are drawn at these alphas.
 * Source: Achieve_CreateResultsScreen shows items 638 and 639 at 175, and Frontend_ShowResultRankBadge shows a badge at 0x96.
 */
enum { RESULTS_ALPHA_STATUS = 175, RESULTS_ALPHA_BADGE = 0x96 };

/** Frames of a rank badge image: rank 0 shows frame 0x5F and rank 4 frame 0x63. */
enum { RESULTS_BADGE_FIRST = 0x5F, RESULTS_BADGE_LAST = 0x63, RESULTS_RANK_COUNT = 5 };

/** Rank of a seat whose badge stays hidden. */
enum { RESULTS_RANK_NONE = -1 };

/** Frames of the image 103 sweep: whoosh_00 to whoosh_11 as the importer exports them, drawn in black, then a solid one. */
enum { RESULTS_SWEEP_FRAMES = 13 };

/** One seated player of the finished match. */
typedef struct ResultsSeat {
    char name[RESULTS_NAME_CAPACITY];
    int rank;   /* 0 to RESULTS_RANK_COUNT - 1, or RESULTS_RANK_NONE */
    int kills;
    int deaths;
} ResultsSeat;

/** The game state screens 17 and 18 show, copied by G_ResultsSnapshot. */
typedef struct ResultsView {
    int seats;                              /* 1 to RESULTS_MAX_SEATS */
    ResultsSeat seat[RESULTS_MAX_SEATS];
    char level[RESULTS_LEVEL_CAPACITY];     /* the level name as the pack holds it */
    char status[RESULTS_STATUS_CAPACITY];   /* the status line, empty for none */
    char save[RESULTS_SAVE_CAPACITY];       /* how the save of the players went, empty for no player of a card */
    int trial;                              /* 1 on the trial path, which offers the Controller Pak row */
    int winner;                             /* the winning seat, or -1 for a tie or no winner */
} ResultsView;

/**
 * Copies the game state screens 17 and 18 show.
 * @param view Receives the snapshot.
 */
void G_ResultsSnapshot(ResultsView *view);

/**
 * Names the badge frame of a rank.
 * @param rank A rank from 0 to RESULTS_RANK_COUNT - 1.
 * @return The frame from RESULTS_BADGE_FIRST to RESULTS_BADGE_LAST, or -1 for a rank outside the range.
 */
int Results_BadgeFrame(int rank);

/** Starts the image 103 sweep that opens screen 17 on its first frame. */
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
