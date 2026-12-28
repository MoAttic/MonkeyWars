/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "PORT/PLAYER_COMMAND.H"

#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/VECTOR4F.H"
#include "PORT/GAME_FAIL.H"
#include "qcommon/com_rng.h"

#include <math.h>
#include <motech/participant.h>
#include <stdint.h>

#define BUTTON_MASK 0xFFFFFu /* the input bits of the pad record */
#define BOT_FIRE_BIT (1u << 20)
#define TAP_MASK 0xFu
#define TAP_SHIFT 20 /* the double tap toggles follow the press toggles */
#define AXIS_SCALE 16384.0f

/* One seat of the match. */
typedef struct CommandSeat {
    const SharedPlayer *player;
    uint32_t written; /* toggles of the command read last */
    uint32_t applied; /* toggles of the command applied last */
    MoTechMoveCmd last;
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
    double turns = (double)radians / 6.283185307179586;
    turns -= floor(turns);
    return (uint32_t)(uint64_t)(turns * 4294967296.0);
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
        .title = {(uint8_t)seat->written, (uint8_t)(seat->written >> 8), (uint8_t)(seat->written >> 16)},
    };
    if (player->computerControlled != 0 && player->aiController->fireRequested != 0)
        command.buttons |= BOT_FIRE_BIT;
    *out = command;
}

void Player_CommandApply(SharedPlayer *player, const MoTechMoveCmd *command) {
    CommandSeat *seat = seat_of(player);
    const uint32_t toggles = (uint32_t)command->title[0] | ((uint32_t)command->title[1] << 8) |
                             ((uint32_t)command->title[2] << 16);
    const uint32_t changed = toggles ^ seat->applied;
    seat->applied = toggles;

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
