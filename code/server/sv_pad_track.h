/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What the pads of a pack arena do to one bot: whether a teleporter sends it to its destination with its yaw, how soon the bot
 * takes the same one again, and how near to the landing a spring puts it down. It takes one sample a tick.
 */
#ifndef SV_PAD_TRACK_H
#define SV_PAD_TRACK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "assets/pack_arena.h"

enum { SV_PAD_RETURN_SECONDS = 10, SV_PADS = 32 };
static constexpr float SV_PAD_NEAR = 1.5F; /* metres from its landing at which a flight counts as down on it */

/** One bot at one tick. */
typedef struct Sv_PadSample {
    bool alive;
    float at[3]; /* game units */
    float yaw;
    uint32_t level;             /* the id of the pack level, 0 for a cartridge level */
    const Pack_Spring *carrier; /* the spring that carries it, or null */
} Sv_PadSample;

/** The last tick of a bot. All zero before the first sample. */
typedef struct Sv_PadTrack {
    Sv_PadSample last;
    uint32_t ticks;          /* since its first sample */
    uint32_t taken[SV_PADS]; /* the tick at which it last took each teleporter, 0 for never */
} Sv_PadTrack;

/** The sum over all bots. */
typedef struct Sv_PadSums {
    uint32_t teleports, astray, returns;
    uint32_t flights, landed;
    float worst; /* metres from its landing of the flight that missed most */
} Sv_PadSums;

/**
 * Takes the next sample.
 *
 * @param track The bot.
 * @param sample The sample.
 * @param sums Receives what the pads did.
 * @param line Receives a line about a pad that did wrong.
 * @param size The room of the line.
 * @return True when there is such a line.
 */
bool Sv_PadTrackStep(Sv_PadTrack *track, const Sv_PadSample *sample, Sv_PadSums *sums, char *line, size_t size);

#endif
