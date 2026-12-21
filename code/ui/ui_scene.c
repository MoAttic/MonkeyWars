/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_scene.c
 * @brief The one declarative menu: state, input and emission through the renderer ABI.
 */
#define _POSIX_C_SOURCE 200809L
#include "ui_scene.h"

#include <math.h>
#include <pthread.h>
#include <string.h>
#include <time.h>

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static long long g_whoosh_until;
static UI_Scene g_scene;
static bool g_have;
static MwuiNav g_nav;
static float g_target_w, g_target_h;
/**
 * Solves the scene for a target.
 * @return 1 for a solved tree, 0 for an animated scene with no extent yet, -1 for a tree that does not solve
 * @param scene the scene
 * @param target_w the target w
 * @param target_h the target h
 * @param boxes the boxes
 * @param count the count
 * @param scale_out the scale out
 * @param words_up the words up
 * @param at_full_size the at full size
 */
static int solve_scene(const UI_Scene *scene, float target_w, float target_h, MwuiBox *boxes, int *count,
                       float *scale_out, bool *words_up, bool at_full_size)
{
    const float scale = fminf(target_w / scene->design_w, target_h / scene->design_h);
    float w, h;
    if (!mwui_measure(scene->root, scene->theme, scale, &w, &h))
        return -1;
    *words_up = true;
    if (scene->animated && !at_full_size) {
        if (!(scene->open_x > 0.0f) || !(scene->open_y > 0.0f))
            return 0;
        w *= scene->open_x;
        h *= scene->open_y;
        *words_up = scene->open_x >= 1.0f && scene->open_y >= 1.0f;
    }
    const float x = (target_w - w) * 0.5f, y = (target_h - h) * 0.5f;
    const int n = mwui_layout(scene->root, scene->theme, (MwuiRect){x, y, x + w, y + h}, scale, boxes, UI_SCENE_MAX_BOXES);
    if (n < 0)
        return -1;
    *count = n;
    *scale_out = scale;
    return 1;
}
/**
 * Replaces any scene and starts the focus at focus_id.
 * @param scene the scene
 * @return true on success, false otherwise
 */
bool UI_SceneSet(const UI_Scene *scene)
{
    if (!scene || !scene->root || !scene->theme || !scene->text || !(scene->design_w > 0.0f) || !(scene->design_h > 0.0f))
        return false;
    pthread_mutex_lock(&g_lock);
    g_scene = *scene;
    g_have = true;
    g_nav.focus = scene->focus_id;
    g_target_w = scene->design_w;
    g_target_h = scene->design_h;
    pthread_mutex_unlock(&g_lock);
    return true;
}
/**
 * Forgets the scene and the focus.
 */
void UI_SceneClear(void)
{
    pthread_mutex_lock(&g_lock);
    g_have = false;
    memset(&g_scene, 0, sizeof g_scene);
    g_nav.focus = 0;
    pthread_mutex_unlock(&g_lock);
}
/**
 * Scales the fractions by the target of the last emit.
 * @param input the input
 * @param window_x the window x
 * @param window_y the window y
 * @param out the out
 * @return true on success, false otherwise
 */
bool UI_SceneInputAt(MwuiInput input, float window_x, float window_y, MwuiAction *out)
{
    pthread_mutex_lock(&g_lock);
    const float x = window_x * g_target_w, y = window_y * g_target_h;
    pthread_mutex_unlock(&g_lock);
    return UI_SceneInput(input, x, y, out);
}
/**
 * Moves the focus or answers the action in *out. (x, y) is the pointer in target pixels.
 * @param input the input
 * @param x the x
 * @param y the y
 * @param out the out
 * @return true on success, false otherwise
 */
bool UI_SceneInput(MwuiInput input, float x, float y, MwuiAction *out)
{
    if (out)
        *out = (MwuiAction){MWUI_ACT_NONE, 0, 0};
    pthread_mutex_lock(&g_lock);
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    int n = 0;
    float scale = 0.0f;
    bool words_up = true;
    const bool ok = g_have && solve_scene(&g_scene, g_target_w, g_target_h, boxes, &n, &scale, &words_up, true) == 1;
    if (ok) {
        if (g_nav.focus == 0)
            mwui_nav_init(&g_nav, boxes, n);
        const MwuiAction action = mwui_nav_input(&g_nav, boxes, n, input, x, y);
        if (out)
            *out = action;
    }
    pthread_mutex_unlock(&g_lock);
    return ok;
}
/**
 * The monotonic clock in milliseconds.
 * @return the value
 */
