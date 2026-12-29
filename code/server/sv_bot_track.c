/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "server/sv_bot_track.h"

#include <string.h>

/** The way in game units that ends a spell: 100 are two metres, more than the body of a fighter is
 * wide. */
static constexpr float MOVED = 100.0F;

/**
 * Tells whether a bot left the place its spell began at.
 *
 * @param stall The spell.
 * @param sample The bot now.
 * @return True after a move.
 */
static bool moved(const Sv_BotStall *stall, const Sv_BotSample *sample) {
    const float x = sample->at[0] - stall->at[0];
    const float y = sample->rises ? sample->at[1] - stall->at[1] : 0.0F;
    const float z = sample->at[2] - stall->at[2];
    return x * x + y * y + z * z > MOVED * MOVED;
}

bool Sv_BotTrackStep(Sv_BotTrack *track, const Sv_BotSample *sample, uint32_t least,
                     Sv_BotStall *ended) {
    const bool left = !sample->alive || moved(&track->now, sample);
    const bool ends = track->begun && left;
    const bool stalled = ends && track->now.ticks >= least;
    if (stalled)
        *ended = track->now;
    if (ends || !track->begun) {
        *track = (Sv_BotTrack){.begun = sample->alive, .airborne = sample->airborne};
        memcpy(track->now.at, sample->at, sizeof track->now.at);
    }
    if (track->begun) {
        ++track->now.ticks;
        ++track->now.deeds[sample->deed];
        track->now.hops += sample->airborne && !track->airborne;
        track->airborne = sample->airborne;
        track->now.from = sample->from;
        track->now.to = sample->to;
        track->now.goal = sample->goal;
        track->now.link = sample->link;
    }
    return stalled;
}

Sv_BotDeed Sv_BotStallDeed(const Sv_BotStall *stall) {
    Sv_BotDeed most = SV_BOT_WALKS;
    for (Sv_BotDeed deed = SV_BOT_WAITS; deed < SV_BOT_DEEDS; ++deed)
        if (stall->deeds[deed] > stall->deeds[most])
            most = deed;
    return most;
}
