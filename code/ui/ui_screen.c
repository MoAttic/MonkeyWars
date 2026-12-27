/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The declarative screen registry: definitions by owner, a stack of open screens per layer, and the one input
 * route from pad and pointer to G_MenuAction.
 */
#include "ui/ui_screen.h"

#include <math.h>
#include <pthread.h>
#include <string.h>

#include "../game/include/PORT/MENU_SEAM.H"
#include "ui/mwui_transition.h"

/** Most definitions the registry holds. */
enum { UI_SCREEN_MAX_DEFS = 96 };
/** Most screens open at once on one layer. */
enum { UI_SCREEN_MAX_DEPTH = 8 };

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static UI_ScreenDef g_defs[UI_SCREEN_MAX_DEFS];
static int g_def_count;
static int g_stack[UI_LAYER_COUNT][UI_SCREEN_MAX_DEPTH];
static int g_depth[UI_LAYER_COUNT];
/** Screens that left the top of their layer since the last tick, each one sounds the focus tick of the cartridge. */
static int g_left;
static UI_Assets *g_assets;
static MoTechVfs *g_vfs;

/**
 * Finds the definition of an owner. The lock is held.
 * @param owner the owner
 * @return the definition, or nullptr when the owner is not registered
 */
static const UI_ScreenDef *def_locked(int owner)
{
    for (int i = 0; i < g_def_count; ++i)
        if (g_defs[i].owner == owner)
            return &g_defs[i];
    return nullptr;
}

/**
 * Finds the place of an owner in the stacks. The lock is held.
 * @param owner the owner
 * @param layer receives the layer
 * @param index receives the index in that layer's stack
 * @return true when the owner is open
 */
static bool open_locked(int owner, int *layer, int *index)
{
    for (int l = 0; l < UI_LAYER_COUNT; ++l)
        for (int i = 0; i < g_depth[l]; ++i)
            if (g_stack[l][i] == owner) {
                *layer = l;
                *index = i;
                return true;
            }
    return false;
}

/** How an installed scene reaches its layer. */
typedef enum { INSTALL_SET, INSTALL_QUEUE, INSTALL_UPDATE, INSTALL_CUT_SETTLED, INSTALL_CUT_OPENING } InstallHow;

/**
 * Builds a screen and puts its scene on its layer, as a fresh opening, queued behind the scene the layer shows, or in
 * place of the tree the layer holds. The lock is held.
 * @param def the definition
 * @param focus the focus the build starts from
 * @param how INSTALL_SET to start an opening on an empty layer, INSTALL_QUEUE to close the shown scene, hold and open
 *        this one, INSTALL_UPDATE to swap the tree in place, INSTALL_CUT_SETTLED or INSTALL_CUT_OPENING to drop the layer
 *        and stand open or open this one
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT for a build that answers no tree or a layer that refuses the scene, or the
 *         refusal of the image load
 */
static int install_locked(const UI_ScreenDef *def, int focus, InstallHow how)
{
    const MwuiTheme *theme = mwui_theme_shared();
    const MwuiNode *root = def->build(def->state, &focus);
    if (!root)
        return MOTECH_ERR_CONTRACT;
    if (g_assets) {
        const int status = UI_AssetsPrepare(g_assets, g_vfs, root);
        if (status != MOTECH_OK)
            return status;
    }
    const UI_Scene scene = {.root = root,
                            .theme = theme,
                            .design_w = theme->design_w,
                            .design_h = theme->design_h,
                            .focus_id = focus,
                            .backdrop = root->black_surround ? UI_BACKDROP_BLACK : def->backdrop,
                            .text = def->text,
                            .level = def->level,
                            .user = def->state,
                            .mute = UI_ScreenTypeMuted(def->type)};
    if (how == INSTALL_CUT_OPENING)
        UI_SceneClear(def->layer);
    bool taken;
    if (how == INSTALL_QUEUE)
        taken = UI_SceneQueue(def->layer, &scene);
    else if (how == INSTALL_UPDATE)
        taken = UI_SceneUpdate(def->layer, &scene);
    else if (how == INSTALL_CUT_SETTLED)
        taken = UI_SceneShow(def->layer, &scene);
    else
        taken = UI_SceneSet(def->layer, &scene);
    return taken ? MOTECH_OK : MOTECH_ERR_CONTRACT;
}

