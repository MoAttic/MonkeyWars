/* SPDX-License-Identifier: GPL-3.0-or-later */
/* How the menus come, go and sound. See menu_transition.h. */
#include "menu_transition.h"

#include <math.h>

/* Taken off a time that is compared: far under any step, far over the rounding of a sum of steps. */
static const double k_rounding_seconds = 1e-6;

/** Tells whether a time has come, a sum of steps that falls short only by rounding included. */
static bool reached(double seconds, double at)
{
    return seconds >= at - k_rounding_seconds;
}

/** The value a share of the way from one to another. */
static float between(float from, float to, float share)
{
    return from + (to - from) * share;
}

/* ---- sounds ------------------------------------------------------------------------------------------------------ */

void menu_sounds_add(MenuSounds *sounds, MenuSound sound)
{
    if (sound == MENU_SOUND_NONE)
        return;
    for (int i = 0; i < sounds->count; ++i)
        if (sounds->sound[i] == sound)
            return;
    sounds->sound[sounds->count++] = sound;
}

/* ---- animations -------------------------------------------------------------------------------------------------- */

/* The original was filmed at 60 frames a second, so every measured time is a count of those frames. */
#define FRAMES(count) ((count) / 60.0)

#define GLASS_REST {0.0f, 0.0f, 1.0f, 1.0f}
#define GLASS_GONE {0.5f, 0.5f, 0.5f, 0.5f}
#define POSE_REST {{1.0f, 1.0f}, GLASS_REST, 1.0f}

/* A pane whose rows and glass scale about their centres. */
#define SCALED(frames, rows_x, rows_y, glass_x, glass_y)                                                              \
    {FRAMES(frames),                                                                                                  \
     {{(rows_x), (rows_y)},                                                                                           \
      {0.5f - (glass_x) * 0.5f, 0.5f - (glass_y) * 0.5f, 0.5f + (glass_x) * 0.5f, 0.5f + (glass_y) * 0.5f},           \
      1.0f}}

/* The glass of the main menu does not scale about its centre, so its rects are kept as they were measured, in percent of the
 * 4:3 picture. At rest it stands from 29.4 to 69.6 across and from 23.1 to 80.3 down. */
#define MAIN_ACROSS(percent) (((percent) - 29.4f) / (69.6f - 29.4f))
#define MAIN_DOWN(percent) (((percent) - 23.1f) / (80.3f - 23.1f))
#define MAIN(frames, rows_x, rows_y, left, right, top, bottom)                                                        \
    {FRAMES(frames),                                                                                                  \
     {{(rows_x), (rows_y)}, {MAIN_ACROSS(left), MAIN_DOWN(top), MAIN_ACROSS(right), MAIN_DOWN(bottom)}, 1.0f}}

/* Steel panels that are a share of their way in. */
#define DOORS(frames, in) {FRAMES(frames), {{1.0f, 1.0f}, GLASS_REST, (in)}}

#define KEYS(list) .keys = (list), .key_count = (int)(sizeof(list) / sizeof(list)[0])

/* A line of light runs out from the middle, the pane opens from it at an even speed, stands past its size for one frame and snaps
 * to rest. */
static const MenuKey k_spring_in[] = {
    SCALED(0, 0.0f, 0.063f, 0.0f, 0.063f), SCALED(1, 0.667f, 0.063f, 0.667f, 0.063f), SCALED(2, 1.0f, 0.063f, 1.0f, 0.063f),
    SCALED(4, 1.0f, 0.385f, 1.0f, 0.385f), SCALED(6, 1.0f, 0.714f, 1.0f, 0.714f),     SCALED(8, 1.0f, 1.2f, 1.0f, 1.2f),
    SCALED(9, 1.0f, 1.2f, 1.0f, 1.2f),     {FRAMES(10), POSE_REST}};

static const MenuKey k_calm_in[] = {
    SCALED(0, 0.0f, 0.063f, 0.0f, 0.063f), SCALED(1, 0.667f, 0.063f, 0.667f, 0.063f), SCALED(2, 1.0f, 0.063f, 1.0f, 0.063f),
    SCALED(4, 1.0f, 0.385f, 1.0f, 0.385f), SCALED(6, 1.0f, 0.714f, 1.0f, 0.714f),     SCALED(8, 1.0f, 1.2f, 1.0f, 1.0f),
    SCALED(9, 1.0f, 1.2f, 1.0f, 1.0f),     {FRAMES(10), POSE_REST}};