static long long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
}
/**
 * The scene draws nothing for UI_SCENE_WHOOSH_HOLD_MS after a note.
 */
void UI_SceneWhooshNote(void)
{
    pthread_mutex_lock(&g_lock);
    g_whoosh_until = now_ms() + UI_SCENE_WHOOSH_HOLD_MS;
    pthread_mutex_unlock(&g_lock);
}
/**
 * The scene draws again at once.
 */
void UI_SceneWhooshClear(void)
{
    pthread_mutex_lock(&g_lock);
    g_whoosh_until = 0;
    pthread_mutex_unlock(&g_lock);
}
/**
 * Returns the id of the row under a point given as window fractions, 0 for none. Changes nothing.
 * @param window_x the window x
 * @param window_y the window y
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_SceneHitAt(float window_x, float window_y)
{
    pthread_mutex_lock(&g_lock);
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    int n = 0;
    float scale = 0.0f;
    bool words_up = true;
    int id = 0;
    if (g_have && g_target_w > 0.0f &&
        solve_scene(&g_scene, g_target_w, g_target_h, boxes, &n, &scale, &words_up, true) == 1)
        id = mwui_hit(boxes, n, window_x * g_target_w, window_y * g_target_h);
    pthread_mutex_unlock(&g_lock);
    return id;
}
/**
 * Writes the left and right edge of the track of slider row id as fractions of the window width.
 * @param id the id
 * @param x0 the x0
 * @param x1 the x1
 * @return true on success, false otherwise
 */
bool UI_SceneTrack(int id, float *x0, float *x1)
{
    pthread_mutex_lock(&g_lock);
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    int n = 0;
    float scale = 0.0f;
    bool words_up = true;
    bool found = false;
    if (g_have && g_target_w > 0.0f &&
        solve_scene(&g_scene, g_target_w, g_target_h, boxes, &n, &scale, &words_up, true) == 1) {
        for (int i = 0; i < n && !found; ++i) {
            if (boxes[i].node->kind != MWUI_SLIDER || boxes[i].node->id != id)
                continue;
            const float right = boxes[i].rect.x1 - g_scene.theme->spacing.pad * scale;
            const float left = right - g_scene.theme->spacing.slider_w * scale;
            if (x0)
                *x0 = left / g_target_w;
            if (x1)
                *x1 = right / g_target_w;
            found = true;
        }
    }
    pthread_mutex_unlock(&g_lock);
    return found;
}
/**
 * Returns the id of the focused button or slider, 0 for none.
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_SceneFocus(void)
{
    pthread_mutex_lock(&g_lock);
    const int focus = g_have ? g_nav.focus : 0;
    pthread_mutex_unlock(&g_lock);
    return focus;
}
/**
 * Stores the width and height fractions the next emit draws at.
 * @param open_x the open x
 * @param open_y the open y
 */
void UI_SceneSetOpen(float open_x, float open_y)
{
    pthread_mutex_lock(&g_lock);
    if (g_have && g_scene.animated) {
        g_scene.open_x = open_x;
        g_scene.open_y = open_y;
    }
    pthread_mutex_unlock(&g_lock);
}
/**
 * Returns true while a scene is up.
 * @return true on success, false otherwise
 */
bool UI_SceneActive(void)
{
    pthread_mutex_lock(&g_lock);
    const bool have = g_have;
    pthread_mutex_unlock(&g_lock);
    return have;
}
/**
 * Splits a double into the tiles of one cell along an axis.
 * @return the tile count, at least 1
 * @param span the span
 * @param step the step
 */
static size_t tiles_of(float span, float step)
{
    if (!(step > 0.0f) || !(span > 0.0f))
        return 1;
    const float n = span / step - 1e-3f;
    size_t count = n > 0.0f ? (size_t)n : 0;
    if ((float)count < n)
        ++count;
    return count > 0 ? count : 1;
}
/**
 * Draws one cell of a skin, tiled along the axes the skin repeats.
 * @return a MoTechStatus
 * @param r the r
 * @param image the image
 * @param dst the dst
 * @param src the src
 * @param tile_x the tile x
 * @param tile_y the tile y
 * @param texel_px the texel px
 */
