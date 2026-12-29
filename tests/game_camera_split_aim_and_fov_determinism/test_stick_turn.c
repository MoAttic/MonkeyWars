/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A stick that turns the view, followed from the staged turn to the picture. A stick turns the view in ticks alone, so
 * a picture between two ticks must stand on the way between them. Each tick runs the real view angle and camera update and
 * builds a frame, and every picture is drawn by the real renderer at its phase with the late turn of the mouse on it. The clock
 * is a counter, so each run is the same. A watched bot turns its view in ticks alone as well, and in a split screen the mouse
 * of a person turns the view of that person and no other.
 */
#include "picture_host.h"

#include "CAMERA/CAMERA_VIEW.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/FIXED_STEP.H"
#include "in_look_host.h"
#include "qcommon/com_seat.h"
#include "renderer/r_interp.h"
#include "renderer/r_model.h"

enum { SECONDS = 1, SETTLE_TICKS = 3, PHASES = 8, SEATS = 2 };

/** How far a heading read back from a picture may be off, in radians: the camera is far from the origin in single floats. */
static constexpr double NEAR_ENOUGH = 1e-4;
/** A stick held at 160 degrees a second. */
static constexpr double RATE = 160.0 * IN_LOOK_RAD_PER_DEGREE;
/** All the way around, where a heading starts again. */
static constexpr double TURN = 360.0 * IN_LOOK_RAD_PER_DEGREE;
/** The angle of one unit of the mouse. */
static constexpr double UNIT = IN_LOOK_MOUSE_DEGREES_PER_UNIT * IN_LOOK_RAD_PER_DEGREE;

/** Where a view looks, in radians: right and up are positive. */
typedef struct Aim {
    double yaw, pitch;
} Aim;

static LevelActor bodies[SEATS];
static ViewTuning tuning;
static int seats;
static bool open; /* a built frame waits for its first picture */

static void draw(void) {
    static const R_Vertex corners[3] = {{{0, 0, 0}, {1, 1, 1, 1}, {0, 0}}, {{1, 0, 0}, {1, 1, 1, 1}, {1, 0}},
                                        {{0, 1, 0}, {1, 1, 1, 1}, {0, 1}}};
    static R_MaterialHandle plain = R_MATERIAL_NONE;
    if (plain == R_MATERIAL_NONE) {
        const R_MaterialSpec spec = R_MaterialDefault(R_TEXTURE_NONE);
        plain = R_RegisterMaterial(&spec);
    }
    const R_ModelState state = {.zbuffer = true, .prim = {255, 255, 255, 255}};
    EXPECT(R_RibbonDraw(corners, 3, plain, &state) == MOTECH_OK, "a triangle was refused");
}

/** Builds the frame of the cameras as they stand: the world of each seat, and for one seat a thing in its hand as well. */
static void build_frame(void) {
    if (open) { /* two ticks of one picture leave the newer frame */
        R_FramePacket dropped = {0};
        EXPECT(R_FrameEnd(&dropped) == MOTECH_OK, "the older frame does not end");
        R_FramePacketFree(&dropped);
    }
    EXPECT(R_FrameBegin(WIDTH, HEIGHT) == MOTECH_OK, "no frame was built");
    for (int seat = 0; seat < seats; ++seat) {
        Camera_WorldViewSet(Camera_PlayerOf(&view_cams[seat]), &view_cams[seat]);
        draw();
    }
    if (seats == 1) {
        R_ModelHeldSet(true);
        draw();
        R_ModelHeldSet(false);
    }
    open = true;
}

/** Puts the players far from the origin of the world with their views at rest. */
static void stand(int count, double sim_hz) {
    seats = count;
    view_world(count, (ViewSurface){320, 240}, Game_StepUnits(1.0 / sim_hz));
    tuning = k_tuning;
    R_InterpGlobalReset();
    for (int seat = 0; seat < count; ++seat) {
        bodies[seat] = (LevelActor){0};
        bodies[seat].position0 = (CVector3){6100.0f, 220.0f, -5300.0f};
        bodies[seat].rotation.w = 1.0f;
        view_players[seat].controlKind = 1;
        view_records[seat].profileMode = 2;
        EXPECT(IN_LookScheme(seat, 2) == 1, "no scheme for seat %d", seat);
        IN_LookClear(seat);
    }
}

