/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_fade.c
 * @brief The fade into the first boot screen: the veil is drawn at the render rate, from the alphas of the built frames,
 *        over the whole target and so over a picture that keeps its own aspect. It never steps at the built frame rate.
 */
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_menu_steps.h"
#include "../../../tests/test_check.h"
#include "../../../tests/test_matrix.h"
#include "../../game/include/COMMON/FIXED_STEP.H"
#include "../../game/include/PORT/MENU_SEAM.H"
#include "../ui_assets.h"
#include "../ui_boot.h"
#include "../ui_console.h"
#include "../ui_fade.h"
#include "../ui_scene.h"
#include "ui_test_pack.h"

/**
 * Defines a renderer callback that has no effect and succeeds.
 * The parameter types follow the callback; they are unnamed.
 */
#define OK_CALLBACK(name, ...) \
    static int name(__VA_ARGS__) { return MOTECH_OK; } \
    static_assert(true)

enum { MAX_QUADS = 256, MAX_DRAWS = 8192 };

typedef struct Recorder {
    int quads;
    MoTechQuad quad[MAX_QUADS];
} Recorder;

/**
 * Records one veil quad.
 * @param self the recorder
 * @param quad the quad
 * @return MOTECH_OK
 */
static int record_quad(void *self, const MoTechQuad *quad)
{
    Recorder *rec = self;
    if (rec->quads < MAX_QUADS)
        rec->quad[rec->quads] = *quad;
    rec->quads++;
    return MOTECH_OK;
}

/**
 * Draws the veil of a render at a phase of the built frame and returns its alpha, or -1 for no veil.
 * @param phase the phase
 * @param w the target width
 * @param h the target height
 * @param quad receives the quad when one was drawn
 * @return the alpha or -1
 */
static int veil_at(double phase, float w, float h, MoTechQuad *quad)
{
    Recorder rec = {0};
    MoTechRendererApi api = {.self = &rec, .draw_quad = record_quad};
    UI_FadePhaseSet(phase);
    Test_Check(UI_FadeEmit(&api, w, h) == MOTECH_OK, "the veil draws");
    if (rec.quads == 0)
        return -1;
    Test_Check(rec.quads == 1, "the veil is one quad");
    if (quad)
        *quad = rec.quad[0];
    return rec.quad[0].color.a;
}

/** The ends of the ramp are exact and its middle is rounded, with a phase outside 0 to 1 held to the ends. */
static void check_alpha_math(void)
{
    Test_Check(UI_FadeAlphaAt(255, 238, 0.0) == 255 && UI_FadeAlphaAt(255, 238, 1.0) == 238, "the ends are exact");
    Test_Check(UI_FadeAlphaAt(255, 238, -3.0) == 255 && UI_FadeAlphaAt(255, 238, 7.0) == 238, "the phase is clamped");
    Test_Check(UI_FadeAlphaAt(255, 238, NAN) == 255, "a phase that is not a number counts as 0");
    Test_Check(UI_FadeAlphaAt(0, 100, 0.5) == 50, "the middle of the ramp is the middle alpha");
    Test_Check(UI_FadeAlphaAt(200, 100, 0.25) == 175, "a ramp downward is blended too");
}

/** A step from clear to black in one built frame is a cut. Every other step blends. */
static void check_cut_step(void)
{
    UI_FadeReset();
    UI_FadeBuilt(0);
    UI_FadeBuilt(255);
    Test_Check(veil_at(0.0, 640.0f, 480.0f, nullptr) == 255, "the veil step 0 to 255 reads 255 at phase 0");
    UI_FadeReset();
    UI_FadeBuilt(13);
    UI_FadeBuilt(0);
    Test_Check(veil_at(0.0, 640.0f, 480.0f, nullptr) == 13 && veil_at(0.5, 640.0f, 480.0f, nullptr) == 7,
               "the step 13 to 0 blends");
    UI_FadeReset();
    UI_FadeBuilt(0);
    UI_FadeBuilt(254);
    Test_Check(veil_at(0.5, 640.0f, 480.0f, nullptr) == 127, "a step short of black blends");
}