static const MenuKey k_fold_out[] = {
    {0.0, POSE_REST},
    SCALED(1, 1.0f, 0.667f, 1.0f, 0.667f),
    SCALED(2, 1.0f, 0.333f, 1.0f, 0.333f),
    SCALED(4, 1.0f, 0.046f, 1.0f, 0.046f),
    SCALED(6, 0.667f, 0.046f, 0.667f, 0.046f),
    SCALED(8, 0.333f, 0.046f, 0.333f, 0.046f),
    SCALED(10, 0.0f, 0.046f, 0.0f, 0.046f)};

static const MenuKey k_main_in[] = {
    MAIN(0, 0.0f, 0.063f, 49.55f, 49.55f, 49.8f, 53.4f),
    MAIN(1, 0.667f, 0.063f, 35.9f, 63.2f, 49.8f, 53.4f),
    MAIN(2, 1.0f, 0.063f, 29.4f, 69.6f, 49.8f, 53.4f),
    MAIN(4, 1.0f, 0.385f, 29.4f, 69.6f, 41.0f, 69.5f),
    MAIN(6, 1.0f, 0.714f, 29.4f, 69.6f, 31.3f, 80.5f),
    MAIN(8, 1.0f, 1.2f, 29.4f, 69.6f, 23.1f, 80.5f),
    MAIN(9, 1.0f, 1.2f, 29.4f, 69.6f, 23.1f, 80.5f),
    {FRAMES(10), POSE_REST}};

static const MenuKey k_main_out[] = {
    {0.0, POSE_REST},
    MAIN(1, 1.0f, 0.667f, 29.4f, 69.6f, 32.8f, 80.5f),
    MAIN(2, 1.0f, 0.333f, 29.4f, 69.6f, 42.2f, 66.8f),
    MAIN(4, 1.0f, 0.046f, 29.4f, 69.6f, 50.2f, 53.8f),
    MAIN(6, 0.667f, 0.046f, 36.3f, 62.8f, 49.8f, 53.8f),
    MAIN(8, 0.333f, 0.046f, 42.9f, 56.3f, 49.8f, 53.6f),
    MAIN(10, 0.0f, 0.046f, 49.6f, 49.6f, 49.8f, 53.6f)};

/* The panels slide past the sides of the picture before the first of them shows, so the slide sounds 8 frames before the
 * thud. */
static const MenuKey k_doors_in[] = {DOORS(0, 0.0f), DOORS(2, 0.0f), DOORS(8, 1.0f)};
static const MenuKey k_doors_out[] = {DOORS(0, 1.0f), DOORS(1, 0.667f), DOORS(2, 0.333f), DOORS(4, 0.0f)};

const MenuAnim MENU_ANIM_SPRING_IN = {.frame = MENU_FRAME_GLASS, KEYS(k_spring_in), .wait = MENU_BARE_SECONDS};
const MenuAnim MENU_ANIM_CALM_IN = {
    .frame = MENU_FRAME_GLASS, KEYS(k_calm_in), .wait = MENU_BARE_SECONDS, .band = true, .band_foot = 9.0f};
const MenuAnim MENU_ANIM_FOLD_OUT = {.frame = MENU_FRAME_GLASS, KEYS(k_fold_out)};
const MenuAnim MENU_ANIM_MAIN_IN = {.frame = MENU_FRAME_GLASS, KEYS(k_main_in), .wait = MENU_BARE_SECONDS, .band = true};
const MenuAnim MENU_ANIM_MAIN_OUT = {.frame = MENU_FRAME_GLASS, KEYS(k_main_out)};
/* The slide starts as the screen before is gone: the panels still outside the picture are the bare rock of the change. */
const MenuAnim MENU_ANIM_DOORS_IN = {.frame = MENU_FRAME_STEEL, KEYS(k_doors_in)};
const MenuAnim MENU_ANIM_DOORS_OUT = {.frame = MENU_FRAME_STEEL, KEYS(k_doors_out)};
const MenuAnim MENU_ANIM_STILL = {.frame = MENU_FRAME_STILL};

static const MenuPose k_rest = POSE_REST;
static const MenuPose k_gone = {{0.0f, 0.0f}, GLASS_GONE, 0.0f};