/** One tick: each stick turns its view by the radians given, on top of the mouse units of the first seat. */
static void tick(const NativeMouseLook stick[SEATS], NativeMouseLook mouse) {
    R_InterpGlobalBeginTick();
    for (int seat = 0; seat < seats; ++seat) {
        IN_ModernInputSample(seat, (IN_Stick){0}, (IN_Stick){0}, seat == 0 ? mouse : (NativeMouseLook){0});
        const NativeMouseLook turn = IN_ModernInputRead(seat).turn;
        IN_LookStage(seat, (NativeMouseLook){turn.x + stick[seat].x, turn.y + stick[seat].y}, stick[seat]);
        view_pass_look(seat);
        Player_UpdateViewAngles(&view_players[seat], &bodies[seat], &tuning, g_frameElapsedTime);
        Player_UpdatePlayerCamera(&view_players[seat], &bodies[seat]);
    }
    build_frame();
    IN_LookFrameBuilt();
}

/** One tick of the first seat with its mouse at rest. */
static void tick_stick(double yaw, double pitch) {
    tick((const NativeMouseLook[SEATS]){{yaw, pitch}}, (NativeMouseLook){0});
}

/** Shows the frame up now at a phase and tells where a pass of it looks. */
static Aim picture(double phase, int pass) {
    if (!open)
        EXPECT(R_FrameReplay(WIDTH, HEIGHT) == MOTECH_OK, "no frame to show again");
    EXPECT(R_FramePhaseSet(phase) == MOTECH_OK, "no phase %g", phase);
    picture_latch();
    EXPECT(R_RendererApi()->end_frame(nullptr) == MOTECH_OK, "no picture");
    open = false;
    Aim aim;
    picture_middle(shown_passes[pass], &aim.yaw, &aim.pitch);
    return aim;
}

/** Every phase of the frame up now stands that much of the way from one aim to another, and a replay shows it again. */
static void expect_way(const char *name, Aim from, Aim to) {
    for (int i = 0; i <= 2 * PHASES; ++i) {
        const int at = i <= PHASES ? i : 2 * PHASES - i;
        const double phase = (double)at / PHASES;
        const Aim aim = picture(phase, 0);
        const double yaw = from.yaw + (to.yaw - from.yaw) * phase, pitch = from.pitch + (to.pitch - from.pitch) * phase;
        EXPECT(fabs(aim.yaw - yaw) < NEAR_ENOUGH && fabs(aim.pitch - pitch) < NEAR_ENOUGH,
               "%s: phase %g looks at %.6f, %.6f and not %.6f, %.6f", name, phase, aim.yaw, aim.pitch, yaw, pitch);
    }
}

/** The least and the most a picture turned against the one before, and the farthest from the even turn. */
typedef struct Steps {
    double least, most, error;
} Steps;

/** Holds the stick for a second. Pictures at the newest frame show the turn as it was before pictures stood on the way. */
static Steps hold(double picture_hz, double sim_hz, bool glide) {
    Steps steps = {.least = INFINITY, .most = -INFINITY};
    double last = 0.0;
    long ticks = 0;
    stand(1, sim_hz);
    const long first = lround(ceil(picture_hz * SETTLE_TICKS / sim_hz)), count = lround(picture_hz * SECONDS);
    for (long i = 0; i <= first + count; ++i) {
        const double at = (double)i / picture_hz * sim_hz + 1e-9; /* in ticks */
        for (; (double)ticks <= at; ++ticks)
            tick_stick(RATE / sim_hz, 0.0);
        const double phase = fmin(fmax(at + 1.0 - (double)ticks, 0.0), 1.0);
        const double yaw = picture(glide ? phase : 1.0, 0).yaw;
        if (i > first) {
            const double turned = remainder(yaw - last, TURN);
            steps.least = fmin(steps.least, turned);
            steps.most = fmax(steps.most, turned);
        }
        steps.error = fmax(steps.error, fabs(remainder(yaw - at * RATE / sim_hz, TURN)));
        last = yaw;
    }
    return steps;
}

