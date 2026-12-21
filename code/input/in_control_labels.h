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

/** The pages of the bindings screen. */
typedef enum IN_BindCategory {
    IN_BIND_MOVEMENT,
    IN_BIND_COMBAT,
    IN_BIND_CAMERA,
    IN_BIND_MENU_NAV,
    IN_BIND_MENU_ACTIONS,
    IN_BIND_CATEGORY_COUNT
} IN_BindCategory;

/** Rows on a bindings page: the most targets any category lists. */
enum { IN_BINDING_PAGE_ROWS = 7 };

/**
 * Names a game bind target for display.
 * @param target An IN_Target value.
 * @return The upper case label, or nullptr for a target the page does not list.
 */
const char *IN_TargetLabel(int target);

/**
 * Names a menu bind target for display.
 * @param target An IN_MenuTarget value.
 * @return The upper case label, or nullptr for a value out of range.
 */
const char *IN_MenuLabel(int target);

/**
 * Gives the page of a game bind target.
 * @param target An IN_Target value.
 * @return An IN_BindCategory value.
 */
int IN_TargetCategory(int target);

/**
 * Lists the game targets of a page in display order.
 * @param category An IN_BindCategory value.
 * @param out Receives up to IN_BINDING_PAGE_ROWS targets.
 * @return The number of targets written.
 */
int IN_CategoryTargets(int category, int out[IN_BINDING_PAGE_ROWS]);

#ifdef __cplusplus
}
#endif

#endif
