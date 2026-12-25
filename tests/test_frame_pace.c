/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Full rate presentation without a 30 FPS cap and without a speedup. The engine runs the fixed 60 Hz step and renders at
 * the display rate. The game builds a frame every second step, and every render presents anyway: a render with no built
 * frame open repeats the last frame and draws the menus afresh at the phase of the build period. The rates and the
 * resolutions here are dynamic: standard ones beside odd ones (37 Hz, 984 Hz, 20000x10984, 1337x777, 419x1999), and
 * no table in the code under test knows any of them. */
#include "game/include/COMMON/FIXED_STEP.H"
#include "game/include/COMMON/HUD_FIT.H"
#include "test_check.h"
#include "test_matrix.h"

#include <math.h>
#include <stdio.h>

/** What a run of the engine loop did. */
typedef struct {
    unsigned renders;    /**< renders the display asked for */
    unsigned presents;   /**< renders that presented a picture */
    unsigned repeated;   /**< renders that repeated the last built frame */
    unsigned steps;      /**< simulation steps run */
    float units;         /**< game time units that passed */
    double worst_step;   /**< largest rise of the phase between two renders of one build period */
    bool phase_in_range; /**< every phase stood in 0 to 1 */
} Run;

/**
 * Runs the engine loop the way the host does: a render every 1 / render_hz of wall time, the fixed steps taken from an
 * exact accumulator, the alpha the accumulator leaves, then the render the game does.
 *
 * @param render_hz Render rate of the display.
 * @param seconds Length of the run in seconds.
 * @return What the run did.
 */
static Run run_loop(unsigned render_hz, unsigned seconds)
{
    unsigned owed = 0;
    uint32_t since = 0;
    bool have_frame = false;
    bool open = false; /* a built frame is open and not yet presented */
    double last_phase = -1.0;
    Run r = {0, 0, 0, 0, 0.0f, 0.0, true};
    for (unsigned i = 0; i < render_hz * seconds; i++) {
        bool built_here = false;
        for (owed += GAME_TICK_HZ; owed >= render_hz; owed -= render_hz) {
            r.steps++;
            if (!Game_StepFrame(&since))
                continue;
            r.units += GAME_FRAME_TIME_UNITS;
            open = true;
            have_frame = true;
            built_here = true;
        }
        const double phase = Game_FramePhase(since, (double)owed / (double)render_hz);
        if (!(phase >= 0.0 && phase <= 1.0))
            r.phase_in_range = false;
        r.renders++;
        if (open) {
            r.presents++;
            open = false;
        } else if (have_frame) {
            r.presents++;
            r.repeated++;
        }
        if (!built_here && last_phase >= 0.0 && phase - last_phase > r.worst_step)
            r.worst_step = phase - last_phase;
        last_phase = phase;
    }
    return r;
}

/**
 * Checks one render rate of the matrix against the fixed step.
 *
 * @param rate Render rate of the display.
 * @param user Unused.
 * @return Zero.
 */
static int check_render_rate(const TestMatrixRate *rate, void *user)
{
    (void)user;
    const unsigned seconds = 4;
    const Run r = run_loop(rate->hz, seconds);
    char what[160];
    /* every render after the first build presents: no cap at the rate frames are built */
    const unsigned first_build_renders = rate->hz / 30u + 1u;
    (void)snprintf(what, sizeof what, "%u Hz render presents every render", rate->hz);
    Test_Check(r.presents + first_build_renders >= r.renders && r.presents <= r.renders, what);
    /* the simulation runs at its own speed whatever the render rate: 60 steps and 15 units a second, exactly */
    (void)snprintf(what, sizeof what, "%u Hz render runs 240 steps in four seconds, got %u", rate->hz, r.steps);
    Test_Check(r.steps == GAME_TICK_HZ * seconds, what);
    (void)snprintf(what, sizeof what, "%u Hz render passes 15 units a second, got %.2f", rate->hz, (double)r.units);
    Test_Check(r.units == (float)(GAME_TIME_UNITS_PER_SECOND * seconds), what);
    (void)snprintf(what, sizeof what, "%u Hz render stands in phase 0 to 1", rate->hz);
    Test_Check(r.phase_in_range, what);
    /* a render at any rate moves the phase no faster than wall time does */
    const double allowed = 60.0 / 2.0 / (double)rate->hz + 1e-9;
    (void)snprintf(what, sizeof what, "%u Hz render phase rises %.4f at most %.4f", rate->hz, r.worst_step, allowed);
    Test_Check(r.worst_step <= allowed, what);
    /* a render faster than the builds repeats frames and a render slower never repeats */
    (void)snprintf(what, sizeof what, "%u Hz render repeats only when it outruns the builds", rate->hz);
    Test_Check(rate->hz > 30u ? r.repeated > 0u : r.repeated == 0u, what);
    return 0;
}

/**
 * Checks the contain fit of a picture in a target stays inside it for one resolution.
 *
 * @param size Target size.
 * @param user Unused.
 * @return Zero.
 */
static int check_fit(const TestMatrixSize *size, void *user)
{
    (void)user;
    const uint32_t width = size->width, height = size->height;
    HudFitFrame f;
    char what[96];
    Test_Check(Hud_FitContain(width, height, 640, 480, &f), "a fit solves");
    (void)snprintf(what, sizeof what, "%s fit stays inside the target", size->label);
    Test_Check(f.x >= 0.0f && f.y >= 0.0f && f.x + f.width <= (float)width + 1.0f && f.y + f.height <= (float)height + 1.0f,
               what);
    (void)snprintf(what, sizeof what, "%s fit keeps the 4:3 aspect", size->label);
    Test_Check(fabs((double)f.width * 480.0 - (double)f.height * 640.0) <= 1e-3 * (double)f.width * 480.0, what);
    return 0;
}

/**
 * Runs the frame pace checks.
 *
 * @return 0 when every check holds.
 */
int main(void)
{
    Test_Check(TestMatrix_EachRate(check_render_rate, nullptr) == 0, "every render rate keeps the pace");
    /* the layout of the picture holds at any shape */
    Test_Check(TestMatrix_EachSize(check_fit, nullptr) == 0, "every size fits");
    puts("frame_pace: ok");
    return 0;
}
