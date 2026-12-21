/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NATIVE_CONTROL_LABELS_H
#define NATIVE_CONTROL_LABELS_H
#include "native_binds.h"

enum { BIND_NORMAL, BIND_ARCADE, BIND_PC };
enum { NATIVE_EDIT_BINDINGS_PAGE = 20003 };

enum {
    BIND_MOVEMENT,
    BIND_COMBAT,
    BIND_CAMERA,
    BIND_LOOK_STEP,
    BIND_MENU_NAV,
    BIND_MENU_ACTIONS,
    BIND_CATEGORY_COUNT
};

static inline int native_binding_category(int layout, int action)
{
    if (action >= NATIVE_ACT_MENU_UP && action <= NATIVE_ACT_MENU_RIGHT) return BIND_MENU_NAV;
    if (action == NATIVE_ACT_DDOWN && layout != BIND_PC) return BIND_MENU_NAV;
    if (action >= NATIVE_ACT_MENU_CONFIRM || action == NATIVE_ACT_START) return BIND_MENU_ACTIONS;
    if (action >= NATIVE_ACT_CUP && action <= NATIVE_ACT_CRIGHT) {
        if (layout == BIND_PC) return BIND_LOOK_STEP;
        return layout == BIND_ARCADE && action <= NATIVE_ACT_CDOWN ? BIND_CAMERA : BIND_MOVEMENT;
    }
    if (action >= NATIVE_ACT_STICK_UP && action <= NATIVE_ACT_STICK_RIGHT)
        return layout == BIND_PC || (layout == BIND_ARCADE && action <= NATIVE_ACT_STICK_DOWN) ?
            BIND_MOVEMENT : BIND_CAMERA;
    if (action == NATIVE_ACT_DUP || (action >= NATIVE_ACT_LOOK_UP && action <= NATIVE_ACT_LOOK_RIGHT))
        return BIND_CAMERA;
    if (action == NATIVE_ACT_WALK || action == NATIVE_ACT_R) return BIND_MOVEMENT;
    return BIND_COMBAT;
}

/* The order a bindings page lists its actions in. An action's number is not its place: jump closes the Movement page. */
static const unsigned char native_binding_display_order[] = {
    NATIVE_ACT_A, NATIVE_ACT_B, NATIVE_ACT_Z, NATIVE_ACT_L, NATIVE_ACT_START,
    NATIVE_ACT_CUP, NATIVE_ACT_CDOWN, NATIVE_ACT_CLEFT, NATIVE_ACT_CRIGHT,
    NATIVE_ACT_DUP, NATIVE_ACT_DDOWN, NATIVE_ACT_DLEFT, NATIVE_ACT_DRIGHT,
    NATIVE_ACT_STICK_UP, NATIVE_ACT_STICK_DOWN, NATIVE_ACT_STICK_LEFT, NATIVE_ACT_STICK_RIGHT,
    NATIVE_ACT_LOOK_UP, NATIVE_ACT_LOOK_DOWN, NATIVE_ACT_LOOK_LEFT, NATIVE_ACT_LOOK_RIGHT,
    NATIVE_ACT_WALK, NATIVE_ACT_R,
    NATIVE_ACT_MENU_UP, NATIVE_ACT_MENU_DOWN, NATIVE_ACT_MENU_LEFT, NATIVE_ACT_MENU_RIGHT,
    NATIVE_ACT_MENU_CONFIRM, NATIVE_ACT_MENU_BACK, NATIVE_ACT_MENU_PAUSE,
};
_Static_assert(sizeof native_binding_display_order == NATIVE_ALL_ACT_COUNT, "the display order names every action once");

/* Rows on a bindings page: the most actions any category of any layout lists. The bindings unit test holds it equal to
 * that count, so a category that grows past it fails the build and one that shrinks leaves no empty row. */
enum { NATIVE_BINDING_PAGE_ROWS = 6 };

/* Presentation names follow the actions of each layout. Archive keys stay in native_binds.c. */
static inline const char *native_control_action_label(int layout, int action)
{
    static const char *const common[] = {
        "WEAPON SELECT", "WEAPON MODE", "FIRE", "ITEM MENU", "JUMP", "PAUSE",
    };
    static const char *const navigation[] = {"MENU UP", "MENU DOWN", "ALT WEAPON", "NEXT ITEM"};
    static const char *const look[] = {"LOOK UP", "LOOK DOWN", "LOOK LEFT", "LOOK RIGHT"};
    static const char *const aim[] = {"LOOK DOWN", "LOOK UP", "TURN LEFT", "TURN RIGHT"};
    static const char *const move[] = {"MOVE FORWARD", "MOVE BACK", "STRAFE LEFT", "STRAFE RIGHT"};
    static const char *const digital_look[] = {"LOOK UP STEP", "LOOK DOWN STEP", "TURN LEFT STEP", "TURN RIGHT STEP"};
    if (layout == BIND_PC) {
        if (action == NATIVE_ACT_L || action == NATIVE_ACT_DUP ||
            (action >= NATIVE_ACT_CUP && action <= NATIVE_ACT_CRIGHT))
            return NULL;
        if (action == NATIVE_ACT_DDOWN) return "USE ITEM";
    }
    if (action >= NATIVE_ACT_A && action <= NATIVE_ACT_START)
        return common[action - NATIVE_ACT_A];
    if (action >= NATIVE_ACT_CUP && action <= NATIVE_ACT_CRIGHT) {
        const int col = action - NATIVE_ACT_CUP;
        if (layout == BIND_PC) return digital_look[col];
        if (layout == BIND_ARCADE && col < 2) return aim[col];
        return move[col];
    }
    if (action >= NATIVE_ACT_DUP && action <= NATIVE_ACT_DRIGHT)
        return navigation[action - NATIVE_ACT_DUP];
    if (action >= NATIVE_ACT_STICK_UP && action <= NATIVE_ACT_STICK_RIGHT) {
        const int col = action - NATIVE_ACT_STICK_UP;
        return layout == BIND_PC || (layout == BIND_ARCADE && col < 2) ? move[col] : aim[col];
    }
    if (action >= NATIVE_ACT_LOOK_UP && action <= NATIVE_ACT_LOOK_RIGHT && layout == BIND_PC)
        return look[action - NATIVE_ACT_LOOK_UP];
    if (action == NATIVE_ACT_WALK && layout != BIND_NORMAL) return "WALK";
    return NULL;
}

/* Operates on a display or conflict snapshot. Archived mappings survive layout changes. */
static inline void native_control_hide_inactive(NativePlayerBinds *player, int layout)
{
    const NativeBind empty = {0};
    for (int action = 0; action < NATIVE_ACT_COUNT; ++action) {
        if (native_control_action_label(layout, action)) continue;
        for (int slot = 0; slot < NATIVE_SLOT_COUNT; ++slot)
            player->slot[action][slot] = empty;
    }
}
#endif