/**
 * The first screen fades in from black. The cartridge builds a frame every second retrace, so its alpha steps 30 times a
 * second, and the renders at 60 a second must show a new alpha every render: no pair of renders shows the same step.
 */
static void check_fade_in_at_full_rate(void)
{
    UI_FadeReset();
    enum { STEP = 17, BUILT = 15 };
    int alpha = 255;
    int last = 256;
    int renders = 0;
    int distinct = 0;
    UI_FadeBuilt((uint8_t)alpha);
    for (int built = 0; built < BUILT; built++) {
        const int before = alpha;
        alpha -= STEP;
        if (alpha < 0)
            alpha = 0;
        UI_FadeBuilt((uint8_t)alpha);
        /* two retraces a built frame: renders at 60 a second land at phase 0.5 and 1.0 of its step */
        for (int r = 1; r <= 2; r++) {
            const double phase = (double)r / 2.0;
            const int shown = veil_at(phase, 1920.0f, 1080.0f, nullptr);
            const int value = shown < 0 ? 0 : shown;
            Test_Check(value <= last, "the veil only clears: the fade in never steps back");
            Test_Check(value >= alpha && value <= before, "a render shows an alpha between the two built frames");
            distinct += value != last;
            last = value;
            renders++;
        }
    }
    Test_Check(renders == 2 * BUILT, "every render of the fade is seen");
    Test_Check(distinct == renders, "every render at 60 a second shows a new alpha, the fade is not capped at 30");
    Test_Check(last == 0, "the fade ends fully clear");
    Test_Check(veil_at(1.0, 1920.0f, 1080.0f, nullptr) == -1, "a clear veil draws nothing");
}

/** The veil covers the whole target at any shape, so a boot picture of its own aspect is never stretched or cropped by it. */
static void check_veil_covers_any_aspect(void)
{
    static const float shapes[][2] = {{640, 480}, {1920, 1080}, {1920, 1200}, {2560, 1080}, {1080, 1920}};
    for (size_t i = 0; i < sizeof shapes / sizeof shapes[0]; i++) {
        UI_FadeReset();
        UI_FadeBuilt(255);
        UI_FadeBuilt(200);
        MoTechQuad quad;
        Test_Check(veil_at(1.0, shapes[i][0], shapes[i][1], &quad) == 200, "the veil reads the built alpha");
        Test_Check(quad.dst.x == 0.0f && quad.dst.y == 0.0f && quad.dst.w == shapes[i][0] && quad.dst.h == shapes[i][1],
                   "the veil covers the whole target, whatever its shape");
        Test_Check(quad.image == nullptr && quad.color.r == 0 && quad.color.g == 0 && quad.color.b == 0,
                   "the veil is flat black");
    }
}

/** Before any built frame there is no veil, and a reset forgets the ramp so the next frame starts where it stands. */
static void check_reset_and_first_frame(void)
{
    UI_FadeReset();
    Test_Check(veil_at(1.0, 640.0f, 480.0f, nullptr) == -1, "no built frame, no veil");
    UI_FadeBuilt(255);
    Test_Check(veil_at(0.0, 640.0f, 480.0f, nullptr) == 255, "the first built frame starts the ramp where it stands");
    UI_FadeBuilt(238);
    Test_Check(veil_at(0.0, 640.0f, 480.0f, nullptr) == 255, "a render at the build of the next frame shows the last one");
    UI_FadeReset();
    Test_Check(veil_at(1.0, 640.0f, 480.0f, nullptr) == -1, "a reset forgets every built frame");
    MoTechRendererApi none = {0};
    Test_Check(UI_FadeEmit(&none, 640.0f, 480.0f) == MOTECH_ERR_INVALID, "a renderer with no quad call is refused");
}

