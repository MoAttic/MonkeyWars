/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_SCENE_H
#define UI_SCENE_H

#include <stdbool.h>

#include "motech/render.h"
#include "menu_transition.h"
#include "mwui_input.h"
#include "qcommon/com_seat.h"
#include "ui_assets.h"
#include "ui_screen_type.h"

/**
 * @module The declarative menu the game has up, one scene per layer.
 *
 * A screen is a constant MwuiNode tree. The game sets a scene on a layer and dismisses it. Every frame the present asks
 * UI_SceneEmit to draw the layers from the HUD up to the notice: each scene is centred in the target at the one scale that
 * fits the design size, solved, and drawn through draw_quad and draw_9slice of the renderer table. Skins, images, the
 * wallpapers and the font come from UI_Assets, loaded from images/ui through the VFS. Input goes to the topmost layer that
 * holds a scene. Any thread may set and clear.
 *
 * Each layer runs the animations its scene's type names (ui_screen_type.h, menu_transition.h). A set scene comes in, a dismissed
 * scene goes out and is cleared when that ends, and the game moves every layer by the length of its tick with UI_SceneStep. A
 * still screen is up and gone at once, a page in consoles slides its sides as doors with the middle hidden until they shut, and
 * any other scene scales its panels about their own centre. A page with no console and no panel folds whole by the same curves:
 * its glass as a pane, its rows about the middle of the picture, and the parts that stay stand. The wallpaper never scales.
 *
 * Under the layers lies one scene for each view of a split screen: what a match says to the player of that view. It is solved for
 * its view as a layer is for the target, and nothing of it leaves the view. It takes no input and has no run of its own: the game
 * sets it for every frame it builds, with how far it is in.
 */

/**
 * The room the 3D model of a choice turns in.
 * @behavior Names the choice, 0 for none, and the box of the model as shares of the target, whatever way the model has turned.
 */
typedef struct UI_ModelBound {
    int id;
    MwuiRect box;
} UI_ModelBound;

/**
 * The scene.
 * @behavior Names the tree, the theme, the surface the theme is laid for and the words and levels of the rows.
 * @invariant The tree, the theme and the type outlive the scene. design_w and design_h are above zero. backdrop is one of
 *            UI_BACKDROP_BLACK up to, not including, UI_BACKDROP_COUNT. The tree wears consoles when, and only when, the
 *            animations of the type move steel.
 */
typedef struct UI_Scene {
    int owner; /* the screen it belongs to (ui_screen.h), 0 for one that no screen set */
    const MwuiNode *root;
    const MwuiTheme *theme;
    float design_w, design_h;
    int focus_id;
    int backdrop;
    /* The words of a text key, or nullptr when there are none. */
    const char *(*text)(void *user, const char *key);
    /* The level of a slider or bar row, 0 to 1, or nullptr for a scene with no slider and no bar. */
    float (*level)(void *user, int id);
    void *user;
    /* The screen type, which names how the scene comes and goes and what it sounds. */
    const UI_ScreenType *type;
    /* Where the game last drew the model of a choice of the scene. UI_SceneModelBound sets it and an update of the scene keeps it. */
    UI_ModelBound model;
} UI_Scene;

/**
 * What a scene lays behind its tree, edge to edge of the target.
 * BLACK is opaque black. TITLE is the healed rock zoomed to cover under a smooth vignette. ROCK is the healed rock zoomed
 * to cover with one uniform scale and centred, with nothing over it. LIVE dims the match behind the menu, or is ROCK when
 * no world is behind it. PAUSE lays the
 * measured tint of the cartridge's pause panel over the whole target and over the match, never the rock. A pause scene
 * draws no skin but its panels, its rows draw from the white bank and the focused row sits on a flat bar.
 */
enum {
    UI_BACKDROP_BLACK = 0,
    UI_BACKDROP_TITLE,
    UI_BACKDROP_ROCK,
    UI_BACKDROP_LIVE,
    UI_BACKDROP_PAUSE,
    UI_BACKDROP_CLEAR, /* nothing: what lies below shows through */
    UI_BACKDROP_COUNT
};

/** Layer stack order for declarative UI screens, the lowest drawn first. */
enum {
    UI_LAYER_HUD = 0,
    UI_LAYER_MENU,
    UI_LAYER_NOTICE,
    UI_LAYER_COVER, /* a wipe over everything below it */
    UI_LAYER_COUNT
};

