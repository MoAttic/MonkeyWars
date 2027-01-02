/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_scene.c
 * @brief The declarative menu: one scene per layer, lifecycle, input and emission through the renderer ABI.
 */
#include "ui_scene.h"
#include "archive_art.h"
#include "glass_shade.h"

#include <math.h>
#include <pthread.h>
#include <string.h>

#include "motech/status.h"
#include "motech/viewport.h"
#include "mwui_flicker.h"
#include "steel_caps.h"
#include "sys/sys_progress_bar.h"
#include "ui_glass.h"
#include "ui_mark.h"
#include "ui_shade.h"
#include "ui_trail.h"

/**
 * One layer: its scene, whether it holds one, its focus, its run and the screen change queued behind its closing.
 * A queued change is the cartridge's own: the scene goes out, the backdrop stands bare, and the next scene comes in. The type of
 * each scene names its animations and its sounds. Two scenes that wear the same consoles change in place, and a still panel
 * takes the place of any scene at once.
 */
typedef struct Layer {
    MwuiNav nav;
    MenuRun run;
    UI_Scene scene;
    UI_Scene next;     /* the scene that installs once the closing and the wait end */
    double age;        /* how long its scene has stood open, the clock of the rising band */
    unsigned pending;  /* MWUI_EVENT_* bits raised since the last step, reported by the next one */
    MenuSounds sounds; /* what was raised since the last step, handed on by the next one */
    bool have;
    bool queued;  /* next is waiting behind the closing or the wait */
    bool holding; /* the closing ended and the wait runs */
    bool due;     /* the wait ended behind a cover: the next step installs, so a cover lifted before it hides nothing */
    bool ended;   /* the last closing ended on the newest step. The layer holds nothing, and a render behind that step still
                     draws the end of it */
} Layer;

/** What one emit draws a layer from, copied out of the locked state. */
typedef struct Frame {
    double age;      /* how long its scene has stood open */
    UI_Scene scene;
    MenuFrame moves; /* what its animations move */
    float dip;      /* the depth of the static in its panes of glass, 0 at rest */
    float late;      /* how far its late pictures are in, 0 to 1 */
    float glass;     /* how much of the glass over an arena that came in is left, 0 to 1 */
    int marked;      /* the row the pointer marks, 0 for none */
    bool pointed;    /* the pointer gave the last input to its scene and stands at */
    float x, y;      /* this place on the target */
    MwuiTarget on;   /* the row the pointer is on where it stands and the part of it, none while doors slide */
    MenuView view;
    bool shown;
    bool holding;
} Frame;

/** The wallpaper keeps this share of the rock's height overflow above the window: the rock is centred. */
static const float k_wallpaper_bias = 0.5f;
/** The seconds of one focus pulse, the triangle wave of the respawn prompt of the original: 512 steps, 20 on each of its 30
 * draws a second. */
static const double k_pulse_seconds = 512.0 / 20.0 / 30.0;
/** The times its colour the chosen row shows at the foot and at the peak of a pulse. */
static const float k_swing_low = 0.9f, k_swing_high = 1.25f;
/** Taken off a time that is compared: far under any step, far over the rounding of a sum of steps. */
static const double k_rounding_seconds = 1e-6;
/** The clear columns every glyph of the menu font ends in. A centred line of glass moves right by half of them, so its ink
 * stands in the middle. */
static const float k_ink_trail = 3.0f;
/** The least share of its natural width a line may be given: below it the layout is wrong. */
static const float k_fit_floor = 0.25f;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static Layer g_layer[UI_LAYER_COUNT];
static float g_target_w, g_target_h;
static bool g_world_live;
static _Atomic bool g_arena_waits;          /* the arena of the menu has no picture yet */
static _Atomic float g_arena_age = 1000.0f; /* the seconds since it has one, from the start long enough for clear glass */
static MenuSounds g_sounds;                 /* what the steps since the last take sound */
static double g_pulse;                      /* the seconds into the focus pulse */
static double g_step;                       /* the length of the newest step */
/** The static of each layer's panes. A scene that installs rests it, and its random stream runs on. */
static MwuiFlicker g_static[UI_LAYER_COUNT];

/** The scene of one view of a split screen. */
typedef struct ViewScene {
    UI_Scene scene;
    UI_ViewPlace place;
    bool have;
} ViewScene;

static ViewScene g_view[UI_SCENE_VIEWS];

/** The random stream the panes of the lowest layer start from, each layer above one further. */
#define STATIC_SEED 0x9E3779B9u

/**
 * Tells whether a number names a layer.
 * @param layer the number
 * @return true for a layer in range
 */
static bool layer_known(int layer)
{
    return layer >= 0 && layer < UI_LAYER_COUNT;
}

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
 * @return true for a scene with a tree, a theme, words, a type, a backdrop in range and a design size
 */
