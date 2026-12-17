/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "mixout_route.h"

#include <math.h>
#include <string.h>

#define PI_F 3.14159265358979f
#define BASS_SHARE 0.25f

float mixout_channel_azimuth(MixoutLayout layout, MixoutChannel channel)
{
    switch (channel) {
    case MIXOUT_FRONT_LEFT: return -30.0f;
    case MIXOUT_FRONT_RIGHT: return 30.0f;
    case MIXOUT_REAR_LEFT: return layout == MIXOUT_7_1 ? -150.0f : -110.0f;
    case MIXOUT_REAR_RIGHT: return layout == MIXOUT_7_1 ? 150.0f : 110.0f;
    case MIXOUT_SIDE_LEFT: return -90.0f;
    case MIXOUT_SIDE_RIGHT: return 90.0f;
    default: return 0.0f;
    }
}

void mixout_lowpass_init(MixoutLowpass *filter, float cutoff_hz, int rate)
{
    const float omega = 2.0f * PI_F * cutoff_hz / (float)rate;
    const float alpha = sinf(omega) / (2.0f * 0.70710678f);
    const float c = cosf(omega), a0 = 1.0f + alpha;
    *filter = (MixoutLowpass){.b0 = (1.0f - c) * 0.5f / a0, .b1 = (1.0f - c) / a0, .b2 = (1.0f - c) * 0.5f / a0,
                              .a1 = -2.0f * c / a0, .a2 = (1.0f - alpha) / a0};
}

float mixout_lowpass_step(MixoutLowpass *filter, float x)
{
    const float y = filter->b0 * x + filter->b1 * filter->x1 + filter->b2 * filter->x2 - filter->a1 * filter->y1 -
                    filter->a2 * filter->y2;
    filter->x2 = filter->x1;
    filter->x1 = x;
    filter->y2 = filter->y1;
    filter->y1 = y;
    return y;
}

/* The speakers that play the full range: their index in the layout and their angle. */
typedef struct { int index[MIXOUT_CHANNELS_MAX]; float azimuth[MIXOUT_CHANNELS_MAX]; int count; } Speakers;

static Speakers speakers_of(MixoutLayout layout, const MixoutMapping *mapping)
{
    Speakers speakers = {.count = 0};
    for (size_t i = 0; i < mapping->count; ++i) {
        if (mapping->order[i] == MIXOUT_LFE) continue;
        int at = speakers.count++;
        const float azimuth = mixout_channel_azimuth(layout, mapping->order[i]);
        while (at > 0 && speakers.azimuth[at - 1] > azimuth) { /* sorted by angle: the pair around a source is adjacent */
            speakers.azimuth[at] = speakers.azimuth[at - 1];
            speakers.index[at] = speakers.index[at - 1];
            --at;
        }
        speakers.azimuth[at] = azimuth;
        speakers.index[at] = (int)i;
    }
    return speakers;
}

/* Constant power panning of a source at azimuth between the two speakers that enclose it. The gains add into gain[]. */
static void pan(const Speakers *speakers, float azimuth, float *gain)
{
    if (speakers->count == 1) {
        gain[speakers->index[0]] += 1.0f;
        return;
    }
    for (int i = 0; i < speakers->count; ++i) {
        const int next = (i + 1) % speakers->count;
        const float first = speakers->azimuth[i];
        float last = speakers->azimuth[next];
        float at = azimuth;
        if (last <= first) last += 360.0f;
        if (at < first) at += 360.0f;
        if (at > last) continue;
        const float t = last > first ? (at - first) / (last - first) : 0.0f;
        gain[speakers->index[i]] += cosf(t * PI_F * 0.5f);
        gain[speakers->index[next]] += sinf(t * PI_F * 0.5f);
        return;
    }
}

/* Stereo and mono carry no rear information. Spreading them over a layout that has rear speakers is the one place the
 * constant power pan is not enough: a front pair would land on the front speakers only. A left channel feeds the front
 * left, a share of the center, and the left side and rear speakers; the right channel mirrors it; mono fills the room
 * around the center. Each channel's weights are scaled to unit power. */
