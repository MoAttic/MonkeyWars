/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_scene.c
 * @brief The declarative menu: one scene per layer, lifecycle, input and emission through the renderer ABI.
 */
#include "ui_scene.h"
#include "archive_art.h"

#include <math.h>
#include <pthread.h>
#include <string.h>

#include "motech/status.h"
#include "motech/viewport.h"
#include "mwui_flicker.h"
#include "steel_caps.h"
#include "ui_glass.h"

/** Everything of a layer that moves with the menu ticks, as it stands at one tick. */
typedef struct Stand {
    MwuiPose pose;
    double age; /* the ticks its scene has been up */
    float dip;  /* the depth of the static in its panes of glass, 0 at rest */
    float late; /* how far its late pictures are in, 0 to 1 */
} Stand;

/**
 * One layer: its scene, whether it holds one, its focus, its lifecycle and the screen change queued behind its closing.
 * A queued change is the cartridge's own: the scene closes, holds with no panel and the backdrop kept, and the next scene
 * installs as a fresh opening. Each motion (mwui_transition.h) sets its own times. Two scenes that wear the same consoles
 * change in place, and a pause panel takes the place of any scene at once.
 */
typedef struct Layer {
    MwuiNav nav;
    MwuiTransition tr;
    Stand before; /* how the layer stood one menu tick ago, which a render blends toward how it stands now */
    UI_Scene scene;
    UI_Scene next;         /* the scene that installs once the closing and the hold end */
    int hold_left;         /* built frames of hold still to wait */
    int late_left;         /* built frames until the late pictures are in, counted from the frame the doors have shut */
    unsigned age;          /* menu ticks its scene has been up, the clock of the rising band */
    unsigned pending;      /* MWUI_EVENT_* bits raised since the last tick, reported by the next one */
    unsigned acts;         /* 1 << MenuAct bits raised since the last tick, handed on by the next one */
    bool have;
    bool queued;  /* next is waiting behind the closing or the hold */
    bool holding; /* the closing ended and the hold runs */
    bool close_unstepped; /* a closing was asked for and no tick has moved it, so no frame has shown it */
} Layer;

/** What one emit draws a layer from, copied out of the locked state. */
typedef struct Frame {
    UI_Scene scene;
    Stand at; /* how the layer stands at the phase of the render */
    MwuiMotion motion;
    bool have;
    bool holding;
    float glass; /* how much of the glass over an arena that came in is left, 0 to 1 */
} Frame;

/** The wallpaper keeps this share of the rock's height overflow above the window: the rock is centred. */
static const float k_wallpaper_bias = 0.5f;
/** The menu ticks of one second of the focus pulse. */
enum { PULSE_TICKS = 60 };
/** The clear columns every glyph of the menu font ends in. A centred line of glass moves right by half of them, so its ink
 * stands in the middle. */
static const float k_ink_trail = 3.0f;
/** The least share of its natural width a line may be given: below it the layout is wrong. */
static const float k_fit_floor = 0.25f;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static Layer g_layer[UI_LAYER_COUNT];
static float g_target_w, g_target_h;
static bool g_world_live;
static _Atomic bool g_arena_waits;                  /* the arena of the menu has no picture yet */
static _Atomic int g_arena_glass, g_arena_before; /* the ticks its glass still takes to clear, now and one tick ago */
static unsigned g_acts; /* the 1 << MenuAct bits of the ticks since the last take */
static unsigned g_pulse_ticks;
static double g_phase = 1.0;
/** The static of each layer's panes. A scene that installs rests it, and its random stream runs on. */
static MwuiFlicker g_static[UI_LAYER_COUNT];

/** The random stream the panes of the lowest layer start from, each layer above one further. */
#define STATIC_SEED 0x9E3779B9u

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
    int kept = 0;
    const bool waits = g_arena_waits, glass = waits || g_arena_glass > 0 || g_arena_before > 0;
    for (int i = 0; i < n; ++i)
        if (!boxes[i].node->waits || (boxes[i].node->kind == MWUI_LABEL ? waits : glass))
            boxes[kept++] = boxes[i];
    *count = kept;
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
 * Moves every box that stays with a console of a cartridge page out past its side of the screen and drops every other box:
 * the glass between the consoles and what stands on it show once the doors are shut.
 * @param boxes the solved boxes, parents before children
 * @param n the box count
 * @param shown how far the doors are in, 0 gone and 1 at rest
 * @param whole the whole target
 * @return the number of boxes kept, at the front of the array
 */
static int slide_doors(MwuiBox *boxes, int n, float shown, MwuiRect whole)
{
    MwuiHold held[UI_SCENE_MAX_BOXES];
    MwuiHold side[UI_SCENE_MAX_BOXES];
    int kept = 0;
    /* Each side moves outward by the same share of the 4:3 picture, however wide the window is. */
    const float travel = (1.0f - shown) * MENU_DOOR_TRAVEL * fminf(whole.x1 - whole.x0, (whole.y1 - whole.y0) * 4.0f / 3.0f);
    for (int i = 0; i < n; ++i) {
        const int depth = boxes[i].depth;
        const MwuiNode *node = boxes[i].node;
        if (node->hold != MWUI_HOLD_PAGE)
            held[depth] = node->hold;
        else
            held[depth] = depth > 0 ? held[depth - 1] : MWUI_HOLD_CENTRE;
        const bool sided = held[depth] == MWUI_HOLD_LEFT || held[depth] == MWUI_HOLD_RIGHT;
        const bool door = shown > 0.0f && !node->pane && sided;
        if (node->kind == MWUI_PAGE || !door)
            continue;
        side[kept] = held[depth];
        boxes[kept++] = boxes[i];
    }
    for (int i = 0; i < kept; ++i) {
        const float x = side[i] == MWUI_HOLD_RIGHT ? travel : -travel;
        boxes[i].rect.x0 += x;
        boxes[i].rect.x1 += x;
    }
    return kept;
}

/**
 * Gives the kind of the glass of a tree: the first pane, or page that folds as one, that is not a spring one decides.
 * @return the kind
 * @param node the root of the tree
 */
static MenuGlassKind glass_kind_of(const MwuiNode *node)
{
    const bool pane = mwui_node_is_glass(node) || node->kind == MWUI_PAGE;
    if (pane && node->glass_kind != MENU_GLASS_SPRING)
        return node->glass_kind;
    for (int i = 0; i < node->child_count; ++i) {
        const MenuGlassKind kind = glass_kind_of(&node->children[i]);
        if (kind != MENU_GLASS_SPRING)
            return kind;
    }
    return MENU_GLASS_SPRING;
}

/**
 * Names the motion of a scene: a pause panel is put up at once, a page that names its consoles slides them as doors and
 * everything else grows its panels, by the kind of its glass.
 * @param scene a valid scene
 * @return the motion
 */
