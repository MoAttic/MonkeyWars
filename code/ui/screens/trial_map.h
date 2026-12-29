/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The map of a Trials run: one strip of floors that scrolls up without end behind the glass of the mission tree.
 *
 * The camera glides to the room under the cursor, and further when the player peeks. The edge of the fog glides up with the frontier,
 * so the floors ahead come out of it as the climb goes on. Every box is in cells of the menu grid.
 */
#ifndef UI_SCREENS_TRIAL_MAP_H
#define UI_SCREENS_TRIAL_MAP_H

#include <stdbool.h>
#include <stdint.h>

#include "ui/mwui_menu.h"
#include "ui/screens/trials_screens.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The pages of the map: its links, its rooms, the rows that take the cursor and the marks over the rooms. */
enum { TRIAL_MAP_PAGES = 4 };

/** The alphas of a room by its tier, and of a link, which is as dim as the dimmer of its two rooms. */
enum { TRIAL_MAP_ALPHA_DIM = 80, TRIAL_MAP_ALPHA_OPEN = 200, TRIAL_MAP_ALPHA_CLEARED = 230 };

/** What a room of the map looks like. */
typedef enum TrialMapLook {
    TRIAL_MAP_ROOM,     /* the wide ring of a match */
    TRIAL_MAP_SIDE_ROOM, /* the small ring of a bonus */
    TRIAL_MAP_BOSS,     /* a portrait in a frame */
    TRIAL_MAP_MINI_BOSS /* the same, smaller */
} TrialMapLook;

/** A room of the strip. */
typedef struct TrialMapRoom {
    int32_t number;       /* its number in the run, which also draws how far it stands off its place */
    int floor, column;    /* the floor from 0 at the bottom of the climb, the column from 0 at the left */
    TrialStage stage;     /* hidden in the fog, shut and dim, pending and open, or finished */
    TrialMapLook look;
    int portrait;         /* of a boss, for UI_PortraitKey */
    int32_t next[4];      /* the numbers of the rooms right, left, up and down that take the cursor, -1 for none */
} TrialMapRoom;

/** A link of the strip, by the places of its two rooms. */
typedef struct TrialMapLink {
    int16_t from, to;
} TrialMapLink;

/** The most rooms and links of three pages of a run. */
enum { TRIAL_MAP_ROOMS = 3 * 42, TRIAL_MAP_LINKS = 3 * 60 };

/** The floors of a run around the one the player stands on. */
typedef struct TrialMap {
    uint64_t climb;  /* another value is another run, whose map stands at once */
    int bottom;      /* the lowest floor of the strip, from 0 */
    int frontier;    /* the highest floor with an open room */
    int32_t focus;   /* the number of the room under the cursor */
    bool barred;     /* the bar of two fighters stands over the glass, so the pane starts and ends lower */
    int rooms, links;
    TrialMapRoom room[TRIAL_MAP_ROOMS];
    TrialMapLink link[TRIAL_MAP_LINKS];
} TrialMap;

/**
 * Builds the strip as the camera sees it now and aims the camera at the room under the cursor.
 * @param map The rooms and links.
 * @param pages Receives the pages, whose nodes are valid until the next build.
 * @return The id of the row to focus.
 */
int TrialMap_Build(const TrialMap *map, MwuiNode pages[TRIAL_MAP_PAGES]);

/**
 * Moves the camera off the room under the cursor by floors. It stays between the bottom of the strip and the fog.
 * @param floors How many, below zero for down.
 */
void TrialMap_Peek(int floors);

/** Brings the camera back to the room under the cursor. */
void TrialMap_EndPeek(void);

/**
 * Moves the camera and the fog by a time and builds the map again while they move.
 * @param seconds Length of the step.
 * @return MOTECH_OK, or the refusal of the refresh.
 */
int TrialMap_Step(double seconds);

#ifdef __cplusplus
}
#endif

#endif