/** A held stick turns every picture by the same angle, at the tick rate, beside it and above it. */
static void test_held_stick_turns_evenly(void) {
    static const double sims[] = {30.0, 60.0, 120.0}, rates[] = {59.94, 60.0, 75.0, 120.0, 144.0, 240.0};
    for (size_t s = 0; s < sizeof sims / sizeof *sims; ++s) {
        for (size_t r = 0; r < sizeof rates / sizeof *rates; ++r) {
            const Steps newest = hold(rates[r], sims[s], false), way = hold(rates[r], sims[s], true);
            const double even = RATE / rates[r];
            (void)printf("%g Hz over %g ticks: %.6f to %.6f radians a picture, %.6f to %.6f at the newest frame, even is %.6f\n",
                         rates[r], sims[s], way.least, way.most, newest.least, newest.most, even);
            EXPECT(fabs(way.least - even) < NEAR_ENOUGH && fabs(way.most - even) < NEAR_ENOUGH,
                   "%g Hz over %g ticks turns by %g to %g and not %g", rates[r], sims[s], way.least, way.most, even);
            EXPECT(way.error < NEAR_ENOUGH, "%g Hz over %g ticks is %g radians off", rates[r], sims[s], way.error);
            if (rates[r] > sims[s] * 1.1) /* the measure sees the stepping that the way takes out */
                EXPECT(fabs(newest.least) < NEAR_ENOUGH && newest.most > even * 1.1, "the measure misses the steps of the stick");
        }
    }
}

/** A stick thrown to the other side turns back from where the view stood, and no picture goes past either end. */
static void test_reversal(void) {
    stand(1, 60.0);
    tick_stick(0.0, 0.0);
    tick_stick(0.05, 0.03);
    expect_way("right and up", (Aim){0.0, 0.0}, (Aim){0.05, 0.03});
    tick_stick(-0.05, -0.04);
    expect_way("left and down", (Aim){0.05, 0.03}, (Aim){0.0, -0.01});
    tick_stick(0.02, 0.0);
    expect_way("right again", (Aim){0.0, -0.01}, (Aim){0.02, -0.01});
}

/** Every phase shows the frame bit for bit as it was built. */
static void expect_still(const char *name) {
    float built[SHOWN_PASSES][16];
    (void)picture(1.0, 0);
    memcpy(built, shown_passes, sizeof built);
    for (int i = 0; i <= PHASES; ++i) {
        (void)picture((double)i / PHASES, 0);
        for (int pass = 0; pass < SHOWN_PASSES; ++pass)
            for (int k = 0; k < 16; ++k)
                EXPECT(shown_passes[pass][k] == built[pass][k], "%s: pass %d moves at phase %d of %d", name, pass, i, PHASES);
    }
}

/** A stick at rest turns nothing, from the first tick after it is let go, and so does a view that is locked. */
static void test_rest(void) {
    stand(1, 60.0);
    tick_stick(0.0, 0.0);
    expect_still("a stick never touched");
    tick_stick(0.05, 0.02);
    (void)picture(0.5, 0);
    tick_stick(0.0, 0.0);
    expect_still("a stick let go");
    tick_stick(0.05, 0.02);
    view_players[0].locked = 1;
    tick_stick(0.05, 0.02);
    expect_still("a locked view");
    view_players[0].locked = 0;
}

