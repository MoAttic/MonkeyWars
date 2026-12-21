/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef S_OUT_HRTF_H
#define S_OUT_HRTF_H

#include "s_out.h"

/* A binaural spatializer: every speaker channel of a layout becomes a virtual speaker at its angle and is heard through
 * two ears on headphones.
 *
 * Without a measured profile the head is modelled: the ear on the far side hears the sound later (the interaural time
 * difference of a spherical head, Woodworth's formula), quieter (the interaural level difference, power normalized so
 * a source keeps its energy), and duller (a low pass that deepens as the source moves to the side), which is also the
 * crossfeed of speakers into the opposite ear. Sources behind the head lose their top end. The subwoofer channel is
 * heard by both ears alike.
 *
 * With a profile (impulse responses per measured direction, the shape a SOFA file or a Steam Audio HRTF holds once
 * decoded) each channel is convolved with the responses of the nearest direction. The caller decodes the file; this
 * module takes only the numbers. */
typedef struct {
    int rate;               /* the profile's sample rate: must be the device's */
    int taps;               /* impulse length, 1 to MIXOUT_HRTF_TAPS_MAX */
    int count;              /* measured directions */
    const float *azimuth;   /* count angles in degrees, positive to the right, in the order of the responses */
    const float *left;      /* count * taps samples: the left ear's responses */
    const float *right;     /* count * taps samples: the right ear's responses */
} MixoutHrtfProfile;

enum { MIXOUT_HRTF_TAPS_MAX = 512 };

typedef struct MixoutHrtf MixoutHrtf;

/* A spatializer for frames of the layout at rate Hz. profile is NULL for the head model. MIXOUT_INVALID for a profile
 * that is empty, too long or at another rate; MIXOUT_UNSUPPORTED for a layout without a speaker map. */
MixoutResult S_OutHrtfOpen(MixoutHrtf **out, MixoutLayout from, int rate, const MixoutHrtfProfile *profile);

/* Fills frames of interleaved left and right ears from frames of the layout. */
void S_OutHrtfProcess(MixoutHrtf *hrtf, const float *in, float *stereo, size_t frames);

void S_OutHrtfClose(MixoutHrtf *hrtf);

/* The head model's time difference in seconds for a source at azimuth degrees (the far ear's delay, never negative). */
float S_OutHrtfItdSeconds(float azimuth);
/* The head model's level difference in decibels between the near and the far ear. */
float S_OutHrtfIldDb(float azimuth);

#endif