static int draw_cell(const MoTechRendererApi *r, const MoTechImage *image, MoTechRect dst, MoTechRect src,
                     bool tile_x, bool tile_y, float texel_px)
{
    const float step_x = src.w * texel_px, step_y = src.h * texel_px;
    const size_t nx = tile_x ? tiles_of(dst.w, step_x) : 1;
    const size_t ny = tile_y ? tiles_of(dst.h, step_y) : 1;
    for (size_t j = 0; j < ny; ++j) {
        for (size_t i = 0; i < nx; ++i) {
            MoTechQuad q = {.dst = dst, .src = src, .image = image, .color = {255, 255, 255, 255}};
            if (tile_x) {
                q.dst.x = dst.x + (float)i * step_x;
                q.dst.w = fminf(step_x, dst.x + dst.w - q.dst.x);
                q.src.w = q.dst.w / texel_px;
            }
            if (tile_y) {
                q.dst.y = dst.y + (float)j * step_y;
                q.dst.h = fminf(step_y, dst.y + dst.h - q.dst.y);
                q.src.h = q.dst.h / texel_px;
            }
            const int status = r->draw_quad(r->self, &q);
            if (status != MOTECH_OK)
                return status;
        }
    }
    return MOTECH_OK;
}
/**
 * Draws a skin into a rectangle.
 *           motech_ui_nine_slice and drawn cell by cell.
 * @return a MoTechStatus
 * @param assets the assets
 * @param r the r
 * @param theme the theme
 * @param skin the skin
 * @param box the box
 * @param scale the scale
 * @behavior A plain skin is one draw_9slice. A skin that tiles its edges or leaves its centre open is cut with
 */
