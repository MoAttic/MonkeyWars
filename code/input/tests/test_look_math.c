/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The raw mouse look path: the MoTech look that the counts turn, the linear angle of a count, and the per player look state
 * of in_look.c over a built frame that is not interpolated. Every expected value is computed from the counts, never
 * looked up. */
#include "input/in_look.h"
#include "input/in_look_host.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include "qcommon/com_format.h"
#include "test_check.h"
#include "test_matrix.h"

#define NEAR(a, b) (fabs((double)(a) - (double)(b)) < 1e-9)
#define DEG(x) ((x) * 0.017453292519943295)

/* Every read takes its counts for good, also in a tick that cannot turn the view. The pictures and the read after it have the
 * counts since and no more. */
static void a_read_takes_its_counts_for_good(void)
{
    const double unit = DEG(IN_LOOK_MOUSE_DEGREES_PER_UNIT);
    Test_Check(IN_LookScheme(0, 2), "scheme 2 for player 0");
    IN_LookClear(0);
    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){12.0, 3.0});
    const IN_ModernInput blocked = IN_ModernInputRead(0);
    Test_Check(NEAR(blocked.turn.x, 12.0 * unit) && NEAR(blocked.turn.y, -3.0 * unit), "right and down for the counts");
    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){1.0, 1.0});
    const NativeMouseLook late = IN_LookLateOffset(0);
    Test_Check(NEAR(late.x, unit) && NEAR(late.y, -unit), "a picture shows the counts since the blocked tick");
    const IN_ModernInput freed = IN_ModernInputRead(0);
    Test_Check(NEAR(freed.turn.x, unit) && NEAR(freed.turn.y, -unit), "the freed tick turns by those counts alone");
    const IN_ModernInput after = IN_ModernInputRead(0);
    Test_Check(after.turn.x == 0.0 && after.turn.y == 0.0, "and they are taken once");
    /* The look holds no range of its own: more than half a turn up is all there for the view to stop. */
    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){-20000.0, -20000.0});
    const IN_ModernInput flick = IN_ModernInputRead(0);
    Test_Check(NEAR(flick.turn.x, -20000.0 * unit) && NEAR(flick.turn.y, 20000.0 * unit), "a flick arrives whole");
}

/* A steady turn of one mouse count a millisecond, run the way the game runs on a fake microsecond clock: the pads are
 * read every 60 Hz step, every second step builds a frame that reads the mouse, and a picture is drawn at the display
 * rate. The built frame is not interpolated, so the camera of a picture is the built turn plus the late offset. It must
 * equal the turn sampled so far on every picture: a lag, an overshoot or a step back all differ from it. */
static int camera_follows_the_mouse(const TestMatrixRate *rate, void *user)
{
    (void)user;
    const long mouse_us = 1000, run_us = 500000;
    const double count = DEG(IN_LOOK_MOUSE_DEGREES_PER_UNIT);
    double moved = 0.0, sampled = 0.0, built = 0.0, worst = 0.0;
    long mice = 0, steps = 0, pictures = 0;
    Test_Check(IN_LookScheme(0, 2), "scheme 2 for player 0");
    IN_LookClear(0);
    for (long us = 0; us <= run_us;) {
        const long next_mouse = (mice + 1) * mouse_us;
        const long next_step = (long)((steps + 1) * INT64_C(1000000) / 60);
        const long next_picture = (long)(pictures * INT64_C(1000000) / rate->hz);
        if (us == next_mouse) {
            moved += 1.0;
            mice++;
        }
        if (us == next_step) {
            IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){moved, 0.0});
            sampled += moved;
            moved = 0.0;
            if (++steps % 2 == 0)
                built += IN_ModernInputRead(0).turn.x;
        }
        if (us == next_picture) {
            const double camera = built + IN_LookLateOffset(0).x;
            const double err = fabs(camera - sampled * count);
            if (err > worst)
                worst = err;
            pictures++;
        }
        const long mouse = (mice + 1) * mouse_us;
        const long step = (long)((steps + 1) * INT64_C(1000000) / 60);
        const long picture = (long)(pictures * INT64_C(1000000) / rate->hz);
        us = mouse < step ? mouse : step;
        us = picture < us ? picture : us;
    }
    char note[96];
    Com_Text(note, sizeof note, "%s: every picture shows the sampled turn, off by %.12f", rate->label, worst);
    Test_Check(worst < 1e-9, note);
    return 0;
}

