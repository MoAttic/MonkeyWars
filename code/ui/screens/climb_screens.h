/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pages around the map of a Trials run: the Trials list, the offer, the swap prompt, the notice of a lost match and
 * the end of a run with its score board. The map itself is screen 10 (trials_screens.h).
 *
 * The pages read the game through ClimbView alone. They hold no run state of their own.
 */
#ifndef CLIMB_SCREENS_H
#define CLIMB_SCREENS_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Screen owner ids. 20020, the Trials submenu, becomes the list. */
enum {
    CLIMB_OWNER_LIST = 20020,
    CLIMB_OWNER_OFFER = 20044,
    CLIMB_OWNER_SWAP = 20040,
    CLIMB_OWNER_LOST = 20041,
    CLIMB_OWNER_OVER = 20042
};

/** Row ids. */
enum {
    CLIMB_ROW_BACK = 1,
    CLIMB_ROW_ONE_PLAYER = 2,
    CLIMB_ROW_TWO_PLAYER = 3,
    CLIMB_ROW_ENDLESS = 4,
    CLIMB_ROW_PASS = 5,
    CLIMB_ROW_AGAIN = 6,
    CLIMB_ROW_SAME_SEED = 7,
    CLIMB_ROW_QUIT = 8,
    CLIMB_ROW_CONTINUE = 9, /* closes the notice of a lost match */
    CLIMB_ROW_OFFER = 20,  /* plus the offer */
    CLIMB_ROW_SLOT = 30,   /* plus the slot */
    CLIMB_ROW_GRAPH = 100  /* plus the place of an authored graph */
};

enum { CLIMB_WORDS = 48, CLIMB_SLOTS = 6, CLIMB_CHOICES = 2, CLIMB_LINES = 5, CLIMB_LIST_ROWS = 5 };

/** An item as the pages draw it. */
typedef struct ClimbItem {
    int picture;            /* the archive record of its badge, or a CONSOLE_PICTURE value (console_frame.h) */
    char name[CLIMB_WORDS];
    bool shut;              /* the row takes no cursor: the melee weapon, or a lifeline that does not work here */
} ClimbItem;

typedef struct ClimbListRow {
    int row;
    char name[CLIMB_WORDS], note[CLIMB_WORDS];
} ClimbListRow;

typedef struct ClimbLine {
    int64_t score;
    int floor, medal;
    bool own; /* the run that just ended */
} ClimbLine;

/** What the open page shows. The game fills only the part of that page. */
typedef struct ClimbView {
    int floor, lives;
    int64_t score;
    uint64_t seed;
    char fighter[CLIMB_WORDS];
    ClimbListRow list[CLIMB_LIST_ROWS]; /* the window of the list around the cursor, for any number of mods */
    int lists;
    ClimbItem choice[CLIMB_CHOICES];
    ClimbItem slot[CLIMB_SLOTS];
    int slots;
    bool lifelines;                     /* the offer and the slots are lifelines, else weapons */
    int waiting;                        /* the offer that waits for a slot */
    ClimbLine line[CLIMB_LINES];
    int lines;
    bool done;                          /* the run finished its graph */
} ClimbView;

/**
 * Reads what a climb page shows.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND for a page that has nothing to show.
 * @behavior Implemented by the game in code/game/src/TRIALS/TRIALS_FLOW.c.
 */
int G_ClimbView(int owner, ClimbView *view);

/** Registers the five pages. Called by UI_ScreensRegisterAll beside UI_ScreensTrials. */
void UI_ScreensClimb(void);

#ifdef __cplusplus
}
#endif

#endif