static MwuiMotion motion_of(const UI_Scene *scene)
{
    if (scene->backdrop == UI_BACKDROP_PAUSE)
        return MWUI_MOTION_INSTANT;
    if (scene->root->chrome != 0)
        return MWUI_MOTION_DOORS;
    const MenuGlassKind kind = glass_kind_of(scene->root);
    if (kind == MENU_GLASS_MAIN)
        return MWUI_MOTION_MAIN;
    return kind == MENU_GLASS_CALM ? MWUI_MOTION_CALM : MWUI_MOTION_SPRING;
}

/**
 * Tells whether one scene takes the place of another with no motion: a pause panel follows, which stands at once over
 * the match, or both pages wear the same consoles.
 * @param shown the scene on the layer
 * @param next the scene that follows
 * @return true for a change in place
 */
static bool changes_in_place(const UI_Scene *shown, const UI_Scene *next)
{
    if (motion_of(next) == MWUI_MOTION_INSTANT)
        return true;
    return motion_of(shown) == MWUI_MOTION_DOORS && motion_of(next) == MWUI_MOTION_DOORS &&
           shown->root->chrome == next->root->chrome;
}

/**
 * Tells whether a layer takes no input: its scene closes, holds or waits for a queued change. The lock is held.
 * @param l the layer
 * @return true when the layer is leaving
 */
static bool leaving_locked(const Layer *l)
{
    return l->queued || l->holding || l->tr.page.phase == MOTECH_UI_EXIT || l->tr.page.phase == MOTECH_UI_CLOSED;
}

/**
 * Gives the bit of an act in a set of acts.
 * @param act the act
 * @return the bit, none for silence
 */
static unsigned act_bit(MenuAct act)
{
    return act == MENU_ACT_NONE ? 0u : 1u << (unsigned)act;
}

/**
 * Names the frame a motion moves.
 * @param motion the motion
 * @return the frame
 */