/** The views that can hold a scene, one for each seat of a match. */
constexpr int UI_SCENE_VIEWS = COM_SEAT_MAX;

/** Where the scene of a view stands: the view as shares of the target, and how far the scene is in, 0 to 1. */
typedef struct UI_ViewPlace {
    MwuiRect box;
    float share;
} UI_ViewPlace;

/** Most boxes of one scene. */
constexpr int UI_SCENE_MAX_BOXES = MWUI_HIT_MAX_BOXES;

/**
 * Sets the scene of a layer.
 * @behavior Replaces any scene of that layer, starts its focus at focus_id and starts its opening from nothing. The open
 *           sound comes with its first picture.
 * @invariant False for a layer out of range, a scene with no tree, theme, words or known type, consoles the type does not
 *            move, a backdrop out of range or a design size of zero.
 */
bool UI_SceneSet(int layer, const UI_Scene *scene);

/**
 * Sets the scene of a layer standing open.
 * @behavior Replaces any scene of that layer with no closing, no hold and no sound, at full extent, with the focus at
 *           focus_id. Events the layer had not reported yet are dropped.
 * @invariant False as for UI_SceneSet.
 */
bool UI_SceneShow(int layer, const UI_Scene *scene);

/**
 * Updates the scene of a layer in place without restarting its opening transition.
 * @behavior Replaces the tree, callbacks, backdrop and focus of an active layer while keeping its current lifecycle state.
 *           When a screen change is queued, updates the queued scene and leaves the closing scene as it is.
 * @invariant False for a layer out of range, an empty or closing layer, or a scene UI_SceneSet would refuse.
 */
bool UI_SceneUpdate(int layer, const UI_Scene *scene);

/**
 * Takes the scene of a layer down at once.
 * @behavior Forgets that layer's scene, focus and lifecycle with no closing.
 * @invariant Safe when the layer holds no scene or is out of range.
 */
void UI_SceneClear(int layer);

/**
 * Takes every scene down at once.
 * @behavior Forgets every layer.
 * @invariant Safe when no scene is up.
 */
void UI_SceneClearAll(void);

/**
 * Sets the scene of one view of a split screen.
 * @behavior Replaces the scene of that view. Its alpha is that of its nodes times the share of the place.
 * @param view the view
 * @param scene the scene, which shows the row of its focus_id as the chosen one
 * @param place where the view stands and how far the scene is in
 * @return false for a view out of range, a scene UI_SceneSet would refuse, one with a backdrop or a window, a view that leaves the
 *         target or has no area, and a share outside 0 to 1
 * @invariant UI_SceneActive and the input of the menus never see it.
 */
bool UI_SceneViewSet(int view, const UI_Scene *scene, const UI_ViewPlace *place);

/**
 * Takes the scene of every view down at once.
 * @invariant Leaves the layers alone. Safe when no view holds a scene.
 */
void UI_SceneViewsClear(void);

/**
 * Drops the pointer from every layer, for a pad that took over from it.
 * @behavior The highlight goes back to the focused row, and a resting pointer marks and focuses nothing until it moves.
 * @invariant Safe when no scene is up.
 */
void UI_ScenePointerRest(void);

/**
 * The topmost layer that holds a scene.
 * @behavior Returns UI_LAYER_COVER, UI_LAYER_NOTICE, UI_LAYER_MENU or UI_LAYER_HUD, the highest one held, or -1. A
 *           closing scene is held until its closing ends.
 * @invariant Changes nothing.
 */
int UI_SceneTopLayer(void);

/**
 * Steps every layer by a time.
 * @behavior Moves the run of every held scene, the bare wait of a change and the install of a queued scene. A scene whose
 *           closing ends with nothing queued is cleared. Writes the OR of the MWUI_EVENT_* bits the step and the sets,
 *           dismissals, queues and focus moves since the last step raised: the open, close and move sounds, OPENED and
 *           CLOSED. A pane of glass standing open flickers as mwui_flicker.h says and each dip raises the static sound. Steel
 *           flickers once, as it lands, unless its page lands unheard. A still panel never does. Every UI_SceneEmit draws the
 *           scenes menu_lag seconds before the newest step.
 * @param seconds the length of the step, at or above 0
 * @param events receives the bits, or nullptr
 * @invariant The same motion at every length of a step. Safe when no scene is up.
 */