/** What the hand holds stays where it is on screen while the world turns on the way. */
static void test_held_things_stay(void) {
    float built[16];
    stand(1, 60.0);
    tick_stick(0.0, 0.0);
    tick_stick(0.05, 0.0);
    (void)picture(1.0, 1);
    EXPECT(shown_count == 2, "%zu passes and not the world and the hand", shown_count);
    memcpy(built, shown_passes[1], sizeof built);
    (void)picture(0.25, 1);
    for (int k = 0; k < 16; ++k)
        EXPECT(shown_passes[1][k] == built[k], "a thing in the hand moves");
}

/** The mouse is whole in every picture, before the tick that takes it and after, and the stick goes its way beside it. */
static void test_mouse_beside_the_stick(void) {
    const NativeMouseLook right = {100.0, 0.0};
    const double mouse = right.x * UNIT;
    stand(1, 60.0);
    tick_stick(0.0, 0.0);
    IN_LookWaiting(0, right);
    expect_way("the mouse before its tick", (Aim){mouse, 0.0}, (Aim){mouse, 0.0});
    tick((const NativeMouseLook[SEATS]){{0}}, right);
    expect_way("the mouse alone", (Aim){mouse, 0.0}, (Aim){mouse, 0.0});
    expect_still("the mouse alone");
    tick((const NativeMouseLook[SEATS]){{0.04, 0.0}}, right);
    expect_way("both", (Aim){2.0 * mouse, 0.0}, (Aim){2.0 * mouse + 0.04, 0.0});
    IN_LookWaiting(0, right);
    expect_way("both and the counts since", (Aim){3.0 * mouse, 0.0}, (Aim){3.0 * mouse + 0.04, 0.0});
    tick((const NativeMouseLook[SEATS]){{-0.04, 0.0}}, right);
    expect_way("the stick against the mouse", (Aim){3.0 * mouse + 0.04, 0.0}, (Aim){3.0 * mouse, 0.0});
}

/** At the end of its range the view goes no farther than the end in any picture, whatever the stick and the mouse do. */
static void test_end_of_the_range(void) {
    const NativeMouseLook up = {0.0, -200.0};
    stand(1, 60.0);
    tuning.upScale = 0.5f;
    tuning.downScale = -0.5f;
    const double end = (double)(NATIVE_LOOK_STICK_FULL * IN_LOOK_LEGACY_DEGREES_PER_STICK_UNIT * IN_LOOK_RAD_PER_DEGREE_F) * 0.5;
    tick_stick(0.0, end - 0.02);
    tick_stick(0.0, 0.05);
    expect_way("up to the end", (Aim){0.0, end - 0.02}, (Aim){0.0, end});
    tick_stick(0.0, 0.05);
    expect_still("a push past the end");
    tick_stick(0.0, -0.03);
    IN_LookWaiting(0, up);
    for (int i = 0; i <= PHASES; ++i) {
        const double pitch = picture((double)i / PHASES, 0).pitch;
        EXPECT(pitch < end + NEAR_ENOUGH, "the picture looks up to %g past the end at %g", pitch, end);
    }
    tick((const NativeMouseLook[SEATS]){{0.0, 0.05}}, up);
    expect_still("the mouse at the end leaves the stick nothing");
}

/** In a split screen each view is on the way of its own stick. */
static void test_split_views(void) {
    static const NativeMouseLook rest[SEATS] = {{0}}, apart[SEATS] = {{0.05, 0.0}, {-0.03, 0.02}};
    stand(SEATS, 60.0);
    tick(rest, (NativeMouseLook){0});
    tick(apart, (NativeMouseLook){0});
    for (int i = 0; i <= PHASES; ++i) {
        const double phase = (double)i / PHASES;
        for (int seat = 0; seat < SEATS; ++seat) {
            const Aim aim = picture(phase, seat);
            EXPECT(fabs(aim.yaw - phase * apart[seat].x) < NEAR_ENOUGH && fabs(aim.pitch - phase * apart[seat].y) < NEAR_ENOUGH,
                   "seat %d looks at %g, %g at phase %g", seat, aim.yaw, aim.pitch, phase);
        }
    }
}

