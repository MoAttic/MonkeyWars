/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_CONTROL_LABELS_H
#define N64C_CONTROL_LABELS_H
#include "n64c_binds.h"

enum { BIND_NORMAL, BIND_ARCADE, BIND_PC };
enum { N64C_EDIT_BINDINGS_PAGE = 20003 };

enum {
    BIND_MOVEMENT,
    BIND_COMBAT,
    BIND_CAMERA,
    BIND_LOOK_STEP,
    BIND_MENU_NAV,
    BIND_MENU_ACTIONS,
    BIND_CATEGORY_COUNT
};

static inline int n64c_binding_category(int layout, int action)
{
    if (action >= N64C_ACT_MENU_UP && action <= N64C_ACT_MENU_RIGHT) return BIND_MENU_NAV;
    if (action == N64C_ACT_DDOWN && layout != BIND_PC) return BIND_MENU_NAV;
    if (action >= N64C_ACT_MENU_CONFIRM || action == N64C_ACT_START) return BIND_MENU_ACTIONS;
    if (action >= N64C_ACT_CUP && action <= N64C_ACT_CRIGHT) {
        if (layout == BIND_PC) return BIND_LOOK_STEP;
        return layout == BIND_ARCADE && action <= N64C_ACT_CDOWN ? BIND_CAMERA : BIND_MOVEMENT;
    }
    if (action >= N64C_ACT_STICK_UP && action <= N64C_ACT_STICK_RIGHT)
        return layout == BIND_PC || (layout == BIND_ARCADE && action <= N64C_ACT_STICK_DOWN) ?
            BIND_MOVEMENT : BIND_CAMERA;
    if (action == N64C_ACT_DUP || (action >= N64C_ACT_LOOK_UP && action <= N64C_ACT_LOOK_RIGHT))
        return BIND_CAMERA;
    if (action == N64C_ACT_WALK || action == N64C_ACT_R) return BIND_MOVEMENT;
    return BIND_COMBAT;
}

/* The order a bindings page lists its actions in. An action's number is not its place: jump closes the Movement page. */
static const unsigned char n64c_binding_display_order[] = {
    N64C_ACT_A, N64C_ACT_B, N64C_ACT_Z, N64C_ACT_L, N64C_ACT_START,
    N64C_ACT_CUP, N64C_ACT_CDOWN, N64C_ACT_CLEFT, N64C_ACT_CRIGHT,
    N64C_ACT_DUP, N64C_ACT_DDOWN, N64C_ACT_DLEFT, N64C_ACT_DRIGHT,
    N64C_ACT_STICK_UP, N64C_ACT_STICK_DOWN, N64C_ACT_STICK_LEFT, N64C_ACT_STICK_RIGHT,
    N64C_ACT_LOOK_UP, N64C_ACT_LOOK_DOWN, N64C_ACT_LOOK_LEFT, N64C_ACT_LOOK_RIGHT,
    N64C_ACT_WALK, N64C_ACT_R,
    N64C_ACT_MENU_UP, N64C_ACT_MENU_DOWN, N64C_ACT_MENU_LEFT, N64C_ACT_MENU_RIGHT,
    N64C_ACT_MENU_CONFIRM, N64C_ACT_MENU_BACK, N64C_ACT_MENU_PAUSE,
};
_Static_assert(sizeof n64c_binding_display_order == N64C_ALL_ACT_COUNT, "the display order names every action once");

/* Rows on a bindings page: the most actions any category of any layout lists. The bindings unit test holds it equal to
 * that count, so a category that grows past it fails the build and one that shrinks leaves no empty row. */
enum { N64C_BINDING_PAGE_ROWS = 6 };

/* Presentation names follow the actions of each layout. Archive keys stay in n64c_binds.c. */
static inline const char *n64c_control_action_label(int layout, int action)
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
        if (action == N64C_ACT_L || action == N64C_ACT_DUP ||
            (action >= N64C_ACT_CUP && action <= N64C_ACT_CRIGHT))
            return NULL;
        if (action == N64C_ACT_DDOWN) return "USE ITEM";
    }
    if (action >= N64C_ACT_A && action <= N64C_ACT_START)
        return common[action - N64C_ACT_A];
    if (action >= N64C_ACT_CUP && action <= N64C_ACT_CRIGHT) {
        const int col = action - N64C_ACT_CUP;
        if (layout == BIND_PC) return digital_look[col];
        if (layout == BIND_ARCADE && col < 2) return aim[col];
        return move[col];
    }
    if (action >= N64C_ACT_DUP && action <= N64C_ACT_DRIGHT)
        return navigation[action - N64C_ACT_DUP];
    if (action >= N64C_ACT_STICK_UP && action <= N64C_ACT_STICK_RIGHT) {
        const int col = action - N64C_ACT_STICK_UP;
        return layout == BIND_PC || (layout == BIND_ARCADE && col < 2) ? move[col] : aim[col];
    }
    if (action >= N64C_ACT_LOOK_UP && action <= N64C_ACT_LOOK_RIGHT && layout == BIND_PC)
        return look[action - N64C_ACT_LOOK_UP];
    if (action == N64C_ACT_WALK && layout != BIND_NORMAL) return "WALK";
    return NULL;
}

/* Operates on a display or conflict snapshot. Archived mappings survive layout changes. */
static inline void n64c_control_hide_inactive(N64cPlayerBinds *player, int layout)
{
    const N64cBind empty = {0};
    for (int action = 0; action < N64C_ACT_COUNT; ++action) {
        if (n64c_control_action_label(layout, action)) continue;
        for (int slot = 0; slot < N64C_SLOT_COUNT; ++slot)
            player->slot[action][slot] = empty;
    }
}
#endif
