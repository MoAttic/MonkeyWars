/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Declarative UI screen registry bridging UI_Scene trees and G_MenuAction.
 */
#ifndef UI_SCREEN_H
#define UI_SCREEN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "motech/status.h"
#include "ui/mwui_input.h"
#include "ui/mwui_menu.h"
#include "ui/ui_assets.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen_type.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Declarative screen descriptor registered once per screen owner ID.
 */
typedef struct UI_ScreenDef {
    int owner;
    int backdrop;
    int layer;
    const char *name;
    const MwuiNode *(*build)(void *state, int *focus_id);
    const char *(*text)(void *state, const char *key);
    float (*level)(void *state, int id);
    void *state;
    /* A screen where every seat has its own cursor: answers the row the cursor of a zero based seat stands on, 0 for a seat
     * that takes no part. nullptr for a screen whose one cursor every seat moves. */
    int (*seat_focus)(void *state, int seat);
    /* A screen with seat cursors: answers whose cursor the input of a zero based seat moves, -1 for none. nullptr where every
     * seat moves its own. */
    int (*seat_driven)(void *state, int seat);
    /* The screen type: its 9 rect frame, content slots, animations and sounds. Required. */
    const UI_ScreenType *type;
    /* The type of the same screen when its build answers a page in steel consoles. nullptr for a screen that always stands in
     * the frame of its type. */
    const UI_ScreenType *console_type;
} UI_ScreenDef;

/**
 * Registers one declarative screen definition by owner ID.
 * @param def Screen descriptor with unique owner ID and non-null build and text callbacks.
 * @return MOTECH_OK, MOTECH_ERR_EXISTS on duplicate owner, or MOTECH_ERR_INVALID.
 */
int UI_ScreenRegister(const UI_ScreenDef *def);

/**
 * Opens a registered screen by owner ID and builds its UI_Scene.
 * @param owner Screen owner identifier from screens.h.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND when unregistered.
 */
int UI_ScreenOpen(int owner);

/** How a cut installs its screen: SETTLED stands open with no cue, OPENING plays the opening and its cue. */
typedef enum { UI_CUT_SETTLED, UI_CUT_OPENING } UI_CutHow;

/**
 * Cuts the layer of a screen to that screen.
 * @param owner Screen owner identifier.
 * @param how UI_CUT_SETTLED or UI_CUT_OPENING.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND when unregistered, MOTECH_ERR_INVALID for another how, or the refusal of the
 *         build or the image load, in which case the layer is left as it was.
 */
int UI_ScreenCut(int owner, UI_CutHow how);

/**
 * Closes an open screen by owner ID. The screen leaves the stack at once, its scene plays the closing, and the screen
 * beneath opens after the hold as a screen change.
 * @param owner Screen owner identifier.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND when not open.
 */
int UI_ScreenClose(int owner);

/**
 * Rebuilds the active scene tree for an open screen.
 * @param owner Screen owner identifier.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND when not open.
 */
int UI_ScreenRefresh(int owner);

/**
 * Steps every layer by a time and plays what the menus raised since the last step, each sound once. The type of each page names
 * its sounds. The game calls it once an engine tick.
 * @param seconds Length of the step.
 * @param play Seam that plays one cue by id and answers a MoTechStatus.
 * @return MOTECH_OK or the first refusal of the seam.
 */
int UI_ScreenStep(double seconds, int (*play)(uint32_t cue));

/**
 * Returns the topmost open screen owner ID on a given layer.
 * @param layer Layer identifier (UI_LAYER_HUD, UI_LAYER_MENU, UI_LAYER_NOTICE, or UI_LAYER_COVER).
 * @return Topmost owner ID or -1 when the layer is empty.
 */
int UI_ScreenTop(int layer);

/**
 * Tells whether the page on top of the menu layer hides the world: it wears the black, the title or the rock backdrop.
 * @return False with no menu page open and under a page that shows the match.
 */
bool UI_ScreenHidesWorld(void);

/**
 * Routes one pad or pointer input through the active screen and dispatches G_MenuAction. A seat moves its own cursor on a
 * screen with seat cursors and the one cursor of any other screen.
 * @param input Logical menu input event.
 * @param seat Zero based seat the input comes from, which the action carries.
 * @param window_x Normalized window X coordinate for pointer events.
 * @param window_y Normalized window Y coordinate for pointer events.
 * @return MOTECH_OK on dispatch or a negative MoTechStatus code.
 */