/** The layouts that ease the view after the stick are on the way as well. */
static void test_eased_layouts(void) {
    for (int mode = 0; mode < 2; ++mode) {
        stand(1, 60.0);
        view_records[0].profileMode = (s8)mode;
        view_records[0].pitchMode = 1;
        view_records[0].sensitivity = view_records[0].yawSensitivity = 128;
        for (int i = 0; i < 4; ++i) {
            const Aim from = {bodies[0].yaw, view_players[0].pitch};
            view_players[0].stick = i < 2 ? 0.5f : -0.5f;
            view_players[0].pitchInput = i < 2 ? -0.5f : 0.5f;
            R_InterpGlobalBeginTick();
            Player_UpdateViewAngles(&view_players[0], &bodies[0], &tuning, g_frameElapsedTime);
            Player_UpdatePlayerCamera(&view_players[0], &bodies[0]);
            build_frame();
            IN_LookFrameBuilt();
            const Aim to = {bodies[0].yaw, view_players[0].pitch};
            EXPECT(fabs(to.yaw - from.yaw) > 1e-3 && fabs(to.pitch - from.pitch) > 1e-3, "layout %d does not turn", mode);
            expect_way(mode == 0 ? "the first layout" : "the second layout", from, to);
        }
    }
}

enum { BOT = 1, UNWATCHED = COM_SEAT_MAX - SEATS };

static AiController brains[1 + UNWATCHED];
static SharedPlayer crowd[UNWATCHED]; /* bots with no view, before the watched one in the list of players */
static Shared_PlayerSettingsRecord crowd_records[UNWATCHED];
static struct ControllerProfile no_pad; /* the pad record of a bot, which is none of the pads of this machine */

/** Makes a player one the bot AI drives. */
static void drive(SharedPlayer *player, int brain) {
    brains[brain] = (AiController){0};
    player->controller = &no_pad;
    player->computerControlled = 1;
    player->aiController = &brains[brain];
}

/** A person in the first view and a watched bot in the second, whose seat lies past the person and the bots nobody watches. */
static void stand_with_bot(int unwatched) {
    stand(SEATS, 60.0);
    view_records[BOT].profileMode = 1;
    view_records[BOT].sensitivity = view_records[BOT].yawSensitivity = 128;
    drive(&view_players[BOT], 0);
    SharedPlayer *last = &view_players[0];
    for (int i = 0; i < unwatched; ++i) {
        crowd[i] = (SharedPlayer){.record = &crowd_records[i]};
        drive(&crowd[i], 1 + i);
        last->next = &crowd[i];
        last = &crowd[i];
    }
    last->next = &view_players[BOT];
    EXPECT(Camera_PlayerOf(&view_cams[BOT]) == 1 + unwatched, "the bot sits in seat %d and not %d",
           Camera_PlayerOf(&view_cams[BOT]), 1 + unwatched);
}

/** One tick of the pair. The bot decides on every second tick alone and its last command stands on the others. */
static void tick_pair(bool decides, float stick, NativeMouseLook mouse) {
    SharedPlayer *const bot = &view_players[BOT];
    R_InterpGlobalBeginTick();
    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, mouse);
    IN_LookStage(0, IN_ModernInputRead(0).turn, (NativeMouseLook){0});
    view_pass_look(0);
    if (decides) {
        bot->stick = stick;
        bot->pitchInput = -stick;
        Player_CommandPass(bot);
    } else {
        Player_CommandRepeat(bot);
    }
    for (int seat = 0; seat < SEATS; ++seat) {
        Player_UpdateViewAngles(&view_players[seat], &bodies[seat], &tuning, g_frameElapsedTime);
        Player_UpdatePlayerCamera(&view_players[seat], &bodies[seat]);
    }
    build_frame();
    IN_LookFrameBuilt();
}

/** The view of a watched bot is on the way of its own turn in every picture, and turns as far in a tick between two decisions
 * as in a tick with one, so the slower clock of the bot shows no step. */