void UI_SceneStep(double seconds, int *events);

/**
 * Starts the closing of a layer.
 * @behavior The scene stays drawn and goes out by the animation of its type. UI_SceneStep clears it and reports
 *           MWUI_EVENT_CLOSED on the step the closing ends.
 * @invariant False for a layer out of range, with no scene or already closing. Cancels a queued screen change, and a layer
 *            that holds between a close and an open is cleared at once.
 */
bool UI_SceneDismiss(int layer);

/**
 * Takes what the menus sound since the last take, by the type of the page of each layer. A sweep silences what goes behind it.
 * @return the sounds in order, each once however many events raised it
 */
MenuSounds UI_SceneTakeSounds(void);

/**
 * Raises input events on a layer, for a cursor the screen keeps itself.
 * @param layer the layer, which nothing happens for when it holds no scene
 * @param events MWUI_EVENT_* bits
 */
void UI_SceneRaise(int layer, int events);

/**
 * Queues the next scene of a layer behind the scene it shows: the screen change of the cartridge.
 * @behavior Copies next. A next still panel, and a page of the shown page's consoles, takes its place with both events, also
 *           when the closing of the shown scene was asked for since the last step: it is taken back. Otherwise the shown scene
 *           goes out (close sound), the backdrop stands bare for the wait of next's animation, then next comes in (open
 *           sound). Consoles have no wait. Behind a sweep every scene waits as long as a pane and installs on the step after,
 *           so the sweep may lift before it. A layer already closing, queued or holding takes next behind that with no second
 *           close sound, and a scene queued before is replaced. A layer with a queued scene takes no input until it is
 *           installed.
 * @invariant False for a layer out of range or with no scene, or a next scene that UI_SceneSet would refuse.
 */
bool UI_SceneQueue(int layer, const UI_Scene *next);

/**
 * Tells whether a layer holds a scene.
 * @behavior True while the layer's scene is drawn, closing or held.
 * @invariant False for a layer out of range. Changes nothing.
 */
bool UI_SceneHeld(int layer);

/**
 * Tells whether a layer still has to take down, or to hold after, the scene that a queued one follows.
 * @behavior True while the closing or the hold runs. False once the next UI_SceneStep opens the queued scene, so a cover lifted
 *           before that step shows the whole opening.
 * @invariant False for an empty layer or a layer out of range. Changes nothing.
 */
bool UI_SceneChanging(int layer);

/**
 * Tells whether a page of a set of consoles would take the place of the page a layer shows, with no door moving, as UI_SceneQueue
 * would do it now. A page asks while it is built, before it is on the layer.
 * @param layer the layer
 * @param chrome the consoles of the page, as in its root
 * @return false for a page with no consoles, for a layer that shows other ones or none and for one whose doors have parted
 */
bool UI_SceneKeepsDoors(int layer, int chrome);

/**
 * Tells whether a layer has finished moving.
 * @behavior True when the layer is open or holds no scene.
 * @invariant False for a layer out of range. Changes nothing.
 */
bool UI_SceneSettled(int layer);

/** How far a page is: its doors or its panel move, it stands with pictures still to fade in, or it stands complete. */
typedef enum { UI_STAGE_MOVING = 0, UI_STAGE_SHUT, UI_STAGE_COMPLETE } UI_SceneStage;

/**
 * Tells how far a layer is once a step as long as the newest one has run. The game builds the 3D of a frame before it steps the menus, so it
 * asks for the stage the frame will show and no bay is empty on the frame its doors shut.
 * @behavior UI_STAGE_SHUT only for a page with late pictures. UI_STAGE_COMPLETE for a layer with no scene.
 * @invariant UI_STAGE_MOVING for a layer out of range. Changes nothing.
 */
UI_SceneStage UI_SceneNextStage(int layer);

/**
 * Names the screen whose scene a layer draws. A screen that leaves is off the stack of ui_screen.h at once and stays here until
 * its last picture, and the one that follows is here from its first.
 * @param layer the layer
 * @return the owner of the scene, or -1 for a layer out of range, with no scene or with a bare backdrop
 */
int UI_SceneOwner(int layer);