int UI_ScreenInput(MwuiInput input, int seat, float window_x, float window_y);

/**
 * Validates a screen descriptor for completeness and contract compliance.
 * @param def Screen descriptor to inspect.
 * @param why Optional error message buffer receiving the refusal reason.
 * @param capacity Byte capacity of the why buffer.
 * @return MOTECH_OK when valid or MOTECH_ERR_INVALID.
 */
int UI_ScreenCheck(const UI_ScreenDef *def, char *why, size_t capacity);

/**
 * Binds the pictures and the VFS the screens load their images from.
 * @param assets Loaded asset set, or nullptr to unbind.
 * @param vfs Mounted VFS the assets read through, nullptr exactly when assets is nullptr.
 * @return MOTECH_OK or MOTECH_ERR_INVALID for a half bound pair.
 */
int UI_ScreenBind(UI_Assets *assets, MoTechVfs *vfs);

/**
 * Gives the menu font of the bound assets, which the open menus draw their words with.
 * @return The font, or nullptr while nothing is bound.
 */
const UI_Font *UI_ScreenFont(void);

/**
 * Adds a picture made at run time to the assets of the open menus, under a key a screen then names.
 * @param key The key.
 * @param image The picture, which must live until UI_ScreenImageRemove or the end of the assets.
 * @return The statuses of UI_AssetsAddImage: MOTECH_ERR_EXISTS for a key held already, MOTECH_ERR_INVALID with no assets.
 */
int UI_ScreenImageAdd(const char *key, const MoTechImage *image);

/**
 * Takes a picture made at run time out of the assets, before its pixels change or go. No open screen may name it.
 * @param key The key.
 * @return The statuses of UI_AssetsRemoveImage: MOTECH_ERR_NOT_FOUND for a key not held, MOTECH_ERR_INVALID with no assets.
 */
int UI_ScreenImageRemove(const char *key);

/** Closes every open screen, newest first, and leaves every layer empty. The registry keeps its definitions. */
void UI_ScreenReset(void);

/**
 * Sets a slider, stepper or tab of an options page straight to a level, the way a press or drag on its track does. The
 * level is a fraction from 0 to 1 of the control's span.
 * @param owner Options screen owner id.
 * @param id Node id of the row, or OPT_TAB_ID for the tab selector.
 * @param level A level from 0 to 1.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an owner that is no options page, or MOTECH_ERR_INVALID for a bad row or level.
 */
int G_MenuOptionsSetLevel(int owner, int id, float level);

/** Registers all built-in declarative UI screens from every slice. */
void UI_ScreensRegisterAll(void);

/** Registers title, boot, legal, and main menu screens. */
void UI_ScreensTitle(void);

/** Registers the support screen of the third start. */
void UI_ScreensSupport(void);

/** Registers the covers of the sweeps to black. */
void UI_ScreensCovers(void);
/** Registers pause, match menu and match confirmation screens. */
void UI_ScreensPause(void);
/** Registers options, video, audio, game, N64 options, cheats, and credits screens. */
void UI_ScreensOptions(void);
/** Registers controls, controllers, key bindings, mouse and keyboard, and gamepad screens. */
void UI_ScreensPlayers(void);
/** Registers character and equipment select screens. */
void UI_ScreensSelect(void);
/** Registers scenario, arena, match options and multiplayer screens. */
void UI_ScreensMatch(void);
/** Registers the screen that asks for the humans and the bots of a match. */
void UI_ScreensHeadcount(void);
/** Registers trials catalog, map, stats, and reset screens. */
void UI_ScreensTrials(void);
/** Registers the match results and trial results screens. */
void UI_ScreensResults(void);
/** Registers Player Select and the look at the Controller Paks of the boot. */
void UI_ScreensPak(void);
/** Registers Content Options (owner 20035). */
void UI_ScreensContent(void);
/** Registers the page of a content pack (owner 20052). */
void UI_ScreensPack(void);

#ifdef __cplusplus
}
#endif

#endif
