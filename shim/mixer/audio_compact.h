/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AUDIO_COMPACT_H
#define AUDIO_COMPACT_H
#include "audio_release_assets.h"

typedef struct {
    size_t start, position, end, repeat, remaining;
    uint32_t tick;
    uint8_t status;
    bool active;
    unsigned loop_count;
    struct {
        size_t position;  /* the loop's end, after its meta event */
        uint32_t tick;    /* the track's tick when it last reached the end */
        unsigned repeats; /* jumps back still to take (an infinite loop never counts down) */
    } loops[128];
} AudioCompactTrack;

typedef struct {
    const uint8_t *data;
    size_t size;
    uint32_t division;
    AudioCompactTrack tracks[AUDIO_RELEASE_TRACKS];
} AudioCompact;

typedef struct {
    uint32_t tick, value;
    uint8_t status, a, b;
} AudioCompactEvent;

/* Host-order headers are produced by the game's pager. With host_header a header the pager left in the ROM's big endian
 * words is read too, when the host order does not fit. Event bytes stay in ROM order. */
bool audio_compact_open(AudioCompact *seq, const void *data, size_t size, bool host_header);
/* 1 = event, 0 = end, -1 = malformed. Meta events use status 0xff and subtype a. An infinite loop whose body takes no
 * ticks is malformed (its second pass ends at the tick the first did), so a stream gives a finite number of events at
 * any one tick. */
int audio_compact_next(AudioCompact *seq, AudioCompactEvent *event);
#endif
