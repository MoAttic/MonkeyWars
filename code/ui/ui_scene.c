/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_scene.c
 * @brief The declarative menu: one scene per layer, lifecycle, input and emission through the renderer ABI.
 */
#define _POSIX_C_SOURCE 200809L
#include "ui_scene.h"

#include <math.h>
#include <pthread.h>
#include <string.h>

#include "motech/status.h"
#include "motech/viewport.h"
#include "menu_grade.h"
#include "steel_caps.h"

/**
 * One layer: its scene, whether it holds one, its focus, its lifecycle and the screen change queued behind its closing.
 * A queued change is the cartridge's own: the scene closes (MWUI_CLOSE_TICKS), holds (MWUI_SWITCH_HOLD_TICKS built
 * frames with no panel and the backdrop kept) and the next scene installs as a fresh opening (MWUI_OPEN_TICKS).
 */
typedef struct Layer {
    UI_Scene scene;
    bool have;
    MwuiNav nav;
    MwuiTransition tr;
    MwuiTransition before; /* the lifecycle one menu tick ago, which a render blends toward tr */
    UI_Scene next;         /* the scene that installs once the closing and the hold end */
    bool queued;           /* next is waiting behind the closing or the hold */
    bool holding;          /* the closing ended and the hold runs */
    int hold_left;         /* built frames of hold still to wait */
    int pending;           /* MWUI_EVENT_* bits raised since the last tick, reported by the next one */
} Layer;

/** What one emit draws a layer from, copied out of the locked state. */
typedef struct Frame {
    UI_Scene scene;
    MwuiTransition tr;
    bool have;
    bool holding;
} Frame;

/** The wallpaper keeps this share of the rock's height overflow above the window. */
static const float k_wallpaper_bias = 0.85f;
/** The menu ticks of one second of the focus pulse. */
enum { PULSE_TICKS = 60 };
/** The least share of its natural width a line may be given: below it the layout is wrong. */
static const float k_fit_floor = 0.25f;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static Layer g_layer[UI_LAYER_COUNT];
static float g_target_w, g_target_h;
static bool g_world_live;
static unsigned g_pulse_ticks;
static double g_phase = 1.0;

/**
 * Finds the topmost layer that holds a scene. The lock is held.
 * @return the layer, or -1 for none
 */
static int top_locked(void)
{
    for (int l = UI_LAYER_COUNT - 1; l >= 0; --l)
        if (g_layer[l].have)
            return l;
    return -1;
}

/**
 * Tells whether a scene can be set.
 * @param scene the scene
 * @return true for a scene with a tree, a theme, words, a backdrop in range and a design size
 */
static bool scene_valid(const UI_Scene *scene)
{
    return scene && scene->root && scene->theme && scene->text && scene->backdrop >= UI_BACKDROP_BLACK &&
           scene->backdrop < UI_BACKDROP_COUNT && scene->design_w > 0.0f && scene->design_h > 0.0f;
}

/** A span of menu grid cells, right and bottom exclusive. Cells are fractional: the art is measured to a tenth. */
typedef struct ConsoleCells {
    double left, top, right, bottom;
} ConsoleCells;

/*
 * The Machine Console Frame, measured on captures of the cartridge's own frame: the left rail from column 2 to 17.9, the
 * inner rail from 84.1 to 100, the strap opening from row 95 to 128.9, the lower opening from row 128.9 to the bottom rail
 * at 209.5, the right bar from column 272 to 282. These are grid cells, never pixels, and the only place the frame's shape
 * is written down. The right console of the wide frame mirrors the left one about the centre column.
 */
static const ConsoleCells k_console_frame = {2.0, 0.0, 282.0, UI_CONSOLE_ROWS};
static const ConsoleCells k_console_left = {2.0, 0.0, 100.0, UI_CONSOLE_ROWS};
static const ConsoleCells k_console_upper = {18.0, 12.0, 84.1, 95.0};
static const ConsoleCells k_console_strap = {2.0, 95.0, 100.0, 128.9};
static const ConsoleCells k_console_lower = {17.9, 128.9, 84.1, 209.5};
static const ConsoleCells k_console_bar = {272.0, 0.0, 282.0, UI_CONSOLE_ROWS};

/**
 * Mirrors a span of cells about the centre column.
 * @return the mirrored span
 * @param c the span
 */
static ConsoleCells console_mirror(ConsoleCells c)
{
    return (ConsoleCells){UI_CONSOLE_COLUMNS - c.right, c.top, UI_CONSOLE_COLUMNS - c.left, c.bottom};
}

/**
 * Gives the cells of a part of the frame.
 * @return true when this kind of frame has the part
 * @param wide true for the symmetric frame
 * @param part the part
 * @param out receives the cells
 */
static bool console_cells(bool wide, UI_ConsolePart part, ConsoleCells *out)
{
    switch (part) {
    case UI_CONSOLE_FRAME:
        *out = k_console_frame;
        return true;
    case UI_CONSOLE_LEFT:
        *out = k_console_left;
        return true;
    case UI_CONSOLE_RIGHT:
        *out = wide ? console_mirror(k_console_left) : k_console_bar;
        return true;
    case UI_CONSOLE_SCREEN:
        *out = (ConsoleCells){k_console_left.right, 0.0, wide ? console_mirror(k_console_left).left : k_console_bar.left,
                              UI_CONSOLE_ROWS};
        return true;
    case UI_CONSOLE_UPPER_BAY:
        *out = k_console_upper;
        return true;
    case UI_CONSOLE_STRAP:
        *out = k_console_strap;
        return true;
    case UI_CONSOLE_LOWER_BAY:
        *out = k_console_lower;
        return true;
    case UI_CONSOLE_RIGHT_UPPER_BAY:
        *out = console_mirror(k_console_upper);
        return wide;
    case UI_CONSOLE_RIGHT_STRAP:
        *out = console_mirror(k_console_strap);
        return wide;
    case UI_CONSOLE_RIGHT_LOWER_BAY:
        *out = console_mirror(k_console_lower);
        return wide;
    case UI_CONSOLE_PART_COUNT:
        break;
    }
    return false;
}

/**
 * Rounds one edge to the nearest pixel and holds it inside the target. Every edge of the frame goes through here, so two
 * boxes that share a cell edge share the pixel edge.
 * @return the edge in pixels
 * @param pixels the edge before rounding
 * @param limit the target extent on that axis
 */
static double console_edge(double pixels, double limit)
{
    return floor(fmin(fmax(pixels, 0.0), limit) + 0.5);
}

/**
 * Lays the grid over a target: the centred 4:3 rect of the target, the fit.
 * @return false for a target with no area or a size that is not finite
 * @param target_w the target width
 * @param target_h the target height
 * @param x receives the left of the fit
 * @param y receives the top of the fit
 * @param w receives the width of the fit
 * @param h receives the height of the fit
 */
static bool console_fit(float target_w, float target_h, double *x, double *y, double *w, double *h)
{
    if (!(target_w > 0.0f) || !(target_h > 0.0f) || !isfinite(target_w) || !isfinite(target_h))
        return false;
    const double unit = fmin((double)target_w / 4.0, (double)target_h / 3.0);
    *w = 4.0 * unit;
    *h = 3.0 * unit;
    *x = ((double)target_w - *w) * 0.5;
    *y = ((double)target_h - *h) * 0.5;
    return true;
}

bool UI_ConsoleBox(float target_w, float target_h, bool wide, UI_ConsolePart part, MwuiRect *out)
{
    ConsoleCells c;
    double fx, fy, fw, fh;
    if (!out || !console_cells(wide, part, &c) || !console_fit(target_w, target_h, &fx, &fy, &fw, &fh))
        return false;
    const double x0 = console_edge(fx + fw / UI_CONSOLE_COLUMNS * c.left, target_w);
    const double x1 = console_edge(fx + fw / UI_CONSOLE_COLUMNS * c.right, target_w);
    const double y0 = console_edge(fy + fh / UI_CONSOLE_ROWS * c.top, target_h);
    const double y1 = console_edge(fy + fh / UI_CONSOLE_ROWS * c.bottom, target_h);
    *out = (MwuiRect){(float)x0, (float)y0, (float)x1, (float)y1};
    return true;
}

/**
 * Tells whether a rectangle holds a pixel.
 * @param box the box
 * @return true for a box with area
 */
static bool has_area(MwuiRect box)
{
    return box.x1 > box.x0 && box.y1 > box.y0;
}

int UI_ConsoleSolve(const MwuiNode *root, const MwuiTheme *theme, float design_h, bool wide, float target_w,
                    float target_h, MwuiBox *boxes, int capacity, float *scale)
{
    static const UI_ConsolePart k_bays[] = {UI_CONSOLE_UPPER_BAY, UI_CONSOLE_LOWER_BAY, UI_CONSOLE_RIGHT_UPPER_BAY,
                                            UI_CONSOLE_RIGHT_LOWER_BAY};
    double fx, fy, fw, fh;
    MwuiRect screen;
    if (!root || !theme || !boxes || !scale || !(design_h > 0.0f) ||
        !console_fit(target_w, target_h, &fx, &fy, &fw, &fh) ||
        !UI_ConsoleBox(target_w, target_h, wide, UI_CONSOLE_SCREEN, &screen))
        return -1;
    const float unit = (float)fh / design_h;
    if (!has_area(screen)) { /* a target too small for a screen column lays out nothing */
        *scale = unit;
        return 0;
    }
    float w, h;
    if (!mwui_measure(root, theme, unit, &w, &h))
        return -1;
    const float room_w = screen.x1 - screen.x0, room_h = screen.y1 - screen.y0;
    if (root->kind == MWUI_PANEL) {
        w = mwui_panel_cross(root, theme, unit, w, room_w);
        h = fminf(h, room_h);
    } else {
        w = room_w;
        h = room_h;
    }
    const float x = screen.x0 + (room_w - w) * 0.5f, y = screen.y0 + (room_h - h) * 0.5f;
    const int n = mwui_layout(root, theme, (MwuiRect){x, y, x + w, y + h}, unit, boxes, capacity);
    if (n < 0)
        return -1;
    size_t bay = 0;
    for (int i = 0; i < n; ++i) {
        if (boxes[i].node->kind != MWUI_VIEWPORT)
            continue;
        const size_t bays = wide ? 4u : 2u;
        if (bay >= bays || !UI_ConsoleBox(target_w, target_h, wide, k_bays[bay], &boxes[i].rect))
            return -1;
        ++bay;
    }
    *scale = unit;
    return n;
}

