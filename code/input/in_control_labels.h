/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Presentation names and page groups of the bind targets for the Game Bindings pages.
 */
#ifndef IN_CONTROL_LABELS_H
#define IN_CONTROL_LABELS_H

#include "in_actions.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The pages of the bindings screen, in tab order. */
typedef enum IN_BindCategory {
    IN_BIND_MOVEMENT,
    IN_BIND_COMBAT,
    IN_BIND_CAMERA,
    IN_BIND_MENU_NAV,
    IN_BIND_MENU_ACTIONS,
    IN_BIND_CATEGORY_COUNT
} IN_BindCategory;

/** Rows on a bindings page: the most rows any category lists. */
enum { IN_BINDING_PAGE_ROWS = 6 };

/** What one row of a bindings page binds. */
typedef struct IN_BindRow {
    bool menu;  /* true for an IN_MenuTarget, one bind for every seat, false for an IN_Target of one player */
    int target; /* an IN_MenuTarget or an IN_Target value */
} IN_BindRow;

/**
 * Names a bindings page for display.
 * @param category An IN_BindCategory value.
 * @return The upper case label, or nullptr for a value out of range.
 */
const char *IN_CategoryLabel(int category);

/**
 * Names the target of a row for display.
 * @param row The row.
 * @return The upper case label, or nullptr for a target no page lists.
 */
const char *IN_BindRowLabel(IN_BindRow row);

/**
 * Lists the rows of a page in display order.
 * @param category An IN_BindCategory value.
 * @param out Receives up to IN_BINDING_PAGE_ROWS rows.
 * @return The number of rows written, 0 for a category out of range.
 */
int IN_CategoryRows(int category, IN_BindRow out[IN_BINDING_PAGE_ROWS]);

#ifdef __cplusplus
}
#endif

#endif
