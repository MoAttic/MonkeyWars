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
 * Finds the teleporter that leads the nearest to a place.
 *
 * @param level The id of the pack level.
 * @param at The place in game units.
 * @return Its number, 0 for an arena without one.
 */
static uint32_t leading_to(uint32_t level, const float at[3]) {
    const Pack_Teleporter *pad;
    float nearest = INFINITY;
    uint32_t best = 0;
    for (uint32_t i = 0; i < SV_PADS && (pad = LevelThings_Teleporter(level, i)) != nullptr; ++i) {
        const float away = apart(at, pad->destination);
        if (away < nearest) {
            nearest = away;
            best = i;
        }
    }
    return best;
}

/**
 * Counts a trip over a teleporter. A bot that is suddenly elsewhere was sent there.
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
    const uint32_t number = leading_to(sample->level, sample->at), before = track->taken[number];
    const Pack_Teleporter *pad = LevelThings_Teleporter(sample->level, number);
    ++sums->teleports;
    const float off = pad ? apart(sample->at, pad->destination) : INFINITY;
    const float turned = pad ? fabsf(remainderf(sample->yaw - pad->yaw, 6.2831853F)) : INFINITY;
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
    const bool follows = track->last.alive && sample->alive && track->last.level == sample->level && sample->level != 0;
    bool told = false;
    ++track->ticks;
    if (follows) {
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
