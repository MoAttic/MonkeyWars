/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "mixer_voice.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

struct MixerVoice {
    const MixerWave *wave;
    double position;
    float pitch, gain, target, step, left, right, dry, send;
    size_t ramp, delay;
    uint32_t loops;
    bool allocated, wrapped;
};

typedef struct {
    MixerReverbTap params;
    float *history;
    float filtered;
    size_t cursor;
} Tap;

struct MixerSynth {
    MixerVoice *voices, *retiring;
    Tap *taps;
    MixerReverb *reverb;
    size_t voice_count, tap_count, max_delay;
    bool effect_muted; /* the shared-line effect runs but its return is left out of the mix */
};

MixerSynth *mixer_synth_create(size_t voices, size_t aux_taps, size_t max_delay_frames)
{
    if (!voices || (aux_taps && !max_delay_frames)) return NULL;
    MixerSynth *synth = calloc(1, sizeof *synth);
    if (!synth) return NULL;
    synth->voices = calloc(voices, sizeof *synth->voices);
    synth->retiring = calloc(voices, sizeof *synth->retiring);
    synth->taps = aux_taps ? calloc(aux_taps, sizeof *synth->taps) : NULL;
    if (!synth->voices || !synth->retiring || (aux_taps && !synth->taps)) {
        mixer_synth_destroy(synth);
        return NULL;
    }
    synth->voice_count = voices;
    synth->tap_count = aux_taps;
    synth->max_delay = max_delay_frames;
    for (size_t i = 0; i < aux_taps; ++i) {
        synth->taps[i].history = calloc(max_delay_frames, sizeof(float));
        if (!synth->taps[i].history) {
            mixer_synth_destroy(synth);
            return NULL;
        }
    }
    return synth;
}

void mixer_synth_destroy(MixerSynth *synth)
{
    if (!synth) return;
    for (size_t i = 0; i < synth->tap_count; ++i) free(synth->taps[i].history);
    mixer_reverb_destroy(synth->reverb);
    free(synth->taps);
    free(synth->retiring);
    free(synth->voices);
    free(synth);
}

MixerVoice *mixer_voice_alloc(MixerSynth *synth)
{
    for (size_t i = 0; i < synth->voice_count; ++i) {
        MixerVoice *voice = &synth->voices[i];
        if (!voice->allocated) {
            *voice = (MixerVoice){.allocated = true};
            return voice;
        }
    }
    return NULL;
}

#ifdef RAGE_NO_SDK_AUDIO
void mixer_synth_forget_wave(MixerSynth *synth, const MixerWave *wave)
{
    for (size_t i = 0; i < synth->voice_count; i++) {
        if (synth->retiring[i].wave == wave) mixer_voice_stop(&synth->retiring[i]);
    }
}

bool mixer_voice_playing(const MixerVoice *voice)
{
    return voice && voice->wave;
}

#endif

void mixer_voice_stop(MixerVoice *voice) { voice->wave = NULL; }
void mixer_voice_free(MixerVoice *voice) { *voice = (MixerVoice){0}; }

static float unit_gain(float gain)
{
    return gain > 0 ? fminf(gain, 1) : 0;
}

bool mixer_voice_set_pitch(MixerVoice *voice, float pitch)
{
    if (!isfinite(pitch) || pitch <= 0) return false;
    voice->pitch = pitch;
    return true;
}

void mixer_voice_set_volume(MixerVoice *voice, float gain, size_t ramp_frames)
{
    voice->target = unit_gain(gain);
    voice->ramp = ramp_frames;
    if (ramp_frames)
        voice->step = (voice->target - voice->gain) / (float)ramp_frames;
    else
        voice->gain = voice->target;
}

void mixer_voice_set_pan(MixerVoice *voice, unsigned pan)
{
    const float angle = (float)pan * (1.57079632679f / 127);
    voice->left = pan >= 127 ? 0 : cosf(angle);
    voice->right = pan >= 127 ? 1 : sinf(angle);
}

void mixer_voice_set_send(MixerVoice *voice, float send) { voice->send = unit_gain(send); }
void mixer_voice_set_mix(MixerVoice *voice, float dry, float wet)
{
    voice->dry = unit_gain(dry);
    mixer_voice_set_send(voice, wet);
}

bool mixer_voice_start(MixerVoice *voice, const MixerWave *wave, float pitch, float gain,
                       unsigned pan, float send, size_t attack_frames)
{
    /* A wave of a lazy bank is decoded the first time a voice plays it. */
    if (wave && !wave->pcm && wave->lazy) (void)wave->lazy->ready(wave);
    if (!voice->allocated || !wave || !wave->count ||
#ifdef RAGE_NO_SDK_AUDIO
        (!wave->pcm && !wave->read_sample) ||
#else
        !wave->pcm ||
#endif
        (wave->loopCount && (wave->loopStart >= wave->loopEnd || wave->loopEnd > wave->count)) ||
        !mixer_voice_set_pitch(voice, pitch))
        return false;
    voice->wave = wave;
    voice->position = 0;
    voice->gain = 0;
    voice->loops = wave->loopCount;
    voice->wrapped = false;
    mixer_voice_set_volume(voice, gain, attack_frames);
    mixer_voice_set_pan(voice, pan);
    mixer_voice_set_mix(voice, 1, send);
    return true;
}

