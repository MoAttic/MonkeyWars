/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio_compact.h"
#include <string.h>

static int track_byte(const AudioCompact *seq, AudioCompactTrack *track)
{
    if (track->remaining) {
        track->remaining--;
        return seq->data[track->repeat++];
    }
    if (track->position >= track->end) return -1;
    size_t marker = track->position++;
    int value = seq->data[marker];
    if (value != 0xfe) return value;
    if (track->position >= track->end) return -1;
    unsigned high = seq->data[track->position++];
    if (high == 0xfe) return high;
    if (track->end - track->position < 2) return -1;
    size_t distance = (high << 8) | seq->data[track->position++];
    size_t length = seq->data[track->position++];
    if (distance > marker || marker - distance < 68 || !length || length > distance)
        return -1;
    track->repeat = marker - distance;
    track->remaining = length - 1;
    return seq->data[track->repeat++];
}

static bool variable(const AudioCompact *seq, AudioCompactTrack *track, uint32_t *value)
{
    *value = 0;
    for (unsigned i = 0; i < 4; i++) {
        int byte = track_byte(seq, track);
        if (byte < 0) return false;
        *value = (*value << 7) | (byte & 127);
        if (byte < 128) return true;
    }
    return false;
}

static bool delta(const AudioCompact *seq, AudioCompactTrack *track)
{
    uint32_t ticks;
    if (!variable(seq, track, &ticks) || ticks > UINT32_MAX - track->tick) return false;
    track->tick += ticks;
    return true;
}

/* A header is sound when its division is one a tempo can use and every track starts past the header, inside the sequence. */
static bool header_fits(const AudioReleaseSequenceHeader *header, size_t size)
{
    if (!header->division || header->division > 32767) return false;
    for (unsigned i = 0; i < AUDIO_RELEASE_TRACKS; i++)
        if (header->offset[i] && (header->offset[i] < 68 || header->offset[i] >= size)) return false;
    return true;
}

bool audio_compact_open(AudioCompact *seq, const void *data, size_t size, bool host_header)
{
    AudioReleaseSequenceHeader header;
    if (host_header) {
        if (!data || size < 68) return false;
        memcpy(&header, data, 68);
        /* The pager leaves host order words in a header it types and the ROM's big endian words in one it does not
         * (a pack the layout table has no row for). The two cannot both fit one sequence, so the host order is tried
         * first and the ROM order after it. */
        if (!header_fits(&header, size) &&
            !(audio_release_sequence_header(&header, data, size) && header_fits(&header, size)))
            return false;
    } else if (!audio_release_sequence_header(&header, data, size)) {
        return false;
    }
    if (!header.division || header.division > 32767) return false;
    memset(seq, 0, sizeof *seq);
    seq->data = data;
    seq->size = size;
    seq->division = header.division;
    for (unsigned i = 0; i < AUDIO_RELEASE_TRACKS; i++) {
        size_t offset = header.offset[i];
        if (!offset) continue;
        if (offset < 68 || offset >= size) return false;
        AudioCompactTrack *track = &seq->tracks[i];
        track->start = track->position = offset;
        track->end = size;
        track->active = true;
        for (unsigned j = 0; j < AUDIO_RELEASE_TRACKS; j++) {
            size_t next = header.offset[j];
            if (next > offset && next < track->end) track->end = next;
        }
        if (!delta(seq, track)) return false;
    }
    return true;
}

static bool meta(const AudioCompact *seq, AudioCompactTrack *track, AudioCompactEvent *event)
{
    int type = track_byte(seq, track);
    track->status = 0;
    event->a = (uint8_t)type;
    switch (type) {
    case 0x2f:
        track->active = false;
        return true;
    case 0x51:
        for (unsigned i = 0; i < 3; i++) {
            int byte = track_byte(seq, track);
            if (byte < 0) return false;
            event->value = (event->value << 8) | byte;
        }
        return event->value != 0;
    case 0x2e: {
        int id = track_byte(seq, track);
        return id >= 0 && id <= 127 && track_byte(seq, track) == 0xff;
    }
    case 0x2d: {
        if (track->remaining || track->end - track->position < 6) return false;
        const uint8_t *body = seq->data + track->position;
        track->position += 6;
        uint32_t distance = (uint32_t)body[2] << 24 | (uint32_t)body[3] << 16 |
                            (uint32_t)body[4] << 8 | body[5];
        if (distance < 8 || distance > track->position - track->start) return false;
        size_t restart = track->position - distance;
        /* The format documents zero for infinite loops, and the
         * recorded game song inventory uses 255 in both count bytes. */
        const bool forever = (body[0] == 0 && body[1] == 0) || body[1] == 255;
        unsigned i = 0;
        while (i < track->loop_count && track->loops[i].position != track->position) i++;
        if (i == track->loop_count) {
            if (i == 128) return false;
            track->loops[i].position = track->position;
            track->loops[i].repeats = body[1];
            track->loop_count++;
        } else if (forever && track->loops[i].tick == track->tick) {
            return false; /* a body of no ticks would repeat its events at this tick without end */
        }
        track->loops[i].tick = track->tick;
        if (forever || track->loops[i].repeats) {
            if (!forever) track->loops[i].repeats--;
            track->position = restart;
        } else {
            track->loops[i] = track->loops[--track->loop_count];
        }
        return true;
    }
    default:
        return false;
    }
}

int audio_compact_next(AudioCompact *seq, AudioCompactEvent *event)
{
    AudioCompactTrack *track = NULL;
    for (unsigned i = 0; i < AUDIO_RELEASE_TRACKS; i++) {
        AudioCompactTrack *candidate = &seq->tracks[i];
        if (candidate->active && (!track || candidate->tick < track->tick)) track = candidate;
    }
    if (!track) return 0;
    *event = (AudioCompactEvent){.tick = track->tick};
    int byte = track_byte(seq, track);
    if (byte < 0) return -1;
    if (byte == 0xff) {
        event->status = 0xff;
        if (!meta(seq, track, event)) return -1;
    } else {
        if (byte >= 0x80 && byte < 0xf0) {
            track->status = byte;
            byte = track_byte(seq, track);
        }
        if (!track->status || byte < 0 || byte >= 128) return -1;
        event->status = track->status;
        event->a = byte;
        unsigned kind = event->status >> 4;
        if (kind != 0xc && kind != 0xd) {
            byte = track_byte(seq, track);
            if (byte < 0 || byte >= 128) return -1;
            event->b = byte;
        }
        if (kind == 9 && !variable(seq, track, &event->value)) return -1;
    }
    if (track->active && !delta(seq, track)) return -1;
    return 1;
}
