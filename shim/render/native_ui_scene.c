/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The one declarative menu the game mod has up. See native_ui_scene.h. */
#include "native_ui_scene.h"
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static N64cUiScene g_scene;
static bool g_have;
static MwuiNav g_nav;            /* the focus of the scene, moved by n64c_native_ui_scene_input */
static float g_target_w, g_target_h; /* the target of the last emit, which the input solves the tree for */

/* Solves the scene for a target: centred at the one scale that fits its design size, at the open fractions an animated
 * scene has. Answers 1 for a solved tree, 0 for an animated scene with no extent and -1 for a tree that does not solve. */
static int solve_scene(const N64cUiScene *scene, float target_w, float target_h, MwuiBox *boxes, int *count,
                       float *scale_out, bool *words_up, bool at_full_size) {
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
    const int n = mwui_layout(scene->root, scene->theme, (MwuiRect){x, y, x + w, y + h}, scale, boxes,
                              N64C_UI_SCENE_MAX_BOXES);
    if (n < 0)
        return -1;
    *count = n;
    *scale_out = scale;
    return 1;
}

bool n64c_native_ui_scene_set(const N64cUiScene *scene) {
    if (!scene || !scene->root || !scene->theme || !scene->skin_pixels || !scene->text || !(scene->design_w > 0.0f) ||
        !(scene->design_h > 0.0f))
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

void n64c_native_ui_scene_clear(void) {
    pthread_mutex_lock(&g_lock);
    g_have = false;
    memset(&g_scene, 0, sizeof g_scene);
    g_nav.focus = 0;
    pthread_mutex_unlock(&g_lock);
}

bool n64c_native_ui_scene_input_at(MwuiInput input, float window_x, float window_y, MwuiAction *out) {
    pthread_mutex_lock(&g_lock);
    const float x = window_x * g_target_w, y = window_y * g_target_h;
    pthread_mutex_unlock(&g_lock);
    return n64c_native_ui_scene_input(input, x, y, out);
}

bool n64c_native_ui_scene_input(MwuiInput input, float x, float y, MwuiAction *out) {
    MwuiAction none = {MWUI_ACT_NONE, 0, 0};
    if (out)
        *out = none;
    pthread_mutex_lock(&g_lock);
    MwuiBox boxes[N64C_UI_SCENE_MAX_BOXES];
    int n = 0;
    float scale = 0.0f;
    bool words_up = true;
    /* An input meets the tree at its full size: a panel still opening takes a press as one that stands does. */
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

int n64c_native_ui_scene_focus(void) {
    pthread_mutex_lock(&g_lock);
    const int focus = g_have ? g_nav.focus : 0;
    pthread_mutex_unlock(&g_lock);
    return focus;
}

void n64c_native_ui_scene_set_open(float open_x, float open_y) {
    pthread_mutex_lock(&g_lock);
    if (g_have && g_scene.animated) {
        g_scene.open_x = open_x;
        g_scene.open_y = open_y;
    }
    pthread_mutex_unlock(&g_lock);
}

bool n64c_native_ui_scene_active(void) {
    pthread_mutex_lock(&g_lock);
    const bool have = g_have;
    pthread_mutex_unlock(&g_lock);
    return have;
}

struct N64cUiSceneDraw {
    R_MaterialHandle skin[MWUI_SKIN_COUNT];
    bool built[MWUI_SKIN_COUNT];
    uint64_t epoch;
    bool have_epoch;
    N64cUiText *text;
    const N64cUiScene *scene; /* the copy under emit */
};

N64cUiSceneDraw *n64c_native_ui_scene_open(void) {
    N64cUiSceneDraw *draw = calloc(1, sizeof *draw);
    if (draw) {
        draw->text = n64c_native_ui_text_open();
        if (!draw->text) {
            free(draw);
            return NULL;
        }
    }
    return draw;
}

void n64c_native_ui_scene_close(N64cUiSceneDraw *draw) {
    if (draw)
        n64c_native_ui_text_close(draw->text);
    free(draw);
}

static R_MaterialHandle skin_of(N64cUiSceneDraw *draw, MwuiSkin skin, int *w, int *h) {
    const MwuiSkinSpec *spec = mwui_theme_skin(draw->scene->theme, skin);
    if (!spec)
        return R_MATERIAL_NONE;
    *w = spec->width;
    *h = spec->height;
    if (draw->built[skin])
        return draw->skin[skin];
    const size_t bytes = (size_t)spec->width * (size_t)spec->height * 4u;
    uint8_t *rgba = bytes ? malloc(bytes) : NULL;
    R_MaterialHandle material = R_MATERIAL_NONE;
    if (rgba && draw->scene->skin_pixels(draw->scene->user, skin, rgba, bytes) == bytes) {
        const R_TextureHandle tex = R_RegisterTexture((uint32_t)spec->width, (uint32_t)spec->height, rgba);
        if (tex != R_TEXTURE_NONE) {
            R_MaterialDef def = R_MaterialDefault(tex);
            def.state.depth_test = false;
            def.state.depth_write = false;
            def.state.blend_mode = R_BLEND_ALPHA;
            def.state.sampler.wrap_u = R_WRAP_CLAMP;
            def.state.sampler.wrap_v = R_WRAP_CLAMP;
            def.state.sampler.filter = R_FILTER_NEAREST;
            material = R_RegisterMaterial(&def);
        }
    }
    free(rgba);
    draw->skin[skin] = material;
    draw->built[skin] = material != R_MATERIAL_NONE; /* a skin that failed is tried again next frame */
    return material;
}

static R_MaterialHandle skin_callback(void *user, MwuiSkin skin, int *w, int *h) {
    return skin_of(user, skin, w, h);
}

static void argb_to_rgba(uint32_t argb, float rgba[4]) {
    rgba[0] = (float)((argb >> 16) & 0xFFu) / 255.0f;
    rgba[1] = (float)((argb >> 8) & 0xFFu) / 255.0f;
    rgba[2] = (float)(argb & 0xFFu) / 255.0f;
    rgba[3] = (float)(argb >> 24) / 255.0f;
}

bool n64c_native_ui_scene_emit(N64cUiSceneDraw *draw, float target_w, float target_h, N64cUiSink sink, void *user,
                               int *skipped) {
    if (skipped)
        *skipped = 0;
    if (!draw || !sink || !(target_w > 0.0f) || !(target_h > 0.0f))
        return false;
    N64cUiScene scene;
    pthread_mutex_lock(&g_lock);
    const bool have = g_have;
    scene = g_scene;
    scene.focus_id = g_nav.focus; /* the engine's own focus, which the input moves */
    g_target_w = target_w;
    g_target_h = target_h;
    pthread_mutex_unlock(&g_lock);
    if (!have)
        return true;
    const uint64_t epoch = R_RegistryEpoch();
    if (!draw->have_epoch || draw->epoch != epoch) {
        draw->have_epoch = true;
        draw->epoch = epoch;
        memset(draw->built, 0, sizeof draw->built);
    }
    draw->scene = &scene;
    MwuiBox boxes[N64C_UI_SCENE_MAX_BOXES];
    int n = 0;
    float scale = 0.0f;
    bool words_up = true;
    const int solved = solve_scene(&scene, target_w, target_h, boxes, &n, &scale, &words_up, false);
    if (solved < 0)
        return false;
    if (solved == 0)
        return true; /* the panel has no extent yet or any more: nothing to draw */
    int skins_skipped = 0;
    bool ok = n64c_native_ui_mesh_emit(boxes, n, scene.theme, scale, scene.focus_id, target_w, target_h, skin_callback,
                                       draw, sink, user, &skins_skipped);
    int words_skipped = 0;
    for (int i = 0; ok && words_up && i < n; ++i) {
        const MwuiNode *node = boxes[i].node;
        if (!node->text_key)
            continue;
        const char *line = scene.text(scene.user, node->text_key);
        if (!line) {
            ++words_skipped;
            continue;
        }
        float color[4];
        argb_to_rgba(scene.theme->color[node->id != 0 && node->id == scene.focus_id ? MWUI_COLOR_TEXT_FOCUS
                                                                                    : MWUI_COLOR_TEXT],
                     color);
        const N64cUiTextBox box = {boxes[i].rect.x0, boxes[i].rect.y0, boxes[i].rect.x1, boxes[i].rect.y1};
        int missing = 0;
        ok = n64c_native_ui_text_emit(draw->text, line, box, node->kind == MWUI_LABEL, color, scene.language,
                                      target_w, target_h, sink, user, &missing);
        words_skipped += missing;
    }
    draw->scene = NULL;
    if (skipped)
        *skipped = skins_skipped + words_skipped;
    return ok;
}