static void the_camera_neither_overshoots_nor_steps_back(void)
{
    Test_Check(TestMatrix_EachRate(camera_follows_the_mouse, NULL) == 0, "every rate of the matrix passed");
}

/* A count of units turns the view in a straight line: the angle of n counts is n times the angle of one, at any size. */
static void the_angle_of_a_count_is_linear(void)
{
    const double unit = DEG(IN_LOOK_MOUSE_DEGREES_PER_UNIT);
    const double counts[] = {1.0, 0.25, 7.0, 123.5, 6000.0, 1e-3};
    for (unsigned i = 0; i < sizeof counts / sizeof *counts; ++i) {
        const NativeMouseLook turn = IN_LookMouseAngles((NativeMouseLook){counts[i], counts[i]});
        Test_Check(NEAR(turn.x, counts[i] * unit), "yaw is the count times the angle of one count");
        Test_Check(NEAR(turn.y, -counts[i] * unit), "pitch is up for a count up, the same angle");
    }
    const NativeMouseLook bad = IN_LookMouseAngles((NativeMouseLook){NAN, 1.0});
    Test_Check(bad.x == 0.0 && bad.y == 0.0, "a count that is not finite turns nothing");
    Test_Check(IN_TurnSpringScaleNow() == 1.0f, "no turn damping reaches the marker spring");
}

static void state_hands_the_picture_the_count_before_the_tick(void)
{
    Test_Check(IN_LookScheme(0, 2), "scheme 2 for player 0");
    IN_LookClear(0);
    NativeMouseLook late = IN_LookLateOffset(0);
    Test_Check(late.x == 0.0 && late.y == 0.0, "no motion, no late offset");
    /* 40 counts right and 20 up at sensitivity scale 1. y is down on the screen, so up is a negative count. */
    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){40.0, -20.0});
    late = IN_LookLateOffset(0);
    Test_Check(NEAR(late.x, 40.0 * DEG(IN_LOOK_MOUSE_DEGREES_PER_UNIT)) &&
                   NEAR(late.y, 20.0 * DEG(IN_LOOK_MOUSE_DEGREES_PER_UNIT)),
               "the picture turns right and up for a mouse moved right and up, before any game tick");
    /* The game tick reads the same counts, then the pictures start from its pose. */
    const IN_ModernInput tick = IN_ModernInputRead(0);
    Test_Check(NEAR(tick.mouse.x, 40.0) && NEAR(tick.mouse.y, -20.0), "the tick step still holds the whole delta");
    Test_Check(NEAR(tick.turn.x, 40.0 * DEG(IN_LOOK_MOUSE_DEGREES_PER_UNIT)) &&
                   NEAR(tick.turn.y, 20.0 * DEG(IN_LOOK_MOUSE_DEGREES_PER_UNIT)),
               "the tick step turns the view by the same angle the picture showed");
    late = IN_LookLateOffset(0);
    Test_Check(late.x == 0.0 && late.y == 0.0, "after the tick the late offset is zero, so a turn is never doubled");
}

/* One second of a steady glide at a matrix rate: every frame's counts reach the late latch and the tick step, and the turn
 * the pictures show plus the turn of the ticks adds up to the count times the angle of one, with no loss at 37 Hz and 984 Hz. */
static int one_rate_flows(const TestMatrixRate *rate, void *user)
{
    (void)user;
    IN_LookClear(0);
    const double dt = TestMatrix_FrameSeconds(rate);
    const double per_frame = 900.0 * dt;
    double sent = 0.0, stepped = 0.0;
    for (unsigned i = 0; i < rate->hz; ++i) {
        IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){per_frame, -per_frame * 0.5});
        sent += per_frame;
        const NativeMouseLook late = IN_LookLateOffset(0);
        Test_Check(late.x > 0.0 && late.y > 0.0, "every frame with motion shows an offset before the tick");
        if (i % 2) {
            const IN_ModernInput tick = IN_ModernInputRead(0);
            stepped += tick.mouse.x;
        }
    }
    const IN_ModernInput rest = IN_ModernInputRead(0);
    stepped += rest.mouse.x;
    Test_Check(NEAR(stepped, sent), rate->label);
    Test_Check(NEAR(IN_LookMouseAngles((NativeMouseLook){stepped, 0}).x, sent * DEG(IN_LOOK_MOUSE_DEGREES_PER_UNIT)),
               "the counts of a second turn the view by their angle at every rate");
    return 0;
}

