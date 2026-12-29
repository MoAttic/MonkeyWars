/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the menus sound and how they sweep, in one place.
 *
 * Every sound of a menu comes from the four tables of this file. The first names the cue of an act. The second names what the
 * frame of a page sounds as it comes, lands and goes. The third names what each family of pages sounds for its cursor, its
 * rows and its departure. The fourth names the act and the sweep of a change that covers the picture.
 *
 * One rule joins them. A page that takes the place of a page in the same frame sounds nothing for the frame, which stands.
 * Any other change sounds the departure of the old page and then the arrival of the new one. The scene raises the acts, the screen
 * registry plays them once a menu tick, and no other file of the menus or the game picks a sound. The cues are those of the
 * cartridge's own menu code. Pure data: no audio, no clock and no state. */
#ifndef MENU_CUES_H
#define MENU_CUES_H

#include <stdbool.h>
#include <stdint.h>

#include "menu_motion.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The acts of a menu that sound. */
typedef enum {
    MENU_ACT_NONE = 0, /* silence */
    MENU_ACT_OPEN,     /* a pane of glass unfolds */
    MENU_ACT_CLOSE,    /* a pane of glass folds */
    MENU_ACT_SLIDE,    /* the steel panels start to slide, in or out */
    MENU_ACT_LAND,     /* the steel panels land against the stone */
    MENU_ACT_TICK,     /* a row of a list loses the cursor */
    MENU_ACT_TURN,     /* the value of a row turns */
    MENU_ACT_LEVEL,    /* a volume of the effects turns */
    MENU_ACT_STATIC,   /* a dip of static on a standing pane, or on steel that has just landed */
    MENU_ACT_STRAP,    /* the strap of a console is pressed, and a costume turns */
    MENU_ACT_REFUSE,   /* a row is pressed that may not act yet */
    MENU_ACT_BOT,      /* the cursor goes to another bot */
    MENU_ACT_FIGHTER,  /* the cursor goes to another fighter */
    MENU_ACT_ITEM,     /* the cursor of a rack moves or its item turns */
    MENU_ACT_PLACE,    /* the cursor goes to another arena or trial */
    MENU_ACT_MEDAL,    /* the cursor goes to another medal */
    MENU_ACT_WHOOSH,   /* the picture sweeps to black */
    MENU_ACT_KINDS
} MenuAct;

/* The cue of an act in data/audio/cues.json, 0 for silence. The cartridge asks for 1120 at its slider and has no sample for it,
 * so it is heard only with a pack that brings one. */
static inline uint32_t menu_cue(MenuAct act)
{
    static const uint32_t cues[MENU_ACT_KINDS] = {
        [MENU_ACT_OPEN] = 3703,  [MENU_ACT_CLOSE] = 3702,  [MENU_ACT_SLIDE] = 3704, [MENU_ACT_LAND] = 3705,
        [MENU_ACT_TICK] = 3700,  [MENU_ACT_TURN] = 3713,   [MENU_ACT_LEVEL] = 1120, [MENU_ACT_STATIC] = 3701,
        [MENU_ACT_STRAP] = 3708, [MENU_ACT_REFUSE] = 3708, [MENU_ACT_BOT] = 3712,   [MENU_ACT_FIGHTER] = 3711,
        [MENU_ACT_ITEM] = 3707,  [MENU_ACT_PLACE] = 3709,  [MENU_ACT_MEDAL] = 3710, [MENU_ACT_WHOOSH] = 3715,
    };
    return cues[act];
}

/* What a page stands in, which is what moves when it comes and goes. */
typedef enum {
    MENU_FRAME_GLASS = 0, /* a pane that folds */
    MENU_FRAME_STEEL,     /* steel panels that slide in from the sides */
    MENU_FRAME_STILL,     /* a panel that is simply there, as in a pause */
    MENU_FRAME_KINDS
} MenuFrame;

/* What a frame sounds as it starts in, once it stands and as it starts out. */
typedef struct {
    MenuAct arrive, land, depart;
} MenuFrameCues;

/* The sounds of a frame. */
static inline MenuFrameCues menu_frame_cues(MenuFrame frame)
{
    static const MenuFrameCues frames[MENU_FRAME_KINDS] = {
        [MENU_FRAME_GLASS] = {MENU_ACT_OPEN, MENU_ACT_NONE, MENU_ACT_CLOSE},
        [MENU_FRAME_STEEL] = {MENU_ACT_SLIDE, MENU_ACT_LAND, MENU_ACT_SLIDE},
        [MENU_FRAME_STILL] = {MENU_ACT_NONE, MENU_ACT_NONE, MENU_ACT_NONE},
    };
    return frames[frame];
}

