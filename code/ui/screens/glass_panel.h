/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The floating glass panel of character select: one choice at a time under its own name, on glass in a worn bronze line with cut corners.
 *
 * It stands in the middle of the screen while one fighter alone is chosen for, else in the bay of its fighter. It opens from a line, folds flat
 * and lets one row give way to the next, each in ten ticks. Under the pointer the bar gets a yellow background and an arrow turns a brighter gold,
 * and nothing on it has an outline. Every node of it is on the menu grid and the page places it (select_screens.c).
 */
#ifndef UI_SCREENS_GLASS_PANEL_H
#define UI_SCREENS_GLASS_PANEL_H

#include <stdbool.h>

#include "ui/mwui_menu.h"
#include "ui/screens/bay_view.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- how it moves ------------------------------------------------------------------------------------------------- */

/** What a panel does now. */
typedef enum GlassPanelPhase {
    GLASS_PANEL_SHUT = 0,
    GLASS_PANEL_OPENS,
    GLASS_PANEL_STANDS,
    GLASS_PANEL_STEPS, /* one row gives way to the next */
    GLASS_PANEL_FOLDS
} GlassPanelPhase;

/** One panel. All zeros is a shut one. */
typedef struct GlassPanel {
    GlassPanelPhase phase;
    double seconds;  /* since the phase began */
    bool large;      /* it stands in the middle of the screen */
    int row, before; /* the row it shows, and the one that gives way to it */
} GlassPanel;

/**
 * Asks for a panel with a row on it. A shut one opens, and one that stands steps to another row. A small one stays small when it could
 * be large, so it never jumps out of its bay. A large one that has to be small opens again in the bay.
 * @param panel The panel.
 * @param row The row, a number of the page.
 * @param large Whether it may stand in the middle of the screen.
 */
void GlassPanel_Show(GlassPanel *panel, int row, bool large);

/** Folds a panel that is open. It keeps its row until it is shut. */
void GlassPanel_Fold(GlassPanel *panel);

/**
 * Moves a panel by a time.
 * @param panel The panel.
 * @param seconds Length of the step.
 * @return True for one that moved, which the page draws again.
 */
bool GlassPanel_Step(GlassPanel *panel, double seconds);

/** Tells whether a panel is on its way, during which its fighter takes no press. */
bool GlassPanel_Moves(const GlassPanel *panel);

/** Tells whether a panel is asked for: it opens, stands or steps, and does not fold. */
bool GlassPanel_IsOpen(const GlassPanel *panel);

/* ---- what is on it ------------------------------------------------------------------------------------------------ */

/** The most nodes of the picture that stands in place of a value. */
enum { GLASS_PANEL_SIGN_NODES = 3 };

/** One row: its name and its value, or a picture in place of the value. */
typedef struct GlassPanelRow {
    const char *heading, *value; /* text keys, no value for a row with a picture */
    MwuiNode sign[GLASS_PANEL_SIGN_NODES]; /* the picture, in the box GlassPanel_Sign gives */
    int signs;
} GlassPanelRow;

/** Where a panel stands and what the page makes of it. */
typedef struct GlassPanelPlace {
    const BayView *bay;    /* the whole bay of its fighter */
    const BayView *window; /* the part of it the fighter has, where a press counts as one on the panel */
    int row, take;         /* the id of its choice, and of the button over its fighter while it stands in the middle */
    bool hand;             /* the pointer is that of its player: it holds the pointer and has the lights */
} GlassPanelPlace;

/** The nodes of one panel, which live as long as the scene. */
enum { GLASS_PANEL_GLASS_NODES = 10, GLASS_PANEL_ROW_NODES = 2 + GLASS_PANEL_SIGN_NODES, GLASS_PANEL_PARTS = 5 };
typedef struct GlassPanelPage {
    MwuiNode glass[GLASS_PANEL_GLASS_NODES], now[GLASS_PANEL_ROW_NODES], before[GLASS_PANEL_ROW_NODES], part[GLASS_PANEL_PARTS];
    MwuiLift glass_lift, now_lift, before_lift;
} GlassPanelPage;

/** The steps of its rows: the page keeps the focus on them. */
[[maybe_unused]] static const MwuiStep k_glass_panel_step = {0};

/**
 * Finds the box of a panel.
 * @param panel The panel.
 * @param bay The bay of its fighter.
 * @return The box, in cells of the menu grid.
 */
MwuiCells GlassPanel_Cells(const GlassPanel *panel, const BayView *bay);

/**
 * Finds the box of the picture that stands in place of a value.
 * @param panel The panel.
 * @param bay The bay of its fighter.
 * @return The box, a square in the middle of the bar.
 */
MwuiCells GlassPanel_Sign(const GlassPanel *panel, const BayView *bay);

/**
 * Builds a panel as it stands now.
 * @param panel The panel.
 * @param place Where it stands.
 * @param now Its row.
 * @param before The row that gives way to it, read while it steps.
 * @param page Receives the nodes.
 * @return The page of it, which lies over all before it, with nothing in it for a shut one.
 */
MwuiNode GlassPanel_Build(const GlassPanel *panel, const GlassPanelPlace *place, const GlassPanelRow *now, const GlassPanelRow *before,
                          GlassPanelPage *page);

#ifdef __cplusplus
}
#endif

#endif