static void counts_flow_linearly_at_every_rate(void)
{
    Test_Check(TestMatrix_EachRate(one_rate_flows, NULL) == 0, "every rate of the matrix passed");
}

/* A stun of five seconds reads the mouse in every tick and turns by none of it. Whatever it lasted, the pictures hold still,
 * and the first free tick has the counts since the last read. */
static void a_long_block_leaves_nothing_behind(void)
{
    enum { BLOCKED_TICKS = 300 };
    const IN_Stick still = {0};
    IN_LookClear(0);
    for (int tick = 0; tick < BLOCKED_TICKS; ++tick) {
        IN_ModernInputSample(0, still, still, (NativeMouseLook){12.0, 3.0});
        const IN_ModernInput blocked = IN_ModernInputRead(0);
        Test_Check(NEAR(blocked.mouse.x, 12.0) && NEAR(blocked.mouse.y, 3.0), "a blocked tick reads its own counts alone");
        IN_LookFrameBuilt();
        IN_LookWaiting(0, (NativeMouseLook){4.0, 4.0});
        const NativeMouseLook late = IN_LookLateOffset(0);
        Test_Check(late.x == 0.0 && late.y == 0.0, "the pictures of a blocked view hold still");
    }
    IN_ModernInputSample(0, still, still, (NativeMouseLook){1.0, 1.0});
    const IN_ModernInput freed = IN_ModernInputRead(0);
    Test_Check(NEAR(freed.mouse.x, 1.0) && NEAR(freed.mouse.y, 1.0), "the freed tick has the counts since the last read");
    const IN_ModernInput after = IN_ModernInputRead(0);
    Test_Check(after.mouse.x == 0.0 && after.mouse.y == 0.0, "and they are taken once");
}

/* A frame built with no view that read the mouse drops what the mouse moved, in the picture and in the next read. A frame
 * whose view read it keeps the counts that came after the read. */
static void a_frame_no_view_read_drops_the_counts(void)
{
    const IN_Stick still = {0};
    IN_LookClear(0);
    IN_LookFrameBuilt();
    IN_ModernInputSample(0, still, still, (NativeMouseLook){-5120.0, -2400.0});
    NativeMouseLook late = IN_LookLateOffset(0);
    Test_Check(late.x == 0.0 && late.y == 0.0, "a frame whose view took no mouse does not turn");
    IN_LookFrameBuilt();
    late = IN_LookLateOffset(0);
    Test_Check(late.x == 0.0 && late.y == 0.0, "no view read them, so no picture turns");
    const IN_ModernInput first = IN_ModernInputRead(0);
    Test_Check(first.mouse.x == 0.0 && first.mouse.y == 0.0, "and the first view does not start with a turn");

    IN_ModernInputSample(0, still, still, (NativeMouseLook){7.0, 0.0});
    IN_LookViewTurned(0, (IN_LookRoom){.yaw = true, .share = 1.0, .down = 1.0, .up = 1.0});
    IN_LookFrameBuilt();
    Test_Check(NEAR(IN_LookLateOffset(0).x, 7.0 * DEG(IN_LOOK_MOUSE_DEGREES_PER_UNIT)), "counts after the read stay on the picture");
    Test_Check(NEAR(IN_ModernInputRead(0).mouse.x, 7.0), "and turn the next read");
    IN_LookFrameBuilt();
    Test_Check(IN_ModernInputRead(0).mouse.x == 0.0, "which takes them for good");
}

/* The counts polled since the last tick turn the picture at once. Each poll replaces the one before, and the tick that takes
 * them leaves the picture where it is. */
