/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The declarative screen registry: definitions by owner, a stack of open screens per layer, and the one input
 * route from pad and pointer to G_MenuAction.
 */
#include "ui/ui_screen.h"

#include <pthread.h>
#include <string.h>

#include "../game/include/PORT/MENU_SEAM.H"

/** Most definitions the registry holds. */
enum { UI_SCREEN_MAX_DEFS = 96 };
/** Most screens open at once on one layer. */
enum { UI_SCREEN_MAX_DEPTH = 8 };

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static UI_ScreenDef g_defs[UI_SCREEN_MAX_DEFS];
static int g_def_count;
static int g_stack[UI_LAYER_COUNT][UI_SCREEN_MAX_DEPTH];
static int g_depth[UI_LAYER_COUNT];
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

/**
 * Builds a screen and sets its scene on its layer. The lock is held.
 * @param def the definition
 * @param focus the focus the build starts from
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT for a build that answers no tree, or the refusal of the image load
 */
static int install_locked(const UI_ScreenDef *def, int focus)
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
                            .backdrop = def->backdrop,
                            .text = def->text,
                            .level = def->level,
                            .user = def->state};
    return UI_SceneSet(def->layer, &scene) ? MOTECH_OK : MOTECH_ERR_CONTRACT;
}

/**
 * Puts the scene of the top screen of a layer up, or takes the layer down when it holds none. The lock is held.
 * @param layer the layer
 * @return MOTECH_OK or the refusal of the build
 */
static int show_top_locked(int layer)
{
    if (g_depth[layer] == 0) {
        UI_SceneClear(layer);
        return MOTECH_OK;
    }
    const UI_ScreenDef *def = def_locked(g_stack[layer][g_depth[layer] - 1]);
    return def ? install_locked(def, 0) : MOTECH_ERR_NOT_FOUND;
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
 * open there. A screen already open is brought to the top and rebuilt.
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
    const int status = install_locked(def, 0);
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
    pthread_mutex_unlock(&g_lock);
    if (!was_open)
        G_MenuOpened(owner);
    return MOTECH_OK;
}

/**
 * Closes an open screen and shows the screen beneath it on its layer, if any.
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
    const int status = was_top ? show_top_locked(layer) : MOTECH_OK;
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
        status = install_locked(def_locked(owner), UI_SceneFocus(layer));
    pthread_mutex_unlock(&g_lock);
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
 * @param window_x the pointer x as a fraction of the window
 * @param window_y the pointer y as a fraction of the window
 * @return MOTECH_OK when the input was read, MOTECH_ERR_NOT_FOUND when no screen is open or the scene is not one a screen
 *         opened, MOTECH_ERR_CONTRACT for a tree that does not solve, or the status of G_MenuAction
 */
int UI_ScreenInput(MwuiInput input, float window_x, float window_y)
{
    pthread_mutex_lock(&g_lock);
    const int layer = UI_SceneTopLayer();
    const int owner = layer >= 0 && g_depth[layer] > 0 ? g_stack[layer][g_depth[layer] - 1] : -1;
    MwuiAction action = {MWUI_ACT_NONE, 0, 0};
    const bool solved = owner >= 0 && UI_SceneInputAt(input, window_x, window_y, &action);
    pthread_mutex_unlock(&g_lock);
    if (owner < 0)
        return MOTECH_ERR_NOT_FOUND;
    if (!solved)
        return MOTECH_ERR_CONTRACT;
    if (action.kind == MWUI_ACT_NONE)
        return MOTECH_OK;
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
 * Closes every open screen, newest layer and newest screen first, and leaves every layer empty.
 */
void UI_ScreenReset(void)
{
    for (int l = UI_LAYER_COUNT - 1; l >= 0; --l) {
        for (;;) {
            const int owner = UI_ScreenTop(l);
            if (owner < 0)
                break;
            pthread_mutex_lock(&g_lock);
            g_depth[l]--;
            pthread_mutex_unlock(&g_lock);
            G_MenuClosed(owner);
        }
        UI_SceneClear(l);
    }
}
