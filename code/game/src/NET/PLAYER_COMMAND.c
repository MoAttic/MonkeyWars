/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "PORT/PLAYER_COMMAND.H"

#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/VECTOR4F.H"
#include "PORT/GAME_FAIL.H"
#include "qcommon/com_rng.h"

#include <math.h>
#include <motech/participant.h>
#include <stdbool.h>
#include <stdint.h>

#define BUTTON_MASK 0xFFFFFu /* the input bits of the pad record */
#define BOT_FIRE_BIT (1u << 20u)
#define TAP_MASK 0xFu
#define TAP_SHIFT 20u /* the double tap toggles follow the press toggles */
#define AXIS_SCALE 16384.0f
#define LOOK_BIT 1u /* of title byte 3: yaw and pitch are the view a device asks for */
#define TURN 6.283185307179586

/* One seat of the match. */
typedef struct CommandSeat {
    const SharedPlayer *player;
    uint32_t written; /* toggles of the command read last */
    uint32_t applied; /* toggles of the command applied last */
    MoTechMoveCmd last;
    double look[2];     /* yaw and pitch a device turned since the last read */
    bool looks;         /* a device turns the view of this seat */
    uint32_t view[2];   /* yaw and pitch of the command applied last */
    bool turns;         /* and whether they wait for the step */
} CommandSeat;

static CommandSeat s_seats[MOTECH_PARTICIPANT_MAX];

void Player_CommandReset(void) {
    __builtin_memset(s_seats, 0, sizeof s_seats);
}

static CommandSeat *seat_of(const SharedPlayer *player) {
    for (unsigned i = 0; i < MOTECH_PARTICIPANT_MAX; ++i) {
        if (s_seats[i].player == nullptr)
            s_seats[i].player = player;
        if (s_seats[i].player == player)
            return &s_seats[i];
    }
    G_Fatal("a match holds more than %u players with input", MOTECH_PARTICIPANT_MAX);
}

static int16_t axis_of(float value) {
    if (!isfinite(value))
        G_Fatal("an input axis is not a number");
    return (int16_t)lroundf(fminf(fmaxf(value * AXIS_SCALE, (float)INT16_MIN), (float)INT16_MAX));
}

/* An angle in radians as turns of 2^32. */
static uint32_t turns_of(float radians) {
    if (!isfinite(radians))
        G_Fatal("a view angle is not a number");
    double turns = (double)radians / TURN;
    turns -= floor(turns);
    return (uint32_t)(uint64_t)(turns * 4294967296.0);
}

/* The shortest way from one angle to another, in radians. It is exactly 0 between equal angles. */
static double way_between(uint32_t from, uint32_t to) {
    return (double)(int32_t)(to - from) * (TURN / 4294967296.0);
}

void Player_CommandLook(const SharedPlayer *player, double yaw, double pitch) {
    CommandSeat *seat = seat_of(player);
    if (!isfinite(yaw) || !isfinite(pitch))
        G_Fatal("a look turn is not a number");
    seat->look[0] = yaw;
    seat->look[1] = pitch;
    seat->looks = true;
}

bool Player_CommandTakeLook(const SharedPlayer *player, double *yaw, double *pitch) {
    CommandSeat *seat = seat_of(player);
    if (!seat->turns)
        return false;
    seat->turns = false;
    *yaw = way_between(turns_of(player->actor.yaw), seat->view[0]);
    *pitch = way_between(turns_of(player->pitch), seat->view[1]);
    return true;
}

void Player_CommandTurn(const MoTechMoveCmd *command, float *yaw, float *pitch) {
    if ((command->title[3] & LOOK_BIT) == 0)
        return;
    *yaw = (float)((double)*yaw + way_between(turns_of(*yaw), command->yaw));
    *pitch = (float)((double)*pitch + way_between(turns_of(*pitch), command->pitch));
}

/* Writes the angles a device asks for. The pitch stays short of the far side, where the way back would turn around. */
static void write_look(CommandSeat *seat, const SharedPlayer *player, MoTechMoveCmd *command) {
    const double half = TURN / 2.0 - 0.01;
    const double pitch = fmax(-half, fmin(half, (double)player->pitch + seat->look[1])) - (double)player->pitch;
    command->yaw = turns_of(player->actor.yaw) + (uint32_t)(int32_t)lround(remainder(seat->look[0], TURN) * (4294967295.0 / TURN));
    command->pitch = turns_of(player->pitch) + (uint32_t)(int32_t)lround(remainder(pitch, TURN) * (4294967295.0 / TURN));
    command->title[3] = LOOK_BIT;
    seat->looks = false;
}

void Player_CommandRead(const SharedPlayer *player, MoTechMoveCmd *out) {
    CommandSeat *seat = seat_of(player);
    seat->written ^= ((uint32_t)player->actionFlags & BUTTON_MASK) | (((uint32_t)player->heldInput & TAP_MASK) << TAP_SHIFT);

    MoTechMoveCmd command = {
        .tick = (uint32_t)Com_RngSharedStep(),
        .buttons = (uint32_t)player->inputFlags & BUTTON_MASK,
        .axes = {axis_of(player->stick), axis_of(player->pitchInput), axis_of(player->strafe), axis_of(player->liftInput)},
        .yaw = turns_of(player->actor.yaw),
        .pitch = turns_of(player->pitch + player->sway[0] - player->viewPitch),
        .title = {(uint8_t)seat->written, (uint8_t)(seat->written >> 8u), (uint8_t)(seat->written >> 16u)},
    };
    if (player->computerControlled != 0 && player->aiController->fireRequested != 0)
        command.buttons |= BOT_FIRE_BIT;
    if (seat->looks)
        write_look(seat, player, &command);
    *out = command;
}

void Player_CommandApply(SharedPlayer *player, const MoTechMoveCmd *command) {
    CommandSeat *seat = seat_of(player);
    const uint32_t toggles = (uint32_t)command->title[0] | ((uint32_t)command->title[1] << 8u) |
                             ((uint32_t)command->title[2] << 16u);
    const uint32_t changed = toggles ^ seat->applied;
    seat->applied = toggles;
    seat->view[0] = command->yaw;
    seat->view[1] = command->pitch;
    seat->turns = (command->title[3] & LOOK_BIT) != 0;

    player->stick = (float)command->axes[0] / AXIS_SCALE;
    player->pitchInput = (float)command->axes[1] / AXIS_SCALE;
    player->strafe = (float)command->axes[2] / AXIS_SCALE;
    player->liftInput = (float)command->axes[3] / AXIS_SCALE;
    player->inputFlags = (s32)(command->buttons & BUTTON_MASK);
    player->actionFlags = (s32)(changed & BUTTON_MASK);
    player->heldInput = (s32)((changed >> TAP_SHIFT) & TAP_MASK);
    /* A command does not carry these, and the match reads neither. */
    player->previousInput = 0;
    player->buttonState = 0;
}

void Player_CommandPass(SharedPlayer *player) {
    MoTechMoveCmd command;
    Player_CommandRead(player, &command);
    Player_CommandApply(player, &command);
    seat_of(player)->last = command;
}

void Player_CommandRepeat(SharedPlayer *player) {
    MoTechMoveCmd command;
    motech_move_cmd_repeat(&seat_of(player)->last, Com_RngSharedStep(), &command);
    Player_CommandApply(player, &command);
    player->aiController->fireRequested = (command.buttons & BOT_FIRE_BIT) != 0;
}
