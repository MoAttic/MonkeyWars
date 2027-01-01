/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The input of a player as a MoTech move command: what survives the command, how a press travels, what a repeat holds,
 * a bot that thinks on authored frames alone, and a recorded stream replayed. */
#include "COMMON/FIXED_STEP.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/VECTOR4F.H"
#include "PORT/PLAYER_COMMAND.H"
#include "qcommon/com_rng.h"
#include "test_check.h"

#include <math.h>
#include <motech/participant.h>
#include <stdint.h>
#include <string.h>

extern float g_frameElapsedTime;
extern void Nav_UpdateComputerPlayerStatus(AiController *brain);

enum : uint32_t { BUTTONS = 0xFFFFFu, TAPS = 0xFu, FIRE = 0x2000u };
enum { INPUTS = 10000, RECORDED = 600 };

/** The input fields a command carries. */
typedef struct {
    float axes[4];
    uint32_t held, pressed, taps;
} Input;

static SharedPlayer player;
static AiController brain;
static uint32_t state = 1u;
static int thinks;

static uint32_t draw(void) {
    state ^= state << 13u;
    state ^= state >> 17u;
    state ^= state << 5u;
    return state;
}

static float draw_axis(void) { return (float)(draw() % 2000001u) / 1000000.0f - 1.0f; }

static Input draw_input(void) {
    return (Input){{draw_axis(), draw_axis(), draw_axis(), draw_axis()}, draw(), draw(), draw()};
}

/** Writes the input fields as a pad does, with the two that no command carries. */
static void feed(Input input) {
    player.stick = input.axes[0];
    player.pitchInput = input.axes[1];
    player.strafe = input.axes[2];
    player.liftInput = input.axes[3];
    player.inputFlags = (s32)input.held;
    player.actionFlags = (s32)input.pressed;
    player.heldInput = (s32)input.taps;
    player.previousInput = player.buttonState = -1;
}

static Input fields(void) {
    return (Input){{player.stick, player.pitchInput, player.strafe, player.liftInput},
        (uint32_t)player.inputFlags, (uint32_t)player.actionFlags, (uint32_t)player.heldInput};
}

static bool same_input(const Input *a, const Input *b) {
    for (int i = 0; i < 4; ++i)
        if (a->axes[i] != b->axes[i])
            return false;
    return a->held == b->held && a->pressed == b->pressed && a->taps == b->taps;
}

static void start(void) {
    Com_RngReseed(7); /* a command is stamped with the step */
    Player_CommandReset();
    memset(&player, 0, sizeof player);
    memset(&brain, 0, sizeof brain);
}

static void round_trip(void) {
    start();
    for (int i = 0; i < INPUTS; ++i) {
        const Input input = draw_input();
        MoTechMoveCmd command, read;
        uint8_t bytes[MOTECH_MOVE_CMD_BYTES];

        feed(input);
        Player_CommandRead(&player, &command);
        motech_move_cmd_write(&command, bytes);
        Test_Check(motech_move_cmd_read(bytes, sizeof bytes, &read) == MOTECH_OK, "the bytes are a move command");
        memset(&player, 0, sizeof player);
        Player_CommandApply(&player, &read);
        const Input out = fields();
        Test_Check(out.held == (input.held & BUTTONS), "the held buttons survive");
        Test_Check(out.pressed == (input.pressed & BUTTONS), "the presses survive");
        Test_Check(out.taps == (input.taps & TAPS), "the double taps survive");
        for (int axis = 0; axis < 4; ++axis)
            Test_Check(fabsf(out.axes[axis] - input.axes[axis]) <= 1.0f / 32768.0f, "an axis is within a half step");
        Test_Check(player.previousInput == 0 && player.buttonState == 0, "nothing else is carried");
    }
}

/* A button that never shows as up still presses each time the pad says so. */
static void rapid_fire(void) {
    static const int rates[] = {30, 60, 120, 240}; /* steps in a second */

    for (size_t rate = 0; rate < sizeof rates / sizeof rates[0]; ++rate) {
        int presses = 0;

        start();
        for (int step = 0; step < rates[rate]; ++step) {
            feed((Input){.held = FIRE, .pressed = step % (rates[rate] / 15) == 0 ? FIRE : 0u});
            Player_CommandPass(&player);
            presses += ((uint32_t)player.actionFlags & FIRE) != 0u;
        }
        Test_Check(presses == 15, "fifteen presses a second give fifteen presses");
    }
}