/** The veil covers every matrix size, and a target that is no finite size above zero draws nothing. */
static void check_veil_sizes(void)
{
    UI_FadeReset();
    UI_FadeBuilt(200);
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; i++) {
        const float w = (float)test_matrix_sizes[i].width, h = (float)test_matrix_sizes[i].height;
        MoTechQuad quad;
        Test_Check(veil_at(1.0, w, h, &quad) == 200 && quad.dst.w == w && quad.dst.h == h, test_matrix_sizes[i].label);
    }
    static const float bad[] = {0.0f, -1.0f, NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        Recorder rec = {0};
        const MoTechRendererApi api = {.self = &rec, .draw_quad = record_quad};
        Test_Check(UI_FadeEmit(&api, bad[i], 480.0f) == MOTECH_ERR_INVALID &&
                       UI_FadeEmit(&api, 640.0f, bad[i]) == MOTECH_ERR_INVALID && rec.quads == 0,
                   "a target that is no size draws nothing");
    }
}

/* The frame draw links the screen registry, which calls the game's menu seam. No screen opens in this test. */
int G_MenuAction(int owner, const MwuiAction *action)
{
    (void)owner;
    (void)action;
    return MOTECH_OK;
}
void G_MenuOpened(int owner) { (void)owner; }
void G_MenuClosed(int owner) { (void)owner; }

/** A host that renders at its own rate over the authored frames: what it owes them, in exact integers. */
typedef struct HostClock {
    unsigned owed; /* GAME_AUTHORED_HZ for every host frame, less the host rate for every authored frame */
} HostClock;

/**
 * Runs one host frame.
 * @param clock the clock
 * @param hz the host rate
 * @return the authored frames that came due in it
 */
static int host_frame(HostClock *clock, unsigned hz)
{
    int due = 0;
    for (clock->owed += GAME_AUTHORED_HZ; clock->owed >= hz; clock->owed -= hz)
        ++due;
    return due;
}

/*
 * The mode 20 fade of the cartridge, in authored frames. Its rate is 0.1 a unit of frame time and an authored frame
 * lasts 0.5 of it, so the timer moves 0.05 a built frame: a fade out of 20 frames to black, a hold of 5 frames and a fade in of
 * 20 frames. The veil alpha of a built frame is 255 - timer * 255, rounded.
 */
enum { FADE_FRAMES = 20, HOLD_FRAMES = 5, BUILT_PER_SECOND = 30 };
#define FADE_STEP 0.05

/**
 * Gives the veil alpha of the nth built frame of a fade out that starts at frame 0, holds, and fades in.
 * @param n the built frame, 0 on
 * @return the alpha, 0 clear to 255 black
 */
static int alpha_of_built(int n)
{
    if (n <= FADE_FRAMES)
        return (int)lround(255.0 - fmax(0.0, 1.0 - FADE_STEP * n) * 255.0);
    if (n <= FADE_FRAMES + HOLD_FRAMES)
        return 255;
    const double timer = fmin(1.0, FADE_STEP * (n - (FADE_FRAMES + HOLD_FRAMES)));
    return (int)lround(255.0 - timer * 255.0);
}

/** What one host rate showed over a run of the fade. */
typedef struct Sweep {
    int built;
    int rising;      /* built frames whose alpha went up on the frame before */
    int renders;
    int outside;     /* renders whose alpha lies outside the two built frame alphas it stands between */
    int backsteps;   /* renders that moved against the direction of the fade */
    int last_render; /* the alpha of the render before */
    int peak_built;  /* the frame the alpha last rose on */
} Sweep;

/**
 * Runs one second of host frames at a rate: the fixed steps build the fade's frames and every host frame renders at the
 * phase the game gives it between the built frames.
 * @param hz the host rate
 * @param out the outcome
 */