static void test_watched_bot_turns_on_the_way(int unwatched) {
    double turned[4];
    stand_with_bot(unwatched);
    tick_pair(true, 0.0f, (NativeMouseLook){0});
    for (int i = 0; i < 4; ++i) {
        const Aim from = {bodies[BOT].yaw, view_players[BOT].pitch};
        tick_pair(i % 2 == 0, 0.5f, (NativeMouseLook){0});
        const Aim to = {bodies[BOT].yaw, view_players[BOT].pitch};
        turned[i] = to.yaw - from.yaw;
        EXPECT(turned[i] > 1e-3 && to.pitch - from.pitch > 1e-4, "tick %d turns the bot by %g and %g", i, turned[i],
               to.pitch - from.pitch);
        EXPECT(fabs(turned[i] - turned[0]) < 1e-5, "tick %d turns by %g and the first by %g", i, turned[i], turned[0]);
        for (int at = 0; at <= PHASES; at += PHASES / 2) {
            const double phase = (double)at / PHASES;
            const Aim aim = picture(phase, BOT), still = picture(phase, 0);
            EXPECT(fabs(aim.yaw - (from.yaw + turned[i] * phase)) < NEAR_ENOUGH &&
                       fabs(aim.pitch - (from.pitch + (to.pitch - from.pitch) * phase)) < NEAR_ENOUGH,
                   "at phase %g the bot looks at %g, %g", phase, aim.yaw, aim.pitch);
            EXPECT(fabs(still.yaw) < NEAR_ENOUGH && fabs(still.pitch) < NEAR_ENOUGH, "the bot turns the person to %g", still.yaw);
        }
    }
}

/** The mouse of the person turns the view of the person before the next tick, and never the view of the bot beside it. */
static void test_mouse_leaves_the_bot(int unwatched) {
    const NativeMouseLook right = {100.0, -40.0};
    stand_with_bot(unwatched);
    tick_pair(true, 0.0f, (NativeMouseLook){0});
    IN_LookWaiting(0, right);
    const Aim person = picture(1.0, 0), bot = picture(1.0, BOT);
    EXPECT(fabs(person.yaw - right.x * UNIT) < NEAR_ENOUGH && fabs(person.pitch + right.y * UNIT) < NEAR_ENOUGH,
           "the mouse turns its view to %g, %g", person.yaw, person.pitch);
    EXPECT(fabs(bot.yaw) < NEAR_ENOUGH && fabs(bot.pitch) < NEAR_ENOUGH, "the mouse pulls the bot to %g, %g", bot.yaw, bot.pitch);
}

/** Two people with a mouse each turn their own views in one picture. */
static void test_two_mice(void) {
    static const NativeMouseLook rest[SEATS] = {{0}}, counts[SEATS] = {{100.0, 0.0}, {-60.0, 0.0}};
    stand(SEATS, 60.0);
    tick(rest, (NativeMouseLook){0});
    for (int seat = 0; seat < SEATS; ++seat)
        IN_LookWaiting(seat, counts[seat]);
    for (int seat = 0; seat < SEATS; ++seat) {
        const Aim aim = picture(1.0, seat);
        EXPECT(fabs(aim.yaw - counts[seat].x * UNIT) < NEAR_ENOUGH, "seat %d looks at %g", seat, aim.yaw);
    }
}

int main(void) {
    picture_start();
    test_held_stick_turns_evenly();
    test_reversal();
    test_rest();
    test_held_things_stay();
    test_mouse_beside_the_stick();
    test_end_of_the_range();
    test_split_views();
    test_eased_layouts();
    for (int unwatched = 0; unwatched <= UNWATCHED; ++unwatched) { /* the bot in every seat but the first */
        test_watched_bot_turns_on_the_way(unwatched);
        test_mouse_leaves_the_bot(unwatched);
    }
    test_two_mice();
    return picture_finish("stick turn");
}
