/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A player who walks and looks around at once, followed from the SDL events to the picture. A held key walks through
 * the real pad read, the mouse sweeps through the real Input plugin, every second tick of 60 Hz builds a frame through the
 * real view angle and camera update, and every picture is drawn by the real renderer. The camera of each picture is taken
 * apart into its eye and its heading, and both must move by even steps: the mouse and the walk are even, so any uneven step
 * is judder that the player sees. The clock is a counter, so each run is the same.
 */
#include "picture_host.h"

#include <SDL3/SDL_events.h>

#include "CAMERA/CAMERA_VIEW.H"
#include "COMMON/FIXED_STEP.H"
#include "in_look_host.h"
#include "in_pad.h"
#include "renderer/r_interp.h"
#include "renderer/r_model.h"

enum { SECONDS = 1, COUNTS_HZ = 1000, SETTLE_FRAMES = 3, OTHER = 77 };

/** What a full walk moves in one built frame, in world units. */
static constexpr double WALK = 15.0;
/** How far the wall beside the player stands, in world units. */
static constexpr double WALL = 400.0;

/** The steps of one run. */
typedef struct Steps {
    double eye_least, eye_most; /* how far the eye moved from one picture to the next */
    double yaw_least, yaw_most; /* how far the heading turned */
    double wall;                /* the most the speed of a point of the wall changed between two pictures, in pixels */
    double beside;              /* the most a fighter that walks along moved against the eye */
    double yaw_error;           /* the farthest the heading is from the counts sent */
} Steps;

static LevelActor body;