double menu_anim_seconds(const MenuAnim *anim)
{
    return anim->key_count > 0 ? anim->keys[anim->key_count - 1].seconds : 0.0;
}

/** The pose a share of the way from one to another. */
static MenuPose pose_between(const MenuPose *from, const MenuPose *to, float share)
{
    return (MenuPose){
        .rows = {between(from->rows.x, to->rows.x, share), between(from->rows.y, to->rows.y, share)},
        .glass = {between(from->glass.x0, to->glass.x0, share), between(from->glass.y0, to->glass.y0, share),
                  between(from->glass.x1, to->glass.x1, share), between(from->glass.y1, to->glass.y1, share)},
        .doors = between(from->doors, to->doors, share)};
}

MenuPose menu_anim_pose(const MenuAnim *anim, double seconds)
{
    if (anim->key_count == 0)
        return k_rest;
    /* A pose at rest is found by its exact numbers, so the two ends are never computed. */
    if (!(seconds > 0.0))
        return anim->keys[0].pose;
    for (int i = 1; i < anim->key_count; ++i) {
        const MenuKey *from = &anim->keys[i - 1], *to = &anim->keys[i];
        if (seconds < to->seconds)
            return pose_between(&from->pose, &to->pose,
                                (float)((seconds - from->seconds) / (to->seconds - from->seconds)));
    }
    return anim->keys[anim->key_count - 1].pose;
}

/* The numbers of a pose that tell two of them apart. */
enum { POSE_PARTS = 7 };

/** Lists the numbers of a pose. */
static void pose_parts(const MenuPose *pose, float out[POSE_PARTS])
{
    out[0] = pose->rows.x;
    out[1] = pose->rows.y;
    out[2] = pose->glass.x0;
    out[3] = pose->glass.y0;
    out[4] = pose->glass.x1;
    out[5] = pose->glass.y1;
    out[6] = pose->doors;
}

/**
 * Finds the pose of an animation nearest to one that stands, on the way between each two keys.
 * @param anim The animation.
 * @param stood The pose that stands.
 * @return The time of the nearest pose, the earliest one of several.
 */
static double nearest_time(const MenuAnim *anim, const MenuPose *stood)
{
    float at[POSE_PARTS];
    pose_parts(stood, at);
    double best = 0.0;
    float least = INFINITY;
    for (int i = 1; i < anim->key_count; ++i) {
        float from[POSE_PARTS], to[POSE_PARTS];
        pose_parts(&anim->keys[i - 1].pose, from);
        pose_parts(&anim->keys[i].pose, to);
        float along = 0.0f, length = 0.0f;
        for (int p = 0; p < POSE_PARTS; ++p) {
            along += (at[p] - from[p]) * (to[p] - from[p]);
            length += (to[p] - from[p]) * (to[p] - from[p]);
        }
        const float share = length > 0.0f ? fminf(fmaxf(along / length, 0.0f), 1.0f) : 0.0f;
        float apart = 0.0f;
        for (int p = 0; p < POSE_PARTS; ++p) {
            const float off = at[p] - between(from[p], to[p], share);
            apart += off * off;
        }
        if (apart < least) {
            least = apart;
            best = anim->keys[i - 1].seconds + (anim->keys[i].seconds - anim->keys[i - 1].seconds) * (double)share;
        }
    }
    return best;
}

float menu_late_share(double seconds)
{
    /* They wait for 14 frames, then come in evenly until they are whole. */
    return (float)fmin(fmax((seconds - FRAMES(14)) / (MENU_LATE_SECONDS - FRAMES(14)), 0.0), 1.0);
}

float menu_band_rise(const MenuAnim *in, float pane_height, double seconds)
{
    /* Reduced in double, so the band stays smooth however long the pane has stood. */
    return (float)fmod((double)in->band_foot + seconds * MENU_BAND_SPEED,
                       (double)(pane_height + MENU_BAND_HEIGHT + MENU_BAND_EDGE));
}

float menu_band_strength(float depth)
{
    const float from_edge = fminf(depth, MENU_BAND_HEIGHT - depth) + 0.5f * MENU_BAND_EDGE;
    return fminf(fmaxf(from_edge / MENU_BAND_EDGE, 0.0f), 1.0f);
}

/* ---- the run of a screen ----------------------------------------------------------------------------------------- */

/** The animation a run plays, or played last. */
static const MenuAnim *playing(const MenuRun *run)
{
    return run->phase == MENU_PHASE_ENTER || run->phase == MENU_PHASE_OPEN ? run->in : run->out;
}

