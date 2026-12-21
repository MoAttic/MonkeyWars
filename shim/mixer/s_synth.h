/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef S_SYNTH_H
#define S_SYNTH_H

#include "s_bank.h"
#include "s_reverb.h"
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
MixerSynth *S_SynthCreate(size_t voices, size_t aux_taps, size_t max_delay_frames);
void S_SynthDestroy(MixerSynth *synth);

/* Native counterparts of the players' alSyn voice operations. Pitch is source samples
 * per output frame, gain and send are linear [0,1], pan is 0 (left) to 127 (right).
 * Ramp lengths are device frames. The game ABI bridge belongs to release selection. */
MixerVoice *S_SynthVoiceAlloc(MixerSynth *synth);
void S_SynthVoiceFree(MixerVoice *voice);
bool S_SynthVoiceStart(MixerVoice *voice, const MixerWave *wave, float pitch, float gain,
                       unsigned pan, float send, size_t attack_frames);
void S_SynthForgetWave(MixerSynth *synth, const MixerWave *wave);
bool S_SynthVoicePlaying(const MixerVoice *voice);
void S_SynthVoiceStop(MixerVoice *voice);
bool S_SynthVoiceSetPitch(MixerVoice *voice, float pitch);
void S_SynthVoiceSetVolume(MixerVoice *voice, float gain, size_t ramp_frames);
void S_SynthVoiceSetPan(MixerVoice *voice, unsigned pan);
void S_SynthVoiceSetSend(MixerVoice *voice, float send);
/* Independent linear dry and wet gains. Start defaults to unity dry. */
void S_SynthVoiceSetMix(MixerVoice *voice, float dry, float wet);

/* Apply bank effect parameters translated to device frames and linear coefficients.
 * A zero delay with zero gains/feedback disables the tap. Changing delay clears its history. */
bool S_SynthSetReverb(MixerSynth *synth, size_t tap, MixerReverbTap params);

/* Select a shared-line aux effect instead of independent taps. Ownership
 * transfers to synth. Passing NULL restores the independent tap path. */
void S_SynthUseSections(MixerSynth *synth, MixerReverb *reverb);
/* Leave the shared-line effect's return out of the mix while it keeps running (its send and state are unchanged), so a capture
 * of the dry voices can sit beside one with the effect. */
void S_SynthMuteEffect(MixerSynth *synth, bool muted);

/* Replace an allocated physical slot belonging to synth. The displaced audio
 * fades while the replacement waits. Only use on slots without a pending handoff. */
void S_SynthVoiceReplace(MixerSynth *synth, MixerVoice *voice, size_t delay, size_t fade);
size_t S_SynthVoiceDelay(const MixerVoice *voice);
bool S_SynthVoicePending(const MixerVoice *voice);

/* Write interleaved left/right float frames. The sum is left unclipped. */
void S_SynthRender(MixerSynth *synth, float *stereo, size_t frames);
#endif