static void waiting_counts_turn_the_picture(void)
{
    const IN_Stick still = {0};
    const double unit = DEG(IN_LOOK_MOUSE_DEGREES_PER_UNIT);
    IN_LookClear(0);
    IN_LookWaiting(0, (NativeMouseLook){2.0, 0.0});
    IN_LookWaiting(0, (NativeMouseLook){3.0, -1.0});
    NativeMouseLook late = IN_LookLateOffset(0);
    Test_Check(NEAR(late.x, 3.0 * unit) && NEAR(late.y, unit), "the newest poll is on the picture before any tick");
    IN_ModernInputSample(0, still, still, (NativeMouseLook){3.0, -1.0});
    late = IN_LookLateOffset(0);
    Test_Check(NEAR(late.x, 3.0 * unit) && NEAR(late.y, unit), "the tick that takes them turns nothing twice");
    IN_LookWaiting(0, (NativeMouseLook){NAN, 0.0});
    IN_LookWaiting(-1, (NativeMouseLook){1.0, 1.0});
    IN_LookWaiting(99, (NativeMouseLook){1.0, 1.0});
    Test_Check(NEAR(IN_LookLateOffset(0).x, 3.0 * unit), "a bad count or player changes nothing");
}

/* A picture never turns farther than the view it stands for, or the next built frame would take the rest back. */
static void a_picture_keeps_to_the_room_of_the_view(void)
{
    const double unit = DEG(IN_LOOK_MOUSE_DEGREES_PER_UNIT);
    IN_LookClear(0);
    (void)IN_ModernInputRead(0);
    IN_LookViewTurned(0, (IN_LookRoom){.yaw = true, .share = 1.0, .down = 2.0 * unit, .up = 0.0});
    IN_LookViewTurned(0, (IN_LookRoom){.yaw = false, .share = 1.0, .down = NAN, .up = 9.0});
    IN_LookViewTurned(0, (IN_LookRoom){.yaw = false, .down = 9.0, .up = 9.0});
    IN_LookViewTurned(0, (IN_LookRoom){.yaw = false, .share = 1.5, .down = 9.0, .up = 9.0});
    IN_LookViewTurned(-1, (IN_LookRoom){0});
    IN_LookViewTurned(99, (IN_LookRoom){0});
    IN_LookFrameBuilt();
    IN_LookWaiting(0, (NativeMouseLook){5.0, -5.0});
    NativeMouseLook late = IN_LookLateOffset(0);
    Test_Check(NEAR(late.x, 5.0 * unit) && late.y == 0.0, "no turn up past the end of the range");
    IN_LookWaiting(0, (NativeMouseLook){5.0, 5.0});
    Test_Check(NEAR(IN_LookLateOffset(0).y, -2.0 * unit), "down as far as there is room");

    (void)IN_ModernInputRead(0);
    IN_LookViewTurned(0, (IN_LookRoom){.yaw = false, .share = 1.0, .down = 1.0, .up = 1.0});
    IN_LookFrameBuilt();
    late = IN_LookLateOffset(0);
    Test_Check(late.x == 0.0 && NEAR(late.y, -5.0 * unit), "a ride that holds the heading still looks up and down");

    (void)IN_ModernInputRead(0);
    IN_LookViewTurned(0, (IN_LookRoom){.yaw = true, .share = 0.25, .down = 1.0, .up = 1.0});
    IN_LookFrameBuilt();
    late = IN_LookLateOffset(0);
    Test_Check(NEAR(late.x, 1.25 * unit) && NEAR(late.y, -1.25 * unit), "a sight takes its share of the turn");

    (void)IN_ModernInputRead(0);
    IN_LookFrameBuilt();
    late = IN_LookLateOffset(0);
    Test_Check(late.x == 0.0 && late.y == 0.0, "a view that took no mouse holds still");
}

int main(void)
{
    a_read_takes_its_counts_for_good();
    the_camera_neither_overshoots_nor_steps_back();
    the_angle_of_a_count_is_linear();
    state_hands_the_picture_the_count_before_the_tick();
    counts_flow_linearly_at_every_rate();
    a_long_block_leaves_nothing_behind();
    a_frame_no_view_read_drops_the_counts();
    waiting_counts_turn_the_picture();
    a_picture_keeps_to_the_room_of_the_view();
    return 0;
}