static void run_second(unsigned hz, Sweep *out)
{
    memset(out, 0, sizeof *out);
    UI_FadeReset();
    HostClock clock = {0};
    int before = 0;
    int now = 0;
    int built_alpha_seen = -1;
    for (unsigned frame = 0; frame < hz; frame++) {
        for (int due = host_frame(&clock, hz); due > 0; --due) {
            before = built_alpha_seen < 0 ? alpha_of_built(out->built) : now;
            now = alpha_of_built(out->built);
            UI_FadeBuilt((uint8_t)now);
            if (built_alpha_seen >= 0 && now > before) {
                out->rising++;
                out->peak_built = out->built;
            }
            built_alpha_seen = now;
            out->built++;
        }
        if (built_alpha_seen < 0)
            continue;
        const double phase = (double)clock.owed / (double)hz;
        const int shown = veil_at(phase, 1920.0f, 1080.0f, nullptr);
        const int value = shown < 0 ? 0 : shown;
        const int low = before < now ? before : now;
        const int high = before < now ? now : before;
        if (value < low || value > high)
            out->outside++;
        const bool falling = out->built - 1 > FADE_FRAMES + HOLD_FRAMES;
        if (out->renders > 0 && (falling ? value > out->last_render : value < out->last_render))
            out->backsteps++;
        out->last_render = value;
        out->renders++;
    }
}

/**
 * Runs one rate of the matrix: the fade is built at the game's own rate whatever the host rate is, and the veil
 * never moves against its direction between two renders.
 * @param rate the rate
 * @param user unused
 * @return 0
 */
static int sweep_rate(const TestMatrixRate *rate, void *user)
{
    (void)user;
    Sweep sweep;
    run_second(rate->hz, &sweep);
    Test_Check(sweep.built == BUILT_PER_SECOND, rate->label);
    Test_Check(sweep.renders > 0, "the rate renders");
    Test_Check(sweep.outside == 0, "a render shows an alpha between the two built frames it stands between");
    Test_Check(sweep.backsteps == 0, "the interpolated alpha is monotonic in each direction of the fade");
    return 0;
}

/**
 * The fade is the same length of wall time at every render rate: 984 host frames of 984 Hz are one second, 30 built frames, and
 * the veil crosses from 0 to 255 in exactly 20 of them, 667 ms for the fade of 20 built frames, 833 ms for the 25 of a fade out
 * with its hold.
 */
static void check_fade_at_every_rate(void)
{
    Test_Check(TestMatrix_EachRate(sweep_rate, nullptr) == 0, "every matrix rate sweeps");
    Sweep sweep;
    run_second(984, &sweep);
    Test_Check(sweep.built == BUILT_PER_SECOND, "one second at 984 Hz builds 30 frames");
    Test_Check(sweep.rising == FADE_FRAMES, "the veil crosses from 0 to 255 in 20 of the built frames");
    Test_Check(sweep.peak_built == FADE_FRAMES, "the 20th rising frame is the one that lands on black");
    Test_Check(alpha_of_built(0) == 0 && alpha_of_built(FADE_FRAMES) == 255, "the fade out runs from clear to black");
    Test_Check(alpha_of_built(FADE_FRAMES + HOLD_FRAMES) == 255 &&
                   alpha_of_built(FADE_FRAMES + HOLD_FRAMES + FADE_FRAMES) == 0,
               "the fade in runs from black to clear after the hold");
    Test_Check(fabs((double)FADE_FRAMES / GAME_AUTHORED_HZ - 2.0 / 3.0) < 1e-3,
               "20 built frames last 667 ms");
    Test_Check(fabs((double)(FADE_FRAMES + HOLD_FRAMES) / GAME_AUTHORED_HZ - 5.0 / 6.0) < 1e-3,
               "25 built frames last 833 ms");
}

typedef enum Kind { DRAW_QUAD, DRAW_SLICE } Kind;

typedef struct Draw {
    Kind kind;
    MoTechQuad quad;
} Draw;

typedef struct Ordered {
    int count;
    Draw draw[MAX_DRAWS];
} Ordered;

/**
 * Records one quad in order.
 * @param self the recorder
 * @param quad the quad
 * @return MOTECH_OK
 */