static int draw_skin(const UI_Assets *assets, const MoTechRendererApi *r, const MwuiTheme *theme, MwuiSkin skin,
                     MwuiRect box, float scale)
{
    const MwuiSkinSpec *spec = mwui_theme_skin(theme, skin);
    const MoTechImage *image = UI_AssetsSkin(assets, skin);
    if (!spec || !image)
        return MOTECH_ERR_NOT_FOUND;
    const float texel_px = mwui_skin_texel(spec) * scale;
    const MoTechRect dst = {box.x0, box.y0, box.x1 - box.x0, box.y1 - box.y0};
    const MoTechInsets src_ins = {(float)spec->inset_left, (float)spec->inset_top, (float)spec->inset_right,
                                  (float)spec->inset_bottom};
    const MoTechInsets dst_ins = {src_ins.left * texel_px, src_ins.top * texel_px, src_ins.right * texel_px,
                                  src_ins.bottom * texel_px};
    if (spec->tile == 0 && skin != MWUI_SKIN_SIDEBAR) {
        const MoTech9Slice slice = {.dst = dst, .dst_border = dst_ins, .image = image, .src_border = src_ins,
                                    .color = {255, 255, 255, 255}};
        return r->draw_9slice(r->self, &slice);
    }
    MoTechRect dcell[9], scell[9];
    motech_ui_nine_slice(dst, dst_ins, dcell);
    motech_ui_nine_slice((MoTechRect){0.0f, 0.0f, (float)image->width, (float)image->height}, src_ins, scell);
    for (int c = 0; c < 9; ++c) {
        if (!(dcell[c].w > 0.0f) || !(dcell[c].h > 0.0f) || !(scell[c].w > 0.0f) || !(scell[c].h > 0.0f))
            continue;
        if (skin == MWUI_SKIN_SIDEBAR && c == 4) /* the sidebar frames live portraits: its centre stays open */
            continue;
        const bool edges = ((unsigned)spec->tile & (unsigned)MWUI_TILE_EDGES) != 0;
        const bool tile_x = (edges && (c == 1 || c == 7)) || (((unsigned)spec->tile & (unsigned)MWUI_TILE_CENTRE_X) && c == 4);
        const bool tile_y = (edges && (c == 3 || c == 5)) || (((unsigned)spec->tile & (unsigned)MWUI_TILE_CENTRE_Y) && c == 4);
        const int status = draw_cell(r, image, dcell[c], scell[c], tile_x, tile_y, texel_px);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}
/**
 * Splits an 0xAARRGGBB color into a MoTechColor.
 * @param argb the argb
 * @return the value
 */
static MoTechColor color_of(uint32_t argb)
{
    return (MoTechColor){(uint8_t)(argb >> 16), (uint8_t)(argb >> 8), (uint8_t)argb, (uint8_t)(argb >> 24)};
}
/**
 * Draws the backdrop layers of a scene over the whole target.
 * @return a MoTechStatus
 * @param assets the assets
 * @param r the r
 * @param theme the theme
 * @param backdrop the backdrop
 * @param target_w the target w
 * @param target_h the target h
 * @param scale the scale
 */
static int draw_backdrop(const UI_Assets *assets, const MoTechRendererApi *r, const MwuiTheme *theme, int backdrop,
                         float target_w, float target_h, float scale)
{
    const MwuiRect whole = {0.0f, 0.0f, target_w, target_h};
    int status = MOTECH_OK;
    if (backdrop == UI_BACKDROP_LOADOUT)
        status = draw_skin(assets, r, theme, MWUI_SKIN_BACKDROP, whole, scale);
    if (status == MOTECH_OK && backdrop != UI_BACKDROP_NONE)
        status = draw_skin(assets, r, theme, MWUI_SKIN_SCANLINES, whole, scale);
    if (status == MOTECH_OK && backdrop == UI_BACKDROP_LOADOUT)
        status = draw_skin(assets, r, theme, MWUI_SKIN_FRAME_INSET, whole, scale);
    return status;
}
/**
 * Draws the track and the fill of every slider row.
 * @return a MoTechStatus
 * @param assets the assets
 * @param r the r
 * @param scene the scene
 * @param boxes the boxes
 * @param n the n
 * @param scale the scale
 */
static int draw_bars(const UI_Assets *assets, const MoTechRendererApi *r, const UI_Scene *scene, const MwuiBox *boxes,
                     int n, float scale)
{
    if (!scene->level)
        return MOTECH_OK;
    const float pad = scene->theme->spacing.pad * scale;
    const float track_w = scene->theme->spacing.slider_w * scale;
    for (int i = 0; i < n; ++i) {
        if (boxes[i].node->kind != MWUI_SLIDER)
            continue;
        float level = scene->level(scene->user, boxes[i].node->id);
        level = level < 0.0f ? 0.0f : level > 1.0f ? 1.0f : level;
        const float bar_h = scene->theme->spacing.row_h * scale * 0.5f;
        const float x1 = boxes[i].rect.x1 - pad, x0 = x1 - track_w;
        const float y0 = (boxes[i].rect.y0 + boxes[i].rect.y1 - bar_h) * 0.5f;
        if (!(x1 > x0))
            continue;
        int status = draw_skin(assets, r, scene->theme, MWUI_SKIN_SLIDER_TRACK, (MwuiRect){x0, y0, x1, y0 + bar_h}, scale);
        if (status == MOTECH_OK && level > 0.0f)
            status = draw_skin(assets, r, scene->theme, MWUI_SKIN_SLIDER_FILL,
                               (MwuiRect){x0, y0, x0 + track_w * level, y0 + bar_h}, scale);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}
/**
 * Draws the words of every row.
 * @return a MoTechStatus, MOTECH_ERR_NOT_FOUND for a text key with no words
 * @param assets the assets
 * @param r the r
 * @param scene the scene
 * @param boxes the boxes
 * @param n the n
 * @param scale the scale
 */
static int draw_words(const UI_Assets *assets, const MoTechRendererApi *r, const UI_Scene *scene, const MwuiBox *boxes,
                      int n, float scale)
{
    const float pad = scene->theme->spacing.pad * scale;
    const float track_w = scene->theme->spacing.slider_w * scale;
    for (int i = 0; i < n; ++i) {
        const MwuiNode *node = boxes[i].node;
        const bool row = node->kind == MWUI_CHOICE || node->kind == MWUI_SLIDER;
        const MwuiRect rc = boxes[i].rect;
        const float x_left = row ? rc.x0 + pad : rc.x0, x_right = row ? rc.x1 - pad : rc.x1;
        const float mid = row ? rc.x0 + (rc.x1 - rc.x0) * 0.55f : x_right;
        const MoTechColor color = color_of(scene->theme->color[node->disabled ? MWUI_COLOR_TEXT_DISABLED
                                                              : node->id != 0 && node->id == scene->focus_id
                                                                  ? MWUI_COLOR_TEXT_FOCUS
                                                                  : MWUI_COLOR_TEXT]);
        for (int part = 0; part < 2; ++part) {
            const char *key = part == 0 ? node->text_key : node->value_key;
            if (!key)
                continue;
            const char *line = scene->text(scene->user, key);
            if (!line)
                return MOTECH_ERR_NOT_FOUND;
            UI_TextBox box;
            UI_TextAlign align;
            if (part == 0) {
                box = (UI_TextBox){x_left, rc.y0, row ? mid : x_right, rc.y1};
                align = !row && (node->kind == MWUI_LABEL || node->kind == MWUI_BUTTON || node->kind == MWUI_TABS)
                            ? UI_TEXT_CENTRE
                            : UI_TEXT_LEFT;
            } else if (node->kind == MWUI_SLIDER) { /* the level reads on its bar, centred on the track */
                box = (UI_TextBox){x_right - track_w, rc.y0, x_right, rc.y1};
                align = UI_TEXT_CENTRE;
            } else {
                box = (UI_TextBox){mid, rc.y0, x_right, rc.y1};
                align = UI_TEXT_RIGHT;
            }
            const int status = UI_TextEmit(UI_AssetsFont(assets), r, line, box, align, color);
            if (status != MOTECH_OK)
                return status;
        }
    }
    return MOTECH_OK;
}
/**
 * Draws the scene: the backdrop, the skins, the slider bars and the words, through the renderer table, inside a
 * begin_frame and end_frame the caller owns. No scene, or a held whoosh, draws nothing and is not an error.
 * @param assets the assets
 * @param renderer the renderer
 * @param target_w the target w
 * @param target_h the target h
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_SceneEmit(const UI_Assets *assets, const MoTechRendererApi *renderer, float target_w, float target_h)
{
    if (!assets || !renderer || !motech_renderer_api_complete(renderer) || !(target_w > 0.0f) || !(target_h > 0.0f))
        return MOTECH_ERR_INVALID;
    UI_Scene scene;
    pthread_mutex_lock(&g_lock);
    const bool have = g_have;
    scene = g_scene;
    scene.focus_id = g_nav.focus;
    g_target_w = target_w;
    g_target_h = target_h;
    const bool sweeping = g_whoosh_until != 0 && now_ms() < g_whoosh_until;
    pthread_mutex_unlock(&g_lock);
    if (!have || sweeping)
        return MOTECH_OK;
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    int n = 0;
    float scale = 0.0f;
    bool words_up = true;
    const int solved = solve_scene(&scene, target_w, target_h, boxes, &n, &scale, &words_up, false);
    if (solved < 0)
        return MOTECH_ERR_CONTRACT;
    if (solved == 0)
        return MOTECH_OK;
    int status = draw_backdrop(assets, renderer, scene.theme, scene.backdrop, target_w, target_h, scale);
    for (int i = 0; status == MOTECH_OK && i < n; ++i) {
        MwuiSkin skin = mwui_node_skin(boxes[i].node);
        if (skin == MWUI_SKIN_BUTTON && scene.focus_id != 0 && boxes[i].node->id == scene.focus_id)
            skin = MWUI_SKIN_BUTTON_FOCUS;
        if (skin != MWUI_SKIN_NONE)
            status = draw_skin(assets, renderer, scene.theme, skin, boxes[i].rect, scale);
    }
    if (status == MOTECH_OK && words_up)
        status = draw_bars(assets, renderer, &scene, boxes, n, scale);
    if (status == MOTECH_OK && words_up)
        status = draw_words(assets, renderer, &scene, boxes, n, scale);
    return status;
}
/**
 * Emits the backdrop under, or the scanlines, inset frame and sidebar over, a game screen.
 * @param assets the assets
 * @param renderer the renderer
 * @param layers the layers
 * @param target_w the target w
 * @param target_h the target h
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_LayersEmit(const UI_Assets *assets, const MoTechRendererApi *renderer, const UI_Layers *layers, float target_w,
                  float target_h)
{
    if (!assets || !renderer || !layers || !motech_renderer_api_complete(renderer) || !(target_w > 0.0f) ||
        !(target_h > 0.0f) || !(layers->design_h > 0.0f))
        return MOTECH_ERR_INVALID;
    const MwuiTheme *theme = mwui_theme_shared();
    const float scale = target_h / layers->design_h;
    const MwuiRect whole = {0.0f, 0.0f, target_w, target_h};
    int status = MOTECH_OK;
    if (layers->part == UI_LAYER_UNDER && layers->backdrop == UI_BACKDROP_LOADOUT)
        status = draw_skin(assets, renderer, theme, MWUI_SKIN_BACKDROP, whole, scale);
    if (layers->part == UI_LAYER_OVER) {
        if (layers->backdrop != UI_BACKDROP_NONE)
            status = draw_skin(assets, renderer, theme, MWUI_SKIN_SCANLINES, whole, scale);
        if (status == MOTECH_OK && layers->backdrop == UI_BACKDROP_LOADOUT)
            status = draw_skin(assets, renderer, theme, MWUI_SKIN_FRAME_INSET, whole, scale);
        if (status == MOTECH_OK && layers->sidebar[2] > layers->sidebar[0] && layers->sidebar[3] > layers->sidebar[1])
            status = draw_skin(assets, renderer, theme, MWUI_SKIN_SIDEBAR,
                               (MwuiRect){layers->sidebar[0], layers->sidebar[1], layers->sidebar[2], layers->sidebar[3]},
                               scale);
    }
    return status;
}
