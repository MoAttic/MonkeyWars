/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Full rate presentation without a 30 FPS cap and without a speedup. The engine runs fixed ticks and renders at the
 * display rate. The cartridge builds a frame every second retrace, and every render presents anyway: a render with no
 * built frame open repeats the last frame and draws the menus afresh at the phase of the build period. The rates and the
 * resolutions here are dynamic: standard ones beside odd ones (37 Hz, 984 Hz, 20000x10984, 1337x777, 419x1999), and
 * no table in the code under test knows any of them. */
#include "game/include/COMMON/FRAMETIMING_RATE.H"
#include "game/include/COMMON/HUD_FIT.H"
#include "test_check.h"

#include <math.h>
#include <stdio.h>

/** What a run of the engine loop did. */
typedef struct {
    unsigned renders;    /**< renders the display asked for */
    unsigned presents;   /**< renders that presented a picture */
    unsigned built;      /**< renders that presented a newly built frame */
    unsigned repeated;   /**< renders that repeated the last built frame */
    unsigned retraces;   /**< retraces the ticks added, the steps of everything the cartridge steps once a retrace */
    float units;         /**< game time units that passed */
    double worst_step;   /**< largest rise of the phase between two renders of one build period */
    bool phase_in_range; /**< every phase stood in 0 to 1 */
} Run;

/**
 * Runs the engine loop the way the host does: a render every 1 / render_hz of wall time, fixed ticks of 1 / tick_hz
 * taken from an accumulator, the alpha the accumulator leaves, then the render the game does.
 *
 * @param tick_hz Fixed tick rate of the engine.
 * @param render_hz Render rate of the display.
 * @param seconds Length of the run in seconds.
 * @return What the run did.
 */
