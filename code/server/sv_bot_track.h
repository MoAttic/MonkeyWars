/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The stalls of one bot: a stall is a spell in which the bot stays within two metres of one
 * place. It knows nothing of the game and takes one sample a tick.
 */
#ifndef SV_BOT_TRACK_H
#define SV_BOT_TRACK_H

#include <stdbool.h>
#include <stdint.h>

/** What a bot does while it stays in one place. */
typedef enum Sv_BotDeed : uint32_t {
    SV_BOT_WALKS,  /* it follows its route, so standing is wrong */
    SV_BOT_WAITS,  /* its route holds it, as for a lift */
    SV_BOT_FIGHTS, /* it dodges before a target that it sees */
    SV_BOT_IDLES,  /* it has no way to go */
    SV_BOT_DEEDS
} Sv_BotDeed;

/** One bot at one tick. */
typedef struct Sv_BotSample {
    bool alive;
    bool rises; /* it climbs, swims or rides, so its height counts as a move */
    bool airborne; /* it stands on nothing and neither climbs nor swims */
    Sv_BotDeed deed;
    float at[3]; /* game units */
    int32_t from, to, goal; /* the points of its link and of its goal, -1 for none */
    int32_t link;           /* the kind of its link, 0 for none */
} Sv_BotSample;

/** One stall. */
typedef struct Sv_BotStall {
    float at[3];
    uint32_t ticks;
    uint32_t deeds[SV_BOT_DEEDS];
    uint32_t hops; /* how often it left the ground */
    int32_t from, to, goal, link; /* of the last sample in it */
} Sv_BotStall;

/** The spell a bot is in. */
typedef struct Sv_BotTrack {
    bool begun, airborne;
    Sv_BotStall now;
} Sv_BotTrack;

/**
 * Takes the next sample.
 *
 * @param track The bot, all zero before the first sample.
 * @param sample The sample.
 * @param least The ticks from which a spell in one place is a stall.
 * @param ended Receives the stall that this sample ends.
 * @return True when the sample ends a stall, by a move or a death.
 */
bool Sv_BotTrackStep(Sv_BotTrack *track, const Sv_BotSample *sample, uint32_t least,
                     Sv_BotStall *ended);

/**
 * Tells what a bot did for most of a stall.
 *
 * @param stall The stall.
 * @return The deed. Of two that are as long, the first.
 */
Sv_BotDeed Sv_BotStallDeed(const Sv_BotStall *stall);

#endif
