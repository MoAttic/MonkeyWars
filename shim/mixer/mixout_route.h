/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef MIXOUT_ROUTE_H
#define MIXOUT_ROUTE_H

#include "mixout.h"

/* Moves interleaved frames from one speaker layout to another.
 *
 * Every source channel sits at an angle (front left minus 30 degrees, front center 0, the surrounds behind) and is
 * panned between the two nearest speakers of the destination with a constant power law, so one channel keeps its
 * energy whichever layout receives it. Mono is the exception: it takes the average of the channels it is given, so a
 * full scale stereo pair can never clip. A destination with a subwoofer is fed bass management: the low band of the
 * full range channels through a second order low pass. A source with an LFE channel plays it on the destination's LFE,
 * or on the two front speakers when there is none.
 *
 * DIRECT keeps each channel on the speaker of its own name and silences speakers the source has no channel for (stereo
 * on a 5.1 device plays on front left and right only). PAN spreads every channel over every speaker. */
typedef enum { MIXOUT_ROUTE_DIRECT, MIXOUT_ROUTE_PAN } MixoutRouteMode;

typedef struct {
    float a1, a2, b0, b1, b2; /* biquad coefficients */
    float x1, x2, y1, y2;     /* its state */
} MixoutLowpass;

typedef struct {
    size_t in_channels, out_channels;
    float gain[MIXOUT_CHANNELS_MAX][MIXOUT_CHANNELS_MAX]; /* [output][input] */
    float lfe_feed[MIXOUT_CHANNELS_MAX];                   /* the share of each input that goes to the bass filter */
    int lfe_out;                                           /* the output channel the bass filter feeds, or -1 */
    MixoutLowpass lowpass;
} MixoutRoute;

enum { MIXOUT_LFE_CUTOFF_HZ = 120 };

/* MIXOUT_UNSUPPORTED for a layout with no speaker map, MIXOUT_INVALID for a rate of zero or less. */
MixoutResult mixout_route_init(MixoutRoute *route, MixoutLayout from, MixoutLayout to, MixoutRouteMode mode, int rate);

/* Fills frames of out (route->out_channels each) from in (route->in_channels each). in and out do not overlap. */
void mixout_route_process(MixoutRoute *route, const float *in, float *out, size_t frames);

/* The angle in degrees of a channel in a layout, positive to the listener's right, in [-180, 180). */
float mixout_channel_azimuth(MixoutLayout layout, MixoutChannel channel);

void mixout_lowpass_init(MixoutLowpass *filter, float cutoff_hz, int rate);
float mixout_lowpass_step(MixoutLowpass *filter, float x);

#endif
