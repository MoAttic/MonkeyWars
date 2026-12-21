/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The one declarative menu the game mod has up. See native_ui_scene.h. */
#include "native_ui_scene.h"
#include "ui/mwui_skin.h"
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static long long g_whoosh_until; /* while the clock is before this the game's whoosh sweep is on screen: the scene waits */
static NativeUiScene g_scene;
static bool g_have;
static MwuiNav g_nav;            /* the focus of the scene, moved by native_ui_scene_input */
static float g_target_w, g_target_h; /* the target of the last emit, which the input solves the tree for */

/* Solves the scene for a target: centred at the one scale that fits its design size, at the open fractions an animated
 * scene has. Answers 1 for a solved tree, 0 for an animated scene with no extent and -1 for a tree that does not solve. */
static int solve_scene(const NativeUiScene *scene, float target_w, float target_h, MwuiBox *boxes, int *count,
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
                              NATIVE_UI_SCENE_MAX_BOXES);
    if (n < 0)
        return -1;
    *count = n;
    *scale_out = scale;
    return 1;
}

bool native_ui_scene_set(const NativeUiScene *scene) {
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

void native_ui_scene_clear(void) {
    pthread_mutex_lock(&g_lock);
    g_have = false;
    memset(&g_scene, 0, sizeof g_scene);
    g_nav.focus = 0;
    pthread_mutex_unlock(&g_lock);
}

bool native_ui_scene_input_at(MwuiInput input, float window_x, float window_y, MwuiAction *out) {
    pthread_mutex_lock(&g_lock);
    const float x = window_x * g_target_w, y = window_y * g_target_h;
    pthread_mutex_unlock(&g_lock);
    return native_ui_scene_input(input, x, y, out);
}

bool native_ui_scene_input(MwuiInput input, float x, float y, MwuiAction *out) {
    MwuiAction none = {MWUI_ACT_NONE, 0, 0};
    if (out)
        *out = none;
    pthread_mutex_lock(&g_lock);
    MwuiBox boxes[NATIVE_UI_SCENE_MAX_BOXES];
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

static long long now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000ll + ts.tv_nsec / 1000000ll;
}

void native_ui_scene_whoosh_note(void) {
    pthread_mutex_lock(&g_lock);
    g_whoosh_until = now_ms() + NATIVE_UI_WHOOSH_HOLD_MS;
    pthread_mutex_unlock(&g_lock);
}

void native_ui_scene_whoosh_clear(void) {
    pthread_mutex_lock(&g_lock);
    g_whoosh_until = 0;
    pthread_mutex_unlock(&g_lock);
}

int native_ui_scene_hit_at(float window_x, float window_y) {
    pthread_mutex_lock(&g_lock);
    MwuiBox boxes[NATIVE_UI_SCENE_MAX_BOXES];
    int n = 0;
    float scale = 0.0f;
    bool words_up = true;
    int id = 0;
    if (g_have && g_target_w > 0.0f && solve_scene(&g_scene, g_target_w, g_target_h, boxes, &n, &scale, &words_up, true) == 1)
        id = mwui_hit(boxes, n, window_x * g_target_w, window_y * g_target_h);
    pthread_mutex_unlock(&g_lock);
    return id;
}

bool native_ui_scene_track(int id, float *x0, float *x1) {
    pthread_mutex_lock(&g_lock);
    MwuiBox boxes[NATIVE_UI_SCENE_MAX_BOXES];
    int n = 0;
    float scale = 0.0f;
    bool words_up = true;
    bool found = false;
    if (g_have && g_target_w > 0.0f && solve_scene(&g_scene, g_target_w, g_target_h, boxes, &n, &scale, &words_up, true) == 1) {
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

int native_ui_scene_focus(void) {
    pthread_mutex_lock(&g_lock);
    const int focus = g_have ? g_nav.focus : 0;
    pthread_mutex_unlock(&g_lock);
    return focus;
}

void native_ui_scene_set_open(float open_x, float open_y) {
    pthread_mutex_lock(&g_lock);
    if (g_have && g_scene.animated) {
        g_scene.open_x = open_x;
        g_scene.open_y = open_y;
    }
    pthread_mutex_unlock(&g_lock);
}

bool native_ui_scene_active(void) {
    pthread_mutex_lock(&g_lock);
    const bool have = g_have;
    pthread_mutex_unlock(&g_lock);
    return have;
}

struct NativeUiSceneDraw {
    R_MaterialHandle skin[MWUI_SKIN_COUNT];
    bool built[MWUI_SKIN_COUNT];
    uint64_t epoch;
    bool have_epoch;
    NativeUiText *text;
    const NativeUiScene *scene; /* the copy under emit */
};

NativeUiSceneDraw *native_ui_scene_open(void) {
    NativeUiSceneDraw *draw = calloc(1, sizeof *draw);
    if (draw) {
        draw->text = native_ui_text_open();
        if (!draw->text) {
            free(draw);
            return NULL;
        }
    }
    return draw;
}

void native_ui_scene_close(NativeUiSceneDraw *draw) {
    if (draw)
        native_ui_text_close(draw->text);
    free(draw);
}

static R_MaterialHandle skin_of(NativeUiSceneDraw *draw, MwuiSkin skin, int *w, int *h) {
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

bool native_ui_scene_emit(NativeUiSceneDraw *draw, float target_w, float target_h, NativeUiSink sink, void *user,
                               int *skipped) {
    if (skipped)
        *skipped = 0;
    if (!draw || !sink || !(target_w > 0.0f) || !(target_h > 0.0f))
        return false;
    NativeUiScene scene;
    pthread_mutex_lock(&g_lock);
    const bool have = g_have;
    scene = g_scene;
    scene.focus_id = g_nav.focus; /* the engine's own focus, which the input moves */
    g_target_w = target_w;
    g_target_h = target_h;
    const bool sweeping = g_whoosh_until != 0 && now_ms() < g_whoosh_until;
    pthread_mutex_unlock(&g_lock);
    if (!have || sweeping)
        return true; /* the sweep of image 103 is drawn in the game's list and the scene lies over it, so it draws after */
    const uint64_t epoch = R_RegistryEpoch();
    if (!draw->have_epoch || draw->epoch != epoch) {
        draw->have_epoch = true;
        draw->epoch = epoch;
        memset(draw->built, 0, sizeof draw->built);
    }
    draw->scene = &scene;
    MwuiBox boxes[NATIVE_UI_SCENE_MAX_BOXES];
    int n = 0;
    float scale = 0.0f;
    bool words_up = true;
    const int solved = solve_scene(&scene, target_w, target_h, boxes, &n, &scale, &words_up, false);
    if (solved < 0)
        return false;
    if (solved == 0)
        return true; /* the panel has no extent yet or any more: nothing to draw */
    int skins_skipped = 0;
    bool ok = true;
    if (scene.backdrop != NATIVE_UI_BACKDROP_NONE) {
        /* The whole target, not the 4:3 design: the backdrop and the scanlines are full bleed on a 16 by 9 window. */
        static const MwuiNode k_back = {.kind = MWUI_SPACER, .skin = MWUI_SKIN_BACKDROP};
        static const MwuiNode k_lines = {.kind = MWUI_SPACER, .skin = MWUI_SKIN_SCANLINES};
        static const MwuiNode k_inset = {.kind = MWUI_SPACER, .skin = MWUI_SKIN_FRAME_INSET};
        const MwuiRect whole = {0.0f, 0.0f, target_w, target_h};
        MwuiBox layers[3];
        int l = 0;
        if (scene.backdrop == NATIVE_UI_BACKDROP_LOADOUT)
            layers[l++] = (MwuiBox){&k_back, whole, 0, 0};
        layers[l++] = (MwuiBox){&k_lines, whole, 0, 0};
        if (scene.backdrop == NATIVE_UI_BACKDROP_LOADOUT)
            layers[l++] = (MwuiBox){&k_inset, whole, 0, 0};
        int layers_skipped = 0;
        ok = native_ui_mesh_emit(layers, l, scene.theme, scale, 0, target_w, target_h, skin_callback, draw, sink, user,
                                 &layers_skipped);
        skins_skipped += layers_skipped;
    }
    int tree_skipped = 0;
    ok = ok && native_ui_mesh_emit(boxes, n, scene.theme, scale, scene.focus_id, target_w, target_h, skin_callback,
                                   draw, sink, user, &tree_skipped);
    skins_skipped += tree_skipped;
    const float pad = scene.theme->spacing.pad * scale;
    const float track_w = scene.theme->spacing.slider_w * scale;
    /* The track of a slider row and the fill of the share its level says, in the right of the row. */
    static const MwuiNode k_track = {.kind = MWUI_SPACER, .skin = MWUI_SKIN_SLIDER_TRACK};
    static const MwuiNode k_fill = {.kind = MWUI_SPACER, .skin = MWUI_SKIN_SLIDER_FILL};
    if (ok && words_up && scene.level) {
        MwuiBox bars[2 * NATIVE_UI_SCENE_MAX_BOXES];
        int m = 0;
        for (int i = 0; i < n; ++i) {
            if (boxes[i].node->kind != MWUI_SLIDER)
                continue;
            float level = scene.level(scene.user, boxes[i].node->id);
            level = level < 0.0f ? 0.0f : level > 1.0f ? 1.0f : level;
            const float bar_h = fmaxf(2.0f, scene.theme->spacing.row_h * scale * 0.5f);
            const float x1 = boxes[i].rect.x1 - pad, x0 = x1 - track_w;
            const float y0 = (boxes[i].rect.y0 + boxes[i].rect.y1 - bar_h) * 0.5f;
            if (!(x1 > x0) || m + 2 > 2 * NATIVE_UI_SCENE_MAX_BOXES)
                continue;
            bars[m++] = (MwuiBox){&k_track, {x0, y0, x1, y0 + bar_h}, boxes[i].depth + 1, 0};
            if (level > 0.0f)
                bars[m++] = (MwuiBox){&k_fill, {x0, y0, x0 + track_w * level, y0 + bar_h}, boxes[i].depth + 1, 0};
        }
        int bars_skipped = 0;
        ok = native_ui_mesh_emit(bars, m, scene.theme, scale, 0, target_w, target_h, skin_callback, draw, sink,
                                      user, &bars_skipped);
        skins_skipped += bars_skipped;
    }
    int words_skipped = 0;
    for (int i = 0; ok && words_up && i < n; ++i) {
        const MwuiNode *node = boxes[i].node;
        const bool row = node->kind == MWUI_CHOICE || node->kind == MWUI_SLIDER;
        const float rect[4] = {boxes[i].rect.x0, boxes[i].rect.y0, boxes[i].rect.x1, boxes[i].rect.y1};
        const float x_left = row ? rect[0] + pad : rect[0], x_right = row ? rect[2] - pad : rect[2];
        const float mid = row ? rect[0] + (rect[2] - rect[0]) * 0.55f : x_right;
        float color[4];
        argb_to_rgba(scene.theme->color[node->disabled ? MWUI_COLOR_TEXT_DISABLED
                                        : node->id != 0 && node->id == scene.focus_id ? MWUI_COLOR_TEXT_FOCUS
                                                                                      : MWUI_COLOR_TEXT],
                     color);
        for (int part = 0; part < 2; ++part) {
            const char *key = part == 0 ? node->text_key : node->value_key;
            if (!key)
                continue;
            const char *line = scene.text(scene.user, key);
            if (!line) {
                ++words_skipped;
                continue;
            }
            NativeUiTextBox box;
            int align;
            if (part == 0) { /* the caption: centred on a label or a button, left on a row that holds a value */
                box = (NativeUiTextBox){x_left, rect[1], row ? mid : x_right, rect[3]};
                align = !row && (node->kind == MWUI_LABEL || node->kind == MWUI_BUTTON || node->kind == MWUI_TABS)
                            ? NATIVE_UI_TEXT_CENTRE
                                                                                           : NATIVE_UI_TEXT_LEFT;
            } else { /* the value: ends at the right edge of the row, before the track of a slider */
                const float end = node->kind == MWUI_SLIDER ? x_right - track_w - pad : x_right;
                box = (NativeUiTextBox){mid, rect[1], end, rect[3]};
                align = NATIVE_UI_TEXT_RIGHT;
            }
            int missing = 0;
            ok = ok && native_ui_text_emit(draw->text, line, box, align, color, scene.language, target_w,
                                                target_h, sink, user, &missing);
            words_skipped += missing;
        }
    }
    draw->scene = NULL;
    if (skipped)
        *skipped = skins_skipped + words_skipped;
    return ok;
}

static size_t layer_pixels(void *user, MwuiSkin skin, uint8_t *rgba, size_t capacity) {
    (void)user;
    return mwui_skin_pixels(mwui_theme_shared(), skin, rgba, capacity);
}

bool native_ui_layers_emit(NativeUiSceneDraw *draw, const NativeUiLayers *layers, float target_w, float target_h,
                           NativeUiSink sink, void *user, int *skipped) {
    if (skipped)
        *skipped = 0;
    if (!draw || !layers || !sink || !(target_w > 0.0f) || !(target_h > 0.0f))
        return false;
    const NativeUiScene local = {.theme = mwui_theme_shared(), .skin_pixels = layer_pixels};
    draw->scene = &local;
    const uint64_t epoch = R_RegistryEpoch();
    if (!draw->have_epoch || draw->epoch != epoch) {
        draw->have_epoch = true;
        draw->epoch = epoch;
        memset(draw->built, 0, sizeof draw->built);
    }
    /* The texel is a design row of the 240 row page, as every menu skin is, so one scale covers every window shape. */
    const float scale = target_h / 240.0f;
    static const MwuiNode k_back = {.kind = MWUI_SPACER, .skin = MWUI_SKIN_BACKDROP};
    static const MwuiNode k_lines = {.kind = MWUI_SPACER, .skin = MWUI_SKIN_SCANLINES};
    static const MwuiNode k_inset = {.kind = MWUI_SPACER, .skin = MWUI_SKIN_FRAME_INSET};
    static const MwuiNode k_side = {.kind = MWUI_SPACER, .skin = MWUI_SKIN_SIDEBAR};
    const MwuiRect whole = {0.0f, 0.0f, target_w, target_h};
    MwuiBox boxes[4];
    int n = 0;
    if (layers->backdrop == NATIVE_UI_BACKDROP_LOADOUT && layers->part == NATIVE_UI_LAYER_UNDER)
        boxes[n++] = (MwuiBox){&k_back, whole, 0, 0};
    if (layers->part == NATIVE_UI_LAYER_OVER) {
        if (layers->backdrop != NATIVE_UI_BACKDROP_NONE)
            boxes[n++] = (MwuiBox){&k_lines, whole, 0, 0};
        if (layers->backdrop == NATIVE_UI_BACKDROP_LOADOUT)
            boxes[n++] = (MwuiBox){&k_inset, whole, 0, 0};
        if (layers->sidebar[2] > layers->sidebar[0] && layers->sidebar[3] > layers->sidebar[1])
            boxes[n++] = (MwuiBox){&k_side, {layers->sidebar[0], layers->sidebar[1], layers->sidebar[2], layers->sidebar[3]}, 0, 0};
    }
    int layer_skipped = 0;
    const bool ok = n == 0 || native_ui_mesh_emit(boxes, n, local.theme, scale, 0, target_w, target_h, skin_callback, draw,
                                                  sink, user, &layer_skipped);
    draw->scene = NULL;
    if (skipped)
        *skipped = layer_skipped;
    return ok;
}
