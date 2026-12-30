/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A playback device that opens nothing: it records what the plugin asked for and lets a
 * test refuse an open.
 */
#ifndef AUDIO_EDGE_FAKE_OUT_H
#define AUDIO_EDGE_FAKE_OUT_H

#include <stddef.h>
#include <stdint.h>

#include "audio/s_out_sdl.h"

typedef struct FakeOut {
    size_t opens;      /* accepted and refused */
    size_t closes;     /* of a real device */
    size_t live;       /* devices open now */
    unsigned refuse;   /* the next opens to refuse */
    const char *error; /* what a refused open reports */
    uint32_t rate;     /* of the latest open */
    char device[160];  /* of the latest open */
    int channels;      /* of the latest open */
    bool spatial;      /* of the latest open */
    int frames;        /* of the latest open */
    int native;        /* channels the fake system reports, 0 for 2 */
    float gain;        /* of the open device */
    bool stopped;      /* the open device pulls no more */
    bool refuse_stop;  /* S_OutSdlStop fails */
    int status;        /* the failure S_OutSdlStatus tells next */
    S_OutPullFn pull;  /* of the latest accepted open */
    void *context;     /* of the latest accepted open */
} FakeOut;

extern FakeOut fake_out;

#endif
