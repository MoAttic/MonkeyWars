/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the menus sound and how they sweep, in one place.
 *
 * A menu names an act, such as a cursor move, and this table knows the cue the cartridge plays for it. It names a change that
 * covers the picture, such as the quit of a match, and the second table knows its act and its sweep. No other file of the
 * menus holds a cue number. Pure data: no audio, no clock and no state. */
#ifndef MENU_CUES_H
#define MENU_CUES_H

#include <stdint.h>

#include "menu_motion.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The acts of a menu that sound. */
typedef enum {
    MENU_ACT_NONE = 0, /* silence */
    MENU_ACT_OPEN,     /* a panel opens */
    MENU_ACT_CLOSE,    /* a panel closes */
    MENU_ACT_LEAVE,    /* a screen left */
    MENU_ACT_MOVE,     /* the cursor moves */
    MENU_ACT_STATIC,   /* a pulse of static on a standing pane */
    MENU_ACT_STEP,     /* the value of a row turns */
    MENU_ACT_SLIDE,    /* a volume of the effects turns */
    MENU_ACT_CONFIRM,  /* a page is left forward */
    MENU_ACT_ACCEPT,   /* a player accepts a choice */
    MENU_ACT_BACK,     /* a choice is taken back or refused, and a costume turns */
    MENU_ACT_WHOOSH,   /* the picture sweeps to black */
    MENU_ACT_KINDS
} MenuAct;

/* The cue of an act in data/audio/cues.json, 0 for silence. The cartridge asks for 1120 at its slider and has no sample for it,
 * so it is heard only with a pack that brings one. */
static inline uint32_t menu_cue(MenuAct act)
{
    static const uint32_t cues[MENU_ACT_KINDS] = {
        [MENU_ACT_OPEN] = 3703,    [MENU_ACT_CLOSE] = 3702, [MENU_ACT_LEAVE] = 3700,  [MENU_ACT_MOVE] = 3713,
        [MENU_ACT_STATIC] = 3701,  [MENU_ACT_STEP] = 3712,  [MENU_ACT_SLIDE] = 1120,  [MENU_ACT_CONFIRM] = 3704,
        [MENU_ACT_ACCEPT] = 3711,  [MENU_ACT_BACK] = 3708,  [MENU_ACT_WHOOSH] = 3715,
    };
    return cues[act];
}

/* The changes between a menu and a match. */
typedef enum {
    MENU_GO_PAUSE = 0, /* a match pauses */
    MENU_GO_PAUSE_OPTIONS,
    MENU_GO_PAUSE_RETURN, /* the Options page of a paused match is left for the pause bay */
    MENU_GO_MATCH_QUIT,
    MENU_GO_MATCH_SKIP,
    MENU_GO_MATCH_START,
    MENU_GO_TRIAL_START,
    MENU_GO_KINDS
} MenuGo;

/* What a change sounds and how it covers the picture. */
typedef struct {
    MenuAct act;
    MenuSweep sweep; /* MENU_SWEEP_KINDS for a change that covers nothing */
} MenuTransition;

/* The transition of a change. */
static inline MenuTransition menu_transition(MenuGo go)
{
    static const MenuTransition transitions[MENU_GO_KINDS] = {
        [MENU_GO_PAUSE] = {MENU_ACT_NONE, MENU_SWEEP_KINDS},
        [MENU_GO_PAUSE_OPTIONS] = {MENU_ACT_WHOOSH, MENU_SWEEP_PAUSE},
        [MENU_GO_PAUSE_RETURN] = {MENU_ACT_WHOOSH, MENU_SWEEP_PAUSE},
        [MENU_GO_MATCH_QUIT] = {MENU_ACT_WHOOSH, MENU_SWEEP_MATCH},
        [MENU_GO_MATCH_SKIP] = {MENU_ACT_WHOOSH, MENU_SWEEP_MATCH},
        [MENU_GO_MATCH_START] = {MENU_ACT_WHOOSH, MENU_SWEEP_MATCH},
        [MENU_GO_TRIAL_START] = {MENU_ACT_WHOOSH, MENU_SWEEP_TRIALS},
    };
    return transitions[go];
}

#ifdef __cplusplus
}
#endif

#endif
