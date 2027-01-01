/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The screens of the dedicated server that the game flow waits on. The frontend, the match
 * start and the results ask which screen is open, so the stack of open screens is real and tells
 * the game of each screen that opens and closes. No screen has a tree, a picture or a closing
 * motion: a layer stands still at once. The states that the menus share with the game live here
 * too. The sweeps are the ones of the game
 * (menu_transition.c), so a server and its clients leave a screen on the same tick.
 */
#include <string.h>

#include "game/include/PORT/MENU_SEAM.H"
#include "motech/status.h"
#include "ui/screens.h"
#include "ui/screens/cover_screens.h"
#include "ui/screens/match_overlay.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/player_select.h"
#include "ui/screens/select_state.h"
#include "ui/screens/title_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

/** Most screens open at once on one layer, as in ui_screen.c. */
enum { SCREEN_DEPTH = 8 };

static int stack[UI_LAYER_COUNT][SCREEN_DEPTH];
static int depth[UI_LAYER_COUNT];

static MatchState match_state = {.count = {.humans = 1, .bots = 3}};
static UI_SelectState select_state = {.named = -1};
static PlayerSelectState players;

/**
 * Gives the layer a screen opens on, the one its definition of the game names.
 *
 * @param owner Screen owner.
 * @return The layer, or -1 for an owner that is no screen.
 */
static int layer_of(int owner) {
    switch (owner) {
    case TITLE_OWNER_BACKDROP:
        return UI_LAYER_HUD;
    case COVER_OWNER_MATCH:
    case COVER_OWNER_RESULTS:
        return UI_LAYER_COVER;
    case TRIALS_OWNER_NOTICE:
    case TRIALS_OWNER_QUIT:
        return UI_LAYER_NOTICE;
    default:
        return owner >= 0 && screen_find(owner) ? UI_LAYER_MENU : -1;
    }
}

/**
 * Finds an open screen on its layer.
 *
 * @param layer Layer of the screen.
 * @param owner Screen owner.
 * @return Its place in the stack, or -1 when it is not open.
 */
static int place_of(int layer, int owner) {
    for (int at = 0; at < depth[layer]; ++at)
        if (stack[layer][at] == owner)
            return at;
    return -1;
}

/**
 * Takes a screen out of its stack.
 *
 * @param layer Layer of the screen.
 * @param at Its place.
 */
static void take_out(int layer, int at) {
    const size_t above = (size_t)(depth[layer] - at - 1);
    memmove(&stack[layer][at], &stack[layer][at + 1], above * sizeof stack[layer][0]);
    depth[layer]--;
}

/**
 * Opens a screen on top of its layer. One that is open already comes to the top.
 *
 * @param owner Screen owner.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an owner that is no screen, or MOTECH_ERR_NOMEM for a
 * full layer.
 */
int UI_ScreenOpen(int owner) {
    const int layer = layer_of(owner);
    if (layer < 0)
        return MOTECH_ERR_NOT_FOUND;
    const int at = place_of(layer, owner);
    if (at < 0 && depth[layer] >= SCREEN_DEPTH)
        return MOTECH_ERR_NOMEM;
    if (at >= 0)
        take_out(layer, at);
    stack[layer][depth[layer]++] = owner;
    if (at < 0)
        G_MenuOpened(owner);
    return MOTECH_OK;
}

/**
 * Closes every screen of a layer and opens one in their place.
 *
 * @param owner Screen owner.
 * @param how UI_CUT_SETTLED or UI_CUT_OPENING, which look the same here.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an owner that is no screen, or MOTECH_ERR_INVALID for
 * another how.
 */
int UI_ScreenCut(int owner, UI_CutHow how) {
    if (how != UI_CUT_SETTLED && how != UI_CUT_OPENING)
        return MOTECH_ERR_INVALID;
    const int layer = layer_of(owner);
    if (layer < 0)
        return MOTECH_ERR_NOT_FOUND;
    int closed[SCREEN_DEPTH];
    const int count = depth[layer];
    memcpy(closed, stack[layer], sizeof closed);
    stack[layer][0] = owner;
    depth[layer] = 1;
    for (int at = count - 1; at >= 0; --at)
        G_MenuClosed(closed[at]);
    G_MenuOpened(owner);
    return MOTECH_OK;
}

