/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "mixout_hrtf.h"
#include "mixout_route.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PI_F 3.14159265358979f
#define HEAD_RADIUS_M 0.0875f
#define SPEED_OF_SOUND 343.0f
#define ILD_MAX_DB 6.0f
#define REAR_CUTOFF_HZ 6000.0f

enum { DELAY = 128, KIND_SKIP = 0, KIND_BASS, KIND_MODEL, KIND_FIR };

typedef struct {
    int kind;
    float near_gain, far_gain, delay_samples;
    bool far_is_right, rear;
    float delay[DELAY];
    unsigned write;
    float far_a, far_state, rear_a, rear_state;
    const float *ir_left, *ir_right; /* the FIR kind: the nearest direction's responses */
    float history[MIXOUT_HRTF_TAPS_MAX];
    unsigned pos;
} Voice;

struct MixoutHrtf {
    size_t channels;
    int taps;
    Voice voice[MIXOUT_CHANNELS_MAX];
};

float mixout_hrtf_itd_seconds(float azimuth)
{
    const float lateral = fabsf(asinf(sinf(azimuth * PI_F / 180.0f)));
    return HEAD_RADIUS_M / SPEED_OF_SOUND * (lateral + sinf(lateral));
}

float mixout_hrtf_ild_db(float azimuth)
{
    return ILD_MAX_DB * fabsf(sinf(azimuth * PI_F / 180.0f));
}

static float one_pole(float cutoff, int rate)
{
    const float limit = 0.45f * (float)rate;
    return expf(-2.0f * PI_F * (cutoff < limit ? cutoff : limit) / (float)rate);
}

static float angle_between(float a, float b)
{
    float d = fabsf(a - b);
    d = fmodf(d, 360.0f);
    return d > 180.0f ? 360.0f - d : d;
}

static void shape_model(Voice *voice, float azimuth, int rate)
{
    const float side = sinf(azimuth * PI_F / 180.0f);
    const float ild = mixout_hrtf_ild_db(azimuth);
    const float near = powf(10.0f, ild / 40.0f), far = powf(10.0f, -ild / 40.0f);
    const float norm = sqrtf(near * near + far * far);
    voice->kind = KIND_MODEL;
    voice->near_gain = near / norm;
    voice->far_gain = far / norm;
    voice->delay_samples = mixout_hrtf_itd_seconds(azimuth) * (float)rate;
    if (voice->delay_samples > (float)(DELAY - 8)) voice->delay_samples = (float)(DELAY - 8);
    voice->far_is_right = side <= 0.0f;
    voice->far_a = fabsf(side) < 1e-3f ? 0.0f : one_pole(18000.0f * (1.0f - fabsf(side)) + 1500.0f * fabsf(side), rate);
    voice->rear = fabsf(azimuth) > 90.0f;
    voice->rear_a = one_pole(REAR_CUTOFF_HZ, rate);
}

MixoutResult mixout_hrtf_open(MixoutHrtf **out, MixoutLayout from, int rate, const MixoutHrtfProfile *profile)
{
    MixoutMapping mapping;
    if (!out) return MIXOUT_INVALID;
    *out = NULL;
    if (mixout_mapping(from, &mapping) != MIXOUT_OK) return MIXOUT_UNSUPPORTED;
    if (rate <= 0) return MIXOUT_INVALID;
    if (profile && (profile->rate != rate || profile->taps < 1 || profile->taps > MIXOUT_HRTF_TAPS_MAX ||
                    profile->count < 1 || !profile->azimuth || !profile->left || !profile->right))
        return MIXOUT_INVALID;
    MixoutHrtf *hrtf = calloc(1, sizeof *hrtf);
    if (!hrtf) return MIXOUT_DEVICE_ERROR;
    hrtf->channels = mapping.count;
    hrtf->taps = profile ? profile->taps : 0;
    for (size_t i = 0; i < mapping.count; ++i) {
        Voice *voice = &hrtf->voice[i];
        if (mapping.order[i] == MIXOUT_LFE) {
            voice->kind = KIND_BASS;
            continue;
        }
        const float azimuth = mixout_channel_azimuth(from, mapping.order[i]);
        if (!profile) {
            shape_model(voice, azimuth, rate);
            continue;
        }
        int nearest = 0;
        for (int d = 1; d < profile->count; ++d)
            if (angle_between(profile->azimuth[d], azimuth) < angle_between(profile->azimuth[nearest], azimuth))
                nearest = d;
        voice->kind = KIND_FIR;
        voice->ir_left = profile->left + (size_t)nearest * (size_t)profile->taps;
        voice->ir_right = profile->right + (size_t)nearest * (size_t)profile->taps;
    }
    *out = hrtf;
    return MIXOUT_OK;
}

void mixout_hrtf_close(MixoutHrtf *hrtf)
{
    free(hrtf);
}

static float delayed(const Voice *voice, float samples)
{
    const unsigned whole = (unsigned)samples;
    const float fraction = samples - (float)whole;
    const float a = voice->delay[(voice->write - whole) % DELAY];
    const float b = voice->delay[(voice->write - whole - 1) % DELAY];
    return a + fraction * (b - a);
}

static void model_frame(Voice *voice, float x, float *left, float *right)
{
    if (voice->rear) {
        voice->rear_state = (1.0f - voice->rear_a) * x + voice->rear_a * voice->rear_state;
        x = voice->rear_state;
    }
    voice->write = (voice->write + 1) % DELAY;
    voice->delay[voice->write] = x;
    const float heard_late = delayed(voice, voice->delay_samples) * voice->far_gain;
    voice->far_state = (1.0f - voice->far_a) * heard_late + voice->far_a * voice->far_state;
    const float near = x * voice->near_gain;
    if (voice->far_is_right) {
        *left += near;
        *right += voice->far_state;
    } else {
        *right += near;
        *left += voice->far_state;
    }
}

static void fir_frame(Voice *voice, int taps, float x, float *left, float *right)
{
    voice->pos = (voice->pos + 1) % (unsigned)taps;
    voice->history[voice->pos] = x;
    float l = 0.0f, r = 0.0f;
    for (int k = 0; k < taps; ++k) {
        const float h = voice->history[(voice->pos + (unsigned)taps - (unsigned)k) % (unsigned)taps];
        l += voice->ir_left[k] * h;
        r += voice->ir_right[k] * h;
    }
    *left += l;
    *right += r;
}

void mixout_hrtf_process(MixoutHrtf *hrtf, const float *in, float *stereo, size_t frames)
{
    for (size_t f = 0; f < frames; ++f) {
        float left = 0.0f, right = 0.0f;
        for (size_t c = 0; c < hrtf->channels; ++c) {
            Voice *voice = &hrtf->voice[c];
            const float x = in[f * hrtf->channels + c];
            if (voice->kind == KIND_BASS) {
                left += x * 0.70710678f;
                right += x * 0.70710678f;
            } else if (voice->kind == KIND_MODEL) {
                model_frame(voice, x, &left, &right);
            } else if (voice->kind == KIND_FIR) {
                fir_frame(voice, hrtf->taps, x, &left, &right);
            }
        }
        stereo[2 * f] = left;
        stereo[2 * f + 1] = right;
    }
}