/** Records one triangle of the world, or of the fighter that walks along. */
static void draw(const float step[3]) {
    static const R_Vertex corners[3] = {{{0, 0, 0}, {1, 1, 1, 1}, {0, 0}}, {{1, 0, 0}, {1, 1, 1, 1}, {1, 0}},
                                        {{0, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
    static R_MaterialHandle plain = R_MATERIAL_NONE;
    if (plain == R_MATERIAL_NONE) {
        const R_MaterialSpec spec = R_MaterialDefault(R_TEXTURE_NONE);
        plain = R_RegisterMaterial(&spec);
    }
    R_ModelState state = {.zbuffer = true, .prim = {255, 255, 255, 255}};
    if (step)
        memcpy(state.step, step, sizeof state.step);
    EXPECT(R_RibbonDraw(corners, 3, plain, &state) == MOTECH_OK, "a triangle was refused");
}

static int sim_hz; /* the tick rate of the run */

/** The way of one tick. The player walks as fast at any tick rate: WALK in a thirtieth of a second. */
static double walk(void) { return WALK * 30.0 / sim_hz; }

/** One tick: it takes the mouse and the walk, updates the camera and builds a frame. */
static void tick(void) {
    IN_PadFrame pad;
    EXPECT(IN_PadRead(0, &pad) == MOTECH_OK, "the pad was not read");
    ViewTuning tuning = k_tuning;
    R_InterpGlobalBeginTick();
    IN_LookStage(0, IN_ModernInputRead(0).turn, (NativeMouseLook){0});
    view_pass_look(0);
    Player_UpdateViewAngles(&view_players[0], &body, &tuning, g_frameElapsedTime);
    /* The way is the same whatever the heading, so an uneven eye is never the turn's doing. */
    EXPECT(pad.stick_y == 80, "the held key walks at %d of 80", pad.stick_y);
    body.position0.x += (f32)(0.6 * walk() * pad.stick_y / 80.0);
    body.position0.z -= (f32)(0.8 * walk() * pad.stick_y / 80.0);
    Player_UpdatePlayerCamera(&view_players[0], &body);
    const float place[3] = {body.position0.x, body.position0.y, body.position0.z};
    float step[3];
    R_InterpGlobalRecordPlace(OTHER, 0, place);
    (void)R_InterpGlobalStep(OTHER, step);
    EXPECT(R_FrameBegin(WIDTH, HEIGHT) == MOTECH_OK, "no frame was built");
    Camera_WorldViewSet(0, &view_cams[0]);
    draw(nullptr);
    draw(step);
    IN_LookFrameBuilt();
}

/** The point a camera stands at: the one with no clip x, y and w. */
static void eye_of(const float m[16], double eye[3]) {
    const double r[3][4] = {{m[0], m[4], m[8], m[12]}, {m[1], m[5], m[9], m[13]}, {m[3], m[7], m[11], m[15]}};
    double cross[3][3];
    for (size_t k = 0; k < 3; ++k) {
        const double *const a = r[(k + 1) % 3], *const b = r[(k + 2) % 3];
        for (size_t i = 0; i < 3; ++i)
            cross[k][i] = a[(i + 1) % 3] * b[(i + 2) % 3] - a[(i + 2) % 3] * b[(i + 1) % 3];
    }
    const double det = r[0][0] * cross[0][0] + r[0][1] * cross[0][1] + r[0][2] * cross[0][2];
    for (size_t i = 0; i < 3; ++i)
        eye[i] = -(cross[0][i] * r[0][3] + cross[1][i] * r[1][3] + cross[2][i] * r[2][3]) / det;
}

/** The heading of a level camera in radians, right is positive, from the row of clip w that points into the picture. */
static double heading_of(const float m[16]) {
    return atan2(-m[3], -m[11]);
}

/** Where a camera shows a point across the picture, in pixels from its middle. */
static double across(const float m[16], const double at[3]) {
    const double x = m[0] * at[0] + m[4] * at[1] + m[8] * at[2] + m[12];
    const double w = m[3] * at[0] + m[7] * at[1] + m[11] * at[2] + m[15];
    return x / w * WIDTH / 2.0;
}

static double apart(const double a[3], const double b[3]) {
    return sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
}

/** Puts the player far from the origin of the world, where a camera loses the most precision, with the walk key held. */
static void stand(void) {
    view_world(1, (ViewSurface){320, 240}, Game_StepUnits(1.0 / sim_hz));
    body = (LevelActor){0};
    body.position0 = (CVector3){6100.0f, 220.0f, -5300.0f};
    body.rotation.w = 1.0f;
    view_players[0].controlKind = 1;
    view_records[0].profileMode = 2;
    IN_LookClear(0);
    R_InterpGlobalReset();
    EXPECT(motech_cvar_set(motech_engine_cvars(view_engine), "in_mouseSensitivity", "10") == MOTECH_OK, "no sensitivity");
    InTest_Key(SDL_SCANCODE_W, true);
}

/**
 * Walks and sweeps the mouse for a second.
 * @param hz Picture rate.
 * @param glide True for pictures on the way between two frames, false for pictures at the newest frame, as they were when
 * the eye did not glide.
 * @param say True to print every picture of the first tenth of a second.
 */
static Steps run(int hz, bool glide, bool say) {
    const double count = IN_LOOK_MOUSE_DEGREES_PER_UNIT * IN_LOOK_RAD_PER_DEGREE;
    Steps steps = {.eye_least = INFINITY, .yaw_least = INFINITY};
    double last_eye[3] = {0}, last_yaw = 0.0, last_x = 0.0, last_speed = 0.0, wall[3] = {0};
    int64_t sent = 0, ticks = 0;
    bool open = false;
    stand();
    (void)InTest_Frame();
    const int first = hz * SETTLE_FRAMES / sim_hz;
    for (int picture = 0; picture <= first + hz * SECONDS; ++picture) {
        const int64_t us = picture * INT64_C(1000000) / hz;
        while ((sent + 1) * INT64_C(1000000) / COUNTS_HZ <= us) {
            const SDL_Event event = {.motion = {.type = SDL_EVENT_MOUSE_MOTION, .xrel = 1.0f}};
            IN_SdlEvent(&event);
            ++sent;
            if (sent % 7 == 0) /* a browser repeats a held key between the motion events */
                InTest_Key(SDL_SCANCODE_W, true);
        }
        (void)InTest_Frame();
        for (; ticks <= us * sim_hz / 1000000; ++ticks) {
            tick();
            open = true;
        }
        if (!open && !R_FrameReplayable())
            continue;
        if (!open)
            EXPECT(R_FrameReplay(WIDTH, HEIGHT) == MOTECH_OK, "no frame to show again");
        const double phase = fmin(fmax((double)us * sim_hz / 1e6 + 1.0 - (double)ticks, 0.0), 1.0);
        EXPECT(R_FramePhaseSet(glide ? phase : 1.0) == MOTECH_OK, "no phase %g", phase);
        NativeMouseLook late;
        if (IN_LookLatePrimary(&late))
            EXPECT(R_FrameLatch(late.x, late.y) == MOTECH_OK, "a turn was refused");
        EXPECT(R_RendererApi()->end_frame(nullptr) == MOTECH_OK, "no picture");
        open = false;

        double eye[3], other[3];
        eye_of(shown_passes[0], eye);
        eye_of(shown_passes[shown_count - 1], other);
        const double yaw = heading_of(shown_passes[0]);
        if (picture < first) {
            /* The wall stands ahead of where the player looks half way through the run. */
            const double middle = ((double)first / hz + SECONDS / 2.0) * COUNTS_HZ * count;
            const double ahead[3] = {eye[0] + 0.3 * WALK * 30.0, eye[1], eye[2] - 0.4 * WALK * 30.0};
            wall[0] = ahead[0] - WALL * sin(middle);
            wall[1] = ahead[1];
            wall[2] = ahead[2] - WALL * cos(middle);
        } else {
            const double x = across(shown_passes[0], wall);
            const double moved = apart(eye, last_eye), turned = yaw - last_yaw, speed = x - last_x;
            if (picture > first) {
                steps.eye_least = fmin(steps.eye_least, moved);
                steps.eye_most = fmax(steps.eye_most, moved);
                steps.yaw_least = fmin(steps.yaw_least, turned);
                steps.yaw_most = fmax(steps.yaw_most, turned);
                if (say && picture <= first + hz / 10)
                    (void)printf("  picture %3d: eye %+8.4f units, yaw %+9.6f radians, wall %+8.3f pixels\n", picture - first,
                                 moved, turned, speed);
            }
            if (picture > first + 1)
                steps.wall = fmax(steps.wall, fabs(speed - last_speed));
            /* The pass of the fighter is built at the same eye as the world. While both walk alike it never leaves the eye, so
             * its camera stands where the frame was built, whatever the phase. */
            const double built[3] = {view_cams[0].position.x, view_cams[0].position.y, view_cams[0].position.z};
            steps.beside = fmax(steps.beside, apart(other, built));
            steps.yaw_error = fmax(steps.yaw_error, fabs(yaw - (double)sent * count));
            last_speed = speed;
            last_x = x;
        }
        memcpy(last_eye, eye, sizeof last_eye);
        last_yaw = yaw;
    }
    InTest_Key(SDL_SCANCODE_W, false);
    (void)InTest_Frame();
    /* The counts of the last pictures wait for a tick. One takes them, so the next run starts with none. */
    IN_PadFrame rest;
    EXPECT(IN_PadRead(0, &rest) == MOTECH_OK && rest.stick_y == 0, "the walk goes on with the key up");
    return steps;
}

static void say_steps(const char *name, int hz, const Steps *steps) {
    (void)printf("%s at %d Hz: eye %.4f to %.4f units a picture, yaw %.6f to %.6f radians, the wall jerks %.3f pixels, a "
                 "fighter alongside leaves by %.4f units, yaw off by %.8f\n",
                 name, hz, steps->eye_least, steps->eye_most, steps->yaw_least, steps->yaw_most, steps->wall, steps->beside,
                 steps->yaw_error);
}

/** The eye and the heading move by even steps in every picture while the player walks and turns. */
static void test_walk_and_look(int ticks_a_second) {
    static const int rates[] = {60, 120, 144, 240};
    sim_hz = ticks_a_second;
    for (size_t r = 0; r < sizeof rates / sizeof *rates; ++r) {
        const int hz = rates[r];
        if (hz <= sim_hz)
            continue; /* a picture for each tick or fewer has no way between two frames to show */
        const Steps newest = run(hz, false, hz == 144), glide = run(hz, true, hz == 144);
        const double even = WALK * 30.0 / hz;
        say_steps("at the newest frame", hz, &newest);
        say_steps("on the way", hz, &glide);
        /* The measure sees the judder: at the newest frame the eye stands still and then jumps by a whole frame. */
        EXPECT(newest.eye_least < 0.01 && fabs(newest.eye_most - walk()) < 0.02, "the measure misses the jump of the eye");
        EXPECT(fabs(glide.eye_least - even) < 0.02 && fabs(glide.eye_most - even) < 0.02,
               "the eye moves %g to %g units a picture at %d Hz and not %g", glide.eye_least, glide.eye_most, hz, even);
        /* A picture holds whole counts, so its turn is off by one count at the most. */
        EXPECT(glide.yaw_most - glide.yaw_least < 1.1 * IN_LOOK_MOUSE_DEGREES_PER_UNIT * IN_LOOK_RAD_PER_DEGREE,
               "the heading turns by %g to %g radians a picture at %d Hz", glide.yaw_least, glide.yaw_most, hz);
        EXPECT(glide.yaw_error < 1e-4, "the heading is %g radians off the counts at %d Hz", glide.yaw_error, hz);
        EXPECT(glide.wall < newest.wall / 4.0, "a wall jerks %g pixels at %d Hz, %g before", glide.wall, hz, newest.wall);
        EXPECT(glide.beside < 0.02, "a fighter that walks along leaves the eye by %g units at %d Hz", glide.beside, hz);
    }
}

/** A player that is placed anew does not glide there, and one that stops glides no more. */
static void test_cut_and_stop(void) {
    float step[3];
    const uint64_t camera = (uint64_t)(uintptr_t)&view_cams[0];
    stand();
    R_InterpGlobalBeginTick();
    Player_UpdatePlayerCamera(&view_players[0], &body);
    EXPECT(!R_InterpGlobalStep(camera, step), "a first frame has no step");
    body.position0.x += 10.0f;
    R_InterpGlobalBeginTick();
    Player_UpdatePlayerCamera(&view_players[0], &body);
    EXPECT(R_InterpGlobalStep(camera, step) && close_to(step[0], 10.0f, 0.01f) && step[1] == 0.0f && step[2] == 0.0f,
           "a walk of 10 units gives a step of %g, %g, %g", step[0], step[1], step[2]);
    R_InterpGlobalBeginTick();
    EXPECT(!R_InterpGlobalStep(camera, step) && step[0] == 0.0f, "a camera that is not updated steps again");
    Player_UpdatePlayerCamera(&view_players[0], &body);
    EXPECT(!R_InterpGlobalStep(camera, step), "a player that stands still steps");
    body.position0.x += 500.0f;
    R_InterpGlobalCutOwner(camera);
    R_InterpGlobalBeginTick();
    Player_UpdatePlayerCamera(&view_players[0], &body);
    EXPECT(!R_InterpGlobalStep(camera, step), "a player at a new spawn glides there");
    InTest_Key(SDL_SCANCODE_W, false);
    (void)InTest_Frame();
}

int main(void) {
    picture_start();
    test_walk_and_look(30);
    test_walk_and_look(60);
    test_walk_and_look(120);
    test_cut_and_stop();
    return picture_finish("walk and look");
}
