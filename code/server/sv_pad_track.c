/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "server/sv_pad_track.h"

#include <math.h>

#include "level/level_mesh.h"
#include "level/level_root.h"
#include "level/level_things.h"
#include "qcommon/com_format.h"

enum { TICKS_A_SECOND = 60 };
static_assert((int)SV_PADS == (int)LEVEL_ROOT_PADS, "one tick for each teleporter of an arena");

/**
 * The distance of a place in game units to one in metres.
 *
 * @param at The place in game units.
 * @param metres The other place.
 * @return Metres.
 */
static float apart(const float at[3], const float metres[3]) {
    const float x = at[0] / LEVEL_UNITS_PER_METRE - metres[0], y = at[1] / LEVEL_UNITS_PER_METRE - metres[1];
    return hypotf(hypotf(x, y), at[2] / LEVEL_UNITS_PER_METRE - metres[2]);
}

/**
 * Finds the teleporter that a bot can enter with one step.
 *
 * @param level The id of the pack level.
 * @param at The place of the bot in game units.
 * @return Its number, SV_PADS for a place beside none.
 */
static uint32_t teleporter_beside(uint32_t level, const float at[3]) {
    static constexpr float STEP = 1.0F, JUMP = 6.0F; /* metres beside the box, and over it for a bot that jumps in */
    const Pack_Teleporter *pad;
    for (uint32_t i = 0; i < SV_PADS && (pad = LevelThings_Teleporter(level, i)) != nullptr; ++i) {
        bool beside = true;
        for (int k = 0; k < 3; ++k) {
            const float place = at[k] / LEVEL_UNITS_PER_METRE;
            beside = beside && place >= pad->low[k] - STEP && place <= pad->high[k] + (k == 1 ? JUMP : STEP);
        }
        if (beside)
            return i;
    }
    return SV_PADS;
}

/**
 * Counts a trip over a teleporter. A bot beside one that is suddenly elsewhere was sent there. Far from any, a new round put it on
 * its start.
 *
 * @param track The bot, whose last sample is the one before the trip.
 * @param sample The bot after it.
 * @param sums Receives the trip.
 * @param line Receives a line about a trip that ended wrong.
 * @param size The room of the line.
 * @return True when there is such a line.
 */
static bool take_trip(Sv_PadTrack *track, const Sv_PadSample *sample, Sv_PadSums *sums, char *line, size_t size) {
    static constexpr float OFF = 1.0F, TURNED = 0.35F; /* metres and radians that its own step may add */
    const uint32_t number = teleporter_beside(sample->level, track->last.at);
    if (number == SV_PADS)
        return false;
    const uint32_t before = track->taken[number];
    const Pack_Teleporter *pad = LevelThings_Teleporter(sample->level, number);
    ++sums->teleports;
    const float off = apart(sample->at, pad->destination);
    const float turned = fabsf(remainderf(sample->yaw - pad->yaw, 6.2831853F));
    if (before != 0 && track->ticks - before < (uint32_t)SV_PAD_RETURN_SECONDS * TICKS_A_SECOND)
        ++sums->returns;
    track->taken[number] = track->ticks;
    if (off <= OFF && turned <= TURNED)
        return false;
    ++sums->astray;
    Com_Text(line, size, "pad: a teleporter took a bot from %.2f %.2f %.2f to %.2f %.2f %.2f, %.2f m and %.2f rad off",
             (double)(track->last.at[0] / LEVEL_UNITS_PER_METRE), (double)(track->last.at[1] / LEVEL_UNITS_PER_METRE),
             (double)(track->last.at[2] / LEVEL_UNITS_PER_METRE), (double)(sample->at[0] / LEVEL_UNITS_PER_METRE),
             (double)(sample->at[1] / LEVEL_UNITS_PER_METRE), (double)(sample->at[2] / LEVEL_UNITS_PER_METRE), (double)off,
             (double)turned);
    return true;
}

/**
 * Counts a flight that ends with this sample.
 *
 * @param pad The spring that carried the bot.
 * @param sample The bot, which is down.
 * @param sums Receives the flight.
 * @param line Receives a line about a flight that missed.
 * @param size The room of the line.
 * @return True when there is such a line.
 */
static bool take_landing(const Pack_Spring *pad, const Sv_PadSample *sample, Sv_PadSums *sums, char *line, size_t size) {
    const float off = apart(sample->at, pad->landing);
    ++sums->flights;
    sums->worst = fmaxf(sums->worst, off);
    if (off <= SV_PAD_NEAR) {
        ++sums->landed;
        return false;
    }
    Com_Text(line, size, "pad: a spring to %.2f %.2f %.2f put a bot down at %.2f %.2f %.2f, %.2f m off", (double)pad->landing[0],
             (double)pad->landing[1], (double)pad->landing[2], (double)(sample->at[0] / LEVEL_UNITS_PER_METRE),
             (double)(sample->at[1] / LEVEL_UNITS_PER_METRE), (double)(sample->at[2] / LEVEL_UNITS_PER_METRE), (double)off);
    return true;
}

bool Sv_PadTrackStep(Sv_PadTrack *track, const Sv_PadSample *sample, Sv_PadSums *sums, char *line, size_t size) {
    static constexpr float SENT = 3.0F; /* metres in one tick, more than any run or fall */
    const bool lives = track->last.alive && sample->alive;
    const bool stays = sample->level != 0 && track->last.level == sample->level;
    bool told = false;
    ++track->ticks;
    if (lives && stays) {
        float before[3];
        for (int k = 0; k < 3; ++k)
            before[k] = track->last.at[k] / LEVEL_UNITS_PER_METRE;
        if (apart(sample->at, before) > SENT)
            told = take_trip(track, sample, sums, line, size);
        else if (track->last.carrier && !sample->carrier)
            told = take_landing(track->last.carrier, sample, sums, line, size);
    }
    track->last = *sample;
    return told;
}