static int order_quad(void *self, const MoTechQuad *quad)
{
    Ordered *rec = self;
    if (rec->count < MAX_DRAWS)
        rec->draw[rec->count] = (Draw){DRAW_QUAD, *quad};
    rec->count++;
    return MOTECH_OK;
}

/**
 * Records one 9 slice in order.
 * @param self the recorder
 * @param slice the slice
 * @return MOTECH_OK
 */
static int order_slice(void *self, const MoTech9Slice *slice)
{
    (void)slice;
    Ordered *rec = self;
    if (rec->count < MAX_DRAWS)
        rec->draw[rec->count] = (Draw){.kind = DRAW_SLICE};
    rec->count++;
    return MOTECH_OK;
}

/**
 * Tells whether a draw is the veil of the test: a flat black quad of alpha 77 over the whole target.
 * @param draw the draw
 * @param w the target width
 * @param h the target height
 * @return true for the veil
 */
static bool is_veil(const Draw *draw, float w, float h)
{
    const MoTechQuad *q = &draw->quad;
    return draw->kind == DRAW_QUAD && !q->image && q->color.r == 0 && q->color.g == 0 && q->color.b == 0 &&
           q->color.a == 77 && q->dst.x == 0.0f && q->dst.y == 0.0f && q->dst.w == w && q->dst.h == h;
}

OK_CALLBACK(ok_begin, void *, uint32_t, uint32_t);
OK_CALLBACK(ok_clear, void *, MoTechColor);
OK_CALLBACK(ok_view, void *, MoTechViewport);
OK_CALLBACK(ok_cam, void *, const MoTechCamera *);
OK_CALLBACK(ok_mesh, void *, const MoTechMesh *);
OK_CALLBACK(ok_end, void *);
OK_CALLBACK(ok_reload, void *);
/**
 * Answers a readback with success.
 * @param s the s
 * @param o the o
 * @param c the c
 * @param w the w
 * @param h the h
 * @return MOTECH_OK
 */
static int ok_read(void *s, uint8_t *o, size_t c, uint32_t *w, uint32_t *h)
{
    (void)s; (void)o; (void)c; (void)w; (void)h;
    return MOTECH_OK;
}

/**
 * Answers the words of the test scene.
 * @param user unused
 * @param key the text key
 * @return the words
 */
static const char *scene_words(void *user, const char *key)
{
    (void)user;
    (void)key;
    return "BACK";
}

/**
 * The frame draws the scenes, then the session veil, then the startup bar overlay, then the console: the veil covers the
 * title and every menu screen and lies under the bar and the console.
 */