/**
 * Tells how far the left console of a layer stands out of its place in the picture drawn now, menu_lag behind the newest step.
 * What the game draws in a bay of that console moves by it (R_FrameSlideSet).
 * @param layer the layer
 * @param target_w the target width
 * @param target_h the target height
 * @return target pixels, below 0 to the left and 0 at rest, for a scene with no console and for a layer out of range
 */
float UI_SceneDoorShift(int layer, float target_w, float target_h);

/**
 * Applies one menu input to the topmost scene.
 * @behavior Moves the focus or answers the action in *out. (x, y) is the pointer in target pixels.
 * @invariant False when no scene is up or its tree does not solve. A scene that closes, holds or waits for a queued change
 *            answers true with no action.
 */
bool UI_SceneInput(MwuiInput input, float x, float y, MwuiAction *out);

/**
 * Applies one direction, accept or back of a seat that has its own cursor to the topmost scene.
 * @behavior Steps from focus over the rows of every seat and the rows of this one, and leaves the focus of the layer alone. The
 *           screen keeps the cursor of the seat, so the answer names where it goes.
 * @param input a direction, accept or back
 * @param seat the zero based seat, which the action carries
 * @param focus the row the cursor of the seat stands on
 * @param out receives the action
 * @param events receives the MWUI_EVENT_* bits of the input, which the owner of the cursor raises once the cursor took them
 * @return false when no scene is up or its tree does not solve. A scene that closes, holds or waits for a queued change
 *         answers true with no action.
 */
bool UI_SceneSeatInput(MwuiInput input, int seat, int focus, MwuiAction *out, int *events);

/**
 * The same input with the pointer as fractions of the window.
 * @behavior Scales the fractions by the target of the last emit.
 * @invariant The scene takes the input at its full size even while it opens.
 */
bool UI_SceneInputAt(MwuiInput input, float window_x, float window_y, MwuiAction *out);

/**
 * Applies one pointer event to the topmost scene through the one pointer grammar of the widgets (mwui_nav_pointer).
 * @behavior Maps the point of the event from the window into the target of the last emit (letterboxed at the target's own
 *           aspect), solves the scene there and steps the stream of the layer. A row takes the pointer on it and near it.
 *           Hover focuses, a click activates, a press or drag on a slider track sets its level, a press on an arrow of a choice
 *           or tab turns it the way it points, and one between them turns it on or accepts one that picks, a wheel turns the row
 *           under the pointer. A secondary press on a choice, a tab or a button that is an arrow turns back, does nothing on a right
 *           arrow of a choice or tab, and goes back from anywhere else. A move or release in the bars
 *           holds to the picture's edge, a press or wheel in the bars hits nothing. The answer is written to *out.
 * @param event the pointer event, its point in window units and its serial above every serial consumed before
 * @param window_w the window width in window units, above zero
 * @param window_h the window height in window units, above zero
 * @param out receives the action, NONE when the event made none
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND when no scene is up, MOTECH_ERR_CONTRACT for a tree that does not solve,
 *         MOTECH_ERR_EXISTS for a serial already consumed, or MOTECH_ERR_INVALID for a bad argument or event
 * @invariant A scene that closes, holds or waits for a queued change takes the event as MOTECH_OK with no action.
 */
int UI_ScenePointer(const MoTechPointerEvent *event, float window_w, float window_h, MwuiAction *out);

/**
 * Routes one pointer event through the topmost open screen and hands the action it answers to G_MenuAction.
 * @behavior Reads UI_ScenePointer. A slider level is turned into the adjust steps the game's own row takes, read back from
 *           the screen's level callback, until the row stands at the level or stops moving, so the game sees only the
 *           actions it already handles.
 * @param event the pointer event, as UI_ScenePointer
 * @param window_w the window width
 * @param window_h the window height
 * @return MOTECH_OK when the event was read, MOTECH_ERR_NOT_FOUND when no screen is open, otherwise the status of
 *         UI_ScenePointer or of G_MenuAction
 */
int UI_ScreenPointer(const MoTechPointerEvent *event, float window_w, float window_h);

/**
 * The focusable row the pointer takes at a point.
 * @behavior Returns the id of the row of the topmost scene on or near a point given as window fractions, 0 for none, as
 *           UI_ScenePointer takes it. Changes nothing.
 * @invariant Reads the target of the last emit.
 */
int UI_SceneHitAt(float window_x, float window_y);