/* The families of pages. Every screen type names one. */
typedef enum {
    MENU_PAGE_SILENT = 0, /* the boot pages, the title and the sweeps */
    MENU_PAGE_LIST,       /* rows of a menu, of the results and of the Controller Pak */
    MENU_PAGE_OPTIONS,    /* rows of the options: over a paused match their panels follow the whoosh in silence */
    MENU_PAGE_NOTICE,     /* the match start notice, which departs with the whoosh by every way out of it */
    MENU_PAGE_BOTS,       /* the bot configuration */
    MENU_PAGE_FIGHTERS,   /* character select */
    MENU_PAGE_RACKS,      /* equipment select */
    MENU_PAGE_MAP,        /* the arenas and the trials */
    MENU_PAGE_MEDALS,     /* the badges of a player */
    MENU_PAGE_KINDS
} MenuPage;

/* Which moves of its frame a page lets sound. */
enum { MENU_HEARS_GLASS_IN = 1, MENU_HEARS_STEEL_IN = 2, MENU_HEARS_OUT = 4, MENU_HEARS_ALL = 7 };

/* What a page sounds. A row that is pressed has no sound of its own: what it brings about sounds. */
typedef struct {
    MenuAct move;    /* its cursor moves */
    MenuAct turn;    /* a row turns */
    MenuAct strap;   /* its strap is pressed */
    MenuAct departs; /* it goes, in place of what its frame sounds then, also when its frame stands. NONE for the frame's */
    unsigned hears;  /* MENU_HEARS_* bits */
} MenuCueSheet;

/* The sounds of a page in a frame. A page that is simply there, as the pause bay and its questions, makes none at all. */
static inline MenuCueSheet menu_cue_sheet(MenuPage page, MenuFrame frame)
{
    static const MenuCueSheet sheets[MENU_PAGE_KINDS] = {
        [MENU_PAGE_LIST] = {MENU_ACT_TICK, MENU_ACT_TURN, MENU_ACT_STRAP, MENU_ACT_NONE, MENU_HEARS_ALL},
        [MENU_PAGE_OPTIONS] = {MENU_ACT_TICK, MENU_ACT_TURN, MENU_ACT_STRAP, MENU_ACT_NONE,
                               (unsigned)MENU_HEARS_GLASS_IN | (unsigned)MENU_HEARS_OUT},
        [MENU_PAGE_NOTICE] = {MENU_ACT_TICK, MENU_ACT_TURN, MENU_ACT_STRAP, MENU_ACT_WHOOSH, MENU_HEARS_ALL},
        [MENU_PAGE_BOTS] = {MENU_ACT_BOT, MENU_ACT_TURN, MENU_ACT_NONE, MENU_ACT_NONE, MENU_HEARS_ALL},
        [MENU_PAGE_FIGHTERS] = {MENU_ACT_FIGHTER, MENU_ACT_FIGHTER, MENU_ACT_STRAP, MENU_ACT_NONE, MENU_HEARS_ALL},
        [MENU_PAGE_RACKS] = {MENU_ACT_ITEM, MENU_ACT_ITEM, MENU_ACT_STRAP, MENU_ACT_NONE, MENU_HEARS_ALL},
        [MENU_PAGE_MAP] = {MENU_ACT_PLACE, MENU_ACT_PLACE, MENU_ACT_STRAP, MENU_ACT_NONE, MENU_HEARS_ALL},
        [MENU_PAGE_MEDALS] = {MENU_ACT_MEDAL, MENU_ACT_TURN, MENU_ACT_STRAP, MENU_ACT_NONE, MENU_HEARS_ALL},
    };
    return sheets[frame == MENU_FRAME_STILL ? MENU_PAGE_SILENT : page];
}

/* The changes that may cover the picture. */
typedef enum {
    MENU_GO_PAUSE = 0, /* a match pauses */
    MENU_GO_PAUSE_OPTIONS,
    MENU_GO_PAUSE_RETURN, /* the Options page of a paused match is left for the pause bay */
    MENU_GO_MATCH_QUIT,
    MENU_GO_MATCH_SKIP,
    MENU_GO_MATCH_START,
    MENU_GO_TRIAL_START,
    MENU_GO_RESULTS, /* a finished match gives way to its results */
    MENU_GO_RESULTS_NEXT, /* the results of a match are left with CONTINUE */
    MENU_GO_TITLE,   /* the main menu is left for the title */
    MENU_GO_DESKTOP, /* the game is quit */
    MENU_GO_BOOT,    /* the held loading bar gives way to the boot */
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
        [MENU_GO_RESULTS] = {MENU_ACT_WHOOSH, MENU_SWEEP_MATCH},
        [MENU_GO_RESULTS_NEXT] = {MENU_ACT_WHOOSH, MENU_SWEEP_MATCH},
        [MENU_GO_TITLE] = {MENU_ACT_WHOOSH, MENU_SWEEP_MATCH},
        [MENU_GO_DESKTOP] = {MENU_ACT_WHOOSH, MENU_SWEEP_MATCH},
        [MENU_GO_BOOT] = {MENU_ACT_WHOOSH, MENU_SWEEP_MATCH},
    };
    return transitions[go];
}

#ifdef __cplusplus
}
#endif

#endif