static void check_frame_order(void)
{
    enum { CELL_W = 4, CELL_H = 8 };
    static uint8_t font_px[(UI_FONT_COLUMNS * CELL_W) * (UI_FONT_ROWS * CELL_H) * 4];
    memset(font_px, 255, sizeof font_px);
    const MoTechImage atlas = {UI_FONT_COLUMNS * CELL_W, UI_FONT_ROWS * CELL_H, font_px};
    const MwuiTheme *theme = mwui_theme_shared();
    static uint8_t *px[MWUI_SKIN_COUNT];
    MoTechImage skins[MWUI_SKIN_COUNT];
    memset(skins, 0, sizeof skins);
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)i);
        px[i] = calloc((size_t)spec->width * (size_t)spec->height, 4);
        if (!px[i])
            abort();
        skins[i] = (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height, px[i]};
    }
    static uint8_t rock_px[4], inset_px[4];
    const MoTechImage art[UI_ART_COUNT] = {{1, 1, rock_px}, {1, 1, inset_px}};
    UI_FontMetrics metrics;
    ui_test_metrics_fill(&metrics, CELL_W, CELL_H);
    const MoTechImage *const banks[UI_TEST_FONT_BANKS] = {&atlas, &atlas, &atlas};
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &assets) == MOTECH_OK, "assets");

    static const MwuiNode rows[] = {{.kind = MWUI_BUTTON, .id = 4, .text_key = "back"}};
    static const MwuiNode root = {.kind = MWUI_PANEL, .id = 1, .min_w = 200, MWUI_CHILDREN(rows)};
    const UI_Scene scene = {.root = &root, .theme = theme, .type = &UI_SCREEN_MENU, .design_w = theme->design_w, .design_h = theme->design_h,
                            .focus_id = 4, .text = scene_words, .backdrop = UI_BACKDROP_BLACK};
    UI_SceneClearAll();
    Test_Check(UI_SceneSet(UI_LAYER_MENU, &scene), "a menu screen sets");
    for (int i = 0; i < STEPS_IN; ++i)
        UI_SceneStep(MENU_STEP, nullptr);

    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    MoTechConsole *console = motech_console_create(cvars);
    Test_Check(console != nullptr, "a console");
    motech_console_set_open(console, true);
    motech_console_print(console, "HELLO");

    static Ordered rec;
    const MoTechRendererApi api = {&rec, ok_begin, ok_clear, ok_view, ok_cam, order_quad,
                                   order_slice, ok_mesh, ok_end, ok_read, ok_reload};
    const float w = 1280.0f, h = 720.0f;

    rec.count = 0;
    UI_FadeReset();
    UI_FadeBuilt(77);
    UI_FadePhaseSet(1.0);
    Test_Check(UI_SceneEmit(assets, &api, w, h) == MOTECH_OK, "the scene draws");
    const int scene_draws = rec.count;
    Test_Check(scene_draws > 0, "the menu screen draws quads");

    rec.count = 0;
    UI_ProgressOverlaySet(true, 0.5f, "LOADING");
    Test_Check(UI_FrameEmit(assets, &api, console, w, h, 240.0f) == MOTECH_OK, "the frame draws");
    UI_ProgressOverlaySet(false, 0.0f, nullptr);
    Test_Check(rec.count > scene_draws + 2 && rec.count < MAX_DRAWS, "the frame holds the scene, the veil, the bar and the console");
    int veils = 0;
    int veil_at_index = -1;
    for (int i = 0; i < rec.count; i++) {
        if (is_veil(&rec.draw[i], w, h)) {
            veils++;
            veil_at_index = i;
        }
    }
    Test_Check(veils == 1, "the frame draws one veil");
    Test_Check(veil_at_index == scene_draws, "the veil comes right after the last quad of the scene");
    Test_Check(rec.draw[veil_at_index + 1].kind == DRAW_QUAD && rec.draw[veil_at_index + 1].quad.color.a == 153 &&
                   !rec.draw[veil_at_index + 1].quad.image,
               "the startup bar overlay comes after the veil");
    int slices_after = 0;
    for (int i = veil_at_index + 1; i < rec.count; i++)
        slices_after += rec.draw[i].kind == DRAW_SLICE;
    Test_Check(slices_after == 1, "the console drawer is drawn after the veil");
    Test_Check(rec.draw[rec.count - 1].kind == DRAW_QUAD && rec.draw[rec.count - 1].quad.image == nullptr &&
                   rec.draw[rec.count - 2].kind == DRAW_QUAD && rec.draw[rec.count - 2].quad.image != nullptr,
               "the prompt of the console and the caret over it are the last things the frame draws");

    motech_console_destroy(console);
    motech_cvar_registry_destroy(cvars);
    UI_SceneClearAll();
    UI_AssetsFree(assets);
    for (int i = 0; i < MWUI_SKIN_COUNT; i++)
        free(px[i]);
}

/**
 * Runs the boot fade checks.
 * @return 0 when every check passes
 */
int main(void)
{
    check_alpha_math();
    check_cut_step();
    check_fade_in_at_full_rate();
    check_veil_covers_any_aspect();
    check_reset_and_first_frame();
    check_veil_sizes();
    check_fade_at_every_rate();
    check_frame_order();
    return 0;
}
