/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef MIXER_VOICE_H
#define MIXER_VOICE_H

#include "mixer_bank.h"
#include "mixer_reverb.h"
#include <stdbool.h>

typedef struct MixerSynth MixerSynth;
typedef struct MixerVoice MixerVoice;

typedef struct {
    size_t delay_frames;
    float feedback;
    float damping; /* 0 passes the delayed sample, nearer 1 smooths it */
    float left, right; /* wet return gains */
} MixerReverbTap;

/* Fixed pool and delay storage. Calls, including render, must be serialized by the owner.
 * Wave storage must outlive its playing voices. No allocations occur in render. */
MixerSynth *mixer_synth_create(size_t voices, size_t aux_taps, size_t max_delay_frames);
void mixer_synth_destroy(MixerSynth *synth);

/* Native counterparts of the players' alSyn voice operations. Pitch is source samples
 * per output frame, gain and send are linear [0,1], pan is 0 (left) to 127 (right).
 * Ramp lengths are device frames. The game ABI bridge belongs to release selection. */
MixerVoice *mixer_voice_alloc(MixerSynth *synth);
void mixer_voice_free(MixerVoice *voice);
bool mixer_voice_start(MixerVoice *voice, const MixerWave *wave, float pitch, float gain,
                       unsigned pan, float send, size_t attack_frames);
#ifdef RAGE_NO_SDK_AUDIO
void mixer_synth_forget_wave(MixerSynth *synth, const MixerWave *wave);
#endif
#ifdef RAGE_NO_SDK_AUDIO
bool mixer_voice_playing(const MixerVoice *voice);
#endif
void mixer_voice_stop(MixerVoice *voice);
bool mixer_voice_set_pitch(MixerVoice *voice, float pitch);
void mixer_voice_set_volume(MixerVoice *voice, float gain, size_t ramp_frames);
void mixer_voice_set_pan(MixerVoice *voice, unsigned pan);
void mixer_voice_set_send(MixerVoice *voice, float send);
/* Independent linear dry and wet gains. Start defaults to unity dry. */
void mixer_voice_set_mix(MixerVoice *voice, float dry, float wet);

/* Apply bank effect parameters translated to device frames and linear coefficients.
 * A zero delay with zero gains/feedback disables the tap. Changing delay clears its history. */
bool mixer_synth_set_reverb(MixerSynth *synth, size_t tap, MixerReverbTap params);

/* Select a shared-line aux effect instead of independent taps. Ownership
 * transfers to synth. Passing NULL restores the independent tap path. */
void mixer_synth_use_sections(MixerSynth *synth, MixerReverb *reverb);
/* Leave the shared-line effect's return out of the mix while it keeps running (its send and state are unchanged), so a capture
 * of the dry voices can sit beside one with the effect. */
void mixer_synth_mute_effect(MixerSynth *synth, bool muted);

/* Replace an allocated physical slot belonging to synth. The displaced audio
 * fades while the replacement waits. Only use on slots without a pending handoff. */
void mixer_voice_replace(MixerSynth *synth, MixerVoice *voice, size_t delay, size_t fade);
#ifdef RAGE_NO_SDK_AUDIO
size_t mixer_voice_delay(const MixerVoice *voice);
#endif
bool mixer_voice_pending(const MixerVoice *voice);

/* Write interleaved left/right float frames. The sum is left unclipped. */
void mixer_synth_render(MixerSynth *synth, float *stereo, size_t frames);
#endif