void menu_run_init(MenuRun *run, const MenuAnim *in, const MenuAnim *out)
{
    const double gone = menu_anim_seconds(out);
    *run = (MenuRun){.in = in, .out = out, .seconds = gone, .from = gone};
}

void menu_run_show(MenuRun *run)
{
    const double whole = menu_anim_seconds(run->in) + MENU_LATE_SECONDS;
    *run = (MenuRun){.in = run->in,
                     .out = run->out,
                     .phase = MENU_PHASE_OPEN,
                     .told = MENU_PHASE_OPEN,
                     .seconds = whole,
                     .from = whole};
}

/** Starts an animation at a time of its own. */
static void run_start(MenuRun *run, MenuPhase phase, double from, unsigned due, MenuSound sound)
{
    run->phase = phase;
    run->told = phase;
    run->seconds = run->from = from;
    run->due = due;
    run->sound = sound;
    run->stepped = false;
}

bool menu_run_open(MenuRun *run, MenuSound sound)
{
    if (run->phase == MENU_PHASE_ENTER || run->phase == MENU_PHASE_OPEN)
        return false;
    double from = 0.0;
    if (run->phase == MENU_PHASE_EXIT) {
        const MenuPose stood = menu_anim_pose(run->out, run->seconds);
        from = nearest_time(run->in, &stood);
    }
    run_start(run, MENU_PHASE_ENTER, from, MWUI_EVENT_OPEN_SOUND, sound);
    if (menu_anim_seconds(run->in) <= 0.0)
        run->phase = MENU_PHASE_OPEN;
    return true;
}

bool menu_run_close(MenuRun *run, MenuSound sound)
{
    if (run->phase == MENU_PHASE_EXIT || run->phase == MENU_PHASE_CLOSED)
        return false;
    const double takes = menu_anim_seconds(run->out);
    double from = 0.0;
    if (run->phase == MENU_PHASE_ENTER) {
        const MenuPose stood = menu_anim_pose(run->in, run->seconds);
        from = run->seconds > 0.0 ? nearest_time(run->out, &stood) : takes; /* a screen that never moved is gone at once */
    }
    run_start(run, MENU_PHASE_EXIT, from, MWUI_EVENT_CLOSE_SOUND, sound);
    if (from >= takes)
        run->phase = MENU_PHASE_CLOSED;
    return true;
}

unsigned menu_run_take_due(MenuRun *run)
{
    const unsigned due = run->due;
    run->due = 0;
    return due;
}

unsigned menu_run_step(MenuRun *run, double seconds)
{
    run->stepped = true;
    run->seconds += seconds;
    unsigned events = menu_run_take_due(run);
    if (menu_run_after(run) > k_rounding_seconds) {
        if (run->phase == MENU_PHASE_ENTER)
            run->phase = MENU_PHASE_OPEN;
        else if (run->phase == MENU_PHASE_EXIT)
            run->phase = MENU_PHASE_CLOSED;
    }
    if (run->phase != run->told)
        events |= run->phase == MENU_PHASE_OPEN ? (unsigned)MWUI_EVENT_OPENED : (unsigned)MWUI_EVENT_CLOSED;
    run->told = run->phase;
    return events;
}

double menu_run_after(const MenuRun *run)
{
    return run->seconds - menu_anim_seconds(playing(run));
}

MenuView menu_run_view(const MenuRun *run, double lag)
{
    const MenuAnim *anim = playing(run);
    const double takes = menu_anim_seconds(anim), at = fmax(run->seconds - lag, run->from);
    const bool leaves = run->phase == MENU_PHASE_EXIT || run->phase == MENU_PHASE_CLOSED;
    if (!reached(at, takes))
        return (MenuView){.pose = menu_anim_pose(anim, at), .visible = true, .moving = true};
    /* A screen whose last picture has gone keeps its backdrop until a step closes it. */
    return (MenuView){.pose = leaves ? k_gone : k_rest, .visible = run->phase != MENU_PHASE_CLOSED};
}

static double g_lag;

void menu_lag_set(double seconds)
{
    g_lag = seconds > 0.0 ? seconds : 0.0;
}

double menu_lag(void)
{
    return g_lag;
}

/* ---- sweeps to black --------------------------------------------------------------------------------------------- */