static MenuFrame frame_of(MwuiMotion motion)
{
    if (motion == MWUI_MOTION_DOORS)
        return MENU_FRAME_STEEL;
    return motion == MWUI_MOTION_INSTANT ? MENU_FRAME_STILL : MENU_FRAME_GLASS;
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
 * Names what the page of a layer sounds as it departs: the departure of its own, or that of its frame. A page behind a
 * sweep is not heard. The lock is held.
 * @param l the layer
 * @return the act
 */
static MenuAct departure_locked(const Layer *l)
{
    const MenuFrame frame = frame_of(l->tr.motion);
    const MenuCueSheet sheet = menu_cue_sheet(l->scene.page, frame);
    if ((sheet.hears & (unsigned)MENU_HEARS_OUT) == 0 || covered_locked(l))
        return MENU_ACT_NONE;
    return sheet.departs != MENU_ACT_NONE ? sheet.departs : menu_frame_cues(frame).depart;
}

/**
 * Looks up what the page and the frame of a layer sound for some events. The lock is held.
 * @param l the layer
 * @param events MWUI_EVENT_* bits
 * @return the acts as 1 << MenuAct bits
 */
static unsigned acts_locked(const Layer *l, unsigned events)
{
    const MenuFrame frame = frame_of(l->tr.motion);
    const MenuCueSheet sheet = menu_cue_sheet(l->scene.page, frame);
    MenuFrameCues cues = menu_frame_cues(frame);
    const unsigned entry = frame == MENU_FRAME_STEEL ? MENU_HEARS_STEEL_IN : MENU_HEARS_GLASS_IN;
    if ((sheet.hears & entry) == 0)
        cues.arrive = cues.land = MENU_ACT_NONE;
    cues.depart = departure_locked(l);
    const struct {
        int event;
        MenuAct act;
    } heard[] = {{MWUI_EVENT_OPEN_SOUND, cues.arrive},
                 {MWUI_EVENT_OPENED, cues.land},
                 {MWUI_EVENT_CLOSE_SOUND, cues.depart},
                 {MWUI_EVENT_MOVE_SOUND, sheet.move},
                 {MWUI_EVENT_TURN, sheet.turn},
                 {MWUI_EVENT_STRAP, sheet.strap},
                 {MWUI_EVENT_LEVEL, MENU_ACT_LEVEL},
                 {MWUI_EVENT_REFUSE, MENU_ACT_REFUSE},
                 {MWUI_EVENT_STATIC_SOUND, MENU_ACT_STATIC}};
    unsigned acts = 0;
    for (size_t i = 0; i < sizeof heard / sizeof heard[0]; ++i)
        if ((events & (unsigned)heard[i].event) != 0)
            acts |= act_bit(heard[i].act);
    return acts;
}

/**
 * Looks up what a queued scene sounds as it installs. One that comes up behind a sweep is not heard. The lock is held.
 * @param l the layer
 * @param events MWUI_EVENT_* bits
 * @return the acts as 1 << MenuAct bits
 */
static unsigned arrival_locked(const Layer *l, unsigned events)
{
    return covered_locked(l) ? 0u : acts_locked(l, events);
}

/**
 * Raises events on a layer between two ticks, with what they sound. The lock is held.
 * @param l the layer
 * @param events MWUI_EVENT_* bits
 */
static void raise_locked(Layer *l, int events)
{
    l->pending |= (unsigned)events;
    l->acts |= acts_locked(l, (unsigned)events);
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
 * Reads how a layer stands at the newest tick. The lock is held.
 * @param layer the layer
 * @return the stand
 */
static Stand stand_locked(int layer)
{
    const Layer *l = &g_layer[layer];
    return (Stand){.pose = mwui_transition_pose(&l->tr),
                   .age = (double)l->age,
                   .dip = g_static[layer].depth,
                   .late = menu_late_alpha(MWUI_LATE_TICKS - l->late_left)};
}

/**
 * Finds how a layer stands between two ticks. A pause panel is up or gone at once, so its pose never blends. The lock is
 * held.
 * @param layer the layer
 * @param phase 0 for the tick before to 1 for the newest tick
 * @return the stand
 */
static Stand stand_between_locked(int layer, double phase)
{
    const Stand before = g_layer[layer].before, now = stand_locked(layer);
    const bool instant = g_layer[layer].tr.motion == MWUI_MOTION_INSTANT;
    const float share = (float)phase;
    return (Stand){.pose = mwui_pose_blend(instant ? now.pose : before.pose, now.pose, phase),
                   .age = before.age + (now.age - before.age) * phase,
                   .dip = before.dip + (now.dip - before.dip) * share,
                   .late = before.late + (now.late - before.late) * share};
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
    /* motion_of answers only motions the transition takes. */
    (void)!mwui_transition_init(&l->tr, motion_of(scene));
    rest_static_locked((int)(l - g_layer));
    l->before = stand_locked((int)(l - g_layer));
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
    if (layer < 0 || layer >= UI_LAYER_COUNT || !scene_valid(scene))
        return false;
    pthread_mutex_lock(&g_lock);
    Layer *l = &g_layer[layer];
    const unsigned pending = l->pending, acts = l->acts;
    install_locked(l, scene);
    l->pending = pending;
    l->acts = acts;
    raise_locked(l, mwui_transition_open(&l->tr));
    l->before = stand_locked(layer);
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
    l->before = stand_locked(layer);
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
    const bool ok =
        l->have && (l->queued || (l->tr.page.phase != MOTECH_UI_EXIT && l->tr.page.phase != MOTECH_UI_CLOSED));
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
    memset(g_static, 0, sizeof g_static);
    g_acts = 0;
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
 * Steps the static of a layer that has taken its tick. A pane of glass crackles while it stands open. Steel crackles once, as it
 * lands, when its page lets the landing sound. A pause panel never does. The lock is held.
 * @param layer the layer
 * @param landed whether its doors have shut on this tick
 * @return true when a dip starts that sounds
 */
static bool step_static_locked(int layer, bool landed)
{
    const Layer *l = &g_layer[layer];
    MwuiFlicker *flicker = &g_static[layer];
    const MenuFrame frame = frame_of(l->tr.motion);
    if (landed && (menu_cue_sheet(l->scene.page, frame).hears & (unsigned)MENU_HEARS_STEEL_IN) != 0) {
        mwui_flicker_land(flicker);
        return false; /* the thud is the sound of this tick */
    }
    const bool open = l->tr.page.phase == MOTECH_UI_OPEN;
    const bool glass = frame == MENU_FRAME_GLASS && has_glass(l->scene.root);
    if (open && (glass || (frame == MENU_FRAME_STEEL && mwui_flicker_runs(flicker))))
        return mwui_flicker_step(flicker);
    rest_static_locked(layer);
    return false;
}

/**
 * Installs the queued scene of a layer as a fresh opening, which takes its first tick in this one. The lock is held.
 * @param layer the layer
 * @return the MWUI_EVENT_* bits it raised
 */
static unsigned install_next_locked(int layer)
{
    Layer *l = &g_layer[layer];
    l->scene = l->next;
    memset(&l->nav, 0, sizeof l->nav);
    l->nav.focus = l->scene.focus_id;
    l->queued = false;
    l->holding = false;
    l->late_left = 0;
    l->age = 0;
    (void)!mwui_transition_init(&l->tr, motion_of(&l->scene));
    rest_static_locked(layer);
    unsigned opened = (unsigned)mwui_transition_open(&l->tr);
    l->before = stand_locked(layer);
    opened |= (unsigned)mwui_transition_step(&l->tr);
    g_acts |= arrival_locked(l, opened);
    return opened;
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
    unsigned raised = 0;
    for (int i = 0; i < UI_LAYER_COUNT; ++i) {
        raised |= g_layer[i].pending;
        g_acts |= g_layer[i].acts;
        g_layer[i].pending = g_layer[i].acts = 0;
    }
    ++g_pulse_ticks;
    g_arena_before = g_arena_glass;
    if (!g_arena_waits && g_arena_glass > 0)
        --g_arena_glass;
    for (int i = 0; i < UI_LAYER_COUNT; ++i) {
        Layer *l = &g_layer[i];
        if (!l->have)
            continue;
        l->close_unstepped = false;
        l->before = stand_locked(i);
        if (l->tr.page.phase == MOTECH_UI_OPEN)
            ++l->age; /* the band's clock runs from the tick after the pane stands */
        if (l->late_left > 0 && l->tr.page.phase == MOTECH_UI_OPEN)
            --l->late_left;
        if (l->holding) {
            if (l->hold_left > 0) {
                --l->hold_left;
                continue;
            }
            raised |= install_next_locked(i);
            continue;
        }
        const unsigned stepped = (unsigned)mwui_transition_step(&l->tr);
        raised |= stepped;
        g_acts |= acts_locked(l, stepped);
        const bool landed = (stepped & (unsigned)MWUI_EVENT_OPENED) != 0 && l->tr.motion == MWUI_MOTION_DOORS;
        if (landed) {
            l->late_left = MWUI_LATE_TICKS;
            l->before.late = 0.0f; /* the late pictures wait from this tick on, there is nothing to fade out of */
        }
        if (step_static_locked(i, landed)) {
            raised |= (unsigned)MWUI_EVENT_STATIC_SOUND;
            g_acts |= acts_locked(l, (unsigned)MWUI_EVENT_STATIC_SOUND);
        }
        if ((stepped & (unsigned)MWUI_EVENT_CLOSED) == 0)
            continue;
        if (l->queued && motion_of(&l->next) == MWUI_MOTION_DOORS && !covered_locked(l)) {
            raised |= install_next_locked(i); /* the slide starts with the end of the closing */
        } else if (l->queued) {
            l->holding = true;
            l->hold_left = mwui_transition_hold_ticks(&l->tr);
        } else {
            memset(l, 0, sizeof *l);
        }
    }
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
    } else if (l->have && l->tr.page.phase != MOTECH_UI_EXIT && l->tr.page.phase != MOTECH_UI_CLOSED) {
        raise_locked(l, mwui_transition_close(&l->tr));
        l->close_unstepped = true;
        ok = true;
    }
    pthread_mutex_unlock(&g_lock);
    return ok;
}

unsigned UI_SceneTakeActs(void)
{
    pthread_mutex_lock(&g_lock);
    const unsigned acts = g_acts;
    g_acts = 0;
    pthread_mutex_unlock(&g_lock);
    return acts;
}

void UI_SceneRaise(int layer, int events)
{
    if (layer < 0 || layer >= UI_LAYER_COUNT)
        return;
    pthread_mutex_lock(&g_lock);
    if (g_layer[layer].have)
        raise_locked(&g_layer[layer], events);
    pthread_mutex_unlock(&g_lock);
}

/**
 * Puts the next scene where the shown one stands. No frame moves. A scene of the same frame leaves it standing, so only a
 * departure the shown page has of its own sounds. A scene of another frame, a pause panel, ends the shown one, which
 * departs as it would by closing. The lock is held.
 * @param layer the layer
 * @param next a valid scene that changes in place with the shown one
 */
static void swap_in_place_locked(int layer, const UI_Scene *next)
{
    Layer *l = &g_layer[layer];
    l->pending |= (unsigned)MWUI_EVENT_CLOSE_SOUND | (unsigned)MWUI_EVENT_OPEN_SOUND;
    const MenuFrame frame = frame_of(l->tr.motion);
    const MenuAct departure = departure_locked(l);
    if (l->close_unstepped)
        l->acts &= ~act_bit(departure); /* that closing never moves */
    if (frame != frame_of(motion_of(next)) || menu_cue_sheet(l->scene.page, frame).departs != MENU_ACT_NONE)
        l->acts |= act_bit(departure);
    if (motion_of(&l->scene) != motion_of(next)) {
        /* The lifecycle belongs to the motion: the next scene stands open in its own. */
        (void)!mwui_transition_init(&l->tr, motion_of(next));
        mwui_transition_show(&l->tr);
    }
    l->scene = *next;
    l->age = 0;
    memset(&l->nav, 0, sizeof l->nav);
    l->nav.focus = next->focus_id;
    rest_static_locked(layer);
    l->before = stand_locked(layer);
}

/**
 * Queues the next scene of a layer behind the scene it shows: the shown scene closes, the layer holds, and the next
 * scene installs as a fresh opening. A layer already closing, or holding, takes the scene behind that and sounds no second
 * close. A scene queued before is replaced, it never shows. A scene that changes in place with the shown one takes its
 * place at once, also when a closing of the shown one was asked for in this tick and has not moved: closing one page of a
 * frame and opening another of it never parts the frame.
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
        const bool leaving = l->queued || l->holding || l->tr.page.phase == MOTECH_UI_EXIT;
        const bool standing = l->close_unstepped || (!leaving && l->tr.page.phase != MOTECH_UI_CLOSED);
        if (standing && changes_in_place(&l->scene, next)) {
            const bool closing = l->close_unstepped;
            if (closing)
                mwui_transition_show(&l->tr);
            swap_in_place_locked(layer, next);
            if (closing) {
                l->close_unstepped = false;
                l->queued = false;
            }
        } else {
            l->next = *next;
            l->queued = true;
            if (!leaving) {
                raise_locked(l, mwui_transition_close(&l->tr));
                l->close_unstepped = true;
            }
        }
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
 * Tells whether a queued scene of a layer still waits for more than the next tick.
 * @param layer the layer
 * @return true while the closing or the hold runs, false once the next tick opens the queued scene
 */
bool UI_SceneChanging(int layer)
{
    if (layer < 0 || layer >= UI_LAYER_COUNT)
        return false;
    pthread_mutex_lock(&g_lock);
    const Layer *l = &g_layer[layer];
    const bool changing = l->have && (l->holding ? l->hold_left > 0 : l->queued);
    pthread_mutex_unlock(&g_lock);
    return changing;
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
    const bool settled =
        !g_layer[layer].have || (g_layer[layer].tr.page.phase == MOTECH_UI_OPEN && !g_layer[layer].queued);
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
 * Tells how far a layer is once the next menu tick has run.
 * @param layer the layer
 * @return the stage
 */
UI_SceneStage UI_SceneNextStage(int layer)
{
    if (layer < 0 || layer >= UI_LAYER_COUNT)
        return UI_STAGE_MOVING;
    pthread_mutex_lock(&g_lock);
    const Layer *l = &g_layer[layer];
    UI_SceneStage stage = UI_STAGE_COMPLETE;
    if (l->have) {
        MwuiTransition next = l->tr;
        (void)!mwui_transition_step(&next);
        const bool open = l->tr.page.phase == MOTECH_UI_OPEN;
        if (l->queued || l->holding || next.page.phase != MOTECH_UI_OPEN)
            stage = UI_STAGE_MOVING;
        else if (has_late(l->scene.root) && !(open && l->late_left <= 1))
            stage = UI_STAGE_SHUT;
    }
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
        if (nav->focus == 0)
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
        id = mwui_reach(boxes, n, scale, window_x * g_target_w, window_y * g_target_h);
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
                float back_x0 = 0.0f, back_x1 = 0.0f;
                if (boxes[i].focusable)
                    (void)mwui_back_zone(boxes, n, g_layer[layer].scene.theme, scale, boxes[i].node->id, &back_x0, &back_x1);
                out[rows++] = (UI_SceneRow){.id = boxes[i].node->id,
                                            .kind = boxes[i].node->kind,
                                            .x0 = boxes[i].rect.x0 / g_target_w,
                                            .y0 = boxes[i].rect.y0 / g_target_h,
                                            .x1 = boxes[i].rect.x1 / g_target_w,
                                            .y1 = boxes[i].rect.y1 / g_target_h,
                                            .focusable = boxes[i].focusable != 0,
                                            .wheels = boxes[i].node->wheels != 0,
                                            .back_x0 = back_x0 / g_target_w,
                                            .back_x1 = back_x1 / g_target_w};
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
 * Holds whether the arena of the menu has no picture yet.
 * @param waits true while it loads
 */
void UI_SceneArenaWaits(bool waits)
{
    if (waits)
        g_arena_glass = g_arena_before = MWUI_ARENA_TICKS;
    g_arena_waits = waits;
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
        if (boxes[i].node->window == MWUI_WINDOW_ARENA && g_arena_waits)
            continue; /* it is shut: the glass of the empty bay stands in it */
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
 */
static int draw_wallpaper_open(const UI_Assets *assets, const MoTechRendererApi *r, const UI_Scene *scene,
                               const MwuiBox *boxes, int n, bool world_live, MwuiRect whole)
{
    const PixelBox target = {0, 0, (int32_t)whole.x1, (int32_t)whole.y1};
    PixelBox windows[WINDOWS_MAX];
    const int count = find_windows(boxes, n, target, windows);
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
    const MoTechCamera still = {0.0f, 0.0f, 1.0f};
    const int viewport = r->set_viewport(r->self, (MoTechViewport){0, 0, 0, 0});
    const int looked = r->set_camera(r->self, &still);
    if (status != MOTECH_OK)
        return status;
    return viewport != MOTECH_OK ? viewport : looked;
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
    for (int i = 0; i < n; ++i) {
        if (boxes[i].node->kind != MWUI_SLIDER && boxes[i].node->kind != MWUI_BAR)
            continue;
        const float track_w = mwui_slider_track(scene->theme, scale, boxes[i].rect.x1 - boxes[i].rect.x0);
        if (!scene->level)
            return MOTECH_ERR_CONTRACT;
        float level = scene->level(scene->user, boxes[i].node->id);
        if (level < 0.0f)
            level = 0.0f;
        else if (level > 1.0f)
            level = 1.0f;
        const float bar_h = scene->theme->spacing.row_h * scale * 0.62f;
        const float x1 = boxes[i].rect.x1 - pad, x0 = x1 - track_w;
        const float y0 = (boxes[i].rect.y0 + boxes[i].rect.y1 - bar_h) * 0.5f;
        if (!(x1 > x0))
            continue;
        /* the bar of a greyed row is as faint as its words */
        const uint8_t alpha = boxes[i].node->disabled ? color_of(scene->theme->color[MWUI_COLOR_GLASS_TEXT_DISABLED]).a : 255;
        int status = draw_skin(assets, r, scene->theme, MWUI_SKIN_SLIDER_TRACK, (MwuiRect){x0, y0, x1, y0 + bar_h}, scale,
                               alpha);
        if (status == MOTECH_OK && level > 0.0f)
            status = draw_skin(assets, r, scene->theme, MWUI_SKIN_SLIDER_FILL,
                               (MwuiRect){x0, y0, x0 + track_w * level, y0 + bar_h}, scale, alpha);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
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
    const int strips = (int)fmaxf(1.0f, fminf(ceilf(box->node->cells.h), rc.y1 - rc.y0));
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
    const float from = box->cut_left * image_w;
    float across = image_w - box->cut_right * image_w - from;
    /* The renderer refuses a source that leaves the picture by the last bit of a float. */
    while (from + across > image_w)
        across = nextafterf(across, 0.0f);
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
        /* The renderer refuses a source that leaves the picture by the last bit of a float, so both edges of a band are
         * held inside the source of the quad, and its height is taken down until the two add up to no more than that. */
        const float edge = quad->src.y + quad->src.h;
        const float low = fminf(quad->src.y + (b - y0) / quad->dst.h * quad->src.h, edge);
        band.src.y = fminf(quad->src.y + (a - y0) / quad->dst.h * quad->src.h, low);
        band.src.h = low - band.src.y;
        while (band.src.y + band.src.h > low)
            band.src.h = nextafterf(band.src.h, 0.0f);
        band.color.a = (uint8_t)lroundf((float)quad->color.a * share);
        if (band.color.a == 0)
            continue;
        const int status = pane->r->draw_quad(pane->r->self, &band);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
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
 * Draws every MWUI_IMAGE and MWUI_FILL node in tree order: contained images fitted inside their box and centred, covering
 * images zoomed to fill their box, both keeping the picture's aspect, stretched and tiled ones over the whole box, and fills
 * as rectangles of the fade color or as a pane of the rock. A silhouette image is drawn black through its own alpha. An image with the id of a row is
 * a part of that row: while the row has the focus the image is lit, whatever its own alpha. A layer of a soft pane clears
 * toward the ends of that pane.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a key the assets do not hold, or MOTECH_ERR_CONTRACT for a pane that does not
 * fit its two ends
 * @param assets the assets
 * @param r the r
 * @param scene the scene, its focus already set
 * @param boxes the boxes
 * @param n the n
 * @param lit the alpha of a lit image this frame
 * @param frame the scene with its lifecycle: how far the late pictures are in and how much of the arena glass is left
 * @param whole the whole target
 */
static int draw_images(const UI_Assets *assets, const MoTechRendererApi *r, const UI_Scene *scene, const MwuiBox *boxes,
                       int n, uint8_t lit, const Frame *frame, MwuiRect whole)
{
    for (int i = 0; i < n; ++i) {
        if (boxes[i].node->kind != MWUI_FILL && boxes[i].node->kind != MWUI_IMAGE)
            continue;
        float in = frame->at.late;
        if (!boxes[i].node->late)
            in = boxes[i].node->waits ? frame->glass : 1.0f;
        if (!(in > 0.0f))
            continue;
        /* The drawing of one node asks its renderer for quads alone, so a layer of a pane takes a copy that cuts them. */
        SoftPane pane = {.r = r};
        MoTechRendererApi softened = *r;
        const MoTechRendererApi *to = r;
        if (boxes[i].node->soft.rows > 0.0f) {
            const int placed = place_pane(&boxes[i], &pane);
            if (placed != MOTECH_OK)
                return placed;
            softened.self = &pane;
            softened.draw_quad = draw_softened;
            to = &softened;
        }
        if (boxes[i].node->kind == MWUI_FILL) {
            MwuiNode node = *boxes[i].node;
            MwuiBox box = boxes[i];
            node.alpha = (int)lroundf((float)node_alpha(&node) * in);
            box.node = &node;
            if (node.alpha == 0)
                continue; /* an alpha of 0 would name an opaque node */
            const int filled = node.rock ? draw_rock_in(assets, to, whole, box.rect) : draw_fill(to, scene->theme, &box);
            if (filled != MOTECH_OK)
                return filled;
            continue;
        }
        const char *key = boxes[i].node->text_key;
        const bool keycap = key && strncmp(key, "cap/", 4) == 0;
        SteelCap cap;
        const MoTechImage *image = keycap ? nullptr : UI_AssetsImage(assets, key);
        if (keycap ? steel_cap_from_key(key, &cap) != 0 : !image || image->width == 0 || image->height == 0)
            return MOTECH_ERR_NOT_FOUND;
        const float bw = boxes[i].rect.x1 - boxes[i].rect.x0, bh = boxes[i].rect.y1 - boxes[i].rect.y0;
        if (!has_area(boxes[i].rect))
            continue;
        const uint8_t tone = boxes[i].node->silhouette ? 0 : 255;
        const bool focused = boxes[i].node->id != 0 && boxes[i].node->id == scene->focus_id;
        const uint8_t alpha = focused ? lit : node_alpha(boxes[i].node);
        const MoTechColor tint = {tone, tone, tone, (uint8_t)lroundf((float)alpha * in)};
        int status;
        if (keycap) {
            status = steel_cap_emit(&cap, to, (MoTechRect){boxes[i].rect.x0, boxes[i].rect.y0, bw, bh}, tint);
        } else if (boxes[i].node->fit == MWUI_FIT_COVER) {
            status = draw_part(to, image, cover_part((float)image->width, (float)image->height, bw, bh, 0.5f), boxes[i].rect,
                               tint);
        } else if (boxes[i].node->fit == MWUI_FIT_STRETCH) {
            const MwuiCells part = boxes[i].node->part;
            const float iw = (float)image->width, ih = (float)image->height;
            status = draw_part(to, image,
                               part.w > 0.0f ? (MoTechRect){part.x / iw, part.y / ih, part.w / iw, part.h / ih}
                                             : (MoTechRect){0.0f, 0.0f, 1.0f, 1.0f},
                               boxes[i].rect, tint);
        } else if (boxes[i].node->fit == MWUI_FIT_TILE_DOWN) {
            status = draw_tiled_down(to, image, &boxes[i], tint);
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
            status = to->draw_quad(to->self, &q);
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
 * Draws a line of a row: plain words through the font, a line with a keycap as its words, the cap held back for the end of
 * the run. The cap takes the opacity of the words and keeps its own colors.
 * @return a MoTechStatus, MOTECH_ERR_FORMAT for a broken cap mark
 * @param held receives the cap of the line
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
    if (status == MOTECH_OK && held->count == HELD_CAPS)
        status = draw_held(r, held);
    if (status == MOTECH_OK)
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
 * Draws the cartridge's two arrows at the two edges of a tab selector, where mwui_tab_arrow puts them.
 * @return a MoTechStatus, MOTECH_ERR_NOT_FOUND for an arrow the assets do not hold
 * @param assets the assets
 * @param r the r
 * @param arrow the boxes of the left and the right arrow
 * @param alpha the alpha of the words
 */
static int draw_arrows(const UI_Assets *assets, const MoTechRendererApi *r, const MwuiRect arrow[2], uint8_t alpha)
{
    static const char *const keys[2] = {UI_ART_ARROW_LEFT, UI_ART_ARROW_RIGHT};
    for (int i = 0; i < 2; ++i) {
        const MoTechImage *image = UI_AssetsImage(assets, keys[i]);
        if (!image)
            return MOTECH_ERR_NOT_FOUND;
        const int status = draw_part(r, image, (MoTechRect){0.0f, 0.0f, 1.0f, 1.0f}, arrow[i],
                                     (MoTechColor){255, 255, 255, alpha});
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
    HeldCaps held = {.count = 0};
    for (int i = 0; i < n; ++i) {
        const MwuiNode *node = boxes[i].node;
        const float track_w = mwui_slider_track(scene->theme, scale, boxes[i].rect.x1 - boxes[i].rect.x0);
        if (node->kind == MWUI_IMAGE || node->kind == MWUI_VIEWPORT || node->kind == MWUI_CAP || node->kind == MWUI_FILL)
            continue;
        const bool meter = node->kind == MWUI_SLIDER || node->kind == MWUI_BAR;
        const bool row = node->kind == MWUI_CHOICE || node->kind == MWUI_TEXT_ENTRY || meter;
        const MwuiRect rc = boxes[i].rect;
        const bool pause = scene->backdrop == UI_BACKDROP_PAUSE && !node->plain;
        /* A caption keeps the amber and the font scale of a notice's line, and a plain or thin line its own font. */
        const bool glass = boxes[i].glass && !node->plain && !node->thin && !node->caption;
        const UI_Font *font;
        if (glass)
            font = UI_AssetsInkFont(assets);
        else if (node->bold)
            font = UI_AssetsHudFont(assets);
        else
            font = node->plain || node->thin ? UI_AssetsPromptFont(assets) : UI_AssetsFont(assets);
        /* Every line draws at the archive's one font scale, as the cartridge draws every page, or in the middle eight tenths
         * of a row too low for it. A line of a notice or of a page is as low as its words, so it has no such middle and takes
         * up to its whole height. */
        const float row_h = rc.y1 - rc.y0;
        const float letters = node->letters > 0.0f ? node->letters : 1.0f;
        const float base_px = glass ? scene->theme->spacing.glass_font_px : scene->theme->spacing.font_px;
        const bool scaled = glass || node->bare || node->plain;
        const float font_px = scaled ? base_px * letters : base_px;
        const float over = row_h - (float)font->metrics.line_height * font_px * scale;
        const float inset_y = fmaxf(over, node->caption || node->bare || glass ? 0.0f : row_h * 0.20f) * 0.5f;
        const float y0 = rc.y0 + inset_y, y1 = rc.y1 - inset_y;
        const float x_left = row ? rc.x0 + pad : rc.x0;
        const float x_right = row ? rc.x1 - pad : rc.x1;
        const float gutter = row ? 4.0f * scale : 0.0f;
        const MwuiRect arrow[2] = {mwui_tab_arrow(scene->theme, scale, rc, y1 - y0, false),
                                   mwui_tab_arrow(scene->theme, scale, rc, y1 - y0, true)};
        const char *label_line = nullptr;
        if (node->text_key)
            label_line = node->text_key[0] == MWUI_LITERAL_PREFIX ? node->text_key + 1
                                                                : scene->text(scene->user, node->text_key);
        const char *value_line = nullptr;
        if (node->value_key)
            value_line = node->value_key[0] == MWUI_LITERAL_PREFIX ? node->value_key + 1
                                                                 : scene->text(scene->user, node->value_key);
        if (node->text_key && !label_line)
            return MOTECH_ERR_NOT_FOUND;
        if (node->value_key && !value_line)
            return MOTECH_ERR_NOT_FOUND;
        /* On a target so small that a row of the page is under a pixel high, its box is a rounding and holds no words. A row
         * that a box of the page places has no cells of its own, only its solved height. */
        if (node->bare && (node->cells.h > 0.0f ? node->cells.h * scale : row_h) < 1.0f)
            continue;
        float mid = x_right;
        float meter_vw = 0.0f; /* the room a meter's level reads in, left of its track so it never crosses the fill */
        if (meter) {
            mid = x_right - track_w;
            if (value_line)
                meter_vw = fmaxf(0.0f, UI_TextMeasure(font, value_line, y1 - y0));
        } else if (row && x_right > x_left) {
            const float avail = x_right - x_left - 2.0f * gutter;
            const float natural_h = y1 - y0;
            const float lw = label_line ? fmaxf(0.0f, UI_TextMeasure(font, label_line, natural_h)) : 0.0f;
            const float vw = value_line ? fmaxf(0.0f, UI_TextMeasure(font, value_line, natural_h)) : 0.0f;
            if (avail > 0.0f && lw + vw <= avail) {
                mid = x_left + lw + (avail - lw - vw) * 0.5f + gutter;
            } else if (vw < avail * 0.35f) {
                mid = x_right - vw - gutter; /* a short value takes what it needs and leaves the rest to the words */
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
            int color_index;
            if (node->disabled && !node->undimmed)
                color_index = MWUI_COLOR_ROW_DISABLED;
            else
                color_index = focused && !node->disabled ? MWUI_COLOR_ROW_FOCUS : MWUI_COLOR_ROW;
            color = color_of(scene->theme->color[color_index]);
        }
        if (glass) {
            const bool focused = node->id != 0 && node->id == scene->focus_id;
            int color_index = MWUI_COLOR_GLASS_TEXT_DISABLED;
            if (!node->disabled)
                color_index = focused ? MWUI_COLOR_GLASS_TEXT_FOCUS : MWUI_COLOR_GLASS_TEXT;
            color = color_of(scene->theme->color[color_index]);
        }
        if (node->plain) {
            float fade = (scene->level && node->id != 0) ? scene->level(scene->user, node->id) : 1.0f;
            if (!(fade > 0.0f) || fade > 1.0f)
                fade = 1.0f;
            color = color_of(scene->theme->color[MWUI_COLOR_TEXT_SUBTLE]);
            color.a = (uint8_t)lroundf((float)color.a * fade);
        }
        if (node->refusal)
            color = color_of(scene->theme->color[MWUI_COLOR_REFUSAL]);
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
                float lx1;
                if (meter)
                    lx1 = fmaxf(x_left + scale, mid - 2.0f * gutter - meter_vw);
                else
                    lx1 = row ? fmaxf(x_left + scale, mid - gutter) : x_right;
                box = (UI_TextBox){x_left, y0, lx1, y1};
                stand_between(node, arrow, scale, &box);
                align = !row && !node->lead &&
                                (node->kind == MWUI_LABEL || node->kind == MWUI_BUTTON || node->kind == MWUI_TABS)
                            ? UI_TEXT_CENTRE
                            : UI_TEXT_LEFT;
                if (glass && !row) {
                    box.x0 += k_ink_trail * 0.5f * font_px * scale;
                    box.x1 += k_ink_trail * 0.5f * font_px * scale;
                }
                if (node->align == MWUI_ALIGN_LEFT)
                    align = UI_TEXT_LEFT;
                else if (node->align != MWUI_ALIGN_AUTO)
                    align = node->align == MWUI_ALIGN_RIGHT ? UI_TEXT_RIGHT : UI_TEXT_CENTRE;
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
                status = emit_line(&held, font, r, line, box, align, style, color);
            if (status == MOTECH_OK && draws && node->kind == MWUI_TABS)
                status = draw_arrows(assets, r, arrow, color.a);
            if (status != MOTECH_OK)
                return status;
        }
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
 * Draws the dark bands of every panel of glass once more over its words, and the rising band of a main or calm pane.
 * @return a MoTechStatus
 * @param r the r
 * @param theme the theme
 * @param boxes the boxes
 * @param rest the same boxes at rest
 * @param n the n
 * @param scale the scale
 * @param age the ticks the scene has been up, a share of a tick included
 * @param picture_h the height of the picture
 */
static int draw_overs(const MoTechRendererApi *r, const MwuiTheme *theme, const MwuiBox *boxes, const MwuiBox *rest, int n,
                      float scale, double age, float picture_h)
{
    for (int i = 0; i < n; ++i) {
        if (!mwui_node_is_glass(boxes[i].node))
            continue;
        const MwuiRect now = glass_box(boxes[i].rect);
        int status = UI_GlassOver(r, &theme->glass, now, scale);
        const MenuGlassKind kind = boxes[i].node->glass_kind;
        if (status == MOTECH_OK && kind != MENU_GLASS_SPRING) {
            const MwuiRect stood = glass_box(rest[i].rect);
            const float rise = menu_band_rise(kind, (stood.y1 - stood.y0) * 100.0f / picture_h, age);
            status = UI_GlassBand(r, stood, now, picture_h, rise);
        }
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

/**
 * Draws the skins of the boxes and the panels of glass. A focused row wears the focus bar, pulsing, and its focus skin,
 * but for a row in glass, which shows its focus in the light of its words alone.
 * @return a MoTechStatus
 * @param assets the assets
 * @param r the r
 * @param scene the scene, its focus already set
 * @param boxes the boxes
 * @param n the n
 * @param scale the scale
 * @param pulse the opacity of the focus drawing this frame
 * @param dip the depth of the static in a pane of glass
 */
static int draw_skins(const UI_Assets *assets, const MoTechRendererApi *r, const UI_Scene *scene, const MwuiBox *boxes,
                      int n, float scale, uint8_t pulse, float dip)
{
    for (int i = 0; i < n; ++i) {
        const MwuiRect rc = boxes[i].rect;
        if (!(rc.x1 > rc.x0) || !(rc.y1 > rc.y0))
            continue;
        if (mwui_node_is_glass(boxes[i].node)) {
            const int drawn_glass = UI_GlassDraw(r, &scene->theme->glass, glass_box(rc), scale, dip);
            if (drawn_glass != MOTECH_OK)
                return drawn_glass;
        }
        if (boxes[i].node->plain || boxes[i].node->caption || boxes[i].node->bare || boxes[i].glass)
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

/** The renderer the rows of a moving pane draw through: every draw scales about the middle of the picture. */
typedef struct FoldedPane {
    const MoTechRendererApi *r;
    float cx, cy, x, y;
    MoTechRendererApi through; /* hands every draw to r where the fold puts it */
} FoldedPane;

/**
 * Scales a rectangle about the middle of the picture.
 * @return the rectangle in the fold
 * @param pane the pane
 * @param rect the rectangle at its full size
 */
static MoTechRect folded_rect(const FoldedPane *pane, MoTechRect rect)
{
    return (MoTechRect){pane->cx + (rect.x - pane->cx) * pane->x, pane->cy + (rect.y - pane->cy) * pane->y, rect.w * pane->x,
                        rect.h * pane->y};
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
 * @param whole the whole target
 */
static void fold_open(FoldedPane *pane, const MoTechRendererApi *r, MenuScale rows, MwuiRect whole)
{
    *pane = (FoldedPane){.r = r,
                         .cx = (whole.x0 + whole.x1) * 0.5f,
                         .cy = (whole.y0 + whole.y1) * 0.5f,
                         .x = rows.x,
                         .y = rows.y,
                         .through = *r};
    pane->through.self = pane;
    pane->through.draw_quad = draw_folded_quad;
    pane->through.draw_9slice = draw_folded_slice;
}

/**
 * Draws the rows of every pane of glass, its bars, pictures, keycaps and words, scaled about the middle of the picture, as
 * the original moves them apart from the glass.
 * @return a MoTechStatus
 * @param assets the assets
 * @param r the r
 * @param scene the scene
 * @param boxes the boxes at their full size
 * @param n the n
 * @param scale the scale
 * @param frame the scene with its lifecycle
 * @param lit the alpha of a picture that is a part of the focused row
 * @param whole the whole target
 */
static int draw_rows(const UI_Assets *assets, const MoTechRendererApi *r, const UI_Scene *scene, const MwuiBox *boxes,
                     int n, float scale, const Frame *frame, uint8_t lit, MwuiRect whole)
{
    FoldedPane pane;
    fold_open(&pane, r, frame->at.pose.rows, whole);
    for (int i = 0; i < n;) {
        int end = i + 1;
        if (!mwui_node_is_glass(boxes[i].node)) {
            i = end;
            continue;
        }
        while (end < n && boxes[end].depth > boxes[i].depth)
            ++end;
        int status = draw_bars(assets, &pane.through, scene, &boxes[i], end - i, scale);
        if (status == MOTECH_OK)
            status = draw_images(assets, &pane.through, scene, &boxes[i], end - i, lit, frame, whole);
        if (status == MOTECH_OK)
            status = draw_caps(&pane.through, &boxes[i], end - i, scale);
        if (status == MOTECH_OK)
            status = draw_words(assets, &pane.through, scene, &boxes[i], end - i, scale);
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
static bool pose_rests(const MwuiPose *pose)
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
 * @param assets the assets
 * @param r the renderer
 * @param scene the scene
 * @param boxes the boxes at their full size
 * @param n the box count
 * @param scale the scale
 * @param frame the scene with its lifecycle
 * @param pulse the opacity of the focus drawing this frame
 * @param lit the alpha of a picture that is a part of the focused row
 * @param whole the whole target
 */
static int draw_folding_page(const UI_Assets *assets, const MoTechRendererApi *r, const UI_Scene *scene,
                             const MwuiBox *boxes, int n, float scale, const Frame *frame, uint8_t pulse, uint8_t lit,
                             MwuiRect whole)
{
    MwuiBox part[UI_SCENE_MAX_BOXES];
    const MenuScale rows = frame->at.pose.rows;
    int count = take_part(part, boxes, n, FOLD_STANDS);
    int status = draw_images(assets, r, scene, part, count, lit, frame, whole);
    if (status != MOTECH_OK || !(rows.x > 0.0f))
        return status;
    count = take_part(part, boxes, n, FOLD_GLASS);
    for (int i = 0; i < count; ++i)
        part[i].rect = glass_rect(part[i].rect, frame->at.pose.glass);
    status = draw_images(assets, r, scene, part, count, lit, frame, whole);
    FoldedPane pane;
    fold_open(&pane, r, rows, whole);
    count = take_part(part, boxes, n, FOLD_ROWS);
    if (status == MOTECH_OK)
        status = draw_images(assets, &pane.through, scene, part, count, lit, frame, whole);
    if (status == MOTECH_OK)
        status = draw_skins(assets, &pane.through, scene, part, count, scale, pulse, frame->at.dip);
    if (status == MOTECH_OK)
        status = draw_bars(assets, &pane.through, scene, part, count, scale);
    if (status == MOTECH_OK)
        status = draw_caps(&pane.through, part, count, scale);
    if (status == MOTECH_OK)
        status = draw_words(assets, &pane.through, scene, part, count, scale);
    return status;
}

/**
 * Draws one scene: the backdrop, the skins, the bars, the images, the keycaps and the words. The pictures of a cartridge page
 * are its steel and its glass, so a page draws them first and the skins and bars of its rows over them.
 * @return a MoTechStatus
 * @param assets the assets
 * @param renderer the renderer
 * @param frame the scene with its lifecycle, its focus already set
 * @param target_w the target w
 * @param target_h the target h
 * @param pulse the opacity of the focus drawing this frame
 * @param lit the alpha of a picture that is a part of the focused row
 * @param world_live whether a match runs behind the menu
 */
static int emit_scene(const UI_Assets *assets, const MoTechRendererApi *renderer, const Frame *frame, float target_w,
                      float target_h, uint8_t pulse, uint8_t lit, bool world_live)
{
    const bool doors = frame->motion == MWUI_MOTION_DOORS;
    const bool sliding = doors && (frame->at.pose.moving || frame->holding);
    UI_Scene drawn = frame->scene;
    if (sliding && drawn.backdrop == UI_BACKDROP_BLACK)
        drawn.backdrop = UI_BACKDROP_ROCK; /* the cartridge shows its rock between the parted consoles */
    const UI_Scene *scene = &drawn;
    MwuiBox boxes[UI_SCENE_MAX_BOXES];
    int n = 0;
    float scale = 0.0f;
    if (solve_scene(scene, target_w, target_h, boxes, &n, &scale) < 0)
        return MOTECH_ERR_CONTRACT;
    const MwuiRect whole = {0.0f, 0.0f, target_w, target_h};
    const bool rest = pose_rests(&frame->at.pose);
    if (!rest && page_folds(scene->root)) {
        const int open = draw_wallpaper_open(assets, renderer, scene, boxes, n, world_live, whole);
        if (open != MOTECH_OK)
            return open;
        return draw_folding_page(assets, renderer, scene, boxes, n, scale, frame, pulse, lit, whole);
    }
    /* The consoles carry their own pictures and words through a slide. A pane of glass folds with its words on it, and any
     * other panel has its words once it is at full size. */
    MwuiBox flat[UI_SCENE_MAX_BOXES];
    const MwuiBox *rest_boxes = boxes;
    bool words_up = true, folded = false;
    if (sliding) {
        n = slide_doors(boxes, n, frame->at.pose.doors, whole);
    } else if (!doors && !rest) {
        words_up = false;
        folded = has_glass(scene->root);
        memcpy(flat, boxes, (size_t)n * sizeof flat[0]);
        rest_boxes = flat;
        apply_glass(boxes, n, frame->at.pose.glass);
    }
    int status = draw_wallpaper_open(assets, renderer, scene, boxes, n, world_live, whole);
    const bool page = scene->root->kind == MWUI_PAGE;
    if (status == MOTECH_OK && page && words_up)
        status = draw_images(assets, renderer, scene, boxes, n, lit, frame, whole);
    if (status == MOTECH_OK)
        status = draw_skins(assets, renderer, scene, boxes, n, scale, pulse, frame->at.dip);
    if (status == MOTECH_OK && folded && frame->at.pose.rows.x > 0.0f)
        status = draw_rows(assets, renderer, scene, flat, n, scale, frame, lit, whole);
    if (status == MOTECH_OK && words_up)
        status = draw_bars(assets, renderer, scene, boxes, n, scale);
    if (status == MOTECH_OK && !page && words_up)
        status = draw_images(assets, renderer, scene, boxes, n, lit, frame, whole);
    if (status == MOTECH_OK && words_up)
        status = draw_caps(renderer, boxes, n, scale);
    if (status == MOTECH_OK && words_up)
        status = draw_words(assets, renderer, scene, boxes, n, scale);
    if (status == MOTECH_OK)
        status = draw_overs(renderer, scene->theme, boxes, rest_boxes, n, scale, frame->at.age, target_h);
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
    const double phase = g_phase;
    const float glass_was = (float)g_arena_before, glass_is = (float)g_arena_glass;
    const float glass_left = glass_was + (glass_is - glass_was) * (float)phase;
    for (int l = 0; l < UI_LAYER_COUNT; ++l) {
        frame[l].glass = glass_left / (float)MWUI_ARENA_TICKS;
        frame[l].have = g_layer[l].have;
        frame[l].scene = g_layer[l].scene;
        frame[l].scene.focus_id = g_layer[l].nav.focus;
        frame[l].holding = g_layer[l].holding;
        frame[l].at = stand_between_locked(l, phase);
        frame[l].motion = g_layer[l].tr.motion;
    }
    const bool world_live = g_world_live;
    /* the menu ticks the render stands at: the newest tick, less the share of the step the render has not reached */
    const double smooth_ticks = g_pulse_ticks > 0u ? (double)g_pulse_ticks - 1.0 + phase : 0.0;
    const float turn = (float)(fmod(smooth_ticks, (double)PULSE_TICKS) / (double)PULSE_TICKS);
    g_target_w = target_w;
    g_target_h = target_h;
    pthread_mutex_unlock(&g_lock);
    /* The focus drawing pulses once a second between 0.7 and 1.0 of its opacity. */
    const float wave = sinf(6.2831853f * turn);
    const uint8_t pulse = (uint8_t)lroundf(255.0f * (0.85f + 0.15f * wave));
    /* The lit pictures of a row swing between the alphas the cartridge gives the stage under the cursor of its map. */
    const uint8_t lit = (uint8_t)lroundf(185.0f + 65.0f * wave);
    /* A holding layer draws its backdrop with no panel, as the cartridge's screen holds between its close and open. */
    bool shown[UI_LAYER_COUNT];
    int first = 0; /* a scene with a window hides the scenes below it, or they would stand in the window */
    for (int l = 0; l < UI_LAYER_COUNT; ++l) {
        shown[l] = frame[l].have && (frame[l].at.pose.visible || frame[l].holding);
        if (shown[l] && has_window(frame[l].scene.root))
            first = l;
    }
    for (int l = first; l < UI_LAYER_COUNT; ++l) {
        if (!shown[l])
            continue;
        const int status = emit_scene(assets, renderer, &frame[l], target_w, target_h, pulse, lit, world_live);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}