static bool spread(MixoutLayout from, MixoutChannel channel, const MixoutMapping *out, float *gain)
{
    if (from != MIXOUT_STEREO && from != MIXOUT_MONO) return false;
    bool rears = false;
    for (size_t o = 0; o < out->count; ++o) rears = rears || out->order[o] == MIXOUT_REAR_LEFT;
    if (!rears) return false;
    const bool left = channel == MIXOUT_FRONT_LEFT, right = channel == MIXOUT_FRONT_RIGHT;
    float power = 0.0f;
    for (size_t o = 0; o < out->count; ++o) {
        float w = 0.0f;
        switch (out->order[o]) {
        case MIXOUT_FRONT_LEFT: w = from == MIXOUT_MONO ? 0.35f : left ? 0.80f : 0.0f; break;
        case MIXOUT_FRONT_RIGHT: w = from == MIXOUT_MONO ? 0.35f : right ? 0.80f : 0.0f; break;
        case MIXOUT_FRONT_CENTER: w = from == MIXOUT_MONO ? 0.80f : 0.40f; break;
        case MIXOUT_SIDE_LEFT: w = from == MIXOUT_MONO ? 0.20f : left ? 0.35f : 0.0f; break;
        case MIXOUT_SIDE_RIGHT: w = from == MIXOUT_MONO ? 0.20f : right ? 0.35f : 0.0f; break;
        case MIXOUT_REAR_LEFT: w = from == MIXOUT_MONO ? 0.25f : left ? 0.45f : 0.0f; break;
        case MIXOUT_REAR_RIGHT: w = from == MIXOUT_MONO ? 0.25f : right ? 0.45f : 0.0f; break;
        default: break;
        }
        gain[o] = w;
        power += w * w;
    }
    for (size_t o = 0; o < out->count; ++o) gain[o] /= sqrtf(power);
    return true;
}

MixoutResult mixout_route_init(MixoutRoute *route, MixoutLayout from, MixoutLayout to, MixoutRouteMode mode, int rate)
{
    MixoutMapping in, out;
    if (!route) return MIXOUT_INVALID;
    *route = (MixoutRoute){.lfe_out = -1};
    if (mixout_mapping(from, &in) != MIXOUT_OK || mixout_mapping(to, &out) != MIXOUT_OK) return MIXOUT_UNSUPPORTED;
    if (rate <= 0) return MIXOUT_INVALID;
    route->in_channels = in.count;
    route->out_channels = out.count;
    const Speakers speakers = speakers_of(to, &out);
    int out_lfe = -1, full_range_in = 0;
    for (size_t o = 0; o < out.count; ++o)
        if (out.order[o] == MIXOUT_LFE) out_lfe = (int)o;
    for (size_t i = 0; i < in.count; ++i)
        if (in.order[i] != MIXOUT_LFE) ++full_range_in;
    bool in_has_lfe = full_range_in != (int)in.count;

    for (size_t i = 0; i < in.count; ++i) {
        const MixoutChannel channel = in.order[i];
        float gain[MIXOUT_CHANNELS_MAX] = {0};
        if (channel == MIXOUT_LFE) {
            if (out_lfe >= 0) gain[out_lfe] = 1.0f;
            else if (to != MIXOUT_MONO) pan(&speakers, 0.0f, gain); /* mono drops the subwoofer: it would push the sum past full scale */
        } else {
            int same = -1;
            for (size_t o = 0; o < out.count; ++o)
                if (out.order[o] == channel) same = (int)o;
            if (mode == MIXOUT_ROUTE_DIRECT && same >= 0) gain[same] = 1.0f;
            else if (mode == MIXOUT_ROUTE_PAN && spread(from, channel, &out, gain)) {}
            else pan(&speakers, mixout_channel_azimuth(from, channel), gain);
        }
        const float share = to == MIXOUT_MONO && full_range_in > 0 ? 1.0f / (float)full_range_in : 1.0f;
        for (size_t o = 0; o < out.count; ++o) route->gain[o][i] = gain[o] * share;
        if (out_lfe >= 0 && channel != MIXOUT_LFE && !in_has_lfe && mode == MIXOUT_ROUTE_PAN)
            route->lfe_feed[i] = BASS_SHARE;
    }
    route->lfe_out = out_lfe >= 0 && !in_has_lfe && mode == MIXOUT_ROUTE_PAN ? out_lfe : -1;
    mixout_lowpass_init(&route->lowpass, (float)MIXOUT_LFE_CUTOFF_HZ, rate);
    return MIXOUT_OK;
}

void mixout_route_process(MixoutRoute *route, const float *in, float *out, size_t frames)
{
    for (size_t f = 0; f < frames; ++f) {
        const float *source = in + f * route->in_channels;
        float *target = out + f * route->out_channels;
        for (size_t o = 0; o < route->out_channels; ++o) {
            float sum = 0.0f;
            for (size_t i = 0; i < route->in_channels; ++i) sum += route->gain[o][i] * source[i];
            target[o] = sum;
        }
        if (route->lfe_out >= 0) {
            float bass = 0.0f;
            for (size_t i = 0; i < route->in_channels; ++i) bass += route->lfe_feed[i] * source[i];
            target[route->lfe_out] += mixout_lowpass_step(&route->lowpass, bass);
        }
    }
}
