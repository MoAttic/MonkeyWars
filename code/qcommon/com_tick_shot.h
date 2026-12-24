/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The tick lists of the still capture: which game ticks of a sequence leave a still.
 *
 * A game tick is one built cartridge frame, thirty a second. A list is written as comma separated tick offsets from the
 * start of the sequence, each larger than the one before it, such as 0,45,90. The code reads no clock, so equal lists
 * over equal ticks take equal stills.
 */
#ifndef COM_TICK_SHOT_H
#define COM_TICK_SHOT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Most stills of one list, and the highest tick offset, one hour of play. */
enum { COM_TICK_SHOT_MAX = 64, COM_TICK_SHOT_LAST = 108000 };

/** One sequence and the stills it still owes. */
typedef struct Com_TickTrack {
    uint32_t ticks[COM_TICK_SHOT_MAX];
    size_t count;
    size_t next;   /* first entry not taken and not missed */
    size_t missed; /* entries the sequence passed or ended before */
} Com_TickTrack;

/**
 * Reads a tick list. Empty text is a list with no stills.
 * @param text The list: decimal offsets without spaces, strictly rising, none above COM_TICK_SHOT_LAST.
 * @param track Receives the list at its start. Unchanged when the text is refused.
 * @return True when the whole text is a list.
 */
bool Com_TickTrackParse(const char *text, Com_TickTrack *track);

/**
 * Tells whether the tick the sequence stands at leaves a still. A tick answers true once. Entries behind it count as
 * missed.
 * @param track The sequence.
 * @param tick The tick it stands at, never lower than at the last call.
 * @return True when a still of this tick is due.
 */
bool Com_TickTrackAt(Com_TickTrack *track, uint32_t tick);

/**
 * Ends the sequence: every entry not taken counts as missed.
 * @param track The sequence.
 */
void Com_TickTrackEnd(Com_TickTrack *track);

/**
 * Tells whether every entry was taken or missed.
 * @param track The sequence.
 * @return True when no still is owed.
 */
bool Com_TickTrackDone(const Com_TickTrack *track);

#ifdef __cplusplus
}
#endif

#endif
