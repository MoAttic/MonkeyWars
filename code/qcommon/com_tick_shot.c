/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The tick lists of the still capture.
 */
#include "com_tick_shot.h"

/**
 * Reads a tick list. Empty text is a list with no stills.
 *
 * @param text The list.
 * @param track Receives the list at its start. Unchanged when the text is refused.
 * @return True when the whole text is a list.
 */
bool Com_TickTrackParse(const char *text, Com_TickTrack *track) {
    Com_TickTrack out = {.count = 0};
    const char *at = text;
    if (!text || !track)
        return false;
    while (*at) {
        uint32_t tick = 0;
        const char *first = at;
        for (; *at >= '0' && *at <= '9'; ++at) {
            tick = tick * 10u + (uint32_t)(*at - '0');
            if (tick > COM_TICK_SHOT_LAST)
                return false;
        }
        const bool late = out.count && tick <= out.ticks[out.count - 1];
        if (at == first || out.count == COM_TICK_SHOT_MAX || late)
            return false;
        out.ticks[out.count++] = tick;
        if (*at == ',' && at[1])
            ++at;
        else if (*at)
            return false;
    }
    *track = out;
    return true;
}

/**
 * Tells whether the tick the sequence stands at leaves a still.
 *
 * @param track The sequence.
 * @param tick The tick it stands at.
 * @return True when a still of this tick is due.
 */
bool Com_TickTrackAt(Com_TickTrack *track, uint32_t tick) {
    while (track->next < track->count && track->ticks[track->next] < tick) {
        ++track->next;
        ++track->missed;
    }
    if (track->next == track->count || track->ticks[track->next] != tick)
        return false;
    ++track->next;
    return true;
}

/**
 * Ends the sequence: every entry not taken counts as missed.
 *
 * @param track The sequence.
 */
void Com_TickTrackEnd(Com_TickTrack *track) {
    track->missed += track->count - track->next;
    track->next = track->count;
}

/**
 * Tells whether every entry was taken or missed.
 *
 * @param track The sequence.
 * @return True when no still is owed.
 */
bool Com_TickTrackDone(const Com_TickTrack *track) {
    return track->next == track->count;
}