/** The time a sweep reaches a picture. */
typedef struct {
    double seconds;
    int picture;
} SweepKey;

static const SweepKey k_sweep_match[] = {
    {FRAMES(0), 0}, {FRAMES(6), 2}, {FRAMES(10), 3}, {FRAMES(14), 4}, {FRAMES(20), 5}, {FRAMES(22), MENU_SWEEP_SOLID}};
static const SweepKey k_sweep_trials[] = {{FRAMES(0), 0},  {FRAMES(10), 1}, {FRAMES(12), 2},
                                          {FRAMES(20), 3}, {FRAMES(28), 4}, {FRAMES(34), 5},
                                          {FRAMES(36), MENU_SWEEP_SOLID}};
static const SweepKey k_sweep_pause[] = {{FRAMES(0), 0},  {FRAMES(2), 1},  {FRAMES(6), 2},
                                         {FRAMES(8), 3},  {FRAMES(10), 4}, {FRAMES(16), 5},
                                         {FRAMES(18), 6}, {FRAMES(20), MENU_SWEEP_SOLID}};

static const struct {
    const SweepKey *keys;
    int key_count;
} k_sweeps[MENU_SWEEP_KINDS] = {
    [MENU_SWEEP_MATCH] = {KEYS(k_sweep_match)},
    [MENU_SWEEP_TRIALS] = {KEYS(k_sweep_trials)},
    [MENU_SWEEP_PAUSE] = {KEYS(k_sweep_pause)},
};

double menu_sweep_dark_seconds(MenuSweep sweep)
{
    return k_sweeps[sweep].keys[k_sweeps[sweep].key_count - 1].seconds;
}

double menu_sweep_seconds(MenuSweep sweep)
{
    return menu_sweep_dark_seconds(sweep) + MENU_SWEEP_HOLD_SECONDS;
}

MenuSweepLook menu_sweep_look(MenuSweep sweep, double seconds)
{
    if (reached(seconds, menu_sweep_dark_seconds(sweep)))
        return (MenuSweepLook){.picture = MENU_SWEEP_SOLID};
    const double at = fmax(seconds, 0.0);
    const SweepKey *to = k_sweeps[sweep].keys + 1;
    while (at >= to->seconds)
        ++to;
    const SweepKey *from = to - 1;
    const double way = (at - from->seconds) / (to->seconds - from->seconds);
    const double stands = from->picture + (to->picture - from->picture) * way;
    const int picture = (int)(stands + k_rounding_seconds);
    return (MenuSweepLook){.picture = picture, .next = (float)fmax(stands - picture, 0.0)};
}

const char *menu_sweep_key(int picture)
{
    static const char *const keys[MENU_SWEEP_SOLID] = {"whoosh_00", "whoosh_01", "whoosh_02", "whoosh_03",
                                                       "whoosh_04", "whoosh_05", "whoosh_06", "whoosh_07",
                                                       "whoosh_08", "whoosh_09", "whoosh_10", "whoosh_11"};
    return keys[picture];
}

/** The sweep of each cover. */
static struct {
    MenuSweep sweep;
    MenuSweepStage stage;
    double seconds;
} g_covers[MENU_COVERS];

bool menu_sweep_start(MenuCover cover, MenuSweep sweep)
{
    if (g_covers[cover].stage != MENU_SWEEP_IDLE)
        return false;
    g_covers[cover].sweep = sweep;
    g_covers[cover].stage = MENU_SWEEP_RUNS;
    g_covers[cover].seconds = 0.0;
    return true;
}

MenuSweepStage menu_sweep_step(MenuCover cover, double seconds)
{
    if (g_covers[cover].stage == MENU_SWEEP_IDLE)
        return MENU_SWEEP_IDLE;
    g_covers[cover].seconds += seconds;
    if (reached(g_covers[cover].seconds, menu_sweep_seconds(g_covers[cover].sweep)))
        g_covers[cover].stage = MENU_SWEEP_OVER;
    return g_covers[cover].stage;
}

MenuSweepStage menu_sweep_stage(MenuCover cover)
{
    return g_covers[cover].stage;
}

void menu_sweep_reset(MenuCover cover)
{
    g_covers[cover].stage = MENU_SWEEP_IDLE;
}

MenuSweepLook menu_sweep_shown(MenuCover cover)
{
    return menu_sweep_look(g_covers[cover].sweep, g_covers[cover].seconds - g_lag);
}