static Run run_loop(unsigned tick_hz, double render_hz, unsigned seconds)
{
    const double dt = 1.0 / (double)tick_hz;
    const double span = Game_TickRetraceSpan(dt);
    double carry = 0.0;
    uint32_t h[4] = {0, 0, 0, 0};
    uint32_t frame_ticks = 0;
    uint32_t since = 0;
    bool have_frame = false;
    bool open = false; /* a built frame is open and not yet presented */
    double acc = 0.0;
    double last_phase = -1.0;
    Run r = {0, 0, 0, 0, 0, 0.0f, 0.0, true};
    const unsigned renders = (unsigned)llround(render_hz * (double)seconds);
    for (unsigned i = 0; i < renders; i++) {
        acc += 1.0 / render_hz;
        bool built_here = false;
        while (acc >= dt) {
            acc -= dt;
            const uint32_t per_tick = Game_TickRetraces(dt, &carry);
            r.retraces += per_tick;
            since += per_tick;
            if (per_tick == 0)
                continue;
            if (!Game_FrameDue(since, frame_ticks))
                continue;
            h[3] = h[2];
            h[2] = h[1];
            h[1] = h[0];
            h[0] = since;
            since = 0;
            frame_ticks = Game_FrameTimingTicks(h[0], h[1], h[2], h[3]);
            r.units += Game_FrameElapsedUnits(frame_ticks, 60.0f);
            open = true;
            have_frame = true;
            built_here = true;
        }
        const double alpha = acc / dt;
        const double phase = Game_FramePhase((double)since + carry, span, frame_ticks, alpha);
        if (!(phase >= 0.0 && phase <= 1.0))
            r.phase_in_range = false;
        r.renders++;
        if (open) {
            r.presents++;
            r.built++;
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
 * Checks one render rate against the 60 Hz engine tick.
 *
 * @param render_hz Render rate of the display.
 */
static void check_render_rate(double render_hz)
{
    const unsigned seconds = 4;
    const Run r = run_loop(60, render_hz, seconds);
    char what[160];
    /* every render after the first build presents: no cap at the rate frames are built */
    const unsigned first_build_renders = (unsigned)ceil(render_hz / 30.0) + 1;
    snprintf(what, sizeof what, "%.0f Hz render presents every render", render_hz);
    Test_Check(r.presents + first_build_renders >= r.renders && r.presents <= r.renders, what);
    snprintf(what, sizeof what, "%.0f Hz render presents above the thirty frame build rate", render_hz);
    Test_Check(render_hz < 37.0 || r.presents > 31 * seconds, what);
    /* the cartridge steps at its own speed whatever the render rate: 60 retraces and 15 units a second */
    snprintf(what, sizeof what, "%.0f Hz render runs the retraces at 1x", render_hz);
    Test_Check(r.retraces >= 60 * seconds - 2 && r.retraces <= 60 * seconds + 2, what);
    snprintf(what, sizeof what, "%.0f Hz render passes 15 units a second", render_hz);
    Test_Check(fabsf(r.units - 15.0f * (float)seconds) < 1.0f, what);
    snprintf(what, sizeof what, "%.0f Hz render stands in phase 0 to 1", render_hz);
    Test_Check(r.phase_in_range, what);
    /* a render at any rate moves the phase no faster than wall time does */
    const double allowed = 60.0 / 2.0 / render_hz + 1e-9;
    snprintf(what, sizeof what, "%.0f Hz render phase rises %.4f at most %.4f", render_hz, r.worst_step, allowed);
    Test_Check(r.worst_step <= allowed, what);
    /* a render faster than the builds repeats frames and a render slower never repeats */
    snprintf(what, sizeof what, "%.0f Hz render repeats only when it outruns the builds", render_hz);
    Test_Check(render_hz > 31.0 ? r.repeated > 0u : r.repeated <= r.renders / 10u, what);
}

/**
 * Checks the contain fit of a picture in a target stays inside it for any resolution.
 *
 * @param width Target width in pixels.
 * @param height Target height in pixels.
 */
static void check_fit(uint32_t width, uint32_t height)
{
    HudFitFrame f;
    char what[96];
    Test_Check(Hud_FitContain(width, height, 640, 480, &f), "a fit solves");
    snprintf(what, sizeof what, "%ux%u fit stays inside the target", (unsigned)width, (unsigned)height);
    Test_Check(f.x >= 0.0f && f.y >= 0.0f && f.x + f.width <= (float)width + 1.0f && f.y + f.height <= (float)height + 1.0f,
               what);
    snprintf(what, sizeof what, "%ux%u fit keeps the 4:3 aspect", (unsigned)width, (unsigned)height);
    Test_Check(fabs((double)f.width * 480.0 - (double)f.height * 640.0) <= 1e-3 * (double)f.width * 480.0, what);
}

/**
 * Runs the frame pace checks.
 *
 * @return 0 when every check holds.
 */
int main(void)
{
    /* the phase is the share of the build period a render stands at */
    Test_Check(Game_FramePhase(0, 1, 2, 0.0) == 0.0, "a build opens the period at phase 0");
    Test_Check(fabs(Game_FramePhase(0, 1, 2, 0.5) - 0.25) < 1e-12, "half a tick in is a quarter of a two retrace frame");
    Test_Check(fabs(Game_FramePhase(1, 1, 2, 1.0) - 1.0) < 1e-12, "the last tick before a build ends at phase 1");
    Test_Check(Game_FramePhase(50, 1, 2, 1.0) == 1.0, "the phase never passes 1");
    Test_Check(Game_FramePhase(0, 1, 2, NAN) == 0.0 && Game_FramePhase(0, 1, 2, -3.0) == 0.0, "a bad alpha counts as 0");
    Test_Check(fabs(Game_FramePhase(1, 1, 3, 0.5) - 0.5) < 1e-12, "a three retrace frame holds three retraces");

    /* the tick length gives its own retraces, from no table */
    double c = 0.0;
    Test_Check(Game_TickRetraces(1.0 / 60.0, &c) == 1 && Game_TickRetraces(1.0 / 30.0, &c) == 2, "60 and 30 Hz ticks");
    Test_Check(Game_TickRetraces(1.0 / 20.0, &c) == 3, "a 20 Hz tick is three retraces");
    Test_Check(Game_TickRetraces(0.0, &c) == 0 && Game_TickRetraces(-1.0, &c) == 0 && Game_TickRetraces(NAN, &c) == 0,
               "a tick of no length, a negative one or one that is no number passes no retraces");
    /* the ticks of one second pass exactly the retraces of one second at any rate, none rounded up to a whole one */
    const unsigned tick_rates[] = {20, 30, 37, 60, 61, 120, 240, 984, 10000};
    for (size_t i = 0; i < sizeof tick_rates / sizeof tick_rates[0]; i++) {
        const double dt = 1.0 / (double)tick_rates[i];
        double carry = 0.0;
        unsigned total = 0;
        for (unsigned t = 0; t < tick_rates[i] * 5u; t++)
            total += Game_TickRetraces(dt, &carry);
        char what[96];
        snprintf(what, sizeof what, "%u Hz ticks pass 300 retraces in five seconds, got %u", tick_rates[i], total);
        Test_Check(total >= 299 && total <= 300, what);
    }

    /* standard and odd render rates against the 60 Hz engine tick */
    const double rates[] = {30.0, 37.0, 60.0, 120.0, 240.0, 984.0};
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; i++)
        check_render_rate(rates[i]);

    /* a 30 Hz engine tick builds the same thirty frames and passes the same game time */
    const Run slow = run_loop(30, 144.0, 4);
    Test_Check(slow.retraces >= 4 * 60 - 2 && slow.retraces <= 4 * 60 + 2 && fabsf(slow.units - 60.0f) < 1.0f,
               "a 30 Hz tick runs at 1x too");
    Test_Check(slow.presents + 6 >= slow.renders, "a 144 Hz render over a 30 Hz tick presents every render");

    /* an engine tick at an odd or very high rate passes the same game time: no speedup, no cap, a phase in range */
    const unsigned engine_rates[] = {37, 120, 984};
    for (size_t i = 0; i < sizeof engine_rates / sizeof engine_rates[0]; i++) {
        const Run fast = run_loop(engine_rates[i], 144.0, 4);
        char what[128];
        snprintf(what, sizeof what, "a %u Hz tick runs the retraces at 1x, got %u", engine_rates[i], fast.retraces);
        Test_Check(fast.retraces >= 4 * 60 - 2 && fast.retraces <= 4 * 60 + 2, what);
        snprintf(what, sizeof what, "a %u Hz tick passes 15 units a second, got %.2f", engine_rates[i], (double)fast.units);
        /* a rate that is no divisor of 60 rounds each frame's hold to whole retraces, so the units drift by a tenth at most */
        Test_Check(fabsf(fast.units - 60.0f) < 6.0f, what);
        snprintf(what, sizeof what, "a %u Hz tick keeps the phase in 0 to 1 and presents every render", engine_rates[i]);
        Test_Check(fast.phase_in_range && fast.presents + 12 >= fast.renders, what);
    }

    /* the layout of the picture holds at any shape */
    const uint32_t sizes[][2] = {{320, 240},  {640, 480},   {1920, 1080}, {2560, 1440}, {3840, 2160}, {7680, 4320},
                                 {1337, 777}, {419, 1999},  {800, 1280},  {1080, 1080}, {3440, 1440}, {5120, 1440},
                                 {20000, 10984}};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++)
        check_fit(sizes[i][0], sizes[i][1]);
    puts("frame_pace: ok");
    return 0;
}