static bool scene_valid(const UI_Scene *scene)
{
    if (!scene || !scene->root || !scene->theme)
        return false;
    if (!scene->text || UI_ScreenTypeCheck(scene->type) != MOTECH_OK)
        return false;
    if (scene->backdrop < UI_BACKDROP_BLACK || scene->backdrop >= UI_BACKDROP_COUNT)
        return false;
    /* A page in consoles slides them, and no other scene has any. */
    if ((scene->root->chrome != 0) != (scene->type->in_anim->frame == MENU_FRAME_STEEL))
        return false;
    return scene->design_w > 0.0f && scene->design_h > 0.0f;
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
 * Tells whether a rectangle holds a pixel.
 * @param box the box
 * @return true for a box with area
 */
static bool has_area(MwuiRect box)
{
    return box.x1 > box.x0 && box.y1 > box.y0;
}

/**
 * Finds how much of the glass of an empty bay a render draws.
 * @return 1 while the arena has no picture, then less down to 0
 */
static float arena_glass(void)
{
    if (g_arena_waits)
        return 1.0f;
    const double since = (double)g_arena_age - menu_lag();
    return (float)fmin(fmax(1.0 - since / MENU_ARENA_SECONDS, 0.0), 1.0);
}

/**
 * Drops the boxes of an empty bay that its arena has taken over: the words at once, the glass once it is clear.
 * @param boxes the solved boxes, packed in place
 * @param n the box count
 * @return the count of boxes left
 */
static int drop_waited(MwuiBox *boxes, int n)
{
    const bool waits = g_arena_waits, glass = arena_glass() > 0.0f;
    int kept = 0;
    for (int i = 0; i < n; ++i) {
        const bool stands = boxes[i].node->kind == MWUI_LABEL ? waits : glass;
        if (!boxes[i].node->waits || stands)
            boxes[kept++] = boxes[i];
    }
    return kept;
}

/**
 * Narrows the graphic of a choice to the part of its viewport the 3D model in it turns in.
 * @param boxes the solved boxes
 * @param n the box count
 * @param model the model, with id 0 for none
 * @param target_w the target w
 * @param target_h the target h
 */
static void narrow_graphic(MwuiBox *boxes, int n, const UI_ModelBound *model, float target_w, float target_h)
{
    for (int i = 0; model->id != 0 && i < n; ++i) {
        const MwuiNode *node = boxes[i].node;
        if (node->kind != MWUI_VIEWPORT || node->graphic_of != model->id)
            continue;
        const MwuiRect view = boxes[i].rect, box = model->box;
        boxes[i].rect = (MwuiRect){fmaxf(view.x0, box.x0 * target_w), fmaxf(view.y0, box.y0 * target_h),
                                   fminf(view.x1, box.x1 * target_w), fminf(view.y1, box.y1 * target_h)};
    }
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
    /* The words of a cartridge page keep the size of a 4:3 fit in the target, so a wide window does not grow them. */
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
    *count = drop_waited(boxes, n);
    narrow_graphic(boxes, *count, &scene->model, target_w, target_h);
    *scale_out = scale;
    return 1;
}

/**
 * Gives the rect of a pane of glass as the pose has it.
 * @param rest the rect at rest
 * @param glass the glass of the pose
 * @return the rect
 */
static MwuiRect glass_rect(MwuiRect rest, MenuGlass glass)
{
    const float w = rest.x1 - rest.x0, h = rest.y1 - rest.y0;
    return (MwuiRect){rest.x0 + w * glass.x0, rest.y0 + h * glass.y0, rest.x0 + w * glass.x1, rest.y0 + h * glass.y1};
}

/**
 * Puts every outermost panel and what it holds where the glass of the pose stands within the panel's rect.
 * @param boxes the solved boxes, parents before children
 * @param n the box count
 * @param glass the glass of the pose
 */
static void apply_glass(MwuiBox *boxes, int n, MenuGlass glass)
{
    int i = 0;
    while (i < n) {
        if (boxes[i].node->kind != MWUI_PANEL) {
            ++i;
            continue;
        }
        const int depth = boxes[i].depth;
        const MwuiRect rest = boxes[i].rect;
        const float left = rest.x0 + (rest.x1 - rest.x0) * glass.x0, top = rest.y0 + (rest.y1 - rest.y0) * glass.y0;
        const float sx = glass.x1 - glass.x0, sy = glass.y1 - glass.y0;
        int j = i;
        do {
            boxes[j].rect.x0 = left + (boxes[j].rect.x0 - rest.x0) * sx;
            boxes[j].rect.x1 = left + (boxes[j].rect.x1 - rest.x0) * sx;
            boxes[j].rect.y0 = top + (boxes[j].rect.y0 - rest.y0) * sy;
            boxes[j].rect.y1 = top + (boxes[j].rect.y1 - rest.y0) * sy;
            ++j;
        } while (j < n && boxes[j].depth > depth);
        i = j;
    }
}

/**
 * Finds the door a box slides with.
 * @param node the node of the box
 * @param hold the hold it stands in
 * @return the door, or MWUI_DOOR_NONE for a box that is no part of the steel of a side
 */
static MwuiDoor door_of(const MwuiNode *node, MwuiHold hold)
{
    if (node->door != MWUI_DOOR_NONE || node->pane || node->kind == MWUI_PAGE)
        return node->door;
    if (hold == MWUI_HOLD_LEFT)
        return MWUI_DOOR_LEFT;
    return hold == MWUI_HOLD_RIGHT ? MWUI_DOOR_RIGHT : MWUI_DOOR_NONE;
}

/**
 * Finds how far each door stands out of its place. Each side moves outward by the same share of the 4:3 picture, however wide
 * the window is.
 * @param shown how far the doors are in, 0 gone and 1 at rest
 * @param w the target width
 * @param h the target height
 * @return the way in target pixels
 */
static float door_travel(float shown, float w, float h)
{
    return (1.0f - shown) * MENU_DOOR_TRAVEL * fminf(w, h * 4.0f / 3.0f);
}

/**
 * Moves every box that slides with a console of a cartridge page out past its side of the screen, leaves what stays where it is and
 * drops every other box: the glass between the consoles and what stands on it show once the doors are shut.
 * @param boxes the solved boxes, parents before children
 * @param n the box count
 * @param shown how far the doors are in, 0 gone and 1 at rest
 * @param whole the whole target
 * @return the number of boxes kept, at the front of the array
 */
static int slide_doors(MwuiBox *boxes, int n, float shown, MwuiRect whole)
{
    const bool gone = !(shown > 0.0f);
    MwuiHold held[UI_SCENE_MAX_BOXES];
    int kept = 0;
    const float travel = door_travel(shown, whole.x1 - whole.x0, whole.y1 - whole.y0);
    for (int i = 0; i < n; ++i) {
        const int depth = boxes[i].depth;
        const MwuiNode *node = boxes[i].node;
        if (node->hold != MWUI_HOLD_PAGE)
            held[depth] = node->hold;
        else
            held[depth] = depth > 0 ? held[depth - 1] : MWUI_HOLD_CENTRE;
        const MwuiDoor door = door_of(node, held[depth]);
        if (door == MWUI_DOOR_NONE ? !node->stays : gone)
            continue;
        float x = 0.0f;
        if (door != MWUI_DOOR_NONE)
            x = door == MWUI_DOOR_RIGHT ? travel : -travel;
        boxes[kept] = boxes[i];
        boxes[kept].rect.x0 += x;
        boxes[kept++].rect.x1 += x;
    }
    return kept;
}

/**
 * Tells whether one scene takes the place of another with no motion: a still panel follows, which stands at once over
 * the match, or both pages wear the same consoles.
 * @param shown the scene on the layer
 * @param next the scene that follows
 * @return true for a change in place
 */
static bool changes_in_place(const UI_Scene *shown, const UI_Scene *next)
{
    if (next->type->in_anim->frame == MENU_FRAME_STILL)
        return true;
    return next->root->chrome != 0 && shown->root->chrome == next->root->chrome;
}

/**
 * Tells whether a run is on its way out or gone.
 * @param run the run
 * @return true for a run that leaves
 */
static bool run_leaves(const MenuRun *run)
{
    return run->phase == MENU_PHASE_EXIT || run->phase == MENU_PHASE_CLOSED;
}

/**
 * Tells whether a layer takes no input: its scene closes, holds or waits for a queued change. The lock is held.
 * @param l the layer
 * @return true when the layer is leaving
 */
static bool leaving_locked(const Layer *l)
{
    return l->queued || l->holding || run_leaves(&l->run);
}

/**
 * Tells whether the page of a layer still stands: it does not leave, or its closing was asked for since the last step and has not
 * moved. The lock is held.
 * @param l the layer
 * @return true when another page may take its place
 */
static bool stands_locked(const Layer *l)
{
    const bool unmoved = run_leaves(&l->run) && !l->run.stepped;
    return unmoved || !leaving_locked(l);
}

/**
 * Tells whether a sweep covers a layer. What goes behind the black is not heard: the whoosh is its sound. The lock is held.
 * @param l the layer
 * @return true when it does
 */
static bool covered_locked(const Layer *l)
{
    return l != &g_layer[UI_LAYER_COVER] && g_layer[UI_LAYER_COVER].have;
}

/**
 * Names what the page of a layer sounds as it departs. A page behind a sweep is not heard. The lock is held.
 * @param l the layer
 * @return the sound
 */
static MenuSound departure_locked(const Layer *l)
{
    return covered_locked(l) ? MENU_SOUND_NONE : l->scene.type->out_sound;
}

/**
 * Adds what the page of a layer sounds for the events of its rows and its static. The lock is held.
 * @param l the layer
 * @param events MWUI_EVENT_* bits
 * @param sounds receives the sounds
 */
static void hear_locked(const Layer *l, unsigned events, MenuSounds *sounds)
{
    const UI_ScreenType *type = l->scene.type;
    const struct {
        int event;
        MenuSound sound;
    } heard[] = {{MWUI_EVENT_MOVE_SOUND, type->move_sound}, {MWUI_EVENT_TURN, type->turn_sound},
                 {MWUI_EVENT_STRAP, type->strap_sound},     {MWUI_EVENT_LEVEL, MENU_SOUND_LEVEL},
                 {MWUI_EVENT_REFUSE, MENU_SOUND_STRAP},     {MWUI_EVENT_STATIC_SOUND, MENU_SOUND_STATIC},
                 {MWUI_EVENT_CHOICE, MENU_SOUND_LAND},      {MWUI_EVENT_SHIFT, MENU_SOUND_TURN},
                 {MWUI_EVENT_FIGHTER, MENU_SOUND_MEDAL},    {MWUI_EVENT_SKILL, MENU_SOUND_PLACE},
                 {MWUI_EVENT_SKIN, MENU_SOUND_STRAP},       {MWUI_EVENT_TEAM, MENU_SOUND_TICK},
                 {MWUI_EVENT_SLIDE, MENU_SOUND_SLIDE},      {MWUI_EVENT_LAND, MENU_SOUND_LAND}};
    for (size_t i = 0; i < sizeof heard / sizeof heard[0]; ++i)
        if ((events & (unsigned)heard[i].event) != 0)
            menu_sounds_add(sounds, heard[i].sound);
}

/**
 * Raises events on a layer between two steps, with what they sound. The lock is held.
 * @param l the layer
 * @param events MWUI_EVENT_* bits
 */
static void raise_locked(Layer *l, int events)
{
    l->pending |= (unsigned)events;
    hear_locked(l, (unsigned)events, &l->sounds);
}

/**
 * Raises the sound a run still owes, before another run takes its place. The lock is held.
 * @param l the layer
 */
static void settle_due_locked(Layer *l)
{
    const unsigned due = menu_run_take_due(&l->run);
    l->pending |= due;
    if (due != 0)
        menu_sounds_add(&l->sounds, l->run.sound);
}

/**
 * Starts the scene of a layer out. The lock is held.
 * @param l the layer
 */
static void close_locked(Layer *l)
{
    settle_due_locked(l);
    (void)menu_run_close(&l->run, departure_locked(l));
}

/**
 * Puts the static of a layer at rest for a scene that installs. The lock is held.
 * @param layer the layer
 */
static void rest_static_locked(int layer)
{
    const uint32_t seed = g_static[layer].seed;
    mwui_flicker_reset(&g_static[layer], seed ? seed : STATIC_SEED + (uint32_t)layer);
}

/**
 * Finds how far the late pictures of a layer are in for a render. The lock is held.
 * @param l the layer
 * @param lag how far the render stands behind the newest step
 * @return the share, 1 for a layer whose pictures wait for nothing
 */
static float late_locked(const Layer *l, double lag)
{
    /* On the way in the time since the doors shut is below 0, which is none of a picture. */
    if (l->run.in->frame != MENU_FRAME_STEEL || run_leaves(&l->run))
        return 1.0f;
    return menu_late_share(menu_run_after(&l->run) - lag);
}

/**
 * Finds how long the scene of a layer has stood open for a render. The lock is held.
 * @param l the layer
 * @param lag how far the render stands behind the newest step
 * @return the seconds
 */
static double age_locked(const Layer *l, double lag)
{
    /* A scene that leaves keeps the age it left at, and the render may not have come to that yet. */
    const double behind = run_leaves(&l->run) ? fmax(lag - (l->run.seconds - l->run.from), 0.0) : lag;
    return fmax(l->age - behind, 0.0);
}

/**
 * Copies out what a render draws of a layer. The lock is held.
 * @param layer the layer
 * @return the frame
 */
static Frame frame_locked(int layer)
{
    const Layer *l = &g_layer[layer];
    if (!l->have && !l->ended)
        return (Frame){.shown = false};
    const double lag = menu_lag();
    Frame frame = {.scene = l->scene,
                   .view = menu_run_view(&l->run, lag),
                   .moves = l->run.in->frame,
                   .age = age_locked(l, lag),
                   .dip = mwui_flicker_depth(&g_static[layer], lag),
                   .late = late_locked(l, lag),
                   .glass = arena_glass(),
                   .holding = l->holding};
    frame.scene.focus_id = l->nav.focus;
    frame.marked = l->nav.marked;
    frame.pointed = l->nav.pointing && layer == top_locked() && !leaving_locked(l);
    frame.x = l->nav.x;
    frame.y = l->nav.y;
    /* A holding layer draws its backdrop with no panel, as the cartridge's screen holds between its close and open. */
    frame.shown = frame.view.visible || frame.holding;
    return frame;
}

int UI_SceneOwner(int layer)
{
    if (!layer_known(layer))
        return -1;
    pthread_mutex_lock(&g_lock);
    const Layer *l = &g_layer[layer];
    const bool drawn = l->have && !l->holding && l->run.phase != MENU_PHASE_CLOSED;
    const int owner = drawn ? l->scene.owner : -1;
    pthread_mutex_unlock(&g_lock);
    return owner;
}

float UI_SceneDoorShift(int layer, float target_w, float target_h)
{
    if (!layer_known(layer))
        return 0.0f;
    pthread_mutex_lock(&g_lock);
    const Frame frame = frame_locked(layer);
    pthread_mutex_unlock(&g_lock);
    return frame.moves == MENU_FRAME_STEEL ? -door_travel(frame.view.pose.doors, target_w, target_h) : 0.0f;
}

/**
 * Tells whether a tree holds a pane of glass.
 * @return true for a tree with a pane
 * @param node the root of the tree
 */
static bool has_glass(const MwuiNode *node)
{
    if (mwui_node_is_glass(node))
        return true;
    for (int i = 0; i < node->child_count; ++i)
        if (has_glass(&node->children[i]))
            return true;
    return false;
}

/**
 * Puts a scene that has not moved yet on a layer, with its focus and its static fresh. The lock is held.
 * @param layer the layer
 * @param scene the scene, which may be one the layer holds
 */
static void place_locked(int layer, const UI_Scene *scene)
{
    Layer *l = &g_layer[layer];
    l->scene = *scene;
    l->nav = (MwuiNav){.focus = l->scene.focus_id};
    l->age = 0.0;
    rest_static_locked(layer);
}

/**
 * Replaces the state of a layer with a scene that has not moved yet. The lock is held.
 * @param layer the layer
 * @param scene the scene
 */
static void install_locked(int layer, const UI_Scene *scene)
{
    Layer *l = &g_layer[layer];
    memset(l, 0, sizeof *l);
    l->have = true;
    place_locked(layer, scene);
    menu_run_init(&l->run, scene->type->in_anim, scene->type->out_anim);
    g_target_w = scene->design_w;
    g_target_h = scene->design_h;
}

void UI_SceneTarget(float *width, float *height)
{
    pthread_mutex_lock(&g_lock);
    *width = g_target_w;
    *height = g_target_h;
    pthread_mutex_unlock(&g_lock);
}

/**
 * Replaces any scene of the layer and starts it opening with the focus at focus_id.
 * @param layer the layer
 * @param scene the scene
 * @return true on success, false otherwise
 */
bool UI_SceneSet(int layer, const UI_Scene *scene)
{
    if (!layer_known(layer) || !scene_valid(scene))
        return false;
    pthread_mutex_lock(&g_lock);
    Layer *l = &g_layer[layer];
    settle_due_locked(l);
    const unsigned pending = l->pending;
    const MenuSounds sounds = l->sounds;
    install_locked(layer, scene);
    l->pending = pending;
    l->sounds = sounds;
    (void)menu_run_open(&l->run, scene->type->in_sound);
    pthread_mutex_unlock(&g_lock);
    return true;
}

bool UI_SceneShow(int layer, const UI_Scene *scene)
{
    if (!layer_known(layer) || !scene_valid(scene))
        return false;
    pthread_mutex_lock(&g_lock);
    install_locked(layer, scene);
    menu_run_show(&g_layer[layer].run);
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
    if (!layer_known(layer) || !scene_valid(scene))
        return false;
    pthread_mutex_lock(&g_lock);
    Layer *l = &g_layer[layer];
    const bool stands = l->queued || !run_leaves(&l->run);
    const bool ok = l->have && stands;
    if (ok && l->queued) {
        l->next = *scene;
    } else if (ok) {
        const UI_ModelBound model = l->scene.model;
        l->scene = *scene;
        l->scene.model = model;
        l->nav.focus = scene->focus_id;
        MwuiBox boxes[UI_SCENE_MAX_BOXES];
        int n = 0;
        float scale = 0.0f;
        const bool sized = g_target_w > 0.0f && g_target_h > 0.0f;
        l->nav.marked = 0;
        if (sized && l->nav.pointing && solve_scene(&l->scene, g_target_w, g_target_h, boxes, &n, &scale) == 1)
            mwui_nav_follow(&l->nav, boxes, n, l->scene.theme, scale);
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
    if (!layer_known(layer))
        return;
    pthread_mutex_lock(&g_lock);
    memset(&g_layer[layer], 0, sizeof g_layer[layer]);
    pthread_mutex_unlock(&g_lock);
}

/**
 * Tells whether a number names a view.
 * @param view the number
 * @return true for a view in range
 */
static bool view_known(int view)
{
    return view >= 0 && view < UI_SCENE_VIEWS;
}

/**
 * Tells whether a scene can stand in a view.
 * @param place where it would stand
 * @return true for a part of the target with an area and a share from 0 to 1
 */
static bool place_valid(const UI_ViewPlace *place)
{
    if (!place || !has_area(place->box))
        return false;
    const bool starts = place->box.x0 >= 0.0f && place->box.y0 >= 0.0f;
    const bool ends = place->box.x1 <= 1.0f && place->box.y1 <= 1.0f;
    const bool shares = place->share >= 0.0f && place->share <= 1.0f;
    return starts && ends && shares;
}

bool UI_SceneViewSet(int view, const UI_Scene *scene, const UI_ViewPlace *place)
{
    if (!view_known(view) || !place_valid(place))
        return false;
    if (!scene_valid(scene) || scene->backdrop != UI_BACKDROP_CLEAR || has_window(scene->root))
        return false;
    pthread_mutex_lock(&g_lock);
    g_view[view] = (ViewScene){.scene = *scene, .place = *place, .have = true};
    pthread_mutex_unlock(&g_lock);
    return true;
}

void UI_SceneViewsClear(void)
{
    pthread_mutex_lock(&g_lock);
    memset(g_view, 0, sizeof g_view);
    pthread_mutex_unlock(&g_lock);
}

/**
 * Forgets every layer and every view and the events not yet reported.
 */
void UI_SceneClearAll(void)
{
    pthread_mutex_lock(&g_lock);
    memset(g_view, 0, sizeof g_view);
    memset(g_layer, 0, sizeof g_layer);
    memset(g_static, 0, sizeof g_static);
    g_sounds.count = 0;
    pthread_mutex_unlock(&g_lock);
}

/**
 * Drops the pointer from every layer, for a pad that took over from it.
 */
void UI_ScenePointerRest(void)
{
    pthread_mutex_lock(&g_lock);
    for (int i = 0; i < UI_LAYER_COUNT; ++i)
        mwui_nav_rest(&g_layer[i].nav);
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

/**
 * Tells whether the static of a layer runs: that of a pane of glass from its first line of light to its last, that of steel while
 * the burst it landed with lasts. A still panel has none. The lock is held.
 * @param layer the layer
 * @return true for a layer that may crackle
 */
static bool crackles_locked(int layer)
{
    const Layer *l = &g_layer[layer];
    if (l->run.in->frame == MENU_FRAME_GLASS)
        return l->run.phase != MENU_PHASE_CLOSED && has_glass(l->scene.root);
    const bool steel = l->run.in->frame == MENU_FRAME_STEEL && l->run.phase == MENU_PHASE_OPEN;
    return steel && mwui_flicker_runs(&g_static[layer]);
}

/**
 * Steps the static of a layer that has taken its step. Steel starts its burst as it lands. The lock is held.
 * @param layer the layer
 * @param landed whether its doors have shut on this step
 * @param seconds the length of the step
 * @return true when a dip starts that sounds
 */
static bool step_static_locked(int layer, bool landed, double seconds)
{
    const Layer *l = &g_layer[layer];
    MwuiFlicker *flicker = &g_static[layer];
    if (landed && l->run.in->frame == MENU_FRAME_STEEL) {
        mwui_flicker_land(flicker);
        return false; /* the landing is the sound of this step, or its silence */
    }
    if (crackles_locked(layer))
        return mwui_flicker_step(flicker, seconds) && !covered_locked(l);
    rest_static_locked(layer);
    return false;
}

/**
 * Moves the run of a layer and hands on what it sounds: its start with its first picture, its landing, and its static. The lock
 * is held.
 * @param layer the layer
 * @param seconds the length of the step
 * @return the MWUI_EVENT_* bits it raised
 */
static unsigned run_locked(int layer, double seconds)
{
    Layer *l = &g_layer[layer];
    unsigned raised = menu_run_step(&l->run, seconds);
    if ((raised & ((unsigned)MWUI_EVENT_OPEN_SOUND | (unsigned)MWUI_EVENT_CLOSE_SOUND)) != 0)
        menu_sounds_add(&g_sounds, l->run.sound);
    const bool landed = (raised & (unsigned)MWUI_EVENT_OPENED) != 0;
    if (landed)
        menu_sounds_add(&g_sounds, l->scene.type->land_sound);
    if (l->run.phase == MENU_PHASE_OPEN)
        l->age += fmin(seconds, menu_run_after(&l->run));
    if (step_static_locked(layer, landed, seconds)) {
        raised |= (unsigned)MWUI_EVENT_STATIC_SOUND;
        menu_sounds_add(&g_sounds, MENU_SOUND_STATIC);
    }
    return raised;
}

/**
 * Installs the queued scene of a layer, which starts in. The lock is held.
 * @param layer the layer
 * @param seconds how far in it stands on this step
 * @return the MWUI_EVENT_* bits it raised
 */
static unsigned install_next_locked(int layer, double seconds)
{
    Layer *l = &g_layer[layer];
    place_locked(layer, &l->next);
    l->queued = l->holding = l->due = false;
    menu_run_init(&l->run, l->scene.type->in_anim, l->scene.type->out_anim);
    /* A scene that comes up behind a sweep is not heard. */
    (void)menu_run_open(&l->run, covered_locked(l) ? MENU_SOUND_NONE : l->scene.type->in_sound);
    return run_locked(layer, seconds);
}

/**
 * Goes on with a layer whose closing has ended: with nothing queued it holds nothing any more, else the backdrop stands bare for
 * the wait of the next scene. Behind a sweep every scene waits as long as a pane does, and for one step more. The lock is held.
 * @param layer the layer
 * @return the MWUI_EVENT_* bits it raised
 */
static unsigned follow_locked(int layer)
{
    Layer *l = &g_layer[layer];
    if (!l->queued) {
        l->have = false;
        l->ended = true;
        l->pending = 0;
        l->sounds.count = 0;
        return 0;
    }
    l->holding = true;
    const MenuAnim *in = l->next.type->in_anim;
    const bool covered = covered_locked(l);
    const double over = menu_run_after(&l->run) - (covered ? MENU_BARE_SECONDS : in->wait);
    if (covered) {
        l->due = over > -k_rounding_seconds;
        return 0;
    }
    /* The step that is past the start of the next scene brings it in, as the first step after a set does. */
    return over > k_rounding_seconds ? install_next_locked(layer, over) : 0;
}

/**
 * Steps one layer. The lock is held.
 * @param layer the layer
 * @param seconds the length of the step
 * @return the MWUI_EVENT_* bits it raised
 */
static unsigned step_layer_locked(int layer, double seconds)
{
    Layer *l = &g_layer[layer];
    if (!l->have) {
        l->ended = false;
        return 0;
    }
    if (l->due)
        return install_next_locked(layer, seconds);
    const unsigned raised = run_locked(layer, seconds);
    return l->run.phase == MENU_PHASE_CLOSED ? raised | follow_locked(layer) : raised;
}

/**
 * Steps every layer by a time.
 * @param seconds the length of the step
 * @param events the OR of the MWUI_EVENT_* bits raised, or nullptr
 */
void UI_SceneStep(double seconds, int *events)
{
    pthread_mutex_lock(&g_lock);
    unsigned raised = 0;
    for (int i = 0; i < UI_LAYER_COUNT; ++i) {
        raised |= g_layer[i].pending;
        for (int s = 0; s < g_layer[i].sounds.count; ++s)
            menu_sounds_add(&g_sounds, g_layer[i].sounds.sound[s]);
        g_layer[i].pending = 0;
        g_layer[i].sounds.count = 0;
    }
    g_step = seconds;
    g_pulse = fmod(g_pulse + seconds, k_pulse_seconds);
    if (!g_arena_waits)
        g_arena_age = g_arena_age + (float)seconds;
    for (int i = 0; i < UI_LAYER_COUNT; ++i)
        raised |= step_layer_locked(i, seconds);
    pthread_mutex_unlock(&g_lock);
    if (events)
        *events = (int)raised;
}

/**
 * Starts the closing of a layer.
 * @param layer the layer
 * @return true when a closing started
 */
bool UI_SceneDismiss(int layer)
{
    if (!layer_known(layer))
        return false;
    pthread_mutex_lock(&g_lock);
    Layer *l = &g_layer[layer];
    const bool stands = l->queued || !run_leaves(&l->run);
    const bool ok = l->have && stands;
    if (ok && l->holding)
        memset(l, 0, sizeof *l); /* nothing is drawn but the hold: the layer ends with it */
    else if (ok && l->queued)
        l->queued = false; /* the screen change is cancelled: the closing in flight is the layer's last */
    else if (ok)
        close_locked(l);
    pthread_mutex_unlock(&g_lock);
    return ok;
}

MenuSounds UI_SceneTakeSounds(void)
{
    pthread_mutex_lock(&g_lock);
    const MenuSounds sounds = g_sounds;
    g_sounds.count = 0;
    pthread_mutex_unlock(&g_lock);
    return sounds;
}

void UI_SceneRaise(int layer, int events)
{
    if (!layer_known(layer))
        return;
    pthread_mutex_lock(&g_lock);
    if (g_layer[layer].have)
        raise_locked(&g_layer[layer], events);
    pthread_mutex_unlock(&g_lock);
}

/**
 * Puts the next scene where the shown one stands. No frame moves. A scene of the same frame leaves it standing, so only a page
 * that departs with the whoosh sounds. A scene of another frame, a still panel, ends the shown one, which departs as it would by
 * closing. The lock is held.
 * @param layer the layer
 * @param next a valid scene that changes in place with the shown one
 */
static void swap_in_place_locked(int layer, const UI_Scene *next)
{
    Layer *l = &g_layer[layer];
    const MenuAnim *in = next->type->in_anim;
    const bool unmoved = run_leaves(&l->run);
    if (unmoved)
        (void)menu_run_take_due(&l->run); /* that closing never moves, so it never sounds */
    l->pending |= (unsigned)MWUI_EVENT_CLOSE_SOUND | (unsigned)MWUI_EVENT_OPEN_SOUND;
    const MenuSound departs = departure_locked(l);
    if (l->run.in->frame != in->frame || departs == MENU_SOUND_WHOOSH)
        menu_sounds_add(&l->sounds, departs);
    if (unmoved || l->run.in != in) {
        /* The run belongs to the animations: the next scene stands open in its own. */
        settle_due_locked(l);
        menu_run_init(&l->run, in, next->type->out_anim);
        menu_run_show(&l->run);
    }
    l->queued = false;
    place_locked(layer, next);
}

/**
 * Queues the next scene of a layer behind the scene it shows: the shown scene closes, the layer holds, and the next
 * scene installs as a fresh opening. A layer already closing, or holding, takes the scene behind that and sounds no second
 * close. A scene queued before is replaced, it never shows. A scene that changes in place with the shown one takes its
 * place at once, also when a closing of the shown one was asked for since the last step and has not moved: closing one page of a
 * frame and opening another of it never parts the frame.
 * @param layer the layer
 * @param next the scene that follows
 * @return true when the change was queued, false for a layer with no scene or a scene UI_SceneSet would refuse
 */
bool UI_SceneQueue(int layer, const UI_Scene *next)
{
    if (!layer_known(layer) || !scene_valid(next))
        return false;
    pthread_mutex_lock(&g_lock);
    Layer *l = &g_layer[layer];
    const bool ok = l->have;
    if (ok && stands_locked(l) && changes_in_place(&l->scene, next)) {
        swap_in_place_locked(layer, next);
    } else if (ok) {
        l->next = *next;
        l->queued = true;
        if (!run_leaves(&l->run))
            close_locked(l);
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
    if (!layer_known(layer))
        return false;
    pthread_mutex_lock(&g_lock);
    const bool have = g_layer[layer].have;
    pthread_mutex_unlock(&g_lock);
    return have;
}

/**
 * Tells whether a queued scene of a layer still waits for more than the next step.
 * @param layer the layer
 * @return true while the closing or the hold runs, false once the next step opens the queued scene
 */
bool UI_SceneChanging(int layer)
{
    if (!layer_known(layer))
        return false;
    pthread_mutex_lock(&g_lock);
    const bool changing = g_layer[layer].queued && !g_layer[layer].due;
    pthread_mutex_unlock(&g_lock);
    return changing;
}

bool UI_SceneKeepsDoors(int layer, int chrome)
{
    if (!layer_known(layer) || chrome == 0)
        return false;
    pthread_mutex_lock(&g_lock);
    const Layer *l = &g_layer[layer];
    const bool keeps = l->have && stands_locked(l) && l->scene.root->chrome == chrome;
    pthread_mutex_unlock(&g_lock);
    return keeps;
}

/**
 * Tells whether a layer has finished moving.
 * @param layer the layer
 * @return true when the layer is open with no screen change queued or holds no scene
 */
bool UI_SceneSettled(int layer)
{
    if (!layer_known(layer))
        return false;
    pthread_mutex_lock(&g_lock);
    const Layer *l = &g_layer[layer];
    const bool open = l->run.phase == MENU_PHASE_OPEN && !l->queued;
    const bool settled = !l->have || open;
    pthread_mutex_unlock(&g_lock);
    return settled;
}

/**
 * Tells whether a tree has a picture that fades in once the doors have shut.
 * @param node the root of the tree
 * @return true when it has one
 */
static bool has_late(const MwuiNode *node)
{
    if (node->late)
        return true;
    for (int i = 0; i < node->child_count; ++i)
        if (has_late(&node->children[i]))
            return true;
    return false;
}

/**
 * Finds how far a layer is once a step as long as the newest one has run. The lock is held.
 * @param l the layer
 * @return the stage
 */
static UI_SceneStage next_stage_locked(const Layer *l)
{
    if (!l->have)
        return UI_STAGE_COMPLETE;
    MenuRun next = l->run;
    (void)menu_run_step(&next, g_step);
    if (l->queued || l->holding || next.phase != MENU_PHASE_OPEN)
        return UI_STAGE_MOVING;
    const bool late = next.in->frame == MENU_FRAME_STEEL && has_late(l->scene.root);
    return late && menu_run_after(&next) < MENU_LATE_SECONDS - k_rounding_seconds ? UI_STAGE_SHUT : UI_STAGE_COMPLETE;
}

/**
 * Tells how far a layer is once the next step has run.
 * @param layer the layer
 * @return the stage
 */
UI_SceneStage UI_SceneNextStage(int layer)
{
    if (!layer_known(layer))
        return UI_STAGE_MOVING;
    pthread_mutex_lock(&g_lock);
    const UI_SceneStage stage = next_stage_locked(&g_layer[layer]);
    pthread_mutex_unlock(&g_lock);
    return stage;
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

bool UI_SceneSeatInput(MwuiInput input, int seat, int focus, MwuiAction *out, int *events)
{
    *out = (MwuiAction){.kind = MWUI_ACT_NONE, .seat = seat};
    *events = 0;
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
        *events = mwui_nav_take_events(&nav);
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
        if (nav->focus == 0 && input != MWUI_IN_ACCEPT)
            mwui_nav_init(nav, boxes, n);
        const MwuiAction action = mwui_nav_input(nav, boxes, n, input, x, y);
        raise_locked(&g_layer[top], mwui_nav_take_events(nav));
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
 * of the picture keeps its end and a drag ends where the button lets go. Any other event in the bars lands on nothing.
 * @param event the event, its point in window units
 * @param window_w the window width
 * @param window_h the window height
 * @param mapped receives the event with its point in the target
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a surface or point the map refuses
 */
static int map_pointer(const MoTechPointerEvent *event, float window_w, float window_h, MoTechPointerEvent *mapped)
{
    *mapped = *event;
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
            raise_locked(&g_layer[top], mwui_nav_take_events(nav));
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
        id = mwui_target_at(boxes, n, g_layer[top].scene.theme, scale, window_x * g_target_w, window_y * g_target_h).id;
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
            const float left =
                right - mwui_slider_track(g_layer[top].scene.theme, scale, boxes[i].rect.x1 - boxes[i].rect.x0);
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
 * Finds the box of an arrow of a row as fractions of the target. The lock is held.
 * @param boxes the solved boxes
 * @param n the box count
 * @param theme the theme
 * @param scale the scale
 * @param box the row
 * @param right true for its right arrow
 * @return the box, all 0 for a row that shows no such arrow
 */
static MwuiRect arrow_share(const MwuiBox *boxes, int n, const MwuiTheme *theme, float scale, const MwuiBox *box, bool right)
{
    MwuiRect arrow;
    if (!box->focusable || !mwui_arrow_box(boxes, n, theme, scale, box->node->id, right, &arrow))
        return (MwuiRect){0.0f, 0.0f, 0.0f, 0.0f};
    return (MwuiRect){arrow.x0 / g_target_w, arrow.y0 / g_target_h, arrow.x1 / g_target_w, arrow.y1 / g_target_h};
}

/**
 * Lists the nodes of a scene that carry an id, in tree order. The lock is held.
 * @param scene the scene
 * @param target_w the width it is solved for
 * @param target_h the height it is solved for
 * @param out receives the rows, as fractions of the window for a scene that has the whole of it
 * @param capacity how many out holds
 * @return the row count, or -1 for a tree that does not solve or a capacity too small
 */
static int rows_locked(const UI_Scene *scene, float target_w, float target_h, UI_SceneRow *out, int capacity)
{
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    int n = 0, rows = 0;
    float scale = 0.0f;
    if (solve_scene(scene, target_w, target_h, boxes, &n, &scale) != 1)
        return -1;
    for (int i = 0; i < n; ++i) {
        if (boxes[i].node->id <= 0)
            continue;
        if (rows >= capacity)
            return -1;
        const MwuiTheme *theme = scene->theme;
        out[rows++] = (UI_SceneRow){.id = boxes[i].node->id,
                                    .kind = boxes[i].node->kind,
                                    .x0 = boxes[i].rect.x0 / g_target_w,
                                    .y0 = boxes[i].rect.y0 / g_target_h,
                                    .x1 = boxes[i].rect.x1 / g_target_w,
                                    .y1 = boxes[i].rect.y1 / g_target_h,
                                    .focusable = boxes[i].focusable != 0,
                                    .wheels = boxes[i].node->wheels != 0,
                                    .press = boxes[i].node->press,
                                    .back = arrow_share(boxes, n, theme, scale, &boxes[i], false),
                                    .on = arrow_share(boxes, n, theme, scale, &boxes[i], true),
                                    .picks = boxes[i].node->picks != 0};
    }
    return rows;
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
    if (!layer_known(layer) || !out || capacity < 0)
        return -1;
    pthread_mutex_lock(&g_lock);
    const bool held = g_layer[layer].have && g_target_w > 0.0f;
    const int rows = held ? rows_locked(&g_layer[layer].scene, g_target_w, g_target_h, out, capacity) : 0;
    pthread_mutex_unlock(&g_lock);
    return rows;
}

/**
 * Finds the pixels of a view. Two views that share an edge share the pixel edge.
 * @param box the view as shares of the target
 * @param target_w the target w
 * @param target_h the target h
 * @return the view in whole target pixels
 */
static MoTechViewport view_pixels(MwuiRect box, float target_w, float target_h)
{
    const int32_t x0 = (int32_t)lroundf(box.x0 * target_w), y0 = (int32_t)lroundf(box.y0 * target_h);
    const int32_t x1 = (int32_t)lroundf(box.x1 * target_w), y1 = (int32_t)lroundf(box.y1 * target_h);
    return (MoTechViewport){x0, y0, x1 - x0, y1 - y0};
}

int UI_SceneViewRows(int view, UI_SceneRow *out, int capacity)
{
    if (!view_known(view) || !out || capacity < 0)
        return -1;
    pthread_mutex_lock(&g_lock);
    const ViewScene *held = &g_view[view];
    int rows = 0;
    if (held->have && g_target_w > 0.0f) {
        const MoTechViewport at = view_pixels(held->place.box, g_target_w, g_target_h);
        rows = rows_locked(&held->scene, (float)at.width, (float)at.height, out, capacity);
        const float across = (float)at.x / g_target_w, down = (float)at.y / g_target_h;
        for (int i = 0; i < rows; ++i) {
            out[i].x0 += across;
            out[i].x1 += across;
            out[i].y0 += down;
            out[i].y1 += down;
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
    if (!layer_known(layer))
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
 * Holds whether the arena of the menu has no picture yet.
 * @param waits true while it loads
 */
void UI_SceneArenaWaits(bool waits)
{
    if (waits)
        g_arena_age = 0.0f;
    g_arena_waits = waits;
}

void UI_SceneModelBound(int layer, const UI_ModelBound *model)
{
    if (!layer_known(layer))
        return;
    pthread_mutex_lock(&g_lock);
    g_layer[layer].scene.model = model ? *model : (UI_ModelBound){.id = 0};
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

/** The pixels of the target one texel of a skin covers. */
typedef struct TexelPx {
    float across, down;
} TexelPx;

/**
 * Finds the texel of a skin in a box. The highlight fades in from the top and the foot of its row over a share of the height of an
 * option row. A taller row stretches that fade with its height, so the light stays as soft on it. No other skin stretches.
 * @param theme the theme
 * @param skin the skin
 * @param height the height of the box in pixels
 * @param scale the scale
 * @return the texel
 */
static TexelPx texel_in(const MwuiTheme *theme, MwuiSkin skin, float height, float scale)
{
    const float texel = mwui_skin_texel(mwui_theme_skin(theme, skin)) * scale;
    const bool light = skin == MWUI_SKIN_FOCUS_BAR || skin == MWUI_SKIN_BUTTON_FOCUS;
    const float rows = light ? height / (theme->spacing.row_h * scale) : 1.0f;
    return (TexelPx){texel, texel * fmaxf(rows, 1.0f)};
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
 * @param texel the pixels of a texel
 * @param alpha the alpha
 */
static int draw_cell(const MoTechRendererApi *r, const MoTechImage *image, MoTechRect dst, MoTechRect src,
                     bool tile_x, bool tile_y, TexelPx texel, uint8_t alpha)
{
    const float step_x = src.w * texel.across, step_y = src.h * texel.down;
    const size_t nx = tile_x ? tiles_of(dst.w, step_x) : 1;
    const size_t ny = tile_y ? tiles_of(dst.h, step_y) : 1;
    for (size_t j = 0; j < ny; ++j) {
        for (size_t i = 0; i < nx; ++i) {
            MoTechQuad q = {.dst = dst, .src = src, .image = image, .color = {255, 255, 255, alpha}};
            if (tile_x) {
                q.dst.x = dst.x + (float)i * step_x;
                q.dst.w = fminf(step_x, dst.x + dst.w - q.dst.x);
                q.src.w = q.dst.w / texel.across;
            }
            if (tile_y) {
                q.dst.y = dst.y + (float)j * step_y;
                q.dst.h = fminf(step_y, dst.y + dst.h - q.dst.y);
                q.src.h = q.dst.h / texel.down;
            }
            const int status = r->draw_quad(r->self, &q);
            if (status != MOTECH_OK)
                return status;
        }
    }
    return MOTECH_OK;
}

/** The nine cells of a skin, row by row: the middle one is the centre. */
enum { SKIN_CELLS = 9, SKIN_TOP = 1, SKIN_LEFT = 3, SKIN_CENTRE = 4, SKIN_RIGHT = 5, SKIN_BOTTOM = 7 };

/**
 * Tells whether a cell of a skin has something to draw.
 * @param skin the skin
 * @param cell the cell
 * @param dst its box in the target
 * @param src its box in the picture
 * @return true for a cell with area, but for the centre of the sidebar, which frames live portraits
 */
static bool cell_drawn(MwuiSkin skin, int cell, MoTechRect dst, MoTechRect src)
{
    if (!(dst.w > 0.0f) || !(dst.h > 0.0f))
        return false;
    if (!(src.w > 0.0f) || !(src.h > 0.0f))
        return false;
    return skin != MWUI_SKIN_SIDEBAR || cell != SKIN_CENTRE;
}

/**
 * Tells whether a cell of a skin repeats along an axis.
 * @param tile the MWUI_TILE_* bits of the skin
 * @param cell the cell
 * @param edges the two edges that run along the axis
 * @param centre the bit that repeats the centre along it
 * @return true for a cell that repeats
 */
static bool cell_tiles(unsigned tile, int cell, const int edges[2], unsigned centre)
{
    if (cell == SKIN_CENTRE)
        return (tile & centre) != 0;
    const bool along = cell == edges[0] || cell == edges[1];
    return along && (tile & (unsigned)MWUI_TILE_EDGES) != 0;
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
    static const int across[2] = {SKIN_TOP, SKIN_BOTTOM}, down[2] = {SKIN_LEFT, SKIN_RIGHT};
    const MwuiSkinSpec *spec = mwui_theme_skin(theme, skin);
    const MoTechImage *image = UI_AssetsSkin(assets, skin);
    if (!spec || !image)
        return MOTECH_ERR_NOT_FOUND;
    if (!has_area(box))
        return MOTECH_OK;
    const TexelPx texel = texel_in(theme, skin, box.y1 - box.y0, scale);
    const MoTechRect dst = {box.x0, box.y0, box.x1 - box.x0, box.y1 - box.y0};
    const MoTechInsets src_ins = {(float)spec->inset_left, (float)spec->inset_top, (float)spec->inset_right,
                                  (float)spec->inset_bottom};
    const MoTechInsets dst_ins = {src_ins.left * texel.across, src_ins.top * texel.down, src_ins.right * texel.across,
                                  src_ins.bottom * texel.down};
    if (spec->tile == 0 && skin != MWUI_SKIN_SIDEBAR) {
        const MoTech9Slice slice = {.dst = dst, .dst_border = dst_ins, .image = image, .src_border = src_ins,
                                    .color = {255, 255, 255, alpha}};
        return r->draw_9slice(r->self, &slice);
    }
    MoTechRect dcell[SKIN_CELLS], scell[SKIN_CELLS];
    motech_ui_nine_slice(dst, dst_ins, dcell);
    motech_ui_nine_slice((MoTechRect){0.0f, 0.0f, (float)image->width, (float)image->height}, src_ins, scell);
    const unsigned tile = (unsigned)spec->tile;
    for (int c = 0; c < SKIN_CELLS; ++c) {
        if (!cell_drawn(skin, c, dcell[c], scell[c]))
            continue;
        const int status = draw_cell(r, image, dcell[c], scell[c], cell_tiles(tile, c, across, MWUI_TILE_CENTRE_X),
                                     cell_tiles(tile, c, down, MWUI_TILE_CENTRE_Y), texel, alpha);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/** The shape of a soft light on the target. */
typedef struct Glow {
    MwuiRect box; /* all of it, its clear edge too */
    float fade;   /* the pixels it fades over inside every edge */
    uint8_t alpha;
} Glow;

/**
 * Draws the soft yellow light behind an icon. Its nine parts keep the fade as wide on every side of any box, and each is one quad, so a
 * renderer that cuts quads takes them.
 * @return a MoTechStatus
 * @param assets the assets
 * @param r the r
 * @param glow the light
 */
static int draw_glow(const UI_Assets *assets, const MoTechRendererApi *r, Glow glow)
{
    const MoTechImage *image = UI_AssetsImage(assets, UI_SHADE_GLOW);
    if (!image)
        return MOTECH_ERR_NOT_FOUND;
    if (!has_area(glow.box) || glow.alpha == 0)
        return MOTECH_OK;
    const MwuiRect at = glow.box;
    const float rim = (float)UI_SHADE_GLOW_FADE;
    const float fade = fminf(glow.fade, 0.5f * fminf(at.x1 - at.x0, at.y1 - at.y0));
    MoTechRect to[SKIN_CELLS], from[SKIN_CELLS];
    motech_ui_nine_slice((MoTechRect){at.x0, at.y0, at.x1 - at.x0, at.y1 - at.y0}, (MoTechInsets){fade, fade, fade, fade}, to);
    motech_ui_nine_slice((MoTechRect){0.0f, 0.0f, (float)image->width, (float)image->height}, (MoTechInsets){rim, rim, rim, rim}, from);
    int status = MOTECH_OK;
    for (int i = 0; status == MOTECH_OK && i < SKIN_CELLS; ++i) {
        if (!(to[i].w > 0.0f) || !(to[i].h > 0.0f))
            continue;
        const MoTechQuad part = {.dst = to[i], .src = from[i], .image = image, .color = {255, 255, 255, glow.alpha}};
        status = r->draw_quad(r->self, &part);
    }
    return status;
}

/**
 * Gives the light behind an icon: it reaches a little past the icon on every side and is whole behind it.
 * @return the light
 * @param icon the box of the icon
 * @param scale the scale
 * @param alpha its opacity
 */
static Glow glow_behind(MwuiRect icon, float scale, uint8_t alpha)
{
    const float reach = (float)UI_SHADE_GLOW_REACH * scale;
    return (Glow){{icon.x0 - reach, icon.y0 - reach, icon.x1 + reach, icon.y1 + reach}, 1.5f * reach, alpha};
}

/**
 * Splits an 0xAARRGGBB color into a MoTechColor.
 * @param argb the argb
 * @return the value
 */
static MoTechColor color_of(uint32_t argb)
{
    return (MoTechColor){(uint8_t)(argb >> 16U), (uint8_t)(argb >> 8U), (uint8_t)argb, (uint8_t)(argb >> 24U)};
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
    return (uint8_t)lroundf((float)alpha * (float)(node_alpha(node)) / 255.0f);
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
 * Draws the healed rock zoomed to cover the target.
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
 * Draws the part of the rock wallpaper that lies in a box, at the place and the size it has behind a rock screen.
 * @return a MoTechStatus
 * @param assets the assets
 * @param r the r
 * @param whole the whole target
 * @param box the box
 */
static int draw_rock_in(const UI_Assets *assets, const MoTechRendererApi *r, MwuiRect whole, MwuiRect box)
{
    const MoTechImage *rock = UI_AssetsRock(assets);
    if (!rock || rock->width == 0 || rock->height == 0)
        return MOTECH_ERR_NOT_FOUND;
    if (!has_area(box))
        return MOTECH_OK;
    const float ww = whole.x1 - whole.x0, wh = whole.y1 - whole.y0;
    const MoTechRect all = cover_part((float)rock->width, (float)rock->height, ww, wh, k_wallpaper_bias);
    const MoTechRect part = {all.x + (box.x0 - whole.x0) / ww * all.w, all.y + (box.y0 - whole.y0) / wh * all.h,
                             (box.x1 - box.x0) / ww * all.w, (box.y1 - box.y0) / wh * all.h};
    return draw_part(r, rock, part, box, (MoTechColor){255, 255, 255, 255});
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
 */
static int draw_wallpaper(const UI_Assets *assets, const MoTechRendererApi *r, const MwuiTheme *theme, int backdrop,
                          bool world_live, MwuiRect whole)
{
    switch (backdrop) {
    case UI_BACKDROP_BLACK:
        return draw_solid(r, whole, (MoTechColor){0, 0, 0, 255});
    case UI_BACKDROP_TITLE:
        return draw_title(assets, r, whole);
    case UI_BACKDROP_ROCK:
        return draw_rock(assets, r, whole);
    case UI_BACKDROP_LIVE:
        return world_live ? draw_solid(r, whole, color_of(theme->color[MWUI_COLOR_BACKDROP_DIM]))
                          : draw_rock(assets, r, whole);
    case UI_BACKDROP_PAUSE:
        return draw_solid(r, whole, color_of(theme->color[MWUI_COLOR_PAUSE_TINT]));
    case UI_BACKDROP_CLEAR:
        return MOTECH_OK;
    default:
        return MOTECH_ERR_CONTRACT;
    }
}

/** The most window viewports one scene holds: the bays of a symmetric console. */
enum { WINDOWS_MAX = 8 }; /* the fighters of character select, two to a corner */

/** A box in whole target pixels, right and bottom exclusive. */
typedef struct PixelBox {
    int32_t x0, y0, x1, y1;
} PixelBox;

/**
 * Tells whether a node is a window that is shut while the doors of its page move: one the game draws nothing in for as long.
 * @return true for such a window
 * @param node the node
 */
static bool shuts_with_doors(const MwuiNode *node)
{
    return node->kind == MWUI_VIEWPORT && node->window == 1 && !node->slides;
}

/**
 * Tells whether a box is a window that is open now. That on the arena is shut while it waits, and the glass of the empty bay stands in it.
 * @return true for an open window with an area
 * @param box the solved box
 * @param sliding whether the doors of the page move
 */
static bool window_open(const MwuiBox *box, bool sliding)
{
    const MwuiNode *node = box->node;
    if (node->kind != MWUI_VIEWPORT || !node->window || !has_area(box->rect))
        return false;
    if (node->window == MWUI_WINDOW_ARENA && g_arena_waits)
        return false;
    return !sliding || !shuts_with_doors(node);
}

/**
 * Collects the window viewports of a solved tree, cut to the target.
 * @return the count, or -1 for a tree with more windows than WINDOWS_MAX
 * @param boxes the boxes
 * @param n the n
 * @param sliding whether the doors of the page move
 * @param target the target in pixels
 * @param out receives the windows that hold a pixel
 */
static int find_windows(const MwuiBox *boxes, int n, bool sliding, PixelBox target, PixelBox out[WINDOWS_MAX])
{
    int count = 0;
    for (int i = 0; i < n; ++i) {
        if (!window_open(&boxes[i], sliding))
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
 * Tells whether a window stands in a run of a band.
 * @param window the window
 * @param top the top row of the band
 * @param left the first column of the run
 * @param right the column past the run
 * @return true for a window that covers a part of the run
 */
static bool window_in_run(PixelBox window, int32_t top, int32_t left, int32_t right)
{
    const bool in_band = window.y0 <= top && window.y1 > top;
    const bool in_run = window.x1 > left && window.x0 < right;
    return in_band && in_run;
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
                if (!window_in_run(windows[i], top, left, right))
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
 * Lets the draws that follow land on the whole target again.
 * @return a MoTechStatus
 * @param r the renderer
 */
static int uncut(const MoTechRendererApi *r)
{
    const MoTechCamera still = {0.0f, 0.0f, 1.0f};
    const int viewport = r->set_viewport(r->self, (MoTechViewport){0, 0, 0, 0});
    const int looked = r->set_camera(r->self, &still);
    return viewport != MOTECH_OK ? viewport : looked;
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
 * @param sliding whether the doors of the page move
 * @param world_live whether a match runs behind the menu
 * @param whole the whole target
 */
static int draw_wallpaper_open(const UI_Assets *assets, const MoTechRendererApi *r, const UI_Scene *scene,
                               const MwuiBox *boxes, int n, bool sliding, bool world_live, MwuiRect whole)
{
    const PixelBox target = {0, 0, (int32_t)whole.x1, (int32_t)whole.y1};
    PixelBox windows[WINDOWS_MAX];
    const int count = find_windows(boxes, n, sliding, target, windows);
    if (count < 0)
        return MOTECH_ERR_CONTRACT;
    if (count == 0)
        return draw_wallpaper(assets, r, scene->theme, scene->backdrop, world_live, whole);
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
            status = draw_wallpaper(assets, r, scene->theme, scene->backdrop, world_live, whole);
    }
    const int whole_again = uncut(r);
    return status != MOTECH_OK ? status : whole_again;
}

/** What every part of one scene is drawn with. */
typedef struct Paint {
    const UI_Assets *assets;
    const UI_Scene *scene; /* its focus_id names the row that holds the highlight */
    const Frame *frame;
    MwuiRect whole; /* the whole target */
    float scale;
    float swing;   /* the times its colour the chosen row shows this frame */
    uint8_t pulse; /* the opacity of the focus drawing this frame */
    uint8_t lit;   /* the alpha of a picture that is a part of the focused row */
    float glow;    /* the brightness of the mark on the focused stage of a map */
} Paint;

/**
 * Tells whether a node is the focused row or a part of it.
 * @param scene the scene, its focus already set
 * @param node the node
 * @return true for a node with the id of the focused row
 */
static bool in_focus(const UI_Scene *scene, const MwuiNode *node)
{
    return node->id != 0 && node->id == scene->focus_id;
}

/**
 * Draws a fill: one rectangle of the fade color, of the gold or of its own colour, or for a fill that fades down one strip for
 * each row of cells, each a step clearer than the one above it.
 * @return a MoTechStatus
 * @param r the r
 * @param theme the theme
 * @param box the solved fill
 */
static int draw_fill(const MoTechRendererApi *r, const MwuiTheme *theme, const MwuiBox *box)
{
    const MwuiRect rc = box->rect;
    const uint32_t themed = theme->color[box->node->gold ? MWUI_COLOR_GOLD : MWUI_COLOR_FADE];
    MoTechColor color = color_of(box->node->rgb ? 0xFF000000u | box->node->rgb : themed);
    color.a = blend_alpha(color.a, box->node);
    if (!has_area(rc))
        return MOTECH_OK;
    if (!box->node->fade_down)
        return draw_solid(r, rc, color);
    const int strips = (int)(fmaxf(1.0f, fminf(ceilf(box->node->cells.h), rc.y1 - rc.y0)));
    const float full_alpha = (float)color.a, step = (rc.y1 - rc.y0) / (float)strips;
    for (int i = 0; i < strips; ++i) {
        const float y0 = floorf(rc.y0 + (float)i * step + 0.5f), y1 = floorf(rc.y0 + (float)(i + 1) * step + 0.5f);
        const float down = ((float)i + 0.5f) / (float)strips;
        color.a = (uint8_t)lroundf(full_alpha * (box->node->fade_down > 0 ? 1.0f - down : down));
        if (!(y1 > y0) || color.a == 0)
            continue;
        const int status = draw_solid(r, (MwuiRect){rc.x0, y0, rc.x1, y1}, color);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/** The most copies of a picture one tiled box stacks, far past one copy for each pixel row of a screen. */
enum { TILE_COPIES_MAX = 4096 };

/**
 * Finds what is left of a stretch of a picture in a box cut at its sides.
 * @param box the solved image
 * @param from the start of the stretch in pixels of the picture
 * @param across its width
 * @param left receives the start of what is left
 * @return its width
 */
static float cut_stretch(const MwuiBox *box, float from, float across, float *left)
{
    *left = from + box->cut_left * across;
    float rest = across - box->cut_right * across - box->cut_left * across;
    /* The renderer refuses a source that leaves the picture by the last bit of a float. */
    while (*left + rest > from + across)
        rest = nextafterf(rest, 0.0f);
    return rest;
}

/**
 * Draws a picture stretched across a box and repeated down it, one picture row to a row of cells. The last copy is cut. A box
 * cut at a side shows the part of the picture that is left.
 * @return a MoTechStatus, MOTECH_ERR_CONTRACT for a box with no cells or more copies than TILE_COPIES_MAX
 * @param r the r
 * @param image the picture
 * @param box the solved image
 * @param tint the tint, alpha included
 */
static int draw_tiled_down(const MoTechRendererApi *r, const MoTechImage *image, const MwuiBox *box, MoTechColor tint)
{
    const MwuiRect rc = box->rect;
    const float rows = box->node->cells.h, image_h = (float)image->height;
    const float copies = ceilf(rows / image_h);
    if (!(rows > 0.0f) || !(copies <= (float)TILE_COPIES_MAX))
        return MOTECH_ERR_CONTRACT;
    const float cell = (rc.y1 - rc.y0) / rows, image_w = (float)image->width;
    float from = 0.0f;
    const float across = cut_stretch(box, 0.0f, image_w, &from);
    for (int i = 0; i < (int)copies; ++i) {
        const float at = (float)i * image_h;
        const float used = fminf(image_h, rows - at);
        const float y0 = floorf(rc.y0 + at * cell + 0.5f), y1 = floorf(rc.y0 + (at + used) * cell + 0.5f);
        if (!(y1 > y0))
            continue;
        const MoTechQuad q = {.dst = {rc.x0, y0, rc.x1 - rc.x0, y1 - y0},
                              .src = {from, 0.0f, across, used},
                              .image = image,
                              .color = tint};
        const int status = r->draw_quad(r->self, &q);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/** The steps of alpha each end of a pane clears in, fine enough that no one step shows. */
enum { SOFT_STEPS = 16, SOFT_CUTS = 2 * SOFT_STEPS + 2 };

/** The renderer a layer of a pane draws through, with the pixel rows where the alpha of the pane changes: the pane starts
 * at the first, is whole from cut SOFT_STEPS to the next one and ends at the last. */
typedef struct SoftPane {
    const MoTechRendererApi *r;
    float cut[SOFT_CUTS];
} SoftPane;

/**
 * Cuts a stretch of the source of a quad. The renderer refuses a source that leaves the picture by the last bit of a float, so both
 * ends are held inside the source of the quad, and the length is taken down until the two add up to no more than that.
 * @param from the start of the source
 * @param length its length
 * @param a the start of the stretch as a share of it
 * @param b the end of the stretch as a share of it
 * @param out receives the start of what is left
 * @return its length
 */
static float cut_source(float from, float length, float a, float b, float *out)
{
    const float end = fminf(from + b * length, from + length);
    *out = fminf(from + a * length, end);
    float left = end - *out;
    while (*out + left > end)
        left = nextafterf(left, 0.0f);
    return left;
}

/**
 * Draws a quad as the bands of a pane it crosses, each with its share of the quad's alpha and its part of the picture: clear
 * at the two ends of the pane, whole between them. What lies past an end is not drawn.
 * @return a MoTechStatus
 * @param self the SoftPane
 * @param quad the quad
 */
static int draw_softened(void *self, const MoTechQuad *quad)
{
    const SoftPane *pane = self;
    const float y0 = quad->dst.y, y1 = y0 + quad->dst.h;
    /* Most quads lie between the two ends and go through as they are. */
    if (y0 >= pane->cut[SOFT_STEPS] && y1 <= pane->cut[SOFT_STEPS + 1])
        return pane->r->draw_quad(pane->r->self, quad);
    for (int i = 0; i < SOFT_CUTS - 1 && pane->cut[i] < y1; ++i) {
        const float from = pane->cut[i], to = pane->cut[i + 1];
        if (to <= y0)
            continue;
        const float a = from > y0 ? from : y0;
        const float b = to < y1 ? to : y1;
        if (!(b > a))
            continue;
        const int step = i < SOFT_STEPS ? i : 2 * SOFT_STEPS - i;
        const float share = step < SOFT_STEPS ? ((float)step + 0.5f) / (float)SOFT_STEPS : 1.0f;
        MoTechQuad band = *quad;
        band.dst.y = a;
        band.dst.h = b - a;
        band.src.h = cut_source(quad->src.y, quad->src.h, (a - y0) / quad->dst.h, (b - y0) / quad->dst.h, &band.src.y);
        band.color.a = (uint8_t)lroundf((float)quad->color.a * share);
        if (band.color.a == 0)
            continue;
        const int status = pane->r->draw_quad(pane->r->self, &band);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/** The renderer a picture under a floating window draws through, with the pixels of the window. */
typedef struct FloatedPane {
    const MoTechRendererApi *r;
    MwuiRect window;
} FloatedPane;

/**
 * Draws the parts of a quad around a floating window: the rows above and under it, and what is left beside it.
 * @return a MoTechStatus
 * @param self the FloatedPane
 * @param quad the quad
 */
static int draw_around_window(void *self, const MoTechQuad *quad)
{
    const FloatedPane *pane = self;
    const MoTechRect at = quad->dst;
    const float x1 = at.x + at.w, y1 = at.y + at.h;
    const float left = fmaxf(at.x, pane->window.x0), right = fminf(x1, pane->window.x1);
    const float top = fmaxf(at.y, pane->window.y0), foot = fminf(y1, pane->window.y1);
    if (!(right > left) || !(foot > top))
        return pane->r->draw_quad(pane->r->self, quad);
    MoTechRect src = quad->src;
    if (quad->image && !(src.w > 0.0f && src.h > 0.0f))
        src = (MoTechRect){0.0f, 0.0f, (float)quad->image->width, (float)quad->image->height}; /* no size is all of it */
    const MwuiRect parts[] = {{at.x, at.y, x1, top}, {at.x, top, left, foot}, {right, top, x1, foot}, {at.x, foot, x1, y1}};
    for (size_t i = 0; i < sizeof parts / sizeof parts[0]; ++i) {
        const MwuiRect part = parts[i];
        if (!has_area(part))
            continue;
        MoTechQuad cut = *quad;
        cut.dst = (MoTechRect){part.x0, part.y0, part.x1 - part.x0, part.y1 - part.y0};
        cut.src.w = cut_source(src.x, src.w, (part.x0 - at.x) / at.w, (part.x1 - at.x) / at.w, &cut.src.x);
        cut.src.h = cut_source(src.y, src.h, (part.y0 - at.y) / at.h, (part.y1 - at.y) / at.h, &cut.src.y);
        const int status = pane->r->draw_quad(pane->r->self, &cut);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/** The floating windows of a tree, in tree order, and what draws around each of them and all those after it. */
typedef struct FloatedPanes {
    int place[WINDOWS_MAX]; /* where each stands in the tree */
    FloatedPane under[WINDOWS_MAX];
    MoTechRendererApi around[WINDOWS_MAX];
    int count;
} FloatedPanes;

/**
 * Finds the floating windows of a tree.
 * @param panes receives them, and outlives what they draw
 * @param r the renderer
 * @param boxes the solved boxes
 * @param n the box count
 * @return false for a tree with more of them than WINDOWS_MAX
 */
static bool find_floating(FloatedPanes *panes, const MoTechRendererApi *r, const MwuiBox *boxes, int n)
{
    panes->count = 0;
    for (int i = 0; i < n; ++i) {
        if (boxes[i].node->kind != MWUI_VIEWPORT || !boxes[i].node->floats || !has_area(boxes[i].rect))
            continue;
        if (panes->count == WINDOWS_MAX)
            return false;
        panes->place[panes->count++] = i;
    }
    for (int i = panes->count - 1; i >= 0; --i) {
        const MoTechRendererApi *next = i + 1 < panes->count ? &panes->around[i + 1] : r;
        panes->under[i] = (FloatedPane){.r = next, .window = boxes[panes->place[i]].rect};
        panes->around[i] = *next;
        panes->around[i].self = &panes->under[i];
        panes->around[i].draw_quad = draw_around_window;
    }
    return true;
}

/**
 * Places the pane of a layer in the window.
 * @return a MoTechStatus, MOTECH_ERR_CONTRACT for a layer with no cells or a pane too short for its two ends
 * @param box the solved layer
 * @param out receives the ends of the pane in window pixels
 */
static int place_pane(const MwuiBox *box, SoftPane *out)
{
    const MwuiSoft soft = box->node->soft;
    const MwuiCells cells = box->node->cells;
    if (!(cells.h > 0.0f) || !(soft.bottom - soft.top >= 2.0f * soft.rows))
        return MOTECH_ERR_CONTRACT;
    const float cell = (box->rect.y1 - box->rect.y0) / cells.h;
    const float top = box->rect.y0 + (soft.top - cells.y) * cell;
    const float bottom = box->rect.y0 + (soft.bottom - cells.y) * cell;
    const float step = soft.rows * cell / (float)SOFT_STEPS;
    for (int i = 0; i <= SOFT_STEPS; ++i) {
        out->cut[i] = floorf(top + (float)i * step + 0.5f);
        out->cut[SOFT_CUTS - 1 - i] = floorf(bottom - (float)i * step + 0.5f);
    }
    return MOTECH_OK;
}

/**
 * Draws one image of a sweep in black through its own alpha, over the whole box with one uniform scale, so no bar shows at any
 * aspect.
 * @return a MoTechStatus, MOTECH_ERR_NOT_FOUND for an image the assets do not hold
 * @param r the r
 * @param box the box
 * @param image a picture of the sweep or a part of a blend
 * @param share how much of it is drawn, 0 to 255
 */
static int draw_sweep_image(const MoTechRendererApi *r, MwuiRect box, const MoTechImage *image, uint8_t share)
{
    if (!image || image->width == 0 || image->height == 0)
        return MOTECH_ERR_NOT_FOUND;
    const MoTechRect part =
        cover_part((float)image->width, (float)image->height, box.x1 - box.x0, box.y1 - box.y0, 0.5f);
    return draw_part(r, image, part, box, (MoTechColor){0, 0, 0, share});
}

/**
 * Draws the sweep of a cover as it stands now. Between two pictures every texel is as black as the two mixed by how far the next
 * one has come, so the light left only moves from the one to the other. The solid black comes over the last picture.
 * @return a MoTechStatus
 * @param paint the paint
 * @param r the r
 * @param box the solved cover
 */
static int draw_sweep(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *box)
{
    const MenuSweepLook look = menu_sweep_shown((MenuCover)(box->node->sweep - 1));
    if (look.picture == MENU_SWEEP_SOLID)
        return draw_solid(r, box->rect, (MoTechColor){0, 0, 0, 255});
    const uint8_t comes = (uint8_t)lroundf(255.0f * look.next);
    const bool last = look.picture + 1 == MENU_SWEEP_SOLID;
    if (comes == 0 || last) {
        const int status = draw_sweep_image(r, box->rect, UI_AssetsImage(paint->assets, menu_sweep_key(look.picture)), 255);
        if (status != MOTECH_OK || comes == 0)
            return status;
        return draw_solid(r, box->rect, (MoTechColor){0, 0, 0, comes});
    }
    const UI_SweepBlend *blend = UI_AssetsSweepBlend(paint->assets, look.picture);
    if (!blend)
        return MOTECH_ERR_NOT_FOUND;
    int status = draw_sweep_image(r, box->rect, &blend->shared, 255);
    if (status == MOTECH_OK)
        status = draw_sweep_image(r, box->rect, &blend->arriving, comes);
    return status == MOTECH_OK ? draw_sweep_image(r, box->rect, &blend->leaving, (uint8_t)(255 - comes)) : status;
}

/**
 * Draws a whole picture inside its box, in the middle. A box cut at a side shows what is left of the picture there.
 * @return a MoTechStatus
 * @param r the r
 * @param image the picture
 * @param box the solved image
 * @param tint the tint, alpha included
 */
static int draw_contained(const MoTechRendererApi *r, const MoTechImage *image, const MwuiBox *box, MoTechColor tint)
{
    const float iw = (float)image->width, ih = (float)image->height;
    const float left = box->cut_left, shown = 1.0f - left - box->cut_right;
    const float bw = (box->rect.x1 - box->rect.x0) / shown, bh = box->rect.y1 - box->rect.y0;
    const float disp_w = iw * (box->node->pixel_aspect > 0.0f ? box->node->pixel_aspect : 1.0f);
    const float fit = fminf(bw / disp_w, bh / ih);
    const float w = disp_w * fit, h = ih * fit;
    MoTechQuad q = {.dst = {box->rect.x0 - left * bw + (bw - w) * 0.5f, box->rect.y0 + (bh - h) * 0.5f, w, h},
                    .src = {0.0f, 0.0f, iw, ih},
                    .image = image,
                    .color = tint};
    if (shown < 1.0f) {
        const float x = q.dst.x, x0 = fmaxf(x, box->rect.x0), x1 = fminf(x + w, box->rect.x1);
        if (!(x1 > x0))
            return MOTECH_OK;
        q.dst.x = x0;
        q.dst.w = x1 - x0;
        q.src.w = cut_source(0.0f, iw, (x0 - x) / w, (x1 - x) / w, &q.src.x);
    }
    return r->draw_quad(r->self, &q);
}

/**
 * Draws a picture in its box by the fit of its node.
 * @return a MoTechStatus
 * @param r the r
 * @param image the picture
 * @param box the solved image
 * @param tint the tint, alpha included
 */
static int draw_fitted(const MoTechRendererApi *r, const MoTechImage *image, const MwuiBox *box, MoTechColor tint)
{
    const MwuiNode *node = box->node;
    const float iw = (float)image->width, ih = (float)image->height;
    const float bw = box->rect.x1 - box->rect.x0, bh = box->rect.y1 - box->rect.y0;
    if (node->fit == MWUI_FIT_COVER)
        return draw_part(r, image, cover_part(iw, ih, bw, bh, 0.5f), box->rect, tint);
    if (node->fit == MWUI_FIT_TILE_DOWN)
        return draw_tiled_down(r, image, box, tint);
    if (node->fit == MWUI_FIT_STRETCH) {
        const MwuiCells part = node->part.w > 0.0f ? node->part : (MwuiCells){0.0f, 0.0f, iw, ih};
        float from = 0.0f;
        const float across = cut_stretch(box, part.x, part.w, &from);
        const MoTechQuad q = {.dst = {box->rect.x0, box->rect.y0, bw, bh},
                              .src = {from, part.y, across, part.h},
                              .image = image,
                              .color = tint};
        return r->draw_quad(r->self, &q);
    }
    return draw_contained(r, image, box, tint);
}

/**
 * Tells whether a node is the light of a part of a selector, which stands still while it shows.
 * @param node the node
 * @return false for any other picture, the light of a whole row among them
 */
static bool lights_part(const MwuiNode *node)
{
    return node->lights == MWUI_LIGHTS_BACK || node->lights == MWUI_LIGHTS_MIDDLE || node->lights == MWUI_LIGHTS_ON;
}

/**
 * Tells whether the pointer is on the part of a selector a node is the light of.
 * @param on what the pointer is on
 * @param node the light
 * @return true while it shows
 */
static bool part_pointed(MwuiTarget on, const MwuiNode *node)
{
    if (on.id == 0 || on.id != node->id)
        return false;
    if (node->lights == MWUI_LIGHTS_BACK)
        return on.part == MWUI_PART_BACK;
    if (node->lights == MWUI_LIGHTS_ON)
        return on.part == MWUI_PART_ON;
    return on.part == MWUI_PART_PICK || on.part == MWUI_PART_STEP;
}

/**
 * Draws an image node: a keycap or a picture.
 * @return a MoTechStatus, MOTECH_ERR_NOT_FOUND for a key the assets do not hold
 * @param paint the paint
 * @param r the r
 * @param box the solved image
 * @param in how much of it is in, above 0 to 1
 */
static int draw_image(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *box, float in)
{
    const char *key = box->node->text_key;
    const bool pulses = box->node->lights != MWUI_LIGHTS_NONE || in_focus(paint->scene, box->node);
    const bool lit = pulses && !lights_part(box->node);
    const uint8_t alpha = lit ? paint->lit : node_alpha(box->node);
    MoTechColor tint = color_of(box->node->rgb ? box->node->rgb : 0xFFFFFFu);
    tint.a = (uint8_t)lroundf((float)alpha * in);
    if (key && strncmp(key, "cap/", 4) == 0) {
        SteelCap cap;
        if (steel_cap_from_key(key, &cap) != 0)
            return MOTECH_ERR_NOT_FOUND;
        const MwuiRect rc = box->rect;
        return has_area(rc) ? steel_cap_emit(&cap, r, (MoTechRect){rc.x0, rc.y0, rc.x1 - rc.x0, rc.y1 - rc.y0}, tint)
                            : MOTECH_OK;
    }
    const MoTechImage *image = UI_AssetsImage(paint->assets, key);
    if (!image || image->width == 0 || image->height == 0)
        return MOTECH_ERR_NOT_FOUND;
    return has_area(box->rect) ? draw_fitted(r, image, box, tint) : MOTECH_OK;
}

/**
 * Draws a fill that is a pane of glass with cut corners.
 * @return a MoTechStatus, MOTECH_ERR_CONTRACT for a pane with no cells
 * @param paint the paint
 * @param r the r
 * @param box the solved pane
 */
static int draw_cut_glass(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *box)
{
    const MwuiCells cells = box->node->cells;
    const MwuiRect at = box->rect;
    if (!(cells.w > 0.0f) || !(cells.h > 0.0f))
        return MOTECH_ERR_CONTRACT;
    const float across = box->node->glass * (at.x1 - at.x0) / cells.w, down = box->node->glass * (at.y1 - at.y0) / cells.h;
    return has_area(at) ? UI_GlassCut(r, &paint->scene->theme->glass, at, paint->scale, across, down) : MOTECH_OK;
}

/**
 * Draws a fill that is the soft light behind a picture. The light of a row pulses as the lit pictures of the row do.
 * @return a MoTechStatus, MOTECH_ERR_CONTRACT for a light with no cells
 * @param paint the paint
 * @param r the r
 * @param box the solved light
 * @param in how much of it is in, 0 to 1
 */
static int draw_glow_node(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *box, float in)
{
    const MwuiNode *node = box->node;
    if (!(node->cells.h > 0.0f))
        return MOTECH_ERR_CONTRACT;
    const float cell = (box->rect.y1 - box->rect.y0) / node->cells.h;
    const uint8_t alpha = node->lights != MWUI_LIGHTS_NONE ? paint->lit : node_alpha(node);
    return draw_glow(paint->assets, r, (Glow){box->rect, node->glow * cell, (uint8_t)lroundf((float)alpha * in)});
}

/**
 * Draws the line that winds through a fill.
 * @return a MoTechStatus, MOTECH_ERR_NOT_FOUND for assets with no dot
 * @param paint the paint
 * @param r the r
 * @param box the solved fill
 * @param in how much of it is in, 0 to 1
 */
static int draw_trail_node(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *box, float in)
{
    const MoTechImage *dot = UI_AssetsImage(paint->assets, UI_SHADE_DOT);
    if (!dot)
        return MOTECH_ERR_NOT_FOUND;
    return UI_TrailDraw(r, dot, box, (uint8_t)lroundf((float)(node_alpha(box->node)) * in));
}

/**
 * Draws a fill node: a sweep, a pane of the rock, a pane of glass, a soft light, a line that winds or a rectangle.
 * @return a MoTechStatus
 * @param paint the paint
 * @param r the r
 * @param box the solved fill
 * @param in how much of it is in, above 0 to 1
 */
static int draw_fill_node(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *box, float in)
{
    if (box->node->sweep != 0)
        return draw_sweep(paint, r, box);
    if (box->node->glass > 0.0f)
        return draw_cut_glass(paint, r, box);
    if (box->node->glow > 0.0f)
        return draw_glow_node(paint, r, box, in);
    if (box->node->trail)
        return draw_trail_node(paint, r, box, in);
    MwuiNode node = *box->node;
    MwuiBox faded = *box;
    node.alpha = (int)lroundf((float)(node_alpha(&node)) * in);
    faded.node = &node;
    if (node.alpha == 0)
        return MOTECH_OK; /* an alpha of 0 would name an opaque node */
    return node.rock ? draw_rock_in(paint->assets, r, paint->whole, faded.rect) : draw_fill(r, paint->scene->theme, &faded);
}

/**
 * Finds how much of a picture or a fill is in.
 * @param paint the paint, whose scene has its focus on the row that holds the highlight
 * @param node the node
 * @return the share, 1 for a node that waits for nothing and 0 for the light of a row the pointer, the cursor or the highlight is not on
 */
static float node_in(const Paint *paint, const MwuiNode *node)
{
    const Frame *const frame = paint->frame;
    if (lights_part(node))
        return part_pointed(frame->on, node) ? 1.0f : 0.0f;
    const bool pointed = node->id == frame->marked || node->id == frame->on.id;
    if (node->lights == MWUI_LIGHTS_POINTED && !pointed)
        return 0.0f;
    if (node->lights == MWUI_LIGHTS_CHOSEN && !in_focus(&frame->scene, node))
        return 0.0f;
    if (node->lights == MWUI_LIGHTS_HIGHLIT && !in_focus(paint->scene, node))
        return 0.0f;
    if (node->late)
        return frame->late;
    return node->waits ? frame->glass : 1.0f;
}

/**
 * Draws one node of the pictures of a page: a fill, the mark of a stage or an image.
 * @return a MoTechStatus
 * @param paint the paint
 * @param r the r
 * @param box the solved node
 * @param in how much of it is in, above 0 to 1
 */
static int draw_picture(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *box, float in)
{
    const MwuiNode *node = box->node;
    if (node->kind == MWUI_FILL)
        return draw_fill_node(paint, r, box, in);
    if (node->kind == MWUI_MARK) {
        const bool focused = in_focus(paint->scene, node);
        const bool pointed = node->id == paint->frame->marked || node->id == paint->frame->on.id;
        const MwuiColor words = focused ? MWUI_COLOR_GLASS_TEXT_FOCUS : MWUI_COLOR_GLASS_TEXT;
        return UI_MarkDraw(r, box, (UI_MarkState){.focused = focused,
                                                  .hovered = node->id != 0 && pointed,
                                                  .glow = paint->glow,
                                                  .words = paint->scene->theme->color[words] & 0xFFFFFFu});
    }
    return draw_image(paint, r, box, in);
}

/**
 * Draws every MWUI_IMAGE, MWUI_FILL and MWUI_MARK node in tree order: contained images fitted inside their box and centred, covering
 * images zoomed to fill their box, both keeping the picture's aspect, stretched and tiled ones over the whole box, and fills
 * as rectangles of the fade color, as a pane of the rock or as the sweep of a cover. An image with the id of a row is a part of
 * that row: while the row has the focus the image is lit, whatever its own alpha. A layer of a soft pane clears toward the ends of
 * that pane. What comes before a floating window is cut out of its box.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a key the assets do not hold, or MOTECH_ERR_CONTRACT for a pane that does not
 * fit its two ends and for a tree with too many floating windows
 * @param paint the paint
 * @param r the r
 * @param boxes the boxes
 * @param n the n
 */
static int draw_images(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *boxes, int n)
{
    FloatedPanes floated;
    if (!find_floating(&floated, r, boxes, n))
        return MOTECH_ERR_CONTRACT;
    int next = 0; /* the first floating window after the node */
    for (int i = 0; i < n; ++i) {
        while (next < floated.count && floated.place[next] <= i)
            ++next;
        const MwuiNode *node = boxes[i].node;
        if (node->kind != MWUI_FILL && node->kind != MWUI_IMAGE && node->kind != MWUI_MARK)
            continue;
        const float in = node_in(paint, node);
        if (!(in > 0.0f))
            continue;
        /* The drawing of one node asks its renderer for quads alone, so a layer of a pane takes a copy that cuts them, and so does
         * everything under a floating window. */
        const MoTechRendererApi *to = next < floated.count ? &floated.around[next] : r;
        SoftPane pane = {.r = to};
        MoTechRendererApi softened = *to;
        if (node->soft.rows > 0.0f) {
            const int placed = place_pane(&boxes[i], &pane);
            if (placed != MOTECH_OK)
                return placed;
            softened.self = &pane;
            softened.draw_quad = draw_softened;
            to = &softened;
        }
        const int status = draw_picture(paint, to, &boxes[i], in);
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

/** A keycap of a line, placed and not yet drawn. */
typedef struct HeldCap {
    SteelCap cap;
    MoTechRect dst;
    uint8_t alpha;
} HeldCap;

/** The most keycaps held back at once: more than a page of bindings shows. A full run is drawn and started again. */
enum { HELD_CAPS = 64 };

/** The keycaps of a run of lines, drawn after their words, so the words stay one run of the font and the caps one run of
 * the sheet. A cap has room of its own in its line, so the order does not change the picture. */
typedef struct HeldCaps {
    HeldCap at[HELD_CAPS];
    int count;
} HeldCaps;

/**
 * Draws the held keycaps and empties the run.
 * @return a MoTechStatus
 * @param r the r
 * @param held the held caps
 */
static int draw_held(const MoTechRendererApi *r, HeldCaps *held)
{
    for (int i = 0; i < held->count; ++i) {
        const HeldCap *cap = &held->at[i];
        const int status = steel_cap_emit(&cap->cap, r, cap->dst, (MoTechColor){255, 255, 255, cap->alpha});
        if (status != MOTECH_OK)
            return status;
    }
    held->count = 0;
    return MOTECH_OK;
}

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
            spacing + (float)(steel_cap_inline_trail_gap(&cut->cap, font->metrics.letter_spacing)) * archive_px;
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
 * Draws a line of a row: plain words through the font, a line with a keycap as its words, the cap held back for the end of
 * the run. The cap takes the opacity of the words and keeps its own colors.
 * @return a MoTechStatus, MOTECH_ERR_FORMAT for a broken cap mark
 * @param held receives the cap of the line, or nullptr to draw its words alone
 * @param font the font
 * @param r the r
 * @param line the line
 * @param box the box fit_box answered for the line
 * @param align the align
 * @param style the style bank
 * @param color the tint
 */
static int emit_line(HeldCaps *held, const UI_Font *font, const MoTechRendererApi *r, const char *line, UI_TextBox box,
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
    float start;
    if (align == UI_TEXT_CENTRE)
        start = (box.x0 + box.x1 - width) * 0.5f;
    else
        start = align == UI_TEXT_RIGHT ? box.x1 - width : box.x0;
    const float left = roundf(start);
    const float cap_x = left + spans.head + spans.lead, tail_x = cap_x + spans.cap + spans.trail;
    /* a pixel of room past the words: the layout refuses a box a rounding error too narrow */
    int status = UI_TextEmitStyle(font, r, cut.head, (UI_TextBox){left, box.y0, left + spans.head + 1.0f, box.y1},
                                  UI_TEXT_LEFT, style, color);
    if (held && status == MOTECH_OK && held->count == HELD_CAPS)
        status = draw_held(r, held);
    if (held && status == MOTECH_OK)
        held->at[held->count++] = (HeldCap){cut.cap, {cap_x, box.y0, spans.cap, h}, color.a};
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
 * @param fits whether the line may shrink under the least share of its width
 * @param box the box the row offers, replaced by the box to draw the line in
 * @param draws receives false for a line under one pixel tall
 */
static int fit_box(const UI_Font *font, const char *line, bool fits, UI_TextBox *box, bool *draws)
{
    const float box_w = box->x1 - box->x0, box_h = box->y1 - box->y0;
    *draws = false;
    if (!(box_h > 0.0f))
        return MOTECH_OK;
    const float natural = measure_line(font, line, box_h);
    if (natural > 0.0f && !(box_w >= natural * (fits ? 0.0f : k_fit_floor)))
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

/** How much of the alpha of its words a resting arrow of a tab selector has, out of 255. */
enum { TAB_ARROW_REST = 150 };

/**
 * Draws the cartridge's two arrows at the two edges of a tab selector, where mwui_tab_arrow puts them.
 * @return a MoTechStatus, MOTECH_ERR_NOT_FOUND for an arrow the assets do not hold
 * @param assets the assets
 * @param r the r
 * @param arrow the boxes of the left and the right arrow
 * @param alpha the alpha of the words, of which a resting arrow takes a part, so that the lit one stands out
 */
static int draw_arrows(const UI_Assets *assets, const MoTechRendererApi *r, const MwuiRect arrow[2], uint8_t alpha)
{
    static const char *const keys[2] = {UI_ART_ARROW_LEFT, UI_ART_ARROW_RIGHT};
    for (int i = 0; i < 2; ++i) {
        const MoTechImage *image = UI_AssetsImage(assets, keys[i]);
        if (!image)
            return MOTECH_ERR_NOT_FOUND;
        const int status = draw_part(r, image, (MoTechRect){0.0f, 0.0f, 1.0f, 1.0f}, arrow[i],
                                     (MoTechColor){255, 255, 255, (uint8_t)(alpha * TAB_ARROW_REST / 255)});
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/**
 * Keeps the name of a tab selector between its arrows, so it never moves them. Any other row keeps its box.
 * @param node the row
 * @param arrow the boxes of the left and the right arrow
 * @param scale the scale
 * @param box the box of the words
 */
static void stand_between(const MwuiNode *node, const MwuiRect arrow[2], float scale, UI_TextBox *box)
{
    if (node->kind != MWUI_TABS)
        return;
    box->x0 = arrow[0].x1 + 4.0f * scale;
    box->x1 = arrow[1].x0 - 4.0f * scale;
}

/** The words of one row and where they stand. */
typedef struct RowWords {
    const MwuiNode *node;
    const UI_Font *font;
    const char *label, *value; /* nullptr for a row with none */
    MwuiRect arrow[2];         /* the arrows of a tab selector */
    float font_px;
    float x0, x1, y0, y1; /* the room of the words */
    float gutter;
    float mid;     /* where the label ends and the value starts */
    bool glass, meter;
    bool row; /* it has a label and a value apart */
} RowWords;

/**
 * Tells whether a node is a slider or a bar.
 * @param node the node
 * @return true for a meter
 */
static bool is_meter(const MwuiNode *node)
{
    return node->kind == MWUI_SLIDER || node->kind == MWUI_BAR;
}

/**
 * Tells whether a node has words of its own.
 * @param node the node
 * @return false for a picture, a viewport, a keycap and a fill
 */
static bool has_words(const MwuiNode *node)
{
    switch ((int)node->kind) {
    case MWUI_IMAGE:
    case MWUI_VIEWPORT:
    case MWUI_CAP:
    case MWUI_FILL:
        return false;
    default:
        return true;
    }
}

/**
 * Finds the words of a key.
 * @param scene the scene
 * @param key the key, nullptr for none
 * @param words receives the words, nullptr for no key
 * @return a MoTechStatus, MOTECH_ERR_NOT_FOUND for a key with no words
 */
static int words_of(const UI_Scene *scene, const char *key, const char **words)
{
    *words = nullptr;
    if (!key)
        return MOTECH_OK;
    *words = key[0] == MWUI_LITERAL_PREFIX ? key + 1 : scene->text(scene->user, key);
    return *words ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

/**
 * Finds the font of a row.
 * @param assets the assets
 * @param node the row
 * @param glass whether its words stand in glass
 * @return the font
 */
static const UI_Font *font_of(const UI_Assets *assets, const MwuiNode *node, bool glass)
{
    if (glass)
        return UI_AssetsInkFont(assets);
    if (node->bold)
        return UI_AssetsHudFont(assets);
    return node->plain || node->thin ? UI_AssetsPromptFont(assets) : UI_AssetsFont(assets);
}

/**
 * Finds how wide one round end of the bar of a row is on the target: its texels at the height of the box, and half of the box at most.
 * @param at the solved box of the row
 * @return the width
 */
static float round_end(MwuiRect at)
{
    return fminf((float)GLASS_SHADE_BAR_END * (at.y1 - at.y0) / (float)GLASS_SHADE_BAR_HIGH, 0.5f * (at.x1 - at.x0));
}

/**
 * Says whether the words of a row stand in the frame of a bar with round ends.
 * @param node the row
 * @return true for such a row
 */
static bool framed_by_bar(const MwuiNode *node)
{
    return node->round && node->bar != MWUI_BAR_NONE;
}

/**
 * Finds the box the words of a row stand in. A row that draws a bar with round ends has the part of its box between the two ends, so
 * no word lies on an end. Every other row has its whole box.
 * @param box the solved row
 * @return the box of its words
 */
static MwuiRect words_box(const MwuiBox *box)
{
    MwuiRect at = box->rect;
    if (framed_by_bar(box->node)) {
        const float end = round_end(at);
        at.x0 += end;
        at.x1 -= end;
    }
    return at;
}

/**
 * Finds how much smaller the words of a bare row that asks for larger ones have to be. They are as large as its box is wide at most.
 * @param words the row, its font and size set
 * @param scale the scale
 * @param room the width of its box less a pixel, as a line that the rounding makes too wide loses a letter
 * @return 1 for words that fit and for a row with none
 */
static float fit_letters(const RowWords *words, float scale, float room)
{
    if (!words->label || !(room > 0.0f))
        return 1.0f;
    const float wide = measure_line(words->font, words->label, (float)words->font->metrics.line_height * words->font_px * scale);
    return wide > room ? room / wide : 1.0f;
}

/**
 * Sets the size of the words of a row.
 * @param paint the paint
 * @param box the solved row
 * @param words the words, whose font is set, which receive their size
 * @return how much smaller words that ask for larger ones have to be to fit their box and to be no taller than the words they are
 *         capped by, 1 for any other
 */
static float size_words(const Paint *paint, const MwuiBox *box, RowWords *words)
{
    const MwuiTheme *theme = paint->scene->theme;
    const MwuiNode *node = box->node;
    const float scale = paint->scale;
    const float base_px = words->glass ? theme->spacing.glass_font_px : theme->spacing.font_px;
    const bool sized = words->glass || node->bare || node->plain;
    const bool lettered = sized && node->letters > 0.0f;
    words->font_px = lettered ? base_px * node->letters : base_px;
    if (!lettered || !node->bare)
        return 1.0f;
    const float pad = words->row ? theme->spacing.pad * scale : 0.0f;
    const MwuiRect at = words_box(box);
    const float room = at.x1 - at.x0 - 2.0f * pad - 1.0f;
    const float share = fit_letters(words, scale, room);
    if (!node->tall_as)
        return share;
    RowWords most = *words;
    most.label = node->tall_as;
    return fminf(share, fit_letters(&most, scale, room));
}

/**
 * Places the lines of a row in its box. Every line draws at the archive's one font scale, as the cartridge draws every page, or in
 * the middle eight tenths of a row too low for it. A line of a notice or of a page is as low as its words, so it has no such
 * middle and takes up to its whole height.
 * @param paint the paint
 * @param box the solved row
 * @param words the words, whose font is set, which receive their room
 * @param even the share of their letters the even rows of the page draw at
 */
static void place_words(const Paint *paint, const MwuiBox *box, RowWords *words, float even)
{
    const MwuiTheme *theme = paint->scene->theme;
    const MwuiNode *node = box->node;
    const MwuiRect rc = words_box(box);
    const float scale = paint->scale, row_h = rc.y1 - rc.y0;
    const float own = size_words(paint, box, words);
    words->font_px *= node->even ? even : own;
    const float pad = words->row ? theme->spacing.pad * scale : 0.0f;
    const float over = row_h - (float)words->font->metrics.line_height * words->font_px * scale;
    const bool low = node->caption || node->bare || words->glass;
    const float inset = fmaxf(over, low ? 0.0f : row_h * 0.20f) * 0.5f;
    words->y0 = rc.y0 + inset;
    words->y1 = rc.y1 - inset;
    words->x0 = rc.x0 + pad;
    words->x1 = rc.x1 - pad;
    words->gutter = words->row ? MWUI_ROW_GUTTER * scale : 0.0f;
    for (int right = 0; right < 2; ++right)
        words->arrow[right] = mwui_tab_arrow(theme, scale, rc, words->y1 - words->y0, right != 0);
}

/**
 * Measures a line of a row that may have none.
 * @param words the row
 * @param line the line, or nullptr
 * @return the width, 0 for no line and for one the font cannot measure
 */
static float line_width(const RowWords *words, const char *line)
{
    return line ? fmaxf(0.0f, UI_TextMeasure(words->font, line, words->y1 - words->y0)) : 0.0f;
}

/**
 * Finds where the label of a row ends and its value starts.
 * @param words the placed row
 * @param track_w the width of the track of a meter
 */
static void part_words(RowWords *words, float track_w)
{
    words->mid = words->x1;
    if (words->meter) {
        words->mid = words->x1 - track_w;
        return;
    }
    if (!words->row || !(words->x1 > words->x0))
        return;
    const float room = words->x1 - words->x0 - 2.0f * words->gutter;
    const float label_w = line_width(words, words->label), value_w = line_width(words, words->value);
    if (room > 0.0f && label_w + value_w <= room) {
        words->mid = words->x0 + label_w + (room - label_w - value_w) * 0.5f + words->gutter;
    } else if (value_w < room * 0.35f) {
        words->mid = words->x1 - value_w - words->gutter; /* a short value takes what it needs and leaves the rest to the words */
    } else if (label_w + value_w > 0.0f) {
        const float share = fminf(fmaxf(label_w / (label_w + value_w), 0.35f), 0.65f);
        words->mid = words->x0 + (words->x1 - words->x0) * share;
    } else {
        words->mid = (words->x0 + words->x1) * 0.5f;
    }
}

/**
 * Finds where the words of a label stand in their room.
 * @param words the row
 * @return the alignment
 */
static UI_TextAlign label_align(const RowWords *words)
{
    const MwuiNode *node = words->node;
    switch (node->align) {
    case MWUI_ALIGN_LEFT:
        return UI_TEXT_LEFT;
    case MWUI_ALIGN_RIGHT:
        return UI_TEXT_RIGHT;
    case MWUI_ALIGN_AUTO:
        break;
    case MWUI_ALIGN_CENTRE:
    default:
        return UI_TEXT_CENTRE;
    }
    const bool centred = node->kind == MWUI_LABEL || node->kind == MWUI_BUTTON || node->kind == MWUI_TABS;
    const bool flush = words->row || node->lead;
    return centred && !flush ? UI_TEXT_CENTRE : UI_TEXT_LEFT;
}

/**
 * Finds the room of the label of a row.
 * @param words the row
 * @param scale the scale
 * @return the box
 */
static UI_TextBox label_box(const RowWords *words, float scale)
{
    float right = words->x1;
    if (words->meter)
        right = fmaxf(words->x0 + scale, words->mid - 2.0f * words->gutter);
    else if (words->row)
        right = fmaxf(words->x0 + scale, words->mid - words->gutter);
    UI_TextBox box = {words->x0, words->y0, right, words->y1};
    stand_between(words->node, words->arrow, scale, &box);
    if (words->glass && !words->row) {
        box.x0 += k_ink_trail * 0.5f * words->font_px * scale;
        box.x1 += k_ink_trail * 0.5f * words->font_px * scale;
    }
    return box;
}

/**
 * Finds the room of the value of a row that is no meter.
 * @param words the row
 * @param scale the scale
 * @return the box
 */
static UI_TextBox value_box(const RowWords *words, float scale)
{
    return (UI_TextBox){fminf(words->x1 - scale, words->mid + words->gutter), words->y0, words->x1, words->y1};
}

/**
 * Finds the colour a row shows its state by. The gold of the menu text is in the normal glyph bank: a row draws that gold at an
 * alpha of its own, and a caption that is no row is opaque. Every line of a notice is an idle row, the one that takes the press
 * too. A bare label with the id of a row is a part of that row and lights up with it. A lit caption has a colour of its own.
 * @param scene the scene, its focus already set
 * @param box the solved row
 * @param glass whether its words stand in glass
 * @return the colour of the theme, or MWUI_COLOR_COUNT for the glyphs as they are
 */
static int state_color(const UI_Scene *scene, const MwuiBox *box, bool glass)
{
    const MwuiNode *node = box->node;
    const bool focused = in_focus(scene, node);
    if (glass) {
        if (node->disabled)
            return MWUI_COLOR_GLASS_TEXT_DISABLED;
        return focused ? MWUI_COLOR_GLASS_TEXT_FOCUS : MWUI_COLOR_GLASS_TEXT;
    }
    if (node->caption)
        return MWUI_COLOR_ROW;
    const bool part = node->bare && node->id != 0;
    if (!box->focusable && !node->disabled && !part)
        return MWUI_COLOR_COUNT;
    if (node->disabled)
        return node->undimmed ? MWUI_COLOR_ROW : MWUI_COLOR_ROW_DISABLED;
    return focused ? MWUI_COLOR_ROW_FOCUS : MWUI_COLOR_ROW;
}

/**
 * Places the bar of a slider or bar row: the right end of the row less the padding, four fifths as tall as the row.
 * @return the bar on whole pixels, with no area for a row with no room for one
 * @param theme the theme
 * @param scale the window pixels of one design unit
 * @param row the solved row
 */
static SysBarRect bar_rect(const MwuiTheme *theme, float scale, MwuiRect row)
{
    const float x1 = row.x1 - theme->spacing.pad * scale;
    const float x0 = x1 - mwui_slider_track(theme, scale, row.x1 - row.x0);
    const float bar_h = fminf(row.y1 - row.y0, theme->spacing.row_h * scale) * 0.8f;
    const float y0 = (row.y0 + row.y1 - bar_h) * 0.5f;
    const float left = floorf(x0 + 0.5f), right = floorf(x1 + 0.5f), top = floorf(y0 + 0.5f);
    const float foot = floorf(y0 + bar_h + 0.5f);
    if (!(right > left) || !(foot > top))
        return (SysBarRect){0, 0, 0, 0};
    return (SysBarRect){(int32_t)left, (int32_t)top, (uint32_t)(right - left), (uint32_t)(foot - top)};
}

/**
 * Draws the bar of a slider or bar row as the cartridge draws its own: a thin outline in the color of the words of the row,
 * clear glass inside it and a flat fill of the same color with a gap as wide as the outline around it.
 * @return a MoTechStatus
 * @param r the r
 * @param track the bar, on whole pixels
 * @param level how full it is, 0 to 1
 * @param color the color of the words of the row
 */
static int draw_bar(const MoTechRendererApi *r, SysBarRect track, float level, MoTechColor color)
{
    const SysBarRect inside = sys_progress_inside(track), fill = sys_progress_bar(track, level).fill;
    const float x0 = (float)track.x, y0 = (float)track.y;
    const float x1 = x0 + (float)track.width, y1 = y0 + (float)track.height;
    const MwuiRect whole = {x0, y0, x1, y1};
    if (!has_area(whole))
        return MOTECH_OK;
    if (inside.width == 0)
        return draw_solid(r, whole, color); /* a bar with no room for an inside is all outline */
    const float in_x0 = (float)inside.x, in_y0 = (float)inside.y;
    const float in_x1 = in_x0 + (float)inside.width, in_y1 = in_y0 + (float)inside.height;
    const MwuiRect parts[] = {{x0, y0, x1, in_y0},
                              {x0, in_y1, x1, y1},
                              {x0, in_y0, in_x0, in_y1},
                              {in_x1, in_y0, x1, in_y1},
                              {(float)fill.x, (float)fill.y, (float)fill.x + (float)fill.width, (float)fill.y + (float)fill.height}};
    int status = MOTECH_OK;
    for (size_t i = 0; status == MOTECH_OK && i < sizeof parts / sizeof parts[0]; ++i)
        if (has_area(parts[i]))
            status = draw_solid(r, parts[i], color);
    return status;
}

/**
 * Gives a state colour as a row shows it now. The colour of the chosen row swings with the focus pulse, each channel held to
 * 255, and an opaque colour stays opaque. The words of the pause menu stand still over their highlight.
 * @param paint the paint
 * @param state a colour of the theme, or MWUI_COLOR_COUNT for the glyphs as they are
 * @return the colour
 */
static MoTechColor state_tint(const Paint *paint, int state)
{
    const MoTechColor color =
        state < MWUI_COLOR_COUNT ? color_of(paint->scene->theme->color[state]) : (MoTechColor){255, 255, 255, 255};
    const bool chosen = state == MWUI_COLOR_ROW_FOCUS || state == MWUI_COLOR_GLASS_TEXT_FOCUS;
    if (!chosen || paint->scene->backdrop == UI_BACKDROP_PAUSE)
        return color;
    const float swing = paint->swing;
    return (MoTechColor){(uint8_t)lroundf(fminf((float)color.r * swing, 255.0f)),
                         (uint8_t)lroundf(fminf((float)color.g * swing, 255.0f)),
                         (uint8_t)lroundf(fminf((float)color.b * swing, 255.0f)),
                         color.a == 255 ? color.a : (uint8_t)lroundf(fminf((float)color.a * swing, 255.0f))};
}

/**
 * Draws the bar of every slider and bar row.
 * @return a MoTechStatus
 * @param paint the paint
 * @param r the r
 * @param boxes the boxes
 * @param n the n
 */
static int draw_bars(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *boxes, int n)
{
    const UI_Scene *scene = paint->scene;
    for (int i = 0; i < n; ++i) {
        if (!is_meter(boxes[i].node))
            continue;
        if (!scene->level)
            return MOTECH_ERR_CONTRACT;
        MoTechColor color = state_tint(paint, state_color(scene, &boxes[i], true));
        color.a = blend_alpha(color.a, boxes[i].node);
        const int status = draw_bar(r, bar_rect(scene->theme, paint->scale, boxes[i].rect),
                                    scene->level(scene->user, boxes[i].node->id), color);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/**
 * Finds the colour of the subtle words of a plain row, which breathe with its level.
 * @param scene the scene
 * @param node the row
 * @return the colour
 */
static MoTechColor plain_color(const UI_Scene *scene, const MwuiNode *node)
{
    const float level = scene->level && node->id != 0 ? scene->level(scene->user, node->id) : 1.0f;
    const bool fades = level > 0.0f && level <= 1.0f;
    MoTechColor color = color_of(scene->theme->color[MWUI_COLOR_TEXT_SUBTLE]);
    color.a = (uint8_t)lroundf((float)color.a * (fades ? level : 1.0f));
    return color;
}

/**
 * Finds the colour and the glyph bank of a row. Every pause row is the white bank at full opacity, focused or not: the focus
 * shows as the highlight under the words. A disabled row keeps the normal glyphs under its own tint. Only
 * words in glass draw a shadow (draw_word_shadow).
 * @param paint the paint
 * @param box the solved row
 * @param glass whether its words stand in glass
 * @param style receives the glyph bank
 * @return the colour
 */
static MoTechColor words_color(const Paint *paint, const MwuiBox *box, bool glass, UI_FontStyle *style)
{
    const UI_Scene *scene = paint->scene;
    const MwuiNode *node = box->node;
    const uint32_t *theme = scene->theme->color;
    *style = (UI_FontStyle)node->bank;
    MoTechColor color = state_tint(paint, state_color(scene, box, glass));
    if (node->lit)
        color = color_of(theme[MWUI_COLOR_ROW_FOCUS]);
    if (node->plain)
        color = plain_color(scene, node);
    if (node->refusal)
        color = color_of(theme[MWUI_COLOR_REFUSAL]);
    if (node->round && in_focus(scene, node)) { /* gold words do not read on the yellow bar */
        *style = UI_FONT_STYLE_THIN_WHITE;
        color = (MoTechColor){255, 255, 255, 255};
    }
    if (scene->backdrop == UI_BACKDROP_PAUSE && !node->plain) {
        *style = node->disabled ? UI_FONT_STYLE_NORMAL : UI_FONT_STYLE_HIGHLIGHT;
        color = color_of(theme[node->disabled ? MWUI_COLOR_PAUSE_TEXT_DISABLED : MWUI_COLOR_PAUSE_TEXT]);
    }
    color.a = blend_alpha(color.a, node);
    return color;
}

/**
 * Tells whether the box of a row is only a rounding. On a target so small that a row of the page is under a pixel high, it holds
 * no words. A row that a box of the page places has no cells of its own, only its solved height.
 * @param box the solved row
 * @param scale the scale
 * @return true for a row too low for words
 */
static bool too_low(const MwuiBox *box, float scale)
{
    const float cells = box->node->cells.h;
    return box->node->bare && (cells > 0.0f ? cells * scale : box->rect.y1 - box->rect.y0) < 1.0f;
}

/** One line of a row, placed. */
typedef struct RowLine {
    const char *line; /* nullptr for none */
    UI_TextBox box;
    UI_TextAlign align;
} RowLine;

/** One ring of the soft shadow of a word: four black copies of it, one out to each corner. */
typedef struct ShadowRing {
    float reach;    /* how far out each copy stands along both axes, in design units */
    float strength; /* the opacity of each copy */
} ShadowRing;

/** The shadow of the words in glass: 2 and 4 pixels out in a picture of 1080 lines, and as far in proportion in any other. */
static const ShadowRing k_word_shadow[] = {{2.0f * 240.0f / 1080.0f, 0.30f}, {4.0f * 240.0f / 1080.0f, 0.18f}};

/**
 * Draws the soft shadow of a line in glass, which darkens the stone right around its letters. Every copy moves by whole pixels,
 * so its letters keep the shape of the line, and the outer ring stands past the inner one in the smallest picture too.
 * @return a MoTechStatus
 * @param paint the paint
 * @param r the r
 * @param words the row
 * @param line the line
 * @param at the box fit_box answered for the line
 * @param style the glyph bank
 */
static int draw_word_shadow(const Paint *paint, const MoTechRendererApi *r, const RowWords *words, const RowLine *line,
                            UI_TextBox at, UI_FontStyle style)
{
    static const float corners[4][2] = {{-1.0f, -1.0f}, {1.0f, -1.0f}, {-1.0f, 1.0f}, {1.0f, 1.0f}};
    enum { RINGS = sizeof k_word_shadow / sizeof k_word_shadow[0] };
    for (int i = 0; i < 4 * RINGS; ++i) {
        const int ring = i / 4;
        const float reach = fmaxf((float)(ring + 1), roundf(k_word_shadow[ring].reach * paint->scale));
        const float dx = corners[i % 4][0] * reach, dy = corners[i % 4][1] * reach;
        const uint8_t alpha = blend_alpha((uint8_t)lroundf(255.0f * k_word_shadow[ring].strength), words->node);
        const int status = emit_line(nullptr, words->font, r, line->line,
                                     (UI_TextBox){at.x0 + dx, at.y0 + dy, at.x1 + dx, at.y1 + dy}, line->align, style,
                                     (MoTechColor){0, 0, 0, alpha});
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/**
 * Moves the box of a centred line in the frame of a bar so its ink, not its advances, stands in the middle: the glyphs of the
 * fonts end in clear columns. Such a line holds words alone.
 * @return a MoTechStatus, MOTECH_ERR_FORMAT for a line with a keycap
 * @param font the font
 * @param line the line
 * @param style the glyph bank
 * @param at the box the line is drawn in, moved across
 */
static int centre_ink(const UI_Font *font, const char *line, UI_FontStyle style, UI_TextBox *at)
{
    if (strchr(line, MWUI_CAP_MARK[0]))
        return MOTECH_ERR_FORMAT;
    float shift = 0.0f;
    const int status = UI_TextInkShift(font, line, style, at->y1 - at->y0, &shift);
    at->x0 += shift;
    at->x1 += shift;
    return status;
}

/**
 * Finds the box a line of a row is drawn in: fitted to its room and, centred in the frame of a bar, moved so its ink stands in
 * the middle.
 * @return a MoTechStatus
 * @param words the row
 * @param line the line
 * @param style the glyph bank
 * @param at the box the row offers, replaced by the box to draw the line in
 * @param draws receives false for a line under one pixel tall
 */
static int line_box(const RowWords *words, const RowLine *line, UI_FontStyle style, UI_TextBox *at, bool *draws)
{
    const int status = fit_box(words->font, line->line, words->node->fits != 0, at, draws);
    const bool framed = framed_by_bar(words->node) && line->align == UI_TEXT_CENTRE;
    if (status != MOTECH_OK || !*draws || !framed)
        return status;
    return centre_ink(words->font, line->line, style, at);
}

/**
 * Draws one line of a row, its shadow under it in glass, and the arrows of a tab selector beside it. A keycap keeps its own colours, so
 * in the row of glass under the cursor a soft light lies behind it. The keycap is drawn after the words and so over its light.
 * @return a MoTechStatus
 * @param paint the paint
 * @param r the r
 * @param words the row
 * @param line the line
 * @param style the glyph bank
 * @param color the colour
 * @param held receives the keycap of the line
 */
static int draw_line(const Paint *paint, const MoTechRendererApi *r, const RowWords *words, const RowLine *line,
                     UI_FontStyle style, MoTechColor color, HeldCaps *held)
{
    if (!line->line)
        return MOTECH_OK;
    UI_TextBox at = line->box;
    bool draws = false;
    int status = line_box(words, line, style, &at, &draws);
    if (status != MOTECH_OK || !draws)
        return status;
    if (words->glass)
        status = draw_word_shadow(paint, r, words, line, at, style);
    const int caps = held->count;
    if (status == MOTECH_OK)
        status = emit_line(held, words->font, r, line->line, at, line->align, style, color);
    const bool capped = status == MOTECH_OK && held->count != caps, chosen = words->glass && in_focus(paint->scene, words->node);
    if (capped && chosen) {
        const MoTechRect cap = held->at[held->count - 1].dst;
        status = draw_glow(paint->assets, r, glow_behind((MwuiRect){cap.x, cap.y, cap.x + cap.w, cap.y + cap.h}, paint->scale, paint->lit));
    }
    const bool tabs = words->node->kind == MWUI_TABS;
    return status == MOTECH_OK && tabs ? draw_arrows(paint->assets, r, words->arrow, color.a) : status;
}

/**
 * Draws the level of a meter on the middle of its bar, in the menu font of the rows. It is white in a black outline, so it reads
 * over the glass and over the fill. Its line stands inside the outline of the bar and its black edge on that outline at most, so
 * nothing of it leaves the bar.
 * @return a MoTechStatus
 * @param paint the paint
 * @param r the r
 * @param box the solved row
 * @param level the words of the level, nullptr for a meter that has none
 */
static int draw_level_words(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *box, const char *level)
{
    if (!level)
        return MOTECH_OK;
    const SysBarRect inside = sys_progress_inside(bar_rect(paint->scene->theme, paint->scale, box->rect));
    const UI_Font *font = UI_AssetsInkFont(paint->assets);
    UI_TextBox at = {(float)inside.x, (float)inside.y, (float)inside.x + (float)inside.width, (float)inside.y + (float)inside.height};
    bool draws = false;
    int status = fit_box(font, level, true, &at, &draws);
    if (status != MOTECH_OK || !draws)
        return status;
    const uint8_t alpha = box->node->disabled ? color_of(paint->scene->theme->color[MWUI_COLOR_GLASS_TEXT_DISABLED]).a : 255;
    const float line = fmaxf(1.0f, floorf(paint->scale * 0.5f));
    static const float corners[4][2] = {{-1.0f, -1.0f}, {1.0f, -1.0f}, {-1.0f, 1.0f}, {1.0f, 1.0f}};
    for (int i = 0; status == MOTECH_OK && i < 4; ++i) {
        const float dx = corners[i][0] * line, dy = corners[i][1] * line;
        status = UI_TextEmit(font, r, level, (UI_TextBox){at.x0 + dx, at.y0 + dy, at.x1 + dx, at.y1 + dy}, UI_TEXT_CENTRE,
                             (MoTechColor){0, 0, 0, alpha});
    }
    return status == MOTECH_OK ? UI_TextEmit(font, r, level, at, UI_TEXT_CENTRE, (MoTechColor){255, 255, 255, alpha}) : status;
}

/**
 * Finds what the words of a row are and the font they are drawn in.
 * @return a MoTechStatus, MOTECH_ERR_NOT_FOUND for a text key with no words
 * @param paint the paint
 * @param box the solved row
 * @param words receives them
 */
static int read_words(const Paint *paint, const MwuiBox *box, RowWords *words)
{
    const MwuiNode *node = box->node;
    *words = (RowWords){.node = node, .meter = is_meter(node)};
    /* A caption keeps the amber and the font scale of a notice's line, and a plain or thin line its own font. */
    const bool own_font = node->plain || node->thin || node->caption;
    words->glass = box->glass && !own_font;
    words->row = words->meter || node->kind == MWUI_CHOICE || node->kind == MWUI_TEXT_ENTRY;
    words->font = font_of(paint->assets, node, words->glass);
    const int status = words_of(paint->scene, node->text_key, &words->label);
    return status == MOTECH_OK ? words_of(paint->scene, node->value_key, &words->value) : status;
}

/**
 * Finds the one share of their letters the even rows draw at: that of the row that has to shrink the most.
 * @return a MoTechStatus, MOTECH_ERR_NOT_FOUND for a text key with no words
 * @param paint the paint
 * @param boxes the boxes
 * @param n the box count
 * @param share receives it, 1 when every even row fits
 */
static int even_share(const Paint *paint, const MwuiBox *boxes, int n, float *share)
{
    *share = 1.0f;
    for (int i = 0; i < n; ++i) {
        if (!boxes[i].node->even || !has_words(boxes[i].node) || too_low(&boxes[i], paint->scale))
            continue;
        RowWords words;
        const int status = read_words(paint, &boxes[i], &words);
        if (status != MOTECH_OK)
            return status;
        *share = fminf(*share, size_words(paint, &boxes[i], &words));
    }
    return MOTECH_OK;
}

/**
 * Gives the colour and font of the value of a row: those of the label, or the disabled ones for a value greyed on a live row.
 * @return the colour of the value
 * @param paint the paint
 * @param words the words of the row
 * @param label the colour of the label
 * @param style holds the font of the label, receives that of the value
 */
static MoTechColor value_color(const Paint *paint, const RowWords *words, MoTechColor label, UI_FontStyle *style)
{
    if (!words->node->value_disabled || words->node->disabled)
        return label;
    *style = UI_FONT_STYLE_NORMAL;
    MoTechColor color = state_tint(paint, words->glass ? MWUI_COLOR_GLASS_TEXT_DISABLED : MWUI_COLOR_ROW_DISABLED);
    color.a = blend_alpha(color.a, words->node);
    return color;
}

/**
 * Draws the words of one row.
 * @return a MoTechStatus, MOTECH_ERR_NOT_FOUND for a text key with no words
 * @param paint the paint
 * @param r the r
 * @param box the solved row
 * @param held receives the keycaps of its lines
 * @param even the share of their letters the even rows draw at
 */
static int draw_row_words(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *box, HeldCaps *held, float even)
{
    const UI_Scene *scene = paint->scene;
    const float scale = paint->scale;
    RowWords words;
    int status = read_words(paint, box, &words);
    if (status != MOTECH_OK || too_low(box, scale))
        return status;
    place_words(paint, box, &words, even);
    part_words(&words, mwui_slider_track(scene->theme, scale, box->rect.x1 - box->rect.x0));
    UI_FontStyle style;
    const MoTechColor color = words_color(paint, box, words.glass, &style);
    const RowLine label = {words.label, label_box(&words, scale), label_align(&words)};
    const RowLine value = {words.value, value_box(&words, scale), UI_TEXT_RIGHT};
    UI_FontStyle value_style = style;
    const MoTechColor greyed = value_color(paint, &words, color, &value_style);
    status = draw_line(paint, r, &words, &label, style, color, held);
    if (status == MOTECH_OK)
        status = words.meter ? draw_level_words(paint, r, box, words.value)
                             : draw_line(paint, r, &words, &value, value_style, greyed, held);
    return status;
}

/**
 * Draws the words of every row.
 * @return a MoTechStatus, MOTECH_ERR_NOT_FOUND for a text key with no words
 * @param paint the paint
 * @param r the r
 * @param boxes the boxes
 * @param n the n
 */
static int draw_words(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *boxes, int n)
{
    HeldCaps held = {.count = 0};
    float even = 1.0f;
    const int measured = even_share(paint, boxes, n, &even);
    if (measured != MOTECH_OK)
        return measured;
    for (int i = 0; i < n; ++i) {
        const int status = has_words(boxes[i].node) ? draw_row_words(paint, r, &boxes[i], &held, even) : MOTECH_OK;
        if (status != MOTECH_OK)
            return status;
    }
    return draw_held(r, &held);
}

/**
 * Gives the pixels of a panel of glass: its solved box with each edge on a whole pixel.
 * @return the box
 * @param rc the solved box
 */
static MwuiRect glass_box(MwuiRect rc)
{
    return (MwuiRect){floorf(rc.x0 + 0.5f), floorf(rc.y0 + 0.5f), floorf(rc.x1 + 0.5f), floorf(rc.y1 + 0.5f)};
}

/**
 * Draws the dark bands of every panel of glass once more over its words, and the rising band where the screen has one.
 * @return a MoTechStatus
 * @param paint the paint
 * @param r the r
 * @param boxes the boxes
 * @param rest the same boxes at rest
 * @param n the n
 */
static int draw_overs(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *boxes, const MwuiBox *rest, int n)
{
    const MenuAnim *in = paint->scene->type->in_anim;
    const float picture_h = paint->whole.y1;
    for (int i = 0; i < n; ++i) {
        if (!mwui_node_is_glass(boxes[i].node))
            continue;
        const MwuiRect now = glass_box(boxes[i].rect);
        int status = UI_GlassOver(r, &paint->scene->theme->glass, now, paint->scale);
        if (status == MOTECH_OK && in->band) {
            const MwuiRect stood = glass_box(rest[i].rect);
            const float rise = menu_band_rise(in, (stood.y1 - stood.y0) * 100.0f / picture_h, paint->frame->age);
            status = UI_GlassBand(r, stood, now, picture_h, rise);
        }
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/** An arrow of a selector where it is drawn, and its picture. */
typedef struct DrawnArrow {
    MwuiRect at;
    const char *key;
} DrawnArrow;

/**
 * Finds an arrow of a selector where it is drawn.
 * @return 1 for a row that shows it, 0 for one that does not, or a negative MoTechStatus
 * @param paint the paint
 * @param boxes the solved boxes
 * @param n the box count
 * @param row the selector
 * @param right true for the right one
 * @param arrow receives it
 */
static int find_arrow(const Paint *paint, const MwuiBox *boxes, int n, const MwuiBox *row, bool right, DrawnArrow *arrow)
{
    if (row->node->kind == MWUI_TABS) {
        RowWords words;
        const int status = read_words(paint, row, &words);
        if (status != MOTECH_OK || too_low(row, paint->scale))
            return status;
        place_words(paint, row, &words, 1.0f);
        *arrow = (DrawnArrow){words.arrow[right], right ? UI_ART_ARROW_RIGHT : UI_ART_ARROW_LEFT};
        return 1;
    }
    const MwuiBox *picture = mwui_arrow_picture(boxes, n, row->node->id, right);
    if (!picture || picture->node->kind != MWUI_IMAGE)
        return 0;
    *arrow = (DrawnArrow){picture->rect, picture->node->text_key};
    return 1;
}

/**
 * Tells whether the steel doors of a page slide. Doors that have gone stay out in the picture that ends their slide, before the step
 * that closes the page.
 * @return true while they do
 * @param frame the frame
 */
static bool doors_slide(const Frame *frame)
{
    const bool parted = frame->view.pose.doors < 1.0f || frame->holding;
    const bool apart = frame->view.moving || parted;
    return frame->moves == MENU_FRAME_STEEL && apart;
}

/**
 * Lights the arrow under the pointer: the arrow again at its full strength, with nothing round it. A quiet selector has lights of its page,
 * and no arrow has one while doors slide, as it is not where it will stand.
 * @return a MoTechStatus
 * @param paint the paint
 * @param r the r
 * @param boxes the solved boxes
 * @param n the box count
 */
static int draw_lit_arrow(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *boxes, int n)
{
    const MwuiTarget on = paint->frame->on;
    const bool right = on.part == MWUI_PART_ON;
    const MwuiBox *row = right || on.part == MWUI_PART_BACK ? mwui_selector_of(boxes, n, on.id) : nullptr;
    if (!row || row->node->quiet)
        return MOTECH_OK;
    DrawnArrow arrow;
    const int found = find_arrow(paint, boxes, n, row, right, &arrow);
    if (found <= 0)
        return found;
    const MoTechImage *image = UI_AssetsImage(paint->assets, arrow.key);
    if (!image)
        return MOTECH_ERR_NOT_FOUND;
    return draw_part(r, image, (MoTechRect){0.0f, 0.0f, 1.0f, 1.0f}, arrow.at, (MoTechColor){255, 255, 255, 255});
}

/**
 * Tells whether a box wears the skins of a row.
 * @param box the solved box
 * @return false for a row in glass and for a bare one, which have the highlight alone
 */
static bool wears_skin(const MwuiBox *box)
{
    const MwuiNode *node = box->node;
    const bool skinless = node->plain || node->caption || node->bare;
    return !skinless && !box->glass;
}

/**
 * Tells whether a box is a row of a pane of glass that takes the cursor.
 * @param box the solved box
 * @return true for a row whose highlight is drawn with the words of the pane, as the two fold together
 */
static bool is_glass_row(const MwuiBox *box)
{
    const MwuiNode *node = box->node;
    const bool words_alone = node->plain || node->caption || node->bare;
    return box->glass && box->focusable && !words_alone;
}

/**
 * Tells whether a bare row shows its highlight now.
 * @param paint the paint
 * @param box the solved box
 * @return true for a row whose page puts a cursor on it, and for one that takes the focus and holds the highlight
 */
static bool shows_bar(const Paint *paint, const MwuiBox *box)
{
    const MwuiNode *node = box->node;
    if (node->bar != MWUI_BAR_CURSOR)
        return node->bar == MWUI_BAR_STANDS;
    return box->focusable && in_focus(paint->scene, node);
}

/**
 * Tells whether a bare row takes the highlight of the scene under the pointer.
 * @param node the row
 * @return true for a row whose highlight the scene or its page draws
 */
static bool takes_bar(const MwuiNode *node)
{
    return node->bar == MWUI_BAR_CURSOR || node->bar == MWUI_BAR_PAGE;
}

/**
 * Finds the row that holds the one highlight of a scene: the row the pointer marks and does not focus, when that row can show
 * it, else the focused row.
 * @param marked the row the pointer marks, 0 for none
 * @param focus the focused row
 * @param boxes the solved boxes
 * @param n the box count
 * @return the id of the row
 */
static int highlit_row(int marked, int focus, const MwuiBox *boxes, int n)
{
    for (int i = 0; marked != 0 && i < n; ++i) {
        const MwuiBox *box = &boxes[i];
        const bool shows = wears_skin(box) || is_glass_row(box) || takes_bar(box->node);
        if (box->focusable && box->node->id == marked && shows)
            return marked;
    }
    return focus;
}

/**
 * Draws the highlight of a row as a bar with round ends, which keep their shape in a box of any width. It pulses as every highlight.
 * @return a MoTechStatus, MOTECH_ERR_NOT_FOUND for assets with no such bar
 * @param paint the paint
 * @param r the r
 * @param box the solved row, which has area
 */
static int draw_round_bar(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *box)
{
    const MoTechImage *image = UI_AssetsImage(paint->assets, GLASS_SHADE_BAR_LIT);
    if (!image)
        return MOTECH_ERR_NOT_FOUND;
    const MwuiRect at = box->rect;
    const float end = round_end(at);
    const MoTech9Slice slice = {.dst = {at.x0, at.y0, at.x1 - at.x0, at.y1 - at.y0},
                                .dst_border = {.left = end, .right = end},
                                .image = image,
                                .src_border = {.left = (float)GLASS_SHADE_BAR_END, .right = (float)GLASS_SHADE_BAR_END},
                                .color = {255, 255, 255, blend_alpha(paint->pulse, box->node)}};
    return r->draw_9slice(r->self, &slice);
}

/**
 * Draws the highlight of a row. On a pause scene it is a transparent white box that stands still. Elsewhere it is the yellow background
 * and the light over it, which pulse together, or the bar with round ends. None has a line around it.
 * @return a MoTechStatus
 * @param paint the paint
 * @param r the r
 * @param box the solved row
 */
static int draw_highlight(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *box)
{
    const MwuiTheme *theme = paint->scene->theme;
    if (paint->scene->backdrop == UI_BACKDROP_PAUSE) {
        MoTechColor white = color_of(theme->color[MWUI_COLOR_PAUSE_FOCUS]);
        white.a = blend_alpha(white.a, box->node);
        return draw_solid(r, box->rect, white);
    }
    if (box->node->round)
        return draw_round_bar(paint, r, box);
    const uint8_t alpha = blend_alpha(paint->pulse, box->node);
    const int status = draw_skin(paint->assets, r, theme, MWUI_SKIN_FOCUS_BAR, box->rect, paint->scale, alpha);
    if (status != MOTECH_OK)
        return status;
    return draw_skin(paint->assets, r, theme, MWUI_SKIN_BUTTON_FOCUS, box->rect, paint->scale, alpha);
}

/**
 * Draws the highlight of the row of glass that holds it.
 * @return a MoTechStatus
 * @param paint the paint
 * @param r the r
 * @param boxes the boxes
 * @param n the n
 */
static int draw_glass_highlight(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *boxes, int n)
{
    int status = MOTECH_OK;
    for (int i = 0; status == MOTECH_OK && i < n; ++i)
        if (is_glass_row(&boxes[i]) && in_focus(paint->scene, boxes[i].node) && has_area(boxes[i].rect))
            status = draw_highlight(paint, r, &boxes[i]);
    return status;
}

/**
 * Draws the skin of a row, or the highlight in place of the skin of a button on the focused one.
 * @return a MoTechStatus
 * @param paint the paint
 * @param r the r
 * @param box the solved box
 */
static int draw_row_skin(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *box)
{
    const MwuiTheme *theme = paint->scene->theme;
    const MwuiNode *node = box->node;
    const bool focused = box->focusable && in_focus(paint->scene, node);
    /* A pause scene draws its panels and the highlight, and no skin of a row. */
    if (paint->scene->backdrop == UI_BACKDROP_PAUSE && node->kind != MWUI_PANEL)
        return focused ? draw_highlight(paint, r, box) : MOTECH_OK;
    const MwuiSkin skin = mwui_node_skin(node);
    if (focused && skin == MWUI_SKIN_BUTTON)
        return draw_highlight(paint, r, box);
    int status = MOTECH_OK;
    if (focused)
        status = draw_skin(paint->assets, r, theme, MWUI_SKIN_FOCUS_BAR, box->rect, paint->scale,
                           blend_alpha(paint->pulse, node));
    if (status != MOTECH_OK || skin == MWUI_SKIN_NONE)
        return status;
    return draw_skin(paint->assets, r, theme, skin, box->rect, paint->scale, node_alpha(node));
}

/**
 * Draws the skins of the boxes, the highlights of the bare rows and the panels of glass.
 * @return a MoTechStatus
 * @param paint the paint
 * @param r the r
 * @param boxes the boxes
 * @param n the n
 */
static int draw_skins(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *boxes, int n)
{
    for (int i = 0; i < n; ++i) {
        if (!has_area(boxes[i].rect))
            continue;
        int status = MOTECH_OK;
        if (mwui_node_is_glass(boxes[i].node))
            status = UI_GlassDraw(r, &paint->scene->theme->glass, glass_box(boxes[i].rect), paint->scale, paint->frame->dip);
        if (status == MOTECH_OK && wears_skin(&boxes[i]))
            status = draw_row_skin(paint, r, &boxes[i]);
        else if (status == MOTECH_OK && shows_bar(paint, &boxes[i]))
            status = draw_highlight(paint, r, &boxes[i]);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/** The renderer the rows of a moving pane draw through: every draw scales about one place, the middle of the picture for a pane. */
typedef struct FoldedPane {
    const MoTechRendererApi *r;
    float cx, cy, x, y;
    float down, share; /* the pixels every draw stands lower, and the share of its alpha */
    MoTechRendererApi through; /* hands every draw to r where the fold puts it */
} FoldedPane;

/**
 * Scales a rectangle about the place of a fold.
 * @return the rectangle in the fold
 * @param pane the pane
 * @param rect the rectangle at its full size
 */
static MoTechRect folded_rect(const FoldedPane *pane, MoTechRect rect)
{
    return (MoTechRect){pane->cx + (rect.x - pane->cx) * pane->x, pane->cy + (rect.y - pane->cy) * pane->y + pane->down,
                        rect.w * pane->x, rect.h * pane->y};
}

/**
 * Draws a quad where the fold of its pane puts it.
 * @return a MoTechStatus
 * @param self the FoldedPane
 * @param quad the quad
 */
static int draw_folded_quad(void *self, const MoTechQuad *quad)
{
    const FoldedPane *pane = self;
    MoTechQuad put = *quad;
    put.dst = folded_rect(pane, quad->dst);
    put.color.a = (uint8_t)lroundf((float)quad->color.a * pane->share);
    return pane->r->draw_quad(pane->r->self, &put);
}

/**
 * Draws a picture in nine parts where the fold of its pane puts it. Its borders fold with it.
 * @return a MoTechStatus
 * @param self the FoldedPane
 * @param slice the picture
 */
static int draw_folded_slice(void *self, const MoTech9Slice *slice)
{
    const FoldedPane *pane = self;
    MoTech9Slice put = *slice;
    put.dst = folded_rect(pane, slice->dst);
    put.dst_border = (MoTechInsets){slice->dst_border.left * pane->x, slice->dst_border.top * pane->y,
                                    slice->dst_border.right * pane->x, slice->dst_border.bottom * pane->y};
    return pane->r->draw_9slice(pane->r->self, &put);
}

/**
 * Starts a fold of the rows of a scene.
 * @param pane receives the fold, which the draws go through while it lives
 * @param r the renderer
 * @param rows the scale of the rows
 * @param about the box they scale about the middle of
 */
static void fold_open(FoldedPane *pane, const MoTechRendererApi *r, MenuScale rows, MwuiRect about)
{
    *pane = (FoldedPane){.r = r,
                         .cx = (about.x0 + about.x1) * 0.5f,
                         .cy = (about.y0 + about.y1) * 0.5f,
                         .x = rows.x,
                         .y = rows.y,
                         .share = 1.0f,
                         .through = *r};
    pane->through.self = pane;
    pane->through.draw_quad = draw_folded_quad;
    pane->through.draw_9slice = draw_folded_slice;
}

/**
 * Draws the rows of every pane of glass, its highlight, bars, pictures, keycaps and words, scaled about the middle of the picture, as
 * the original moves them apart from the glass.
 * @return a MoTechStatus
 * @param paint the paint
 * @param r the r
 * @param boxes the boxes at their full size
 * @param n the n
 */
static int draw_rows(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *boxes, int n)
{
    FoldedPane pane;
    fold_open(&pane, r, paint->frame->view.pose.rows, paint->whole);
    for (int i = 0; i < n;) {
        int end = i + 1;
        if (!mwui_node_is_glass(boxes[i].node)) {
            i = end;
            continue;
        }
        while (end < n && boxes[end].depth > boxes[i].depth)
            ++end;
        int status = draw_glass_highlight(paint, &pane.through, &boxes[i], end - i);
        if (status == MOTECH_OK)
            status = draw_bars(paint, &pane.through, &boxes[i], end - i);
        if (status == MOTECH_OK)
            status = draw_images(paint, &pane.through, &boxes[i], end - i);
        if (status == MOTECH_OK)
            status = draw_caps(&pane.through, &boxes[i], end - i, paint->scale);
        if (status == MOTECH_OK)
            status = draw_words(paint, &pane.through, &boxes[i], end - i);
        if (status != MOTECH_OK)
            return status;
        i = end;
    }
    return MOTECH_OK;
}

/**
 * Tells whether a pose is the one at rest.
 * @param pose the pose
 * @return true for rows and glass at their full size
 */
static bool pose_rests(const MenuPose *pose)
{
    const MenuGlass glass = pose->glass;
    const bool rows = pose->rows.x == 1.0f && pose->rows.y == 1.0f;
    const bool start = glass.x0 == 0.0f && glass.y0 == 0.0f;
    const bool end = glass.x1 == 1.0f && glass.y1 == 1.0f;
    return rows && start && end;
}

/**
 * Tells whether a page folds whole: it has no consoles that slide as doors and no pane of glass that folds for it.
 * @param root the root of the tree
 * @return true for such a page
 */
static bool page_folds(const MwuiNode *root)
{
    return root->kind == MWUI_PAGE && root->chrome == 0 && !has_glass(root);
}

/** The parts of a page that folds, in the order they are drawn. */
typedef enum FoldPart { FOLD_STANDS = 0, FOLD_GLASS, FOLD_ROWS } FoldPart;

/**
 * Copies the boxes of one part of a page that folds.
 * @param out receives them, in their order
 * @param boxes the solved boxes at their full size
 * @param n the box count
 * @param part the part
 * @return how many there are
 */
static int take_part(MwuiBox *out, const MwuiBox *boxes, int n, FoldPart part)
{
    int kept = 0;
    for (int i = 0; i < n; ++i) {
        FoldPart of = FOLD_ROWS;
        if (boxes[i].node->stays)
            of = FOLD_STANDS;
        else if (boxes[i].node->pane)
            of = FOLD_GLASS;
        if (of == part)
            out[kept++] = boxes[i];
    }
    return kept;
}

/**
 * Draws a page that folds on its way in or out: the parts that stay stand in their place, its glass takes the rect of the pose
 * and everything else scales about the middle of the picture with the rows.
 * @return a MoTechStatus
 * @param paint the paint
 * @param r the renderer
 * @param boxes the boxes at their full size
 * @param n the box count
 */
static int draw_folding_page(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *boxes, int n)
{
    MwuiBox part[UI_SCENE_MAX_BOXES];
    const MenuPose *pose = &paint->frame->view.pose;
    int count = take_part(part, boxes, n, FOLD_STANDS);
    int status = draw_images(paint, r, part, count);
    if (status != MOTECH_OK || !(pose->rows.x > 0.0f))
        return status;
    count = take_part(part, boxes, n, FOLD_GLASS);
    for (int i = 0; i < count; ++i)
        part[i].rect = glass_rect(part[i].rect, pose->glass);
    status = draw_images(paint, r, part, count);
    FoldedPane pane;
    fold_open(&pane, r, pose->rows, paint->whole);
    count = take_part(part, boxes, n, FOLD_ROWS);
    if (status == MOTECH_OK)
        status = draw_images(paint, &pane.through, part, count);
    if (status == MOTECH_OK)
        status = draw_skins(paint, &pane.through, part, count);
    if (status == MOTECH_OK)
        status = draw_bars(paint, &pane.through, part, count);
    if (status == MOTECH_OK)
        status = draw_caps(&pane.through, part, count, paint->scale);
    if (status == MOTECH_OK)
        status = draw_words(paint, &pane.through, part, count);
    return status;
}

/**
 * Draws a page that lies over the rest of its screen, as its lift has it now.
 * @return a MoTechStatus
 * @param paint the paint
 * @param r the renderer
 * @param boxes the page and what it holds, at their full size
 * @param n the box count
 */
static int draw_lifted(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *boxes, int n)
{
    const MwuiLift *lift = boxes[0].node->lift;
    const bool sized = lift->x > 0.0f && lift->y > 0.0f;
    if (n < 2 || !sized || !(lift->share > 0.0f))
        return MOTECH_OK;
    const MwuiRect about = boxes[1].rect;
    FoldedPane moved, faded;
    fold_open(&moved, r, (MenuScale){lift->x, lift->y}, about);
    moved.down = lift->down * (about.y1 - about.y0);
    moved.share = lift->share;
    /* A pane of glass keeps the bands of the window, so its box folds and not what is drawn in it. The words fold as they are drawn. */
    fold_open(&faded, r, (MenuScale){1.0f, 1.0f}, about);
    faded.share = lift->share;
    MwuiBox put[UI_SCENE_MAX_BOXES];
    for (int i = 0; i < n; ++i) {
        const MwuiRect rest = boxes[i].rect;
        const MoTechRect at = folded_rect(&moved, (MoTechRect){rest.x0, rest.y0, rest.x1 - rest.x0, rest.y1 - rest.y0});
        put[i] = boxes[i];
        put[i].rect = (MwuiRect){at.x, at.y, at.x + at.w, at.y + at.h};
    }
    int status = draw_images(paint, &faded.through, put, n);
    if (status == MOTECH_OK)
        status = draw_caps(&moved.through, boxes, n, paint->scale);
    return status == MOTECH_OK ? draw_words(paint, &moved.through, boxes, n) : status;
}

/**
 * Draws the parts of a scene whose words are up. The pictures of a cartridge page are its steel and its glass, so a page draws them
 * first and the skins and bars of its rows over them.
 * @return a MoTechStatus
 * @param paint the paint
 * @param r the renderer
 * @param boxes the boxes
 * @param n the box count
 */
static int draw_standing(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *boxes, int n)
{
    const bool page = paint->scene->root->kind == MWUI_PAGE;
    int status = page ? draw_images(paint, r, boxes, n) : MOTECH_OK;
    if (status == MOTECH_OK)
        status = draw_skins(paint, r, boxes, n);
    if (status == MOTECH_OK)
        status = draw_glass_highlight(paint, r, boxes, n);
    if (status == MOTECH_OK)
        status = draw_bars(paint, r, boxes, n);
    if (status == MOTECH_OK && !page)
        status = draw_images(paint, r, boxes, n);
    if (status == MOTECH_OK)
        status = draw_caps(r, boxes, n, paint->scale);
    if (status == MOTECH_OK)
        status = draw_words(paint, r, boxes, n);
    return status;
}

/**
 * Draws a scene that stands: what comes before each lifted page, then that page over it, and so on to the end of the tree. The light
 * of an arrow under the pointer lies over all of it.
 * @return a MoTechStatus
 * @param paint the paint
 * @param r the renderer
 * @param boxes the boxes
 * @param n the box count
 */
static int draw_layers(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *boxes, int n)
{
    int status = MOTECH_OK;
    for (int from = 0, end; status == MOTECH_OK && from < n; from = end) {
        if (boxes[from].node->lift) {
            end = mwui_box_end(boxes, n, from);
            status = draw_lifted(paint, r, &boxes[from], end - from);
            continue;
        }
        end = from + 1;
        while (end < n && !boxes[end].node->lift)
            ++end;
        status = draw_standing(paint, r, &boxes[from], end - from);
    }
    return status == MOTECH_OK ? draw_lit_arrow(paint, r, boxes, n) : status;
}

/**
 * Draws the panels of a scene on their way in or out. A pane of glass folds with its words on it, and any other panel has its
 * words once it is at full size.
 * @return a MoTechStatus
 * @param paint the paint
 * @param r the renderer
 * @param boxes the boxes where the glass of the pose puts them
 * @param rest the same boxes at their full size
 * @param n the box count
 */
static int draw_folding(const Paint *paint, const MoTechRendererApi *r, const MwuiBox *boxes, const MwuiBox *rest, int n)
{
    const int status = draw_skins(paint, r, boxes, n);
    const bool rows = has_glass(paint->scene->root) && paint->frame->view.pose.rows.x > 0.0f;
    return status == MOTECH_OK && rows ? draw_rows(paint, r, rest, n) : status;
}

/**
 * Draws the windows that are shut while the doors of a page move black, over the backdrop and under the steel.
 * @return a MoTechStatus
 * @param r the renderer
 * @param boxes the solved boxes, where the doors have them
 * @param n the box count
 */
static int draw_shut_windows(const MoTechRendererApi *r, const MwuiBox *boxes, int n)
{
    int status = MOTECH_OK;
    for (int i = 0; i < n && status == MOTECH_OK; ++i)
        if (shuts_with_doors(boxes[i].node) && has_area(boxes[i].rect))
            status = draw_solid(r, boxes[i].rect, (MoTechColor){0, 0, 0, 255});
    return status;
}

/**
 * Finds what the pointer is on in a scene as it stands.
 * @return the row and the part of it, none for a scene the pointer did not touch last
 * @param frame the frame
 * @param scene the scene
 * @param boxes the solved boxes at rest
 * @param n the box count
 * @param scale the scale
 */
static MwuiTarget find_pointed(const Frame *frame, const UI_Scene *scene, const MwuiBox *boxes, int n, float scale)
{
    if (!frame->pointed || doors_slide(frame))
        return (MwuiTarget){0};
    return mwui_target_at(boxes, n, scene->theme, scale, frame->x, frame->y);
}

/**
 * Draws one scene: the backdrop and then its parts as its run has them.
 * @return a MoTechStatus
 * @param given the paint of the scene, whose scale is not set yet
 * @param r the renderer
 * @param world_live whether a match runs behind the menu
 */
static int emit_scene(const Paint *given, const MoTechRendererApi *r, bool world_live)
{
    const Frame *frame = given->frame;
    const bool steel = frame->moves == MENU_FRAME_STEEL, sliding = doors_slide(frame);
    UI_Scene drawn = *given->scene;
    if (sliding && drawn.backdrop == UI_BACKDROP_BLACK)
        drawn.backdrop = UI_BACKDROP_ROCK; /* the cartridge shows its rock between the parted consoles */
    Paint paint = *given;
    paint.scene = &drawn;
    MwuiBox boxes[UI_SCENE_MAX_BOXES], rest[UI_SCENE_MAX_BOXES];
    int n = 0;
    if (solve_scene(&drawn, paint.whole.x1, paint.whole.y1, boxes, &n, &paint.scale) < 0)
        return MOTECH_ERR_CONTRACT;
    drawn.focus_id = highlit_row(frame->marked, drawn.focus_id, boxes, n);
    Frame pointed = *frame;
    pointed.on = find_pointed(frame, &drawn, boxes, n, paint.scale);
    paint.frame = &pointed;
    const bool folding = !steel && !pose_rests(&frame->view.pose);
    const bool whole_page = folding && page_folds(drawn.root);
    if (sliding)
        n = slide_doors(boxes, n, frame->view.pose.doors, paint.whole);
    memcpy(rest, boxes, (size_t)n * sizeof rest[0]);
    if (folding && !whole_page)
        apply_glass(boxes, n, frame->view.pose.glass);
    int status = draw_wallpaper_open(paint.assets, r, &drawn, boxes, n, sliding, world_live, paint.whole);
    if (status == MOTECH_OK && sliding)
        status = draw_shut_windows(r, boxes, n);
    if (status != MOTECH_OK)
        return status;
    if (whole_page)
        return draw_folding_page(&paint, r, boxes, n);
    status = folding ? draw_folding(&paint, r, boxes, rest, n) : draw_layers(&paint, r, boxes, n);
    return status == MOTECH_OK ? draw_overs(&paint, r, boxes, rest, n) : status;
}

/**
 * Draws the scene of one view, cut to the view, whose corner is the origin of its draws. All of it takes the alpha of its share.
 * @return a MoTechStatus
 * @param shared what every scene of the frame is drawn with
 * @param r the renderer
 * @param view the scene and its place
 */
static int emit_view(const Paint *shared, const MoTechRendererApi *r, const ViewScene *view)
{
    const MoTechViewport at = view_pixels(view->place.box, shared->whole.x1, shared->whole.y1);
    if (at.width <= 0 || at.height <= 0 || !(view->place.share > 0.0f))
        return MOTECH_OK;
    const Frame frame = {.scene = view->scene,
                         .view = {.pose = menu_anim_pose(&MENU_ANIM_STILL, 0.0), .visible = true},
                         .moves = MENU_FRAME_STILL,
                         .late = 1.0f,
                         .shown = true};
    Paint paint = *shared;
    paint.frame = &frame;
    paint.scene = &frame.scene;
    paint.whole = (MwuiRect){0.0f, 0.0f, (float)at.width, (float)at.height};
    FoldedPane pane;
    fold_open(&pane, r, (MenuScale){1.0f, 1.0f}, paint.whole);
    pane.share = view->place.share;
    const MoTechCamera corner = {0.0f, 0.0f, 1.0f};
    int status = r->set_viewport(r->self, at);
    if (status == MOTECH_OK)
        status = r->set_camera(r->self, &corner);
    if (status == MOTECH_OK)
        status = emit_scene(&paint, &pane.through, false);
    const int whole_again = uncut(r);
    return status != MOTECH_OK ? status : whole_again;
}

/**
 * Draws the scene of every view that holds one.
 * @return a MoTechStatus
 * @param shared what every scene of the frame is drawn with
 * @param r the renderer
 */
static int emit_views(const Paint *shared, const MoTechRendererApi *r)
{
    ViewScene views[UI_SCENE_VIEWS];
    pthread_mutex_lock(&g_lock);
    memcpy(views, g_view, sizeof views);
    pthread_mutex_unlock(&g_lock);
    int status = MOTECH_OK;
    for (int v = 0; status == MOTECH_OK && v < UI_SCENE_VIEWS; ++v)
        if (views[v].have)
            status = emit_view(shared, r, &views[v]);
    return status;
}

/**
 * Draws the scene of every view and then every layer's scene from the HUD up through the renderer table, inside a begin_frame and
 * end_frame the caller owns. No scene draws nothing and is not an error.
 * @param assets the assets
 * @param renderer the renderer
 * @param target_w the target w
 * @param target_h the target h
 * @return MOTECH_OK or a negative MoTechStatus
 */
int UI_SceneEmit(const UI_Assets *assets, const MoTechRendererApi *renderer, float target_w, float target_h)
{
    if (!assets || !renderer || !motech_renderer_api_complete(renderer))
        return MOTECH_ERR_INVALID;
    if (!(target_w > 0.0f) || !(target_h > 0.0f))
        return MOTECH_ERR_INVALID;
    Frame frame[UI_LAYER_COUNT];
    int first = 0; /* a scene with a window hides the scenes below it, or they would stand in the window */
    bool windowed = false;
    pthread_mutex_lock(&g_lock);
    for (int l = 0; l < UI_LAYER_COUNT; ++l) {
        frame[l] = frame_locked(l);
        if (frame[l].shown && has_window(frame[l].scene.root)) {
            first = l;
            windowed = true;
        }
    }
    const bool world_live = g_world_live;
    const double turn = (g_pulse - menu_lag()) / k_pulse_seconds;
    g_target_w = target_w;
    g_target_h = target_h;
    pthread_mutex_unlock(&g_lock);
    /* One triangle wave climbs from 0 to 1 and falls again each pulse. The words of the chosen row swing with it, the focus
     * drawing keeps the same share of its opacity, the lit pictures of a row run between the alphas the cartridge gives them
     * and the mark of a stage between 200 and 255 of its brightness. */
    const float rise = 1.0f - fabsf(2.0f * (float)(turn - floor(turn)) - 1.0f);
    const float swing = k_swing_low + (k_swing_high - k_swing_low) * rise;
    Paint paint = {.assets = assets,
                   .whole = {0.0f, 0.0f, target_w, target_h},
                   .swing = swing,
                   .pulse = (uint8_t)lroundf(255.0f * swing / k_swing_high),
                   .lit = (uint8_t)lroundf(120.0f + 130.0f * rise),
                   .glow = (200.0f + 55.0f * rise) / 255.0f};
    int status = windowed ? MOTECH_OK : emit_views(&paint, renderer);
    for (int l = first; status == MOTECH_OK && l < UI_LAYER_COUNT; ++l) {
        if (!frame[l].shown)
            continue;
        paint.frame = &frame[l];
        paint.scene = &frame[l].scene;
        status = emit_scene(&paint, renderer, world_live);
    }
    return status;
}