static void repeat_holds_and_presses_nothing(void) {
    start();
    player.aiController = &brain;
    player.computerControlled = 1;
    feed((Input){{0.5f, -0.25f, 1.0f, -1.0f}, FIRE, FIRE, 1u});
    brain.fireRequested = 1;
    Player_CommandPass(&player);
    Test_Check(player.actionFlags == (s32)FIRE && player.heldInput == 1, "the command read presses");
    for (int step = 0; step < 3; ++step) {
        feed((Input){0});
        brain.fireRequested = 0;
        Player_CommandRepeat(&player);
        const Input out = fields();
        Test_Check(out.held == FIRE && out.axes[0] == 0.5f && out.axes[1] == -0.25f && out.axes[2] == 1.0f &&
                       out.axes[3] == -1.0f && brain.fireRequested == 1,
            "a repeat holds buttons, axes and fire");
        Test_Check(out.pressed == 0u && out.taps == 0u, "a repeat presses and taps nothing");
    }
    /* A new match forgets the toggles. */
    Player_CommandReset();
    feed((Input){.pressed = FIRE});
    Player_CommandPass(&player);
    Test_Check(player.actionFlags == (s32)FIRE, "the first press of a match is a press");
}

static void think(SharedPlayer *bot) {
    ++thinks;
    bot->inputFlags = (s32)((uint32_t)bot->inputFlags | FIRE);
    bot->liftInput = 1.0f;
    brain.fireRequested = 1;
}

/* A charge weapon takes the request each step and lets go on the first step without one. */
static void bot_holds_charge(int steps) { /* steps in one authored frame */
    static Shared_PlayerSettingsRecord record;
    static AiBehaviourEntry behaviour;

    start();
    thinks = 0;
    behaviour.update = think;
    brain.player = &player;
    brain.behaviour = &behaviour;
    player.aiController = &brain;
    player.computerControlled = 1;
    player.record = &record;
    brain.thinkSeconds = (float)(GAME_AUTHORED_SECONDS * (steps - 1) / steps); /* it decides on the first step */
    for (int step = 0; step < 30 * steps; ++step) {
        g_frameElapsedTime = GAME_AUTHORED_STEP / (float)steps;
        feed((Input){0}); /* the neutral pad of a bot, before it thinks */
        Nav_UpdateComputerPlayerStatus(&brain);
        Test_Check(brain.fireRequested == 1 && ((uint32_t)player.inputFlags & FIRE) != 0u && player.liftInput == 1.0f,
            "a bot holds its charge on every step");
        brain.fireRequested = 0; /* the weapon takes the request */
    }
    Test_Check(thinks == 30, "a bot thinks thirty times a second at every tick rate");
}

static void replay_gives_the_same_fields(void) {
    static uint8_t bytes[RECORDED * MOTECH_MOVE_CMD_BYTES];
    static Input seen[RECORDED];
    uint64_t first = 0;

    start();
    for (int i = 0; i < RECORDED; ++i) {
        MoTechMoveCmd command;

        Com_RngSharedAdvance();
        if (i == 0)
            first = Com_RngSharedStep();
        feed(draw_input());
        Player_CommandRead(&player, &command);
        motech_move_cmd_write(&command, bytes + (size_t)i * MOTECH_MOVE_CMD_BYTES);
        Player_CommandApply(&player, &command);
        seen[i] = fields();
    }

    const MoTechReplayTrack track = {bytes, RECORDED, first};
    MoTechController controller;
    Test_Check(motech_replay_controller(&track, &controller) == MOTECH_OK, "the recording is a controller");
    start();
    for (int i = 0; i < RECORDED; ++i) {
        MoTechMoveCmd command;

        Test_Check(controller.fill(controller.self, 0, first + (uint64_t)i, &command) == MOTECH_OK,
            "the recording holds every step");
        Player_CommandApply(&player, &command);
        const Input out = fields();
        Test_Check(same_input(&out, &seen[i]), "a replayed step gives the same input fields");
    }
}

/* A command turns bare angles as it turns a player, and one of a stick turns nothing. */
static void turns_bare_angles(void) {
    MoTechMoveCmd command;
    float yaw = 1.0f, pitch = 0.2f;

    start();
    player.actor.yaw = yaw;
    player.pitch = pitch;
    Player_CommandRead(&player, &command);
    Player_CommandTurn(&command, &yaw, &pitch);
    Test_Check(yaw == 1.0f && pitch == 0.2f, "a stick leaves the angles alone");
    Player_CommandLook(&player, -0.75, 0.125);
    Player_CommandRead(&player, &command);
    Player_CommandTurn(&command, &yaw, &pitch);
    Test_Check(fabsf(yaw - 0.25f) < 1e-6f && fabsf(pitch - 0.325f) < 1e-6f, "a look turns them");
}

int main(void) {
    turns_bare_angles();
    round_trip();
    rapid_fire();
    repeat_holds_and_presses_nothing();
    for (int steps = 2; steps <= 8; steps *= 2)
        bot_holds_charge(steps);
    replay_gives_the_same_fields();
    puts("player_command: ok");
    return 0;
}