/**
 * Where the track of a slider lies.
 * @behavior Writes the left and right edge of the track of slider row id of the topmost scene as fractions of the window
 *           width.
 * @invariant False when no scene is up or it has no such slider.
 */
bool UI_SceneTrack(int id, float *x0, float *x1);

/**
 * One node of a solved scene that carries an id.
 * @behavior Names the id, the kind, whether focus can reach it, its rectangle as fractions of the window and whether it is a
 * button that takes wheels, and how it takes a press. back and on are the boxes of the left and the right arrow of a choice or tab
 * (mwui_arrow_box), as fractions of the window and all 0 for a row that shows no such arrow. The pointer takes them with the grace of
 * mwui_target_at. picks tells a choice whose words
 * and graphic accept it from one that is stepped through.
 * @invariant Only nodes with an id above zero are listed.
 */
typedef struct UI_SceneRow {
    int id;
    MwuiKind kind;
    float x0, y0, x1, y1;
    bool focusable;
    bool wheels;
    MwuiPress press;
    MwuiRect back, on;
    bool picks;
} UI_SceneRow;

/**
 * The nodes of a layer's scene that carry an id.
 * @behavior Solves the scene of the layer at full size and writes one row per node with an id, in tree order. The game reads
 *           the rectangle of an MWUI_VIEWPORT here and renders into it. A test reads every focusable row here.
 * @invariant Returns the row count, 0 for a layer with no scene, or -1 for a tree that does not solve or a capacity too
 *            small to hold every row.
 */
int UI_SceneRows(int layer, UI_SceneRow *out, int capacity);

/**
 * The nodes of the scene of a view that carry an id, as UI_SceneRows lists those of a layer.
 * @param view the view
 * @param out receives the rows, as fractions of the window
 * @param capacity how many out holds
 * @return the row count, 0 for a view with no scene, or -1 as UI_SceneRows
 */
int UI_SceneViewRows(int view, UI_SceneRow *out, int capacity);

/**
 * The focused row.
 * @behavior Returns the id of the focused node of a layer's scene, 0 for none.
 * @invariant Reads the engine's own focus. A layer out of range answers 0.
 */
int UI_SceneFocus(int layer);

/**
 * Tests for a scene.
 * @behavior Returns true while any layer holds a scene.
 * @invariant Changes nothing.
 */
bool UI_SceneActive(void);

/**
 * Answers the size of the target the scenes are solved for, in pixels.
 * @param width Receives the width, 0 before a first scene.
 * @param height Receives the height, 0 before a first scene.
 */
void UI_SceneTarget(float *width, float *height);

/**
 * Tells the scene whether a match is behind the menu.
 * @behavior A UI_BACKDROP_LIVE scene dims the match when live and wears the rock when not.
 * @invariant Starts false.
 */
void UI_SceneSetWorld(bool live);

/**
 * Tells the scene whether the arena the menu shows has no picture yet.
 * @behavior While it waits, each window on the arena is shut and holds the glass of an empty bay. Once it does not, the arena
 *           comes through the glass over MENU_ARENA_SECONDS. The next drawn frame follows with no change of the screen.
 * @invariant Starts false.
 */
void UI_SceneArenaWaits(bool waits);

/**
 * Tells the scene of a layer where the game draws the 3D model of a choice.
 * @behavior The graphic of that choice (MwuiNode.graphic_of) counts for the pointer in the part of its viewport the model turns in. With
 *           no model it is the whole viewport. Clicks and the lights under the pointer both read it. A new scene starts with none.
 * @param layer The layer.
 * @param model The model, or nullptr for none.
 * @invariant Changes nothing for a layer out of range.
 */
void UI_SceneModelBound(int layer, const UI_ModelBound *model);

/**
 * Draws the scenes.
 * @behavior Emits the scenes of the views, each cut to its view, and then the backdrop, the skins, the bars, the images, the
 *           keycaps and the words of each layer's scene from the HUD up through the renderer table, inside a begin_frame and
 *           end_frame the caller owns. A scene with a window viewport shows the 3D there, so no scene below it draws.
 * @invariant Returns MOTECH_OK for no scene. A missing skin, image, word or glyph is the error of the call, nothing is
 *            substituted.
 */
int UI_SceneEmit(const UI_Assets *assets, const MoTechRendererApi *renderer, float target_w, float target_h);

#endif