/**
 * Solves the scene for a target at its full size, centred.
 * @return 1 for a solved tree, -1 for a tree that does not solve
 * @param scene the scene
 * @param target_w the target w
 * @param target_h the target h
 * @param boxes the boxes
 * @param count the count
 * @param scale_out the scale out
 */
static int solve_scene(const UI_Scene *scene, float target_w, float target_h, MwuiBox *boxes, int *count,
                       float *scale_out)
{
    if (scene->backdrop == UI_BACKDROP_CONSOLE || scene->backdrop == UI_BACKDROP_CONSOLE_WIDE) {
        const int laid = UI_ConsoleSolve(scene->root, scene->theme, scene->design_h,
                                         scene->backdrop == UI_BACKDROP_CONSOLE_WIDE, target_w, target_h, boxes,
                                         UI_SCENE_MAX_BOXES, scale_out);
        if (laid < 0)
            return -1;
        *count = laid;
        return 1;
    }
    /* The words of a cartridge page keep their size to its grid, which covers the centred 4:3 rectangle of the target. */
    const float scale = scene->root->kind == MWUI_PAGE
                            ? 3.0f * fminf(target_w / 4.0f, target_h / 3.0f) / scene->design_h
                            : fminf(target_w / scene->design_w, target_h / scene->design_h);
    float w, h;
    if (!mwui_measure(scene->root, scene->theme, scale, &w, &h))
        return -1;
    if (scene->root->kind == MWUI_PANEL) {
        w = mwui_panel_cross(scene->root, scene->theme, scale, w, target_w);
        h = fminf(h, target_h);
    } else {
        w = target_w;
        h = target_h;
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
 * Scales every outermost panel and what it holds about the panel's own centre.
 * @param boxes the solved boxes, parents before children
 * @param n the box count
 * @param open_x the width fraction
 * @param open_y the height fraction
 */
static void apply_open(MwuiBox *boxes, int n, float open_x, float open_y)
{
    int i = 0;
    while (i < n) {
        if (boxes[i].node->kind != MWUI_PANEL) {
            ++i;
            continue;
        }
        const int depth = boxes[i].depth;
        const float cx = (boxes[i].rect.x0 + boxes[i].rect.x1) * 0.5f;
        const float cy = (boxes[i].rect.y0 + boxes[i].rect.y1) * 0.5f;
        int j = i;
        do {
            boxes[j].rect.x0 = cx + (boxes[j].rect.x0 - cx) * open_x;
            boxes[j].rect.x1 = cx + (boxes[j].rect.x1 - cx) * open_x;
            boxes[j].rect.y0 = cy + (boxes[j].rect.y0 - cy) * open_y;
            boxes[j].rect.y1 = cy + (boxes[j].rect.y1 - cy) * open_y;
            ++j;
        } while (j < n && boxes[j].depth > depth);
        i = j;
    }
}

/**
 * Tells whether a layer takes no input: its scene closes, holds or waits for a queued change. The lock is held.
 * @param l the layer
 * @return true when the layer is leaving
 */
static bool leaving_locked(const Layer *l)
{
    return l->queued || l->holding || l->tr.state == MWUI_CLOSING || l->tr.state == MWUI_CLOSED;
}

/**
 * Replaces the state of a layer with a scene that has not moved yet. The lock is held.
 * @param l the layer
 * @param scene the scene
 */
static void install_locked(Layer *l, const UI_Scene *scene)
{
    memset(l, 0, sizeof *l);
    l->scene = *scene;
    l->have = true;
    l->nav.focus = scene->focus_id;
    mwui_transition_init(&l->tr);
    g_target_w = scene->design_w;
    g_target_h = scene->design_h;
}

/**
 * Replaces any scene of the layer and starts it opening with the focus at focus_id.
 * @param layer the layer
 * @param scene the scene
 * @return true on success, false otherwise
 */
bool UI_SceneSet(int layer, const UI_Scene *scene)
{
    if (layer < 0 || layer >= UI_LAYER_COUNT || !scene_valid(scene))
        return false;
    pthread_mutex_lock(&g_lock);
    Layer *l = &g_layer[layer];
    const int pending = l->pending;
    install_locked(l, scene);
    l->pending = pending | mwui_transition_open(&l->tr);
    l->before = l->tr;
    pthread_mutex_unlock(&g_lock);
    return true;
}

bool UI_SceneShow(int layer, const UI_Scene *scene)
{
    if (layer < 0 || layer >= UI_LAYER_COUNT || !scene_valid(scene))
        return false;
    pthread_mutex_lock(&g_lock);
    Layer *l = &g_layer[layer];
    install_locked(l, scene);
    mwui_transition_show(&l->tr);
    l->before = l->tr;
    pthread_mutex_unlock(&g_lock);
    return true;
}

/**
 * Replaces the tree and focus of an active layer in place without restarting its opening transition.
 * @param layer the layer
 * @param scene the scene
 * @return true on success, false otherwise
 */
bool UI_SceneUpdate(int layer, const UI_Scene *scene)
{
    if (layer < 0 || layer >= UI_LAYER_COUNT || !scene_valid(scene))
        return false;
    pthread_mutex_lock(&g_lock);
    Layer *l = &g_layer[layer];
    const bool ok = l->have && (l->queued || (l->tr.state != MWUI_CLOSING && l->tr.state != MWUI_CLOSED));
    if (ok) {
        if (l->queued) {
            l->next = *scene;
        } else {
            l->scene = *scene;
            l->nav.focus = scene->focus_id;
        }
    }
    pthread_mutex_unlock(&g_lock);
    return ok;
}

/**
 * Forgets the scene and the focus of a layer.
 * @param layer the layer
 */
void UI_SceneClear(int layer)
{
    if (layer < 0 || layer >= UI_LAYER_COUNT)
        return;
    pthread_mutex_lock(&g_lock);
    memset(&g_layer[layer], 0, sizeof g_layer[layer]);
    pthread_mutex_unlock(&g_lock);
}

/**
 * Forgets every layer and the events not yet reported.
 */
void UI_SceneClearAll(void)
{
    pthread_mutex_lock(&g_lock);
    memset(g_layer, 0, sizeof g_layer);
    pthread_mutex_unlock(&g_lock);
}

/**
 * Returns the highest layer that holds a scene.
 * @return the layer, or -1 for none
 */
int UI_SceneTopLayer(void)
{
    pthread_mutex_lock(&g_lock);
    const int top = top_locked();
    pthread_mutex_unlock(&g_lock);
    return top;
}

void UI_ScenePhaseSet(double phase)
{
    if (!(phase > 0.0))
        phase = 0.0;
    else if (phase > 1.0)
        phase = 1.0;
    pthread_mutex_lock(&g_lock);
    g_phase = phase;
    pthread_mutex_unlock(&g_lock);
}

/**
 * Steps every layer by one menu tick.
 * @param events the OR of the MWUI_EVENT_* bits raised, or nullptr
 */
void UI_SceneTick(int *events)
{
    pthread_mutex_lock(&g_lock);
    int raised = 0;
    for (int i = 0; i < UI_LAYER_COUNT; ++i) {
        raised |= g_layer[i].pending;
        g_layer[i].pending = 0;
    }
    ++g_pulse_ticks;
    for (int i = 0; i < UI_LAYER_COUNT; ++i) {
        Layer *l = &g_layer[i];
        if (!l->have)
            continue;
        l->before = l->tr;
        if (l->holding) {
            if (l->hold_left > 0) {
                --l->hold_left;
                continue;
            }
            /* The hold is over: the queued scene installs as a fresh opening and takes its first tick in this one. */
            l->scene = l->next;
            memset(&l->nav, 0, sizeof l->nav);
            l->nav.focus = l->scene.focus_id;
            l->queued = false;
            l->holding = false;
            mwui_transition_init(&l->tr);
            raised |= mwui_transition_open(&l->tr);
            l->before = l->tr;
            raised |= mwui_transition_step(&l->tr);
            continue;
        }
        const int stepped = mwui_transition_step(&l->tr);
        raised |= stepped;
        if ((stepped & MWUI_EVENT_CLOSED) == 0)
            continue;
        if (l->queued) {
            l->holding = true;
            l->hold_left = MWUI_SWITCH_HOLD_TICKS;
        } else {
            memset(l, 0, sizeof *l);
        }
    }
    pthread_mutex_unlock(&g_lock);
    if (events)
        *events = raised;
}

/**
 * Starts the closing of a layer.
 * @param layer the layer
 * @return true when a closing started
 */
bool UI_SceneDismiss(int layer)
{
    if (layer < 0 || layer >= UI_LAYER_COUNT)
        return false;
    pthread_mutex_lock(&g_lock);
    Layer *l = &g_layer[layer];
    bool ok = false;
    if (l->have && l->holding) {
        memset(l, 0, sizeof *l); /* nothing is drawn but the hold: the layer ends with it */
        ok = true;
    } else if (l->have && l->queued) {
        l->queued = false; /* the screen change is cancelled: the closing in flight is the layer's last */
        ok = true;
    } else if (l->have && l->tr.state != MWUI_CLOSING && l->tr.state != MWUI_CLOSED) {
        l->pending |= mwui_transition_close(&l->tr);
        ok = true;
    }
    pthread_mutex_unlock(&g_lock);
    return ok;
}

/**
 * Queues the next scene of a layer behind the scene it shows: the shown scene closes, the layer holds, and the next
 * scene installs as a fresh opening. A layer already closing, or holding, takes the scene behind that and sounds no second
 * close. A scene queued before is replaced, it never shows.
 * @param layer the layer
 * @param next the scene that follows
 * @return true when the change was queued, false for a layer with no scene or a scene UI_SceneSet would refuse
 */
bool UI_SceneQueue(int layer, const UI_Scene *next)
{
    if (layer < 0 || layer >= UI_LAYER_COUNT || !scene_valid(next))
        return false;
    pthread_mutex_lock(&g_lock);
    Layer *l = &g_layer[layer];
    const bool ok = l->have;
    if (ok) {
        const bool leaving = l->queued || l->holding || l->tr.state == MWUI_CLOSING;
        l->next = *next;
        l->queued = true;
        if (!leaving)
            l->pending |= mwui_transition_close(&l->tr);
    }
    pthread_mutex_unlock(&g_lock);
    return ok;
}

/**
 * Tells whether a layer holds a scene, drawn or closing or held.
 * @param layer the layer
 * @return true when the layer holds a scene
 */
bool UI_SceneHeld(int layer)
{
    if (layer < 0 || layer >= UI_LAYER_COUNT)
        return false;
    pthread_mutex_lock(&g_lock);
    const bool have = g_layer[layer].have;
    pthread_mutex_unlock(&g_lock);
    return have;
}

/**
 * Tells whether a layer has finished moving.
 * @param layer the layer
 * @return true when the layer is open with no screen change queued or holds no scene
 */
bool UI_SceneSettled(int layer)
{
    if (layer < 0 || layer >= UI_LAYER_COUNT)
        return false;
    pthread_mutex_lock(&g_lock);
    const bool settled = !g_layer[layer].have || (g_layer[layer].tr.state == MWUI_OPEN && !g_layer[layer].queued);
    pthread_mutex_unlock(&g_lock);
    return settled;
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
 * Drops the rows that belong to the cursor of another seat.
 * @return the count of boxes left
 * @param boxes the boxes, packed in place
 * @param n the n
 * @param seat the zero based seat whose cursor moves
 */
static int keep_seat(MwuiBox *boxes, int n, int seat)
{
    int kept = 0;
    for (int i = 0; i < n; ++i)
        if (boxes[i].node->seat == 0 || boxes[i].node->seat == seat + 1)
            boxes[kept++] = boxes[i];
    return kept;
}

bool UI_SceneSeatInput(MwuiInput input, int seat, int focus, MwuiAction *out)
{
    *out = (MwuiAction){.kind = MWUI_ACT_NONE, .seat = seat};
    pthread_mutex_lock(&g_lock);
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    int n = 0;
    float scale = 0.0f;
    const int top = top_locked();
    if (top >= 0 && leaving_locked(&g_layer[top])) {
        pthread_mutex_unlock(&g_lock);
        return true;
    }
    const bool ok = top >= 0 && solve_scene(&g_layer[top].scene, g_target_w, g_target_h, boxes, &n, &scale) == 1;
    if (ok) {
        MwuiNav nav = {.focus = focus};
        *out = mwui_nav_input(&nav, boxes, keep_seat(boxes, n, seat), input, 0.0f, 0.0f);
        out->seat = seat;
        g_layer[top].pending = (int)((unsigned)g_layer[top].pending | (unsigned)mwui_nav_take_events(&nav));
    }
    pthread_mutex_unlock(&g_lock);
    return ok;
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
        *out = (MwuiAction){.kind = MWUI_ACT_NONE};
    pthread_mutex_lock(&g_lock);
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    int n = 0;
    float scale = 0.0f;
    const int top = top_locked();
    if (top >= 0 && leaving_locked(&g_layer[top])) {
        pthread_mutex_unlock(&g_lock); /* a scene that closes or holds takes no input, as the cartridge's modes 2 and 3 */
        return true;
    }
    const bool ok = top >= 0 && solve_scene(&g_layer[top].scene, g_target_w, g_target_h, boxes, &n, &scale) == 1;
    if (ok) {
        MwuiNav *nav = &g_layer[top].nav;
        if (nav->focus == 0)
            mwui_nav_init(nav, boxes, n);
        const MwuiAction action = mwui_nav_input(nav, boxes, n, input, x, y);
        g_layer[top].pending |= mwui_nav_take_events(nav);
        if (out)
            *out = action;
    }
    pthread_mutex_unlock(&g_lock);
    return ok;
}

/** A point far outside every box: where the pointer is when it is in the letterbox bars and nothing may hit. */
static const float k_offscreen = -1.0e9f;

/**
 * Maps the point of a pointer event from the window into the target the scene is solved for.
 * A point in the letterbox bars is held to the edge of the fitted target for a move or a release, so a slider dragged out
 * of the picture keeps its end and a drag ends where the button lets go. A press or a wheel in the bars lands on nothing.
 * @param event the event, its point in window units
 * @param window_w the window width
 * @param window_h the window height
 * @param mapped receives the event with its point in the target
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a surface or point the map refuses
 */
static int map_pointer(const MoTechPointerEvent *event, float window_w, float window_h, MoTechPointerEvent *mapped)
{
    *mapped = *event;
    if (event->kind == MOTECH_POINTER_BACK) {
        mapped->point = (MoTechPointerPoint){k_offscreen, k_offscreen};
        return MOTECH_OK;
    }
    const MoTechPointerSurface surface = {window_w, window_h, g_target_w, g_target_h};
    int status = motech_pointer_map(surface, event->point, &mapped->point);
    if (status != MOTECH_ERR_NOT_FOUND)
        return status;
    mapped->point = (MoTechPointerPoint){k_offscreen, k_offscreen};
    if (event->kind != MOTECH_POINTER_MOVE && event->kind != MOTECH_POINTER_RELEASE)
        return MOTECH_OK;
    MoTechViewportRect fit;
    status = motech_viewport_fit(window_w, window_h, g_target_w / g_target_h, &fit);
    if (status != MOTECH_OK)
        return status;
    const float cx = fminf(fmaxf(event->point.x, fit.x), fit.x + fit.w);
    const float cy = fminf(fmaxf(event->point.y, fit.y), fit.y + fit.h);
    status = motech_pointer_map(surface, (MoTechPointerPoint){cx, cy}, &mapped->point);
    return status == MOTECH_ERR_NOT_FOUND ? MOTECH_OK : status;
}

int UI_ScenePointer(const MoTechPointerEvent *event, float window_w, float window_h, MwuiAction *out)
{
    if (out)
        *out = (MwuiAction){.kind = MWUI_ACT_NONE};
    if (!event || !out)
        return MOTECH_ERR_INVALID;
    pthread_mutex_lock(&g_lock);
    int status = MOTECH_OK;
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    int n = 0;
    float scale = 0.0f;
    const int top = top_locked();
    if (top < 0) {
        status = MOTECH_ERR_NOT_FOUND;
    } else if (leaving_locked(&g_layer[top])) {
        status = MOTECH_OK; /* a scene that is closing or holding takes no pointer */
    } else if (!(g_target_w > 0.0f) || !(g_target_h > 0.0f) ||
               solve_scene(&g_layer[top].scene, g_target_w, g_target_h, boxes, &n, &scale) != 1) {
        status = MOTECH_ERR_CONTRACT;
    } else {
        MoTechPointerEvent mapped;
        status = map_pointer(event, window_w, window_h, &mapped);
        if (status == MOTECH_OK) {
            MwuiNav *nav = &g_layer[top].nav;
            if (nav->focus == 0)
                nav->focus = mwui_focus_first(boxes, n);
            status = mwui_nav_pointer(nav, boxes, n, g_layer[top].scene.theme, scale, &mapped, out);
            g_layer[top].pending |= mwui_nav_take_events(nav);
        }
    }
    pthread_mutex_unlock(&g_lock);
    return status;
}

/**
 * Returns the id of the row under a point given as window fractions, 0 for none. Changes nothing.
 * @param window_x the window x
 * @param window_y the window y
 * @return the id of the row, 0 for none
 */
int UI_SceneHitAt(float window_x, float window_y)
{
    pthread_mutex_lock(&g_lock);
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    int n = 0;
    float scale = 0.0f;
    int id = 0;
    const int top = top_locked();
    if (top >= 0 && g_target_w > 0.0f &&
        solve_scene(&g_layer[top].scene, g_target_w, g_target_h, boxes, &n, &scale) == 1)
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
    bool found = false;
    const int top = top_locked();
    if (top >= 0 && g_target_w > 0.0f &&
        solve_scene(&g_layer[top].scene, g_target_w, g_target_h, boxes, &n, &scale) == 1) {
        for (int i = 0; i < n && !found; ++i) {
            if (boxes[i].node->kind != MWUI_SLIDER || boxes[i].node->id != id)
                continue;
            const float right = boxes[i].rect.x1 - g_layer[top].scene.theme->spacing.pad * scale;
            const float left = right - g_layer[top].scene.theme->spacing.slider_w * scale;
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
 * Writes one row per node with an id, as window fractions, in tree order.
 * @param layer the layer
 * @param out the rows
 * @param capacity the capacity of out
 * @return the row count, 0 for no scene, or -1 for a tree that does not solve or a capacity too small
 */
int UI_SceneRows(int layer, UI_SceneRow *out, int capacity)
{
    if (layer < 0 || layer >= UI_LAYER_COUNT || !out || capacity < 0)
        return -1;
    pthread_mutex_lock(&g_lock);
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    int n = 0;
    float scale = 0.0f;
    int rows = 0;
    if (g_layer[layer].have && g_target_w > 0.0f) {
        if (solve_scene(&g_layer[layer].scene, g_target_w, g_target_h, boxes, &n, &scale) != 1) {
            rows = -1;
        } else {
            for (int i = 0; i < n && rows >= 0; ++i) {
                if (boxes[i].node->id <= 0)
                    continue;
                if (rows >= capacity) {
                    rows = -1;
                    break;
                }
                out[rows++] = (UI_SceneRow){boxes[i].node->id,
                                            boxes[i].node->kind,
                                            boxes[i].focusable != 0,
                                            boxes[i].rect.x0 / g_target_w,
                                            boxes[i].rect.y0 / g_target_h,
                                            boxes[i].rect.x1 / g_target_w,
                                            boxes[i].rect.y1 / g_target_h};
            }
        }
    }
    pthread_mutex_unlock(&g_lock);
    return rows;
}

/**
 * Returns the id of the focused node of a layer's scene, 0 for none.
 * @param layer the layer
 * @return the id
 */
int UI_SceneFocus(int layer)
{
    if (layer < 0 || layer >= UI_LAYER_COUNT)
        return 0;
    pthread_mutex_lock(&g_lock);
    const int focus = g_layer[layer].have ? g_layer[layer].nav.focus : 0;
    pthread_mutex_unlock(&g_lock);
    return focus;
}

/**
 * Returns true while any layer holds a scene.
 * @return true on success, false otherwise
 */
bool UI_SceneActive(void)
{
    pthread_mutex_lock(&g_lock);
    const bool have = top_locked() >= 0;
    pthread_mutex_unlock(&g_lock);
    return have;
}

/**
 * Holds whether a match is behind the menu.
 * @param live true when a match runs
 */
void UI_SceneSetWorld(bool live)
{
    pthread_mutex_lock(&g_lock);
    g_world_live = live;
    pthread_mutex_unlock(&g_lock);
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
 * @param alpha the alpha
 */
static int draw_cell(const MoTechRendererApi *r, const MoTechImage *image, MoTechRect dst, MoTechRect src,
                     bool tile_x, bool tile_y, float texel_px, uint8_t alpha)
{
    const float step_x = src.w * texel_px, step_y = src.h * texel_px;
    const size_t nx = tile_x ? tiles_of(dst.w, step_x) : 1;
    const size_t ny = tile_y ? tiles_of(dst.h, step_y) : 1;
    for (size_t j = 0; j < ny; ++j) {
        for (size_t i = 0; i < nx; ++i) {
            MoTechQuad q = {.dst = dst, .src = src, .image = image, .color = {255, 255, 255, alpha}};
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
 * Draws a skin into a rectangle. A plain skin is one draw_9slice. A skin that tiles its edges or leaves its centre open is
 * cut with motech_ui_nine_slice and drawn cell by cell.
 * @return a MoTechStatus
 * @param assets the assets
 * @param r the r
 * @param theme the theme
 * @param skin the skin
 * @param box the box
 * @param scale the scale
 * @param alpha the opacity of the drawing, 255 for opaque
 */
static int draw_skin(const UI_Assets *assets, const MoTechRendererApi *r, const MwuiTheme *theme, MwuiSkin skin,
                     MwuiRect box, float scale, uint8_t alpha)
{
    const MwuiSkinSpec *spec = mwui_theme_skin(theme, skin);
    const MoTechImage *image = UI_AssetsSkin(assets, skin);
    if (!spec || !image)
        return MOTECH_ERR_NOT_FOUND;
    if (!has_area(box))
        return MOTECH_OK;
    const float texel_px = mwui_skin_texel(spec) * scale;
    const MoTechRect dst = {box.x0, box.y0, box.x1 - box.x0, box.y1 - box.y0};
    const MoTechInsets src_ins = {(float)spec->inset_left, (float)spec->inset_top, (float)spec->inset_right,
                                  (float)spec->inset_bottom};
    const MoTechInsets dst_ins = {src_ins.left * texel_px, src_ins.top * texel_px, src_ins.right * texel_px,
                                  src_ins.bottom * texel_px};
    if (spec->tile == 0 && skin != MWUI_SKIN_SIDEBAR) {
        const MoTech9Slice slice = {.dst = dst, .dst_border = dst_ins, .image = image, .src_border = src_ins,
                                    .color = {255, 255, 255, alpha}};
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
        const int status = draw_cell(r, image, dcell[c], scell[c], tile_x, tile_y, texel_px, alpha);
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
 * Gives the draw alpha of a node: its own alpha field, where 0 draws opaque.
 * @param node the node
 * @return the alpha out of 255
 */
static uint8_t node_alpha(const MwuiNode *node)
{
    return node->alpha > 0 && node->alpha < 255 ? (uint8_t)node->alpha : 255;
}

/**
 * Scales an alpha by the alpha of a node.
 * @param alpha the alpha of the drawing
 * @param node the node
 * @return the product, out of 255
 */
static uint8_t blend_alpha(uint8_t alpha, const MwuiNode *node)
{
    return (uint8_t)lroundf((float)alpha * (float)node_alpha(node) / 255.0f);
}

/**
 * Draws a flat color over a rectangle.
 * @return a MoTechStatus
 * @param r the r
 * @param box the box
 * @param color the color, alpha included
 */
static int draw_solid(const MoTechRendererApi *r, MwuiRect box, MoTechColor color)
{
    const MoTechQuad q = {.dst = {box.x0, box.y0, box.x1 - box.x0, box.y1 - box.y0},
                          .src = {0.0f, 0.0f, 0.0f, 0.0f},
                          .image = nullptr,
                          .color = color};
    return r->draw_quad(r->self, &q);
}

/**
 * Finds the part of a picture that covers a box with one uniform scale.
 * @return the part in fractions of the picture, from 0 to 1
 * @param image_w the picture width
 * @param image_h the picture height
 * @param box_w the box width
 * @param box_h the box height
 * @param bias the share of the vertical overflow kept above the box, 0.5 for centred
 */
static MoTechRect cover_part(float image_w, float image_h, float box_w, float box_h, float bias)
{
    const float zoom = fmaxf(box_w / image_w, box_h / image_h);
    const float w = fminf(box_w / zoom / image_w, 1.0f), h = fminf(box_h / zoom / image_h, 1.0f);
    return (MoTechRect){(1.0f - w) * 0.5f, (1.0f - h) * bias, w, h};
}

/**
 * Draws a picture zoomed to cover a box.
 * @return a MoTechStatus, MOTECH_ERR_NOT_FOUND for a missing picture
 * @param r the r
 * @param image the picture
 * @param part the part of the picture to show, in fractions
 * @param box the box
 * @param color the tint, alpha included
 */
static int draw_part(const MoTechRendererApi *r, const MoTechImage *image, MoTechRect part, MwuiRect box,
                     MoTechColor color)
{
    if (!image || image->width == 0 || image->height == 0)
        return MOTECH_ERR_NOT_FOUND;
    const MoTechQuad q = {.dst = {box.x0, box.y0, box.x1 - box.x0, box.y1 - box.y0},
                          .src = {part.x * (float)image->width, part.y * (float)image->height,
                                  part.w * (float)image->width, part.h * (float)image->height},
                          .image = image,
                          .color = color};
    return r->draw_quad(r->self, &q);
}

/**
 * Draws the seamless composited rock zoomed to cover the target with no inset seam.
 * @return a MoTechStatus
 * @param assets the assets
 * @param r the r
 * @param whole the whole target
 */
static int draw_rock(const UI_Assets *assets, const MoTechRendererApi *r, MwuiRect whole)
{
    const MoTechImage *rock = UI_AssetsRock(assets);
    if (!rock || rock->width == 0 || rock->height == 0)
        return MOTECH_ERR_NOT_FOUND;
    const float ww = whole.x1 - whole.x0, wh = whole.y1 - whole.y0;
    const MoTechRect part = cover_part((float)rock->width, (float)rock->height, ww, wh, k_wallpaper_bias);
    return draw_part(r, rock, part, whole, (MoTechColor){255, 255, 255, 255});
}

/**
 * Draws a rock screen's wallpaper: the graded rock zoomed to cover, under the soft shadow along the window's own edges.
 * The shadow band is a share of the shorter window side, so it is as wide on all four edges at every aspect.
 * @return a MoTechStatus
 * @param assets the assets
 * @param r the r
 * @param whole the whole target
 */
static int draw_rock_screen(const UI_Assets *assets, const MoTechRendererApi *r, MwuiRect whole)
{
    int status = draw_rock(assets, r, whole);
    if (status != MOTECH_OK)
        return status;
    const MoTechImage *shadow = UI_AssetsShadow(assets);
    if (!shadow)
        return MOTECH_ERR_NOT_FOUND;
    const float ww = whole.x1 - whole.x0, wh = whole.y1 - whole.y0;
    const float band = (float)MENU_SHADOW_BAND / 100.0f * fminf(ww, wh);
    const MoTech9Slice slice = {.dst = {whole.x0, whole.y0, ww, wh},
                                .dst_border = {band, band, band, band},
                                .image = shadow,
                                .src_border = {(float)MENU_SHADOW_EDGE, (float)MENU_SHADOW_EDGE, (float)MENU_SHADOW_EDGE,
                                               (float)MENU_SHADOW_EDGE},
                                .color = {255, 255, 255, 255}};
    return r->draw_9slice(r->self, &slice);
}

/**
 * Draws the title: the seamless rock zoomed to cover under the smooth linearly filtered vignette texture.
 * @return a MoTechStatus
 * @param assets the assets
 * @param r the r
 * @param whole the whole target
 */
static int draw_title(const UI_Assets *assets, const MoTechRendererApi *r, MwuiRect whole)
{
    int status = draw_rock(assets, r, whole);
    if (status != MOTECH_OK)
        return status;
    const MoTechImage *vignette = UI_AssetsVignette(assets);
    if (!vignette || vignette->width == 0 || vignette->height == 0)
        return MOTECH_ERR_NOT_FOUND;
    const MoTechQuad q = {.dst = {whole.x0, whole.y0, whole.x1 - whole.x0, whole.y1 - whole.y0},
                          .src = {0.0f, 0.0f, (float)vignette->width, (float)vignette->height},
                          .image = vignette,
                          .color = {255, 255, 255, 255}};
    return r->draw_quad(r->self, &q);
}

/**
 * Draws the wallpaper under a screen.
 * @return a MoTechStatus
 * @param assets the assets
 * @param r the r
 * @param theme the theme
 * @param backdrop the backdrop
 * @param world_live whether a match runs behind the menu
 * @param whole the whole target
 * @param scale the scale
 */
static int draw_wallpaper(const UI_Assets *assets, const MoTechRendererApi *r, const MwuiTheme *theme, int backdrop,
                          bool world_live, MwuiRect whole, float scale)
{
    switch (backdrop) {
    case UI_BACKDROP_BLACK:
        return draw_solid(r, whole, (MoTechColor){0, 0, 0, 255});
    case UI_BACKDROP_TITLE:
        return draw_title(assets, r, whole);
    case UI_BACKDROP_ROCK:
    case UI_BACKDROP_CONSOLE:
    case UI_BACKDROP_CONSOLE_WIDE:
        return draw_rock_screen(assets, r, whole);
    case UI_BACKDROP_LOADOUT:
        return draw_skin(assets, r, theme, MWUI_SKIN_BACKDROP, whole, scale, 255);
    case UI_BACKDROP_LIVE:
        return world_live ? draw_solid(r, whole, color_of(theme->color[MWUI_COLOR_BACKDROP_DIM]))
                          : draw_rock_screen(assets, r, whole);
    case UI_BACKDROP_PAUSE:
        return draw_solid(r, whole, color_of(theme->color[MWUI_COLOR_PAUSE_TINT]));
    case UI_BACKDROP_CLEAR:
        return MOTECH_OK;
    default:
        return MOTECH_ERR_CONTRACT;
    }
}

/** The most window viewports one scene holds: the bays of a symmetric console. */
enum { WINDOWS_MAX = 4 };

/** A box in whole target pixels, right and bottom exclusive. */
typedef struct PixelBox {
    int32_t x0, y0, x1, y1;
} PixelBox;

/**
 * Collects the window viewports of a solved tree, cut to the target.
 * @return the count, or -1 for a tree with more windows than WINDOWS_MAX
 * @param boxes the boxes
 * @param n the n
 * @param target the target in pixels
 * @param out receives the windows that hold a pixel
 */
static int find_windows(const MwuiBox *boxes, int n, PixelBox target, PixelBox out[WINDOWS_MAX])
{
    int count = 0;
    for (int i = 0; i < n; ++i) {
        if (boxes[i].node->kind != MWUI_VIEWPORT || !boxes[i].node->window || !has_area(boxes[i].rect))
            continue;
        PixelBox box = {(int32_t)lroundf(boxes[i].rect.x0), (int32_t)lroundf(boxes[i].rect.y0),
                        (int32_t)lroundf(boxes[i].rect.x1), (int32_t)lroundf(boxes[i].rect.y1)};
        box.x0 = box.x0 > target.x0 ? box.x0 : target.x0;
        box.y0 = box.y0 > target.y0 ? box.y0 : target.y0;
        box.x1 = box.x1 < target.x1 ? box.x1 : target.x1;
        box.y1 = box.y1 < target.y1 ? box.y1 : target.y1;
        if (box.x1 <= box.x0 || box.y1 <= box.y0)
            continue;
        if (count == WINDOWS_MAX)
            return -1;
        out[count++] = box;
    }
    return count;
}

/**
 * Cuts the target into the boxes no window covers: a band between each two window edges, and in each band the runs between
 * its windows.
 * @return the count of boxes written
 * @param target the target in pixels
 * @param windows the windows, inside the target
 * @param count the count of windows
 * @param out receives the boxes, at most (2 * WINDOWS_MAX + 1) * (WINDOWS_MAX + 1)
 */
static int cut_windows(PixelBox target, const PixelBox *windows, int count,
                       PixelBox out[(2 * WINDOWS_MAX + 1) * (WINDOWS_MAX + 1)])
{
    int written = 0;
    for (int32_t top = target.y0; top < target.y1;) {
        int32_t bottom = target.y1;
        for (int i = 0; i < count; ++i) {
            if (windows[i].y0 > top && windows[i].y0 < bottom)
                bottom = windows[i].y0;
            if (windows[i].y1 > top && windows[i].y1 < bottom)
                bottom = windows[i].y1;
        }
        for (int32_t left = target.x0; left < target.x1;) {
            int32_t right = target.x1, next = target.x1;
            for (int i = 0; i < count; ++i) {
                if (windows[i].y0 > top || windows[i].y1 <= top || windows[i].x1 <= left || windows[i].x0 >= right)
                    continue;
                right = windows[i].x0 > left ? windows[i].x0 : left;
                next = windows[i].x1;
            }
            if (right > left)
                out[written++] = (PixelBox){left, top, right, bottom};
            left = next;
        }
        top = bottom;
    }
    return written;
}

/**
 * Draws the wallpaper and leaves the window viewports of the tree open. The one picture is drawn once through each box
 * around the windows, so it is the same at every pixel it covers.
 * @return a MoTechStatus, MOTECH_ERR_CONTRACT for a tree with more windows than WINDOWS_MAX
 * @param assets the assets
 * @param r the r
 * @param scene the scene
 * @param boxes the boxes
 * @param n the n
 * @param world_live whether a match runs behind the menu
 * @param whole the whole target
 * @param scale the scale
 */
static int draw_wallpaper_open(const UI_Assets *assets, const MoTechRendererApi *r, const UI_Scene *scene,
                               const MwuiBox *boxes, int n, bool world_live, MwuiRect whole, float scale)
{
    const PixelBox target = {0, 0, (int32_t)whole.x1, (int32_t)whole.y1};
    PixelBox windows[WINDOWS_MAX];
    const int count = find_windows(boxes, n, target, windows);
    if (count < 0)
        return MOTECH_ERR_CONTRACT;
    if (count == 0)
        return draw_wallpaper(assets, r, scene->theme, scene->backdrop, world_live, whole, scale);
    PixelBox parts[(2 * WINDOWS_MAX + 1) * (WINDOWS_MAX + 1)];
    const int part_count = cut_windows(target, windows, count, parts);
    int status = MOTECH_OK;
    for (int i = 0; status == MOTECH_OK && i < part_count; ++i) {
        const PixelBox part = parts[i];
        const MoTechCamera camera = {(float)part.x0, (float)part.y0, 1.0f};
        status = r->set_viewport(r->self, (MoTechViewport){part.x0, part.y0, part.x1 - part.x0, part.y1 - part.y0});
        if (status == MOTECH_OK)
            status = r->set_camera(r->self, &camera);
        if (status == MOTECH_OK)
            status = draw_wallpaper(assets, r, scene->theme, scene->backdrop, world_live, whole, scale);
    }
    const MoTechCamera still = {0.0f, 0.0f, 1.0f};
    const int viewport = r->set_viewport(r->self, (MoTechViewport){0, 0, 0, 0});
    const int looked = r->set_camera(r->self, &still);
    return status != MOTECH_OK ? status : viewport != MOTECH_OK ? viewport : looked;
}

/**
 * Draws the metal of a Machine Console Frame over the rock: each console and each strap in the sidebar skin, whose centre
 * stays open. The bays are the viewport nodes of the tree and wear their own inset skin.
 * @return a MoTechStatus
 * @param assets the assets
 * @param r the r
 * @param theme the theme
 * @param wide true for the symmetric frame
 * @param whole the whole target
 * @param scale the scale
 */
static int draw_console_metal(const UI_Assets *assets, const MoTechRendererApi *r, const MwuiTheme *theme, bool wide,
                              MwuiRect whole, float scale)
{
    static const UI_ConsolePart k_metal[] = {UI_CONSOLE_LEFT, UI_CONSOLE_RIGHT, UI_CONSOLE_STRAP,
                                             UI_CONSOLE_RIGHT_STRAP};
    for (size_t i = 0; i < sizeof k_metal / sizeof k_metal[0]; ++i) {
        MwuiRect box;
        if (!UI_ConsoleBox(whole.x1 - whole.x0, whole.y1 - whole.y0, wide, k_metal[i], &box)) {
            if (!wide && k_metal[i] == UI_CONSOLE_RIGHT_STRAP)
                continue; /* the asymmetric frame has no right strap */
            return MOTECH_ERR_CONTRACT;
        }
        const int status = draw_skin(assets, r, theme, MWUI_SKIN_SIDEBAR, box, scale, 255);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/**
 * Draws what a backdrop lays over the art of its screen: the inset frame of a loadout bay and the metal of a console.
 * @return a MoTechStatus
 * @param assets the assets
 * @param r the r
 * @param theme the theme
 * @param backdrop the backdrop
 * @param whole the whole target
 * @param scale the scale
 */
static int draw_overlay(const UI_Assets *assets, const MoTechRendererApi *r, const MwuiTheme *theme, int backdrop,
                        MwuiRect whole, float scale)
{
    if (backdrop == UI_BACKDROP_LOADOUT)
        return draw_skin(assets, r, theme, MWUI_SKIN_FRAME_INSET, whole, scale, 255);
    if (backdrop == UI_BACKDROP_CONSOLE || backdrop == UI_BACKDROP_CONSOLE_WIDE)
        return draw_console_metal(assets, r, theme, backdrop == UI_BACKDROP_CONSOLE_WIDE, whole, scale);
    return MOTECH_OK;
}

/**
 * Draws the track and the fill of every slider and bar row.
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
    const float pad = scene->theme->spacing.pad * scale;
    const float track_w = scene->theme->spacing.slider_w * scale;
    for (int i = 0; i < n; ++i) {
        if (boxes[i].node->kind != MWUI_SLIDER && boxes[i].node->kind != MWUI_BAR)
            continue;
        if (!scene->level)
            return MOTECH_ERR_CONTRACT;
        float level = scene->level(scene->user, boxes[i].node->id);
        level = level < 0.0f ? 0.0f : level > 1.0f ? 1.0f : level;
        const float bar_h = scene->theme->spacing.row_h * scale * 0.62f;
        const float x1 = boxes[i].rect.x1 - pad, x0 = x1 - track_w;
        const float y0 = (boxes[i].rect.y0 + boxes[i].rect.y1 - bar_h) * 0.5f;
        if (!(x1 > x0))
            continue;
        int status = draw_skin(assets, r, scene->theme, MWUI_SKIN_SLIDER_TRACK, (MwuiRect){x0, y0, x1, y0 + bar_h}, scale,
                               255);
        if (status == MOTECH_OK && level > 0.0f)
            status = draw_skin(assets, r, scene->theme, MWUI_SKIN_SLIDER_FILL,
                               (MwuiRect){x0, y0, x0 + track_w * level, y0 + bar_h}, scale, 255);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/**
 * Draws a fill: one rectangle of the fade color, or for a fill that fades down one strip for each row of cells, each a step
 * clearer than the one above it.
 * @return a MoTechStatus
 * @param r the r
 * @param theme the theme
 * @param box the solved fill
 */
static int draw_fill(const MoTechRendererApi *r, const MwuiTheme *theme, const MwuiBox *box)
{
    const MwuiRect rc = box->rect;
    MoTechColor color = color_of(theme->color[MWUI_COLOR_FADE]);
    color.a = blend_alpha(color.a, box->node);
    if (!has_area(rc))
        return MOTECH_OK;
    if (!box->node->fade_down)
        return draw_solid(r, rc, color);
    const int strips = (int)fmaxf(1.0f, fminf(ceilf(box->node->cells.h), rc.y1 - rc.y0));
    const float top_alpha = (float)color.a, step = (rc.y1 - rc.y0) / (float)strips;
    for (int i = 0; i < strips; ++i) {
        const float y0 = floorf(rc.y0 + (float)i * step + 0.5f), y1 = floorf(rc.y0 + (float)(i + 1) * step + 0.5f);
        color.a = (uint8_t)lroundf(top_alpha * (1.0f - ((float)i + 0.5f) / (float)strips));
        if (!(y1 > y0) || color.a == 0)
            continue;
        const int status = draw_solid(r, (MwuiRect){rc.x0, y0, rc.x1, y1}, color);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/**
 * Draws a picture stretched across a box and repeated down it, one picture row to a row of cells. The last copy is cut.
 * @return a MoTechStatus, MOTECH_ERR_CONTRACT for a box with no cells
 * @param r the r
 * @param image the picture
 * @param box the solved image
 * @param tint the tint, alpha included
 */
static int draw_tiled_down(const MoTechRendererApi *r, const MoTechImage *image, const MwuiBox *box, MoTechColor tint)
{
    const MwuiRect rc = box->rect;
    const float rows = box->node->cells.h, image_h = (float)image->height;
    if (!(rows > 0.0f))
        return MOTECH_ERR_CONTRACT;
    const float cell = (rc.y1 - rc.y0) / rows;
    for (float at = 0.0f; at < rows; at += image_h) {
        const float used = fminf(image_h, rows - at);
        const float y0 = floorf(rc.y0 + at * cell + 0.5f), y1 = floorf(rc.y0 + (at + used) * cell + 0.5f);
        if (!(y1 > y0))
            continue;
        const MoTechQuad q = {.dst = {rc.x0, y0, rc.x1 - rc.x0, y1 - y0},
                              .src = {0.0f, 0.0f, (float)image->width, used},
                              .image = image,
                              .color = tint};
        const int status = r->draw_quad(r->self, &q);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/**
 * Draws every MWUI_IMAGE and MWUI_FILL node in tree order: contained images fitted inside their box and centred, covering
 * images zoomed to fill their box, both keeping the picture's aspect, stretched and tiled ones over the whole box, and fills
 * as rectangles of the fade color. A silhouette image is drawn black through its own alpha.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND for a key the assets do not hold
 * @param assets the assets
 * @param r the r
 * @param theme the theme
 * @param boxes the boxes
 * @param n the n
 */
static int draw_images(const UI_Assets *assets, const MoTechRendererApi *r, const MwuiTheme *theme, const MwuiBox *boxes,
                       int n)
{
    for (int i = 0; i < n; ++i) {
        if (boxes[i].node->kind == MWUI_FILL) {
            const int filled = draw_fill(r, theme, &boxes[i]);
            if (filled != MOTECH_OK)
                return filled;
            continue;
        }
        if (boxes[i].node->kind != MWUI_IMAGE)
            continue;
        const MoTechImage *image = UI_AssetsImage(assets, boxes[i].node->text_key);
        if (!image || image->width == 0 || image->height == 0)
            return MOTECH_ERR_NOT_FOUND;
        const float bw = boxes[i].rect.x1 - boxes[i].rect.x0, bh = boxes[i].rect.y1 - boxes[i].rect.y0;
        if (!has_area(boxes[i].rect))
            continue;
        const uint8_t tone = boxes[i].node->silhouette ? 0 : 255;
        const MoTechColor tint = {tone, tone, tone, node_alpha(boxes[i].node)};
        int status;
        if (boxes[i].node->fit == MWUI_FIT_COVER) {
            status = draw_part(r, image, cover_part((float)image->width, (float)image->height, bw, bh, 0.5f), boxes[i].rect,
                               tint);
        } else if (boxes[i].node->fit == MWUI_FIT_STRETCH) {
            status = draw_part(r, image, (MoTechRect){0.0f, 0.0f, 1.0f, 1.0f}, boxes[i].rect, tint);
        } else if (boxes[i].node->fit == MWUI_FIT_TILE_DOWN) {
            status = draw_tiled_down(r, image, &boxes[i], tint);
        } else {
            const float px_aspect = boxes[i].node->pixel_aspect > 0.0f ? boxes[i].node->pixel_aspect : 1.0f;
            const float disp_w = (float)image->width * px_aspect;
            const float disp_h = (float)image->height;
            const float fit = fminf(bw / disp_w, bh / disp_h);
            const float w = disp_w * fit, h = disp_h * fit;
            const MoTechQuad q = {.dst = {boxes[i].rect.x0 + (bw - w) * 0.5f, boxes[i].rect.y0 + (bh - h) * 0.5f, w, h},
                                  .src = {0.0f, 0.0f, (float)image->width, (float)image->height},
                                  .image = image,
                                  .color = tint};
            status = r->draw_quad(r->self, &q);
        }
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/**
 * Draws every MWUI_CAP node: the steel cap its binding shows, centred in its box. A binding that holds nothing draws
 * nothing.
 * @return a MoTechStatus, MOTECH_ERR_CONTRACT for a cap node with no binding key
 * @param r the r
 * @param boxes the boxes
 * @param n the n
 * @param scale the scale
 */
static int draw_caps(const MoTechRendererApi *r, const MwuiBox *boxes, int n, float scale)
{
    for (int i = 0; i < n; ++i) {
        if (boxes[i].node->kind != MWUI_CAP)
            continue;
        const char *binding = boxes[i].node->value_key;
        if (!binding)
            return MOTECH_ERR_CONTRACT;
        SteelCap cap;
        if (steel_cap_for_binding(binding, &cap) < 0)
            continue;
        int cap_w = 0, cap_h = 0;
        steel_cap_size(&cap, &cap_w, &cap_h);
        const float w = (float)cap_w * scale, h = (float)cap_h * scale;
        const MwuiRect rc = boxes[i].rect;
        const MoTechRect dst = {(rc.x0 + rc.x1 - w) * 0.5f, (rc.y0 + rc.y1 - h) * 0.5f, w, h};
        const int status = steel_cap_emit(&cap, r, dst, (MoTechColor){255, 255, 255, 255});
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/** The most bytes of words on one side of an inline keycap, the end mark included. */
enum { CAP_SIDE_BYTES = 64 };

/** A line cut at its inline keycap. */
typedef struct CapLine {
    char head[CAP_SIDE_BYTES]; /* the words before the cap */
    char tail[CAP_SIDE_BYTES]; /* the words after it */
    SteelCap cap;
} CapLine;

/** The widths of a cut line in target pixels. */
typedef struct CapSpans {
    float head, cap, tail; /* the words before the cap, the cap, the words after it */
    float lead, trail;     /* the room between the head and the cap, and between the cap and the tail */
} CapSpans;

/**
 * Cuts a line at its inline keycap.
 * @return 1 for a line with a cap, 0 for plain words, or MOTECH_ERR_FORMAT for a mark with no partner, a second cap, a key
 *         that names no cap or words too long to hold
 * @param line the line
 * @param cut receives the parts of a line with a cap
 */
static int cut_line(const char *line, CapLine *cut)
{
    const char mark = MWUI_CAP_MARK[0];
    const char *open = strchr(line, mark);
    if (!open)
        return 0;
    const char *close = strchr(open + 1, mark);
    if (!close || strchr(close + 1, mark))
        return MOTECH_ERR_FORMAT;
    const size_t head = (size_t)(open - line), key_bytes = (size_t)(close - open - 1), tail = strlen(close + 1);
    char key[STEEL_CAP_KEY_MAX];
    if (head >= sizeof cut->head || tail >= sizeof cut->tail || key_bytes >= sizeof key)
        return MOTECH_ERR_FORMAT;
    memcpy(cut->head, line, head);
    cut->head[head] = '\0';
    memcpy(cut->tail, close + 1, tail + 1);
    memcpy(key, open + 1, key_bytes);
    key[key_bytes] = '\0';
    return steel_cap_from_key(key, &cut->cap) == 0 ? 1 : MOTECH_ERR_FORMAT;
}

/**
 * Measures a cut line. The cap is one glyph of the line, as tall as the line: the letter spacing stands between it and the
 * words on either side, with the steel cap's own trailing gap before the words that follow.
 * @return the width of the line in target pixels, or a negative value for words the font cannot measure
 * @param font the font
 * @param cut the cut line
 * @param glyph_h the glyph box height
 * @param spans receives the widths of the parts
 */
static float measure_cut(const UI_Font *font, const CapLine *cut, float glyph_h, CapSpans *spans)
{
    const float archive_px = glyph_h / (float)font->metrics.line_height;
    const float spacing = (float)font->metrics.letter_spacing * archive_px;
    int cap_w = 0, cap_h = 0;
    steel_cap_size(&cut->cap, &cap_w, &cap_h);
    *spans = (CapSpans){.cap = glyph_h * (float)cap_w / (float)cap_h};
    if (cut->head[0]) {
        spans->head = UI_TextMeasure(font, cut->head, glyph_h);
        spans->lead = spacing;
    }
    if (cut->tail[0]) {
        spans->tail = UI_TextMeasure(font, cut->tail, glyph_h);
        spans->trail =
            spacing + (float)steel_cap_inline_trail_gap(&cut->cap, font->metrics.letter_spacing) * archive_px;
    }
    if (spans->head < 0.0f || spans->tail < 0.0f)
        return -1.0f;
    return spans->head + spans->lead + spans->cap + spans->trail + spans->tail;
}

/**
 * Measures a line of a row, its inline keycap included.
 * @return the width in target pixels, or a negative value for a line that cannot be measured
 * @param font the font
 * @param line the line
 * @param glyph_h the glyph box height
 */
static float measure_line(const UI_Font *font, const char *line, float glyph_h)
{
    CapLine cut;
    CapSpans spans;
    const int found = cut_line(line, &cut);
    if (found == 0)
        return UI_TextMeasure(font, line, glyph_h);
    return found > 0 && glyph_h > 0.0f ? measure_cut(font, &cut, glyph_h, &spans) : -1.0f;
}

/**
 * Draws a line of a row: plain words through the font, a line with a keycap as its words, the cap and its words. The cap
 * takes the opacity of the words and keeps its own colors.
 * @return a MoTechStatus, MOTECH_ERR_FORMAT for a broken cap mark
 * @param font the font
 * @param r the r
 * @param line the line
 * @param box the box fit_box answered for the line
 * @param align the align
 * @param style the style bank
 * @param color the tint
 */
static int emit_line(const UI_Font *font, const MoTechRendererApi *r, const char *line, UI_TextBox box,
                     UI_TextAlign align, UI_FontStyle style, MoTechColor color)
{
    CapLine cut;
    const int found = cut_line(line, &cut);
    if (found < 0)
        return found;
    if (found == 0)
        return UI_TextEmitStyle(font, r, line, box, align, style, color);
    CapSpans spans;
    const float h = box.y1 - box.y0, width = measure_cut(font, &cut, h, &spans);
    if (width < 0.0f)
        return MOTECH_ERR_FORMAT;
    const float left = roundf(align == UI_TEXT_CENTRE  ? (box.x0 + box.x1 - width) * 0.5f
                              : align == UI_TEXT_RIGHT ? box.x1 - width
                                                       : box.x0);
    const float cap_x = left + spans.head + spans.lead, tail_x = cap_x + spans.cap + spans.trail;
    /* a pixel of room past the words: the layout refuses a box a rounding error too narrow */
    int status = UI_TextEmitStyle(font, r, cut.head, (UI_TextBox){left, box.y0, left + spans.head + 1.0f, box.y1},
                                  UI_TEXT_LEFT, style, color);
    if (status == MOTECH_OK)
        status = steel_cap_emit(&cut.cap, r, (MoTechRect){cap_x, box.y0, spans.cap, h},
                                (MoTechColor){255, 255, 255, color.a});
    if (status == MOTECH_OK)
        status = UI_TextEmitStyle(font, r, cut.tail, (UI_TextBox){tail_x, box.y0, tail_x + spans.tail + 1.0f, box.y1},
                                  UI_TEXT_LEFT, style, color);
    return status;
}

/**
 * Fits a line to its box by the one scale of the archive: a line wider than its box at the box height is drawn in a box
 * that is shorter by the same ratio, centred on the same middle, so every glyph keeps its archive proportion. A line that
 * fits keeps its box. A box under a quarter of the natural width is a wrong layout at every size. A line that cannot get a
 * pixel tall otherwise draws nothing.
 * @return MOTECH_OK, or MOTECH_ERR_FULL for a box under a quarter of the line's natural width
 * @param font the font
 * @param line the line
 * @param box the box the row offers, replaced by the box to draw the line in
 * @param draws receives false for a line under one pixel tall
 */
static int fit_box(const UI_Font *font, const char *line, UI_TextBox *box, bool *draws)
{
    const float box_w = box->x1 - box->x0, box_h = box->y1 - box->y0;
    *draws = false;
    if (!(box_h > 0.0f))
        return MOTECH_OK;
    const float natural = measure_line(font, line, box_h);
    if (natural > 0.0f && !(box_w >= natural * k_fit_floor))
        return MOTECH_ERR_FULL;
    float h = box_h;
    if (natural > box_w + 0.001f) {
        h = floorf(box_h * box_w / natural);
        const float mid = (box->y0 + box->y1) * 0.5f;
        *box = (UI_TextBox){box->x0, mid - h * 0.5f, box->x1, mid + h * 0.5f};
    }
    *draws = h >= 1.0f;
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
        if (node->kind == MWUI_IMAGE || node->kind == MWUI_VIEWPORT || node->kind == MWUI_CAP || node->kind == MWUI_FILL)
            continue;
        const bool meter = node->kind == MWUI_SLIDER || node->kind == MWUI_BAR;
        const bool row = node->kind == MWUI_CHOICE || node->kind == MWUI_TEXT_ENTRY || meter;
        const MwuiRect rc = boxes[i].rect;
        const bool skinned = mwui_node_skin(node) != MWUI_SKIN_NONE;
        const bool pause = scene->backdrop == UI_BACKDROP_PAUSE && !node->plain;
        const UI_Font *font = node->plain || node->thin ? UI_AssetsPromptFont(assets) : UI_AssetsFont(assets);
        /* A skinned row draws its words at the archive's one font scale, or in the middle eight tenths of a row too low for
         * it. A pause row keeps the size its screen zooms it to. A line of a notice is as low as its words, so it has no such
         * middle and draws at the archive's font scale up to its whole height. */
        const float row_h = rc.y1 - rc.y0;
        const float over = row_h - (float)font->metrics.line_height * scene->theme->spacing.font_px * scale;
        const float inset_y = node->caption || node->bare  ? fmaxf(over, 0.0f) * 0.5f
                              : !skinned && !node->heading ? 0.0f
                              : pause       ?fminf(1.5f * scale, row_h * 0.10f)
                                            : fmaxf(over, row_h * 0.20f) * 0.5f;
        const float y0 = rc.y0 + inset_y, y1 = rc.y1 - inset_y;
        const float x_left = row ? rc.x0 + pad : rc.x0, x_right = row ? rc.x1 - pad : rc.x1;
        const float gutter = row ? 4.0f * scale : 0.0f;
        const char *label_line = node->text_key
            ? (node->text_key[0] == MWUI_LITERAL_PREFIX ? node->text_key + 1 : scene->text(scene->user, node->text_key))
            : nullptr;
        const char *value_line = node->value_key
            ? (node->value_key[0] == MWUI_LITERAL_PREFIX ? node->value_key + 1 : scene->text(scene->user, node->value_key))
            : nullptr;
        if (node->text_key && !label_line)
            return MOTECH_ERR_NOT_FOUND;
        if (node->value_key && !value_line)
            return MOTECH_ERR_NOT_FOUND;
        /* On a target so small that a row of the page is under a pixel high, its box is a rounding and holds no words. */
        if (node->bare && node->cells.h * scale < 1.0f)
            continue;
        float mid = x_right;
        float meter_vw = 0.0f; /* the room a meter's level reads in, left of its track so it never crosses the fill */
        if (meter) {
            mid = x_right - track_w;
            if (value_line)
                meter_vw = fmaxf(0.0f, UI_TextMeasure(UI_AssetsFont(assets), value_line, y1 - y0));
        } else if (row && x_right > x_left) {
            const float avail = x_right - x_left - 2.0f * gutter;
            const float natural_h = y1 - y0;
            const float lw = label_line ? fmaxf(0.0f, UI_TextMeasure(UI_AssetsFont(assets), label_line, natural_h)) : 0.0f;
            const float vw = value_line ? fmaxf(0.0f, UI_TextMeasure(UI_AssetsFont(assets), value_line, natural_h)) : 0.0f;
            if (avail > 0.0f && lw + vw <= avail) {
                mid = x_left + lw + (avail - lw - vw) * 0.5f + gutter;
            } else if (lw + vw > 0.0f) {
                const float share = fminf(fmaxf(lw / (lw + vw), 0.35f), 0.65f);
                mid = x_left + (x_right - x_left) * share;
            } else {
                mid = (x_left + x_right) * 0.5f;
            }
        }
        /* The gold of the menu text is in the normal glyph bank: a row shows its state by the alpha it draws that gold at, and
         * a caption that is no row is opaque. Every line of a notice is an idle row, the one that takes the press too. A plain
         * prompt is the one flat tint of the subtle color. */
        UI_FontStyle style = (UI_FontStyle)node->bank;
        MoTechColor color = {255, 255, 255, 255};
        if (node->caption) {
            color = color_of(scene->theme->color[MWUI_COLOR_ROW]);
        } else if (boxes[i].focusable || node->disabled || (node->bare && node->id != 0)) {
            /* A bare label with the id of a row is a part of that row and lights up with it. */
            const bool focused = node->id != 0 && node->id == scene->focus_id;
            color = color_of(scene->theme->color[node->disabled ? MWUI_COLOR_ROW_DISABLED
                                                 : focused      ? MWUI_COLOR_ROW_FOCUS
                                                                : MWUI_COLOR_ROW]);
        }
        if (node->plain) {
            float fade = (scene->level && node->id != 0) ? scene->level(scene->user, node->id) : 1.0f;
            if (!(fade > 0.0f))
                fade = 1.0f;
            else if (fade > 1.0f)
                fade = 1.0f;
            color = color_of(scene->theme->color[MWUI_COLOR_TEXT_SUBTLE]);
            color.a = (uint8_t)lroundf((float)color.a * fade);
        }
        /* Every pause row is the white bank at full opacity, focused or not: the focus shows as a bar under the words. A
         * disabled row keeps the normal glyphs under its own tint. No row of any scene draws a shadow. */
        if (pause) {
            style = node->disabled ? UI_FONT_STYLE_NORMAL : UI_FONT_STYLE_HIGHLIGHT;
            color = color_of(scene->theme->color[node->disabled ? MWUI_COLOR_PAUSE_TEXT_DISABLED : MWUI_COLOR_PAUSE_TEXT]);
        }
        color.a = blend_alpha(color.a, node);
        for (int part = 0; part < 2; ++part) {
            const char *line = part == 0 ? label_line : value_line;
            if (!line)
                continue;
            UI_TextBox box;
            UI_TextAlign align;
            if (part == 0) {
                const float lx1 = meter ? fmaxf(x_left + scale, mid - 2.0f * gutter - meter_vw)
                                  : row ? fmaxf(x_left + scale, mid - gutter) : x_right;
                box = (UI_TextBox){x_left, y0, lx1, y1};
                align = !row && !node->lead &&
                                (node->kind == MWUI_LABEL || node->kind == MWUI_BUTTON || node->kind == MWUI_TABS)
                            ? UI_TEXT_CENTRE
                            : UI_TEXT_LEFT;
                if (node->align != MWUI_ALIGN_AUTO)
                    align = node->align == MWUI_ALIGN_LEFT    ? UI_TEXT_LEFT
                            : node->align == MWUI_ALIGN_RIGHT ? UI_TEXT_RIGHT
                                                              : UI_TEXT_CENTRE;
            } else if (meter) { /* the level reads in the gap before the track, flush against it */
                box = (UI_TextBox){fmaxf(x_left + scale, mid - gutter - meter_vw), y0, mid - gutter, y1};
                align = UI_TEXT_RIGHT;
            } else {
                const float rx0 = fminf(x_right - scale, mid + gutter);
                box = (UI_TextBox){rx0, y0, x_right, y1};
                align = UI_TEXT_RIGHT;
            }
            bool draws = false;
            int status = fit_box(font, line, &box, &draws);
            if (status == MOTECH_OK && draws)
                status = emit_line(font, r, line, box, align, style, color);
            if (status != MOTECH_OK)
                return status;
        }
    }
    return MOTECH_OK;
}

/**
 * Draws the skins of the boxes. A focused row wears the focus bar, pulsing, and its focus skin.
 * @return a MoTechStatus
 * @param assets the assets
 * @param r the r
 * @param scene the scene, its focus already set
 * @param boxes the boxes
 * @param n the n
 * @param scale the scale
 * @param pulse the opacity of the focus drawing this frame
 */
static int draw_skins(const UI_Assets *assets, const MoTechRendererApi *r, const UI_Scene *scene, const MwuiBox *boxes,
                      int n, float scale, uint8_t pulse)
{
    for (int i = 0; i < n; ++i) {
        const MwuiRect rc = boxes[i].rect;
        if (!(rc.x1 > rc.x0) || !(rc.y1 > rc.y0))
            continue;
        if (boxes[i].node->plain || boxes[i].node->caption || boxes[i].node->bare)
            continue;
        const bool focused = boxes[i].focusable && scene->focus_id != 0 && boxes[i].node->id == scene->focus_id;
        /* A pause scene draws its panels and one flat bar under the focused row: no row skin and no focus bar skin. */
        if (scene->backdrop == UI_BACKDROP_PAUSE && boxes[i].node->kind != MWUI_PANEL) {
            if (focused) {
                MoTechColor bar = color_of(scene->theme->color[MWUI_COLOR_PAUSE_FOCUS]);
                bar.a = blend_alpha(bar.a, boxes[i].node);
                const int drawn_bar = draw_solid(r, rc, bar);
                if (drawn_bar != MOTECH_OK)
                    return drawn_bar;
            }
            continue;
        }
        MwuiSkin skin = mwui_node_skin(boxes[i].node);
        int status = MOTECH_OK;
        const MwuiNode *node = boxes[i].node;
        if (focused)
            status = draw_skin(assets, r, scene->theme, MWUI_SKIN_FOCUS_BAR, rc, scale, blend_alpha(pulse, node));
        if (focused && skin == MWUI_SKIN_BUTTON && status == MOTECH_OK) {
            status = draw_skin(assets, r, scene->theme, MWUI_SKIN_BUTTON_FOCUS, rc, scale, blend_alpha(pulse, node));
        } else if (skin != MWUI_SKIN_NONE && status == MOTECH_OK) {
            status = draw_skin(assets, r, scene->theme, skin, rc, scale, node_alpha(node));
        }
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/**
 * Draws one scene: the backdrop, the skins, the bars, the images, the keycaps and the words.
 * @return a MoTechStatus
 * @param assets the assets
 * @param renderer the renderer
 * @param frame the scene with its lifecycle, its focus already set
 * @param target_w the target w
 * @param target_h the target h
 * @param pulse the opacity of the focus drawing this frame
 * @param world_live whether a match runs behind the menu
 */
static int emit_scene(const UI_Assets *assets, const MoTechRendererApi *renderer, const Frame *frame, float target_w,
                      float target_h, uint8_t pulse, bool world_live)
{
    const UI_Scene *scene = &frame->scene;
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    int n = 0;
    float scale = 0.0f;
    if (solve_scene(scene, target_w, target_h, boxes, &n, &scale) < 0)
        return MOTECH_ERR_CONTRACT;
    const bool words_up = frame->tr.x >= 1.0f && frame->tr.y >= 1.0f;
    /* The render between the last tick of an opening and the one before it still stands at the overshoot: the extent
     * decides, not the state of the newest tick. */
    if (frame->tr.state != MWUI_OPEN || frame->tr.x != 1.0f || frame->tr.y != 1.0f)
        apply_open(boxes, n, frame->tr.x, frame->tr.y);
    const MwuiRect whole = {0.0f, 0.0f, target_w, target_h};
    int status = draw_wallpaper_open(assets, renderer, scene, boxes, n, world_live, whole, scale);
    if (status == MOTECH_OK)
        status = draw_overlay(assets, renderer, scene->theme, scene->backdrop, whole, scale);
    if (status == MOTECH_OK)
        status = draw_skins(assets, renderer, scene, boxes, n, scale, pulse);
    if (status == MOTECH_OK && words_up)
        status = draw_bars(assets, renderer, scene, boxes, n, scale);
    if (status == MOTECH_OK && words_up)
        status = draw_images(assets, renderer, scene->theme, boxes, n);
    if (status == MOTECH_OK && words_up)
        status = draw_caps(renderer, boxes, n, scale);
    if (status == MOTECH_OK && words_up)
        status = draw_words(assets, renderer, scene, boxes, n, scale);
    return status;
}

/**
 * Tells whether a tree holds a window on the 3D under the menus.
 * @return true for a tree with a window viewport
 * @param node the root of the tree
 */
static bool has_window(const MwuiNode *node)
{
    if (node->kind == MWUI_VIEWPORT && node->window)
        return true;
    for (int i = 0; i < node->child_count; ++i)
        if (has_window(&node->children[i]))
            return true;
    return false;
}

/**
 * Draws every layer's scene from the HUD up through the renderer table, inside a begin_frame and end_frame the caller
 * owns. No scene draws nothing and is not an error.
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
    Frame frame[UI_LAYER_COUNT];
    pthread_mutex_lock(&g_lock);
    for (int l = 0; l < UI_LAYER_COUNT; ++l) {
        frame[l].have = g_layer[l].have;
        frame[l].scene = g_layer[l].scene;
        frame[l].scene.focus_id = g_layer[l].nav.focus;
        frame[l].holding = g_layer[l].holding;
        frame[l].tr = mwui_transition_at(&g_layer[l].before, &g_layer[l].tr, g_phase);
    }
    const bool world_live = g_world_live;
    /* the menu ticks the render stands at: the newest tick, less the share of the step the render has not reached */
    const double smooth_ticks = g_pulse_ticks > 0u ? (double)g_pulse_ticks - 1.0 + g_phase : 0.0;
    const float phase = (float)(fmod(smooth_ticks, (double)PULSE_TICKS) / (double)PULSE_TICKS);
    g_target_w = target_w;
    g_target_h = target_h;
    pthread_mutex_unlock(&g_lock);
    /* The focus drawing pulses once a second between 0.7 and 1.0 of its opacity. */
    const uint8_t pulse = (uint8_t)lroundf(255.0f * (0.85f + 0.15f * sinf(6.2831853f * phase)));
    /* A holding layer draws its backdrop with no panel, as the cartridge's screen holds between its close and open. */
    bool shown[UI_LAYER_COUNT];
    int first = 0; /* a scene with a window hides the scenes below it, or they would stand in the window */
    for (int l = 0; l < UI_LAYER_COUNT; ++l) {
        shown[l] = frame[l].have && (mwui_transition_visible(&frame[l].tr) || frame[l].holding);
        if (shown[l] && has_window(frame[l].scene.root))
            first = l;
    }
    for (int l = first; l < UI_LAYER_COUNT; ++l) {
        if (!shown[l])
            continue;
        const int status = emit_scene(assets, renderer, &frame[l], target_w, target_h, pulse, world_live);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}