/**
 * Closes an open screen.
 *
 * @param owner Screen owner.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND when it is not open.
 */
int UI_ScreenClose(int owner) {
    const int layer = layer_of(owner);
    const int at = layer < 0 ? -1 : place_of(layer, owner);
    if (at < 0)
        return MOTECH_ERR_NOT_FOUND;
    take_out(layer, at);
    G_MenuClosed(owner);
    return MOTECH_OK;
}

/**
 * Builds an open screen again, which has nothing to build.
 *
 * @param owner Screen owner.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND when it is not open.
 */
int UI_ScreenRefresh(int owner) {
    const int layer = layer_of(owner);
    return layer >= 0 && place_of(layer, owner) >= 0 ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

/**
 * Gives the top screen of a layer.
 *
 * @param layer The layer.
 * @return Its owner, or -1 for an empty layer or no layer.
 */
int UI_ScreenTop(int layer) {
    if (layer < 0 || layer >= UI_LAYER_COUNT || depth[layer] == 0)
        return -1;
    return stack[layer][depth[layer] - 1];
}

/**
 * Drops the picture of a layer, which has none. The stack stays, as in the game.
 *
 * @param layer Not read.
 */
void UI_SceneClear(int layer) {
    (void)layer;
}

/**
 * Tells that no layer changes its screen.
 *
 * @param layer Not read.
 * @return False.
 */
bool UI_SceneChanging(int layer) {
    (void)layer;
    return false;
}

/**
 * Tells that a layer stands still.
 *
 * @param layer The layer.
 * @return True for a layer.
 */
bool UI_SceneSettled(int layer) {
    return layer >= 0 && layer < UI_LAYER_COUNT;
}

/**
 * Tells how far a page is. A page of the server never stands complete, so the game reads no model
 * for its bays.
 *
 * @param layer Not read.
 * @return UI_STAGE_MOVING.
 */
UI_SceneStage UI_SceneNextStage(int layer) {
    (void)layer;
    return UI_STAGE_MOVING;
}

/**
 * Names the screen a layer draws, which is none on a server.
 *
 * @param layer Not read.
 * @return -1.
 */
int UI_SceneOwner(int layer) {
    (void)layer;
    return -1;
}

/**
 * Tells that no menu shows.
 *
 * @return False.
 */
bool UI_SceneActive(void) {
    return false;
}

/**
 * Takes what a page of the menu sounds.
 *
 * @param layer Not read.
 * @param events Not read.
 */
void UI_SceneRaise(int layer, int events) {
    (void)layer;
    (void)events;
}

/**
 * Takes whether a match shows behind the menus.
 *
 * @param live Not read.
 */
void UI_SceneSetWorld(bool live) {
    (void)live;
}

/**
 * Takes whether the arena view of a page is still on its way.
 *
 * @param waits Not read.
 */
void UI_SceneArenaWaits(bool waits) {
    (void)waits;
}

/**
 * Takes the room the model of a choice turns in.
 *
 * @param layer Not read.
 * @param model Not read.
 */
void UI_SceneModelBound(int layer, const UI_ModelBound *model) {
    (void)layer;
    (void)model;
}

/**
 * Takes what a match says over the view of a player, which nobody sees on a server.
 *
 * @param overlay Not read.
 * @param view Not read.
 * @return True, as the game takes a refusal for a fault.
 */
bool MatchOverlay_Show(const MatchOverlay *overlay, const MatchOverlayView *view) {
    (void)overlay;
    (void)view;
    return true;
}

/** Has no overlay to take down. */
void MatchOverlay_Clear(void) {}

/**
 * Gives the match setup the menus and the game share.
 *
 * @return The state, never null.
 */
MatchState *Match_StateGet(void) {
    return &match_state;
}

/**
 * Gives the character and loadout choice the menus and the game share.
 *
 * @return The state, never null.
 */
UI_SelectState *UI_SelectStateGet(void) {
    return &select_state;
}

/**
 * Gives the state of Player Select, which never opens.
 *
 * @return The state, never null.
 */
PlayerSelectState *PlayerSelect_State(void) {
    return &players;
}
