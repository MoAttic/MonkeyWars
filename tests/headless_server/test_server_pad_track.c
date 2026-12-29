/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A bot on the pads: a trip to the destination with the yaw of the pad is right, any other sudden move from beside a pad is astray,
 * one from elsewhere is no trip, a second trip soon after counts as a return, and a flight counts by where it ends. The arena is a stand in.
 */
#include "level/level_things.h"
#include "server/sv_pad_track.h"
#include "test_check.h"

enum { LEVEL = 64 };

static const Pack_Teleporter pads[2] = {{{0, 0, 0}, {2, 2, 2}, {20, 0, 0}, 1.5F}, {{19, 0, -1}, {21, 2, 1}, {1, 0, 1}, -1.5F}};
static const Pack_Spring spring = {{5, 0, 5}, {6, 1, 6}, {5, 6, 15}, 1};

const Pack_Teleporter *LevelThings_Teleporter(uint32_t level, uint32_t number) {
    return level == LEVEL && number < 2 ? &pads[number] : nullptr;
}

static Sv_PadTrack track;
static Sv_PadSums sums;
static char line[256];

/**
 * Lets the bot be at a place for one tick.
 * @param x Metres.
 * @param y Metres.
 * @param z Metres.
 * @param yaw Where it looks.
 * @param carrier The spring that carries it, or null.
 * @return True for a line about a pad that did wrong.
 */
static bool at(float x, float y, float z, float yaw, const Pack_Spring *carrier) {
    const Sv_PadSample sample = {.alive = true, .at = {x * 50, y * 50, z * 50}, .yaw = yaw, .level = LEVEL, .carrier = carrier};
    return Sv_PadTrackStep(&track, &sample, &sums, line, sizeof line);
}

/**
 * Runs the checks.
 * @return 0.
 */
int main(void) {
    const Sv_PadSample dead = {.level = LEVEL};
    Test_Check(!at(-1, 0, 1, 0, nullptr) && !at(-0.5F, 0, 1, 0, nullptr) && sums.teleports == 0, "a walk is no trip");
    Test_Check(!at(20, 0, 0, 1.5F, nullptr) && sums.teleports == 1 && sums.astray == 0, "a trip from beside the box is right");
    Test_Check(!at(1, 0, 1, -1.5F + 6.2831853F, nullptr) && sums.teleports == 2 && sums.returns == 0,
               "the way back takes the other pad, and a whole turn more is the same yaw");
    Test_Check(!at(20, 0, 0, 1.5F, nullptr) && sums.returns == 1, "the same pad again is a return");
    Test_Check(at(1, 0, 1, 1.5F, nullptr) && sums.astray == 1, "another yaw is wrong");
    const uint32_t returns = sums.returns;
    Test_Check(at(9, 9, 9, 0, nullptr) && sums.astray == 2, "and so is another place");
    Test_Check(!at(40, 0, 40, 0, nullptr) && sums.teleports == 5, "a new round moves a bot from anywhere, and that is no trip");
    (void)Sv_PadTrackStep(&track, &dead, &sums, line, sizeof line);
    Test_Check(!at(30, 0, 30, 0, nullptr) && sums.teleports == 5, "a new life elsewhere is no trip");
    const uint32_t soon = sums.returns;
    for (int i = 0; i <= SV_PAD_RETURN_SECONDS * 60; ++i)
        (void)at(30, 0, 30, 0, nullptr);
    (void)at(2.5F, 0, 1, 0, nullptr);
    (void)at(20, 0, 0, 1.5F, nullptr);
    Test_Check(sums.teleports == 6 && returns == 2 && sums.returns == soon, "the same pad much later is no return");

    track = (Sv_PadTrack){0};
    Test_Check(!at(5, 6.5F, 14, 0, &spring) && !at(5, 6, 14.5F, 0, nullptr) && sums.flights == 1 && sums.landed == 1,
               "a flight ends near its landing");
    (void)at(5, 1, 9, 0, &spring);
    Test_Check(at(5, 0, 9, 0, nullptr) && sums.flights == 2 && sums.landed == 1 && sums.worst > 8.0F, "a flight that fell short is named");
    return 0;
}