/**
 * Registers one declarative screen definition by owner ID.
 * @param def the definition
 * @return MOTECH_OK, MOTECH_ERR_EXISTS for a second definition of one owner, MOTECH_ERR_NOMEM for a full registry, or
 *         MOTECH_ERR_INVALID for a definition UI_ScreenCheck refuses
 */
int UI_ScreenRegister(const UI_ScreenDef *def)
{
    if (UI_ScreenCheck(def, nullptr, 0) != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    pthread_mutex_lock(&g_lock);
    int status = MOTECH_OK;
    if (def_locked(def->owner))
        status = MOTECH_ERR_EXISTS;
    else if (g_def_count >= UI_SCREEN_MAX_DEFS)
        status = MOTECH_ERR_NOMEM;
    else
        g_defs[g_def_count++] = *def;
    pthread_mutex_unlock(&g_lock);
    return status;
}

/**
 * Opens a registered screen: builds its tree, loads its images and sets its scene on its layer, above any screen already
 * open there. A layer that shows a scene closes it (cue 3702), holds, and opens the new one (cue 3703), and a layer that
 * is already closing takes the new one behind its closing. An empty layer plays an opening. A screen already open is
 * brought to the top and rebuilt. A screen of a hushed type silences the cues its arrival would sound.
 * @param owner the owner
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an unregistered owner, MOTECH_ERR_NOMEM for a full layer, or the refusal
 *         of the build or the image load, in which case the layer keeps the screen it showed before
 */
int UI_ScreenOpen(int owner)
{
    pthread_mutex_lock(&g_lock);
    const UI_ScreenDef *def = def_locked(owner);
    if (!def) {
        pthread_mutex_unlock(&g_lock);
        return MOTECH_ERR_NOT_FOUND;
    }
    const int layer = def->layer;
    int at_layer, at;
    const bool was_open = open_locked(owner, &at_layer, &at);
    if (!was_open && g_depth[layer] >= UI_SCREEN_MAX_DEPTH) {
        pthread_mutex_unlock(&g_lock);
        return MOTECH_ERR_NOMEM;
    }
    const int status = install_locked(def, 0, UI_SceneHeld(layer) ? INSTALL_QUEUE : INSTALL_SET);
    if (status != MOTECH_OK) {
        pthread_mutex_unlock(&g_lock);
        return status;
    }
    if (was_open) {
        memmove(&g_stack[layer][at], &g_stack[layer][at + 1], (size_t)(g_depth[layer] - at - 1) * sizeof(int));
        g_stack[layer][g_depth[layer] - 1] = owner;
    } else {
        g_stack[layer][g_depth[layer]++] = owner;
    }
    if (def->type->hushed) {
        UI_SceneHush(layer);
        g_left = 0;
    }
    pthread_mutex_unlock(&g_lock);
    if (!was_open)
        G_MenuOpened(owner);
    return MOTECH_OK;
}

/**
 * Cuts the layer of a screen to it: every screen of the layer closes with no closing, no hold and no cue, and the screen
 * installs at once. The build runs first, so a refused one leaves the layer as it was.
 * @param owner the owner
 * @param how UI_CUT_SETTLED to stand open, UI_CUT_OPENING to play the opening
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an unregistered owner, MOTECH_ERR_INVALID for another how, or the refusal of
 *         the build or the image load
 */
int UI_ScreenCut(int owner, UI_CutHow how)
{
    if (how != UI_CUT_SETTLED && how != UI_CUT_OPENING)
        return MOTECH_ERR_INVALID;
    int closed[UI_SCREEN_MAX_DEPTH];
    pthread_mutex_lock(&g_lock);
    const UI_ScreenDef *def = def_locked(owner);
    if (!def) {
        pthread_mutex_unlock(&g_lock);
        return MOTECH_ERR_NOT_FOUND;
    }
    const int layer = def->layer;
    const int status = install_locked(def, 0, how == UI_CUT_SETTLED ? INSTALL_CUT_SETTLED : INSTALL_CUT_OPENING);
    if (status != MOTECH_OK) {
        pthread_mutex_unlock(&g_lock);
        return status;
    }
    const int count = g_depth[layer];
    memcpy(closed, g_stack[layer], sizeof closed);
    g_stack[layer][0] = owner;
    g_depth[layer] = 1;
    pthread_mutex_unlock(&g_lock);
    for (int i = UI_SCREEN_MAX_DEPTH - 1; i >= 0; --i)
        if (i < count)
            G_MenuClosed(closed[i]);
    G_MenuOpened(owner);
    return MOTECH_OK;
}

/**
 * Closes an open screen. The screen leaves the stack at once. When it was the top, the next tick sounds cue 3700, its scene
 * plays the closing, and the screen beneath, if any, opens after the hold as a screen change. A layer with nothing beneath
 * is cleared when the closing ends. When the screen beneath refuses to build, the layer closes all the same, so the closed
 * screen's tree never takes input on behalf of the screen beneath.
 * @param owner the owner
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND when the owner is not open, or the refusal of the build of the screen beneath
 */
int UI_ScreenClose(int owner)
{
    pthread_mutex_lock(&g_lock);
    int layer, at;
    if (!open_locked(owner, &layer, &at)) {
        pthread_mutex_unlock(&g_lock);
        return MOTECH_ERR_NOT_FOUND;
    }
    const bool was_top = at == g_depth[layer] - 1;
    memmove(&g_stack[layer][at], &g_stack[layer][at + 1], (size_t)(g_depth[layer] - at - 1) * sizeof(int));
    g_depth[layer]--;
    int status = MOTECH_OK;
    if (was_top) {
        const UI_ScreenDef *beneath = g_depth[layer] > 0 ? def_locked(g_stack[layer][g_depth[layer] - 1]) : nullptr;
        const bool shown = UI_SceneHeld(layer);
        bool leaving = shown;
        if (g_depth[layer] > 0 && !beneath)
            status = MOTECH_ERR_NOT_FOUND;
        else if (beneath)
            status = install_locked(beneath, 0, shown ? INSTALL_QUEUE : INSTALL_SET);
        else
            leaving = UI_SceneDismiss(layer);
        if (status != MOTECH_OK)
            leaving = UI_SceneDismiss(layer);
        if (leaving && (def_locked(owner)->type->sounds & UI_SOUNDS(MENU_ACT_LEAVE)) != 0u)
            ++g_left;
    }
    pthread_mutex_unlock(&g_lock);
    G_MenuClosed(owner);
    return status;
}

/**
 * Rebuilds the scene tree of an open screen, keeping its focus.
 * @param owner the owner
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND when the owner is not open, or the refusal of the build
 */
int UI_ScreenRefresh(int owner)
{
    pthread_mutex_lock(&g_lock);
    int layer, at;
    if (!open_locked(owner, &layer, &at)) {
        pthread_mutex_unlock(&g_lock);
        return MOTECH_ERR_NOT_FOUND;
    }
    int status = MOTECH_OK;
    if (at == g_depth[layer] - 1)
        status = install_locked(def_locked(owner), UI_SceneFocus(layer), INSTALL_UPDATE);
    pthread_mutex_unlock(&g_lock);
    return status;
}

/**
 * Steps every layer one menu tick and plays the cues of the tick: the focus tick of a screen that left (3700), the close
 * (3702), the open (3703), the list cursor move (3713) and a pane's static (3701), once each however many raised them.
 * @param play the seam that plays one cue by id
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no seam, in which case nothing steps, or the first refusal of the seam
 */
int UI_ScreenTick(int (*play)(uint32_t cue))
{
    if (!play)
        return MOTECH_ERR_INVALID;
    int events = 0;
    UI_SceneTick(&events);
    const unsigned raised = (unsigned)events;
    pthread_mutex_lock(&g_lock);
    const bool left = g_left > 0;
    g_left = 0;
    pthread_mutex_unlock(&g_lock);
    int status = MOTECH_OK;
    const struct {
        bool raised;
        MenuAct act;
    } acts[] = {{left, MENU_ACT_LEAVE},
                {(raised & (unsigned)MWUI_EVENT_CLOSE_SOUND) != 0, MENU_ACT_CLOSE},
                {(raised & (unsigned)MWUI_EVENT_OPEN_SOUND) != 0, MENU_ACT_OPEN},
                {(raised & (unsigned)MWUI_EVENT_MOVE_SOUND) != 0, MENU_ACT_MOVE},
                {(raised & (unsigned)MWUI_EVENT_STATIC_SOUND) != 0, MENU_ACT_STATIC}};
    for (size_t i = 0; i < sizeof acts / sizeof acts[0]; ++i) {
        if (!acts[i].raised)
            continue;
        const int played = play(menu_cue(acts[i].act));
        if (status == MOTECH_OK)
            status = played;
    }
    return status;
}

/**
 * Returns the topmost open screen on a layer.
 * @param layer the layer
 * @return the owner, or -1 when the layer is empty or out of range
 */
int UI_ScreenTop(int layer)
{
    if (layer < 0 || layer >= UI_LAYER_COUNT)
        return -1;
    pthread_mutex_lock(&g_lock);
    const int owner = g_depth[layer] > 0 ? g_stack[layer][g_depth[layer] - 1] : -1;
    pthread_mutex_unlock(&g_lock);
    return owner;
}

/**
 * Routes one pad or pointer input through the topmost screen and hands the action it answers to G_MenuAction.
 * @param input the logical menu input
 * @param seat the zero based seat it comes from
 * @param window_x the pointer x as a fraction of the window
 * @param window_y the pointer y as a fraction of the window
 * @return MOTECH_OK when the input was read, MOTECH_ERR_NOT_FOUND when no screen is open or the scene is not one a screen
 *         opened, MOTECH_ERR_CONTRACT for a tree that does not solve, MOTECH_ERR_INVALID for a negative seat or a point
 *         that is no finite number, or the status of G_MenuAction
 */
int UI_ScreenInput(MwuiInput input, int seat, float window_x, float window_y)
{
    if (seat < 0 || !isfinite(window_x) || !isfinite(window_y))
        return MOTECH_ERR_INVALID;
    pthread_mutex_lock(&g_lock);
    const int layer = UI_SceneTopLayer();
    const int owner = layer >= 0 && g_depth[layer] > 0 ? g_stack[layer][g_depth[layer] - 1] : -1;
    const UI_ScreenDef *def = owner >= 0 ? def_locked(owner) : nullptr;
    MwuiAction action = {.kind = MWUI_ACT_NONE};
    bool solved = false;
    if (def && def->seat_focus) {
        const int focus = def->seat_focus(def->state, seat);
        solved = focus == 0 || UI_SceneSeatInput(input, seat, focus, &action);
    } else if (def) {
        solved = UI_SceneInputAt(input, window_x, window_y, &action);
        action.seat = seat;
    }
    pthread_mutex_unlock(&g_lock);
    if (owner < 0)
        return MOTECH_ERR_NOT_FOUND;
    if (!solved)
        return MOTECH_ERR_CONTRACT;
    if (action.kind == MWUI_ACT_NONE)
        return MOTECH_OK;
    return G_MenuAction(owner, &action);
}

/** Most adjust steps one slider level takes: more than any row of the game has steps. */
enum { UI_SCREEN_LEVEL_STEPS_MAX = 1024 };

/**
 * Turns a slider level into the adjust steps the game's own row takes. Each step is one MWUI_ACT_ADJUST of minus one or one
 * toward the level, and the row's level callback is read back after it. The steps stop when the row stands at the level, when
 * the next step would pass it, or when a step leaves the row where it was (the end of its range).
 * @param owner the screen owner
 * @param def the screen definition, copied out of the registry
 * @param id the slider row
 * @param target the level asked, 0 to 1
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT for a screen with no level callback, or the status of G_MenuAction
 */
static int apply_level(int owner, const UI_ScreenDef *def, int id, float target)
{
    if (!def->level)
        return MOTECH_ERR_CONTRACT;
    float now = def->level(def->state, id);
    int last = 0;
    for (int step = 0; step < UI_SCREEN_LEVEL_STEPS_MAX; ++step) {
        const float gap = target - now;
        const int dir = (gap > 0.0f) - (gap < 0.0f);
        const bool passed = last != 0 && dir != last;
        if (passed || dir == 0)
            return MOTECH_OK;
        const MwuiAction adjust = {.kind = MWUI_ACT_ADJUST, .id = id, .delta = dir};
        const int status = G_MenuAction(owner, &adjust);
        if (status != MOTECH_OK)
            return status;
        const float next = def->level(def->state, id);
        if (next == now)
            return MOTECH_OK;
        now = next;
        last = dir;
    }
    return MOTECH_OK;
}

/**
 * Routes one pointer event through the topmost screen and hands the action it answers to G_MenuAction.
 * @param event the pointer event
 * @param window_w the window width
 * @param window_h the window height
 * @return MOTECH_OK when the event was read, MOTECH_ERR_NOT_FOUND when no screen is open, or the status of the scene or of
 *         G_MenuAction
 */
int UI_ScreenPointer(const MoTechPointerEvent *event, float window_w, float window_h)
{
    pthread_mutex_lock(&g_lock);
    const int layer = UI_SceneTopLayer();
    const int owner = layer >= 0 && g_depth[layer] > 0 ? g_stack[layer][g_depth[layer] - 1] : -1;
    const UI_ScreenDef *registered = owner >= 0 ? def_locked(owner) : nullptr;
    const UI_ScreenDef def = registered ? *registered : (UI_ScreenDef){0};
    MwuiAction action = {.kind = MWUI_ACT_NONE};
    const int status = owner >= 0 ? UI_ScenePointer(event, window_w, window_h, &action) : MOTECH_ERR_NOT_FOUND;
    pthread_mutex_unlock(&g_lock);
    if (status != MOTECH_OK)
        return status;
    if (action.kind == MWUI_ACT_NONE)
        return MOTECH_OK;
    if (action.kind == MWUI_ACT_LEVEL)
        return apply_level(owner, &def, action.id, action.level);
    return G_MenuAction(owner, &action);
}

/**
 * Binds the pictures and the VFS the screens load their images from.
 * @param assets the assets, or nullptr to unbind
 * @param vfs the vfs, nullptr exactly when assets is nullptr
 * @return MOTECH_OK or MOTECH_ERR_INVALID for a half bound pair
 */
int UI_ScreenBind(UI_Assets *assets, MoTechVfs *vfs)
{
    if ((assets == nullptr) != (vfs == nullptr))
        return MOTECH_ERR_INVALID;
    pthread_mutex_lock(&g_lock);
    g_assets = assets;
    g_vfs = vfs;
    pthread_mutex_unlock(&g_lock);
    return MOTECH_OK;
}

/**
 * Adds a picture made at run time to the bound assets.
 * @param key the key
 * @param image the picture, which outlives the assets
 * @return the status of UI_AssetsAddImage, MOTECH_ERR_INVALID with no assets bound
 */
int UI_ScreenImageAdd(const char *key, const MoTechImage *image)
{
    pthread_mutex_lock(&g_lock);
    const int status = UI_AssetsAddImage(g_assets, key, image);
    pthread_mutex_unlock(&g_lock);
    return status;
}

/**
 * Takes a picture made at run time out of the bound assets.
 * @param key the key
 * @return the status of UI_AssetsRemoveImage, MOTECH_ERR_INVALID with no assets bound
 */
int UI_ScreenImageRemove(const char *key)
{
    pthread_mutex_lock(&g_lock);
    const int status = UI_AssetsRemoveImage(g_assets, key);
    pthread_mutex_unlock(&g_lock);
    return status;
}

/**
 * Closes every open screen, newest layer and newest screen first, and leaves every layer empty.
 */
void UI_ScreenReset(void)
{
    for (int l = UI_LAYER_COUNT - 1; l >= 0; --l) {
        for (;;) {
            /* Read and pop under one lock, so a screen opened meanwhile is never dropped unheard. */
            pthread_mutex_lock(&g_lock);
            const int owner = g_depth[l] > 0 ? g_stack[l][--g_depth[l]] : -1;
            pthread_mutex_unlock(&g_lock);
            if (owner < 0)
                break;
            G_MenuClosed(owner);
        }
        UI_SceneClear(l);
    }
    pthread_mutex_lock(&g_lock);
    g_left = 0;
    pthread_mutex_unlock(&g_lock);
}