bool mixer_synth_set_reverb(MixerSynth *synth, size_t tap, MixerReverbTap params)
{
    if (tap >= synth->tap_count || params.delay_frames > synth->max_delay ||
        !(fabsf(params.feedback) < 1) || !(params.damping >= 0 && params.damping < 1) ||
        !isfinite(params.left) || !isfinite(params.right) ||
        (!params.delay_frames && (params.feedback || params.left || params.right)))
        return false;
    Tap *effect = &synth->taps[tap];
    if (effect->params.delay_frames != params.delay_frames) {
        memset(effect->history, 0, synth->max_delay * sizeof *effect->history);
        effect->filtered = 0;
        effect->cursor = 0;
    }
    effect->params = params;
    return true;
}

static float pcm(const MixerWave *wave, uint32_t i, bool wrapped)
{
    if (i >= wave->count) return 0;
#ifdef RAGE_NO_SDK_AUDIO
    if (wave->read_sample) return wave->read_sample(i) * (1.0f / 32768);
#endif
    const int16_t sample = wrapped && wave->loopPcm && i >= wave->loopStart && i < wave->loopEnd
        ? wave->loopPcm[i - wave->loopStart] : wave->pcm[i];
    return sample * (1.0f / 32768);
}

static float voice_frame(MixerVoice *voice)
{
    const MixerWave *wave = voice->wave;
    const uint32_t at = (uint32_t)voice->position;
    const float fraction = (float)(voice->position - at);
    const bool wrap_next = voice->loops && at + 1 == wave->loopEnd;
    const float first = pcm(wave, at, voice->wrapped);
    const float next = wrap_next ? pcm(wave, wave->loopStart, true) : pcm(wave, at + 1, voice->wrapped);
    const float output = (first + (next - first) * fraction) * voice->gain;
    if (voice->ramp) {
        --voice->ramp;
        voice->gain = voice->ramp ? voice->gain + voice->step : voice->target;
    }

    voice->position += voice->pitch;
    if (voice->loops && voice->position >= wave->loopEnd) {
        const double length = wave->loopEnd - wave->loopStart;
        const double overflow = voice->position - wave->loopEnd;
        const double wraps = floor(overflow / length) + 1;
        if (voice->loops == UINT32_MAX) {
            voice->position = wave->loopStart + fmod(overflow, length);
        } else {
            const uint32_t used = wraps >= voice->loops ? voice->loops : (uint32_t)wraps;
            voice->position -= used * length;
            voice->loops -= used;
        }
        voice->wrapped = true;
    }
    if (voice->position >= wave->count) mixer_voice_stop(voice);
    return output;
}

void mixer_synth_use_sections(MixerSynth *synth, MixerReverb *reverb)
{
    if (synth->reverb == reverb) return;
    mixer_reverb_destroy(synth->reverb);
    synth->reverb = reverb;
}

void mixer_synth_mute_effect(MixerSynth *synth, bool muted)
{
    synth->effect_muted = muted;
}

#ifdef RAGE_NO_SDK_AUDIO
size_t mixer_voice_delay(const MixerVoice *voice) { return voice->delay; }
#endif
bool mixer_voice_pending(const MixerVoice *voice) { return voice->delay != 0; }

void mixer_voice_replace(MixerSynth *synth, MixerVoice *voice, size_t delay, size_t fade)
{
    MixerVoice *tail = &synth->retiring[voice - synth->voices];
    *tail = *voice;
    mixer_voice_set_volume(tail, 0, fade);
    *voice = (MixerVoice){.allocated = true, .delay = delay};
}

static void mix_voice(MixerVoice *voice, float *left, float *right, float *send, bool stereo_send)
{
    if (!voice->wave) return;
    const float sample = voice_frame(voice);
    *left += sample * voice->left * voice->dry;
    *right += sample * voice->right * voice->dry;
    const float mono = stereo_send ? (voice->left + voice->right) * 0.70710678118f : 1;
    *send += sample * voice->send * mono;
}

void mixer_synth_render(MixerSynth *synth, float *stereo, size_t frames)
{
    for (size_t frame = 0; frame < frames; ++frame) {
        float left = 0, right = 0, send = 0;
        for (size_t i = 0; i < synth->voice_count; ++i) {
            MixerVoice *voice = &synth->voices[i];
            if (voice->delay) {
                mix_voice(&synth->retiring[i], &left, &right, &send, synth->reverb != NULL);
                --voice->delay;
            } else {
                mix_voice(voice, &left, &right, &send, synth->reverb != NULL);
            }
        }
        if (synth->reverb) {
            const float wet = mixer_reverb_sample(synth->reverb, send);
            if (!synth->effect_muted) {
                left += wet;
                right += wet;
            }
        }
        for (size_t i = 0; !synth->reverb && i < synth->tap_count; ++i) {
            Tap *tap = &synth->taps[i];
            const MixerReverbTap p = tap->params;
            if (!p.delay_frames) continue;
            const float delayed = tap->history[tap->cursor];
            tap->filtered = delayed * (1 - p.damping) + tap->filtered * p.damping;
            tap->history[tap->cursor] = send + tap->filtered * p.feedback;
            if (++tap->cursor == p.delay_frames) tap->cursor = 0;
            left += tap->filtered * p.left;
            right += tap->filtered * p.right;
        }
        *stereo++ = left;
        *stereo++ = right;
    }
}
