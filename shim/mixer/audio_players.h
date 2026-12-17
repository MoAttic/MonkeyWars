/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AUDIO_PLAYERS_H
#define AUDIO_PLAYERS_H
#include "audio_compact.h"
#include "mixer_handles.h"

typedef struct {
    const MixerWave *wave;
    int32_t attack, decay, release;
    float attack_gain, decay_gain, gain, pitch;
    uint8_t pan, priority;
    uint16_t bend_cents;
} AudioPatch;

typedef struct {
    MixerVoiceKey key;
    AudioPatch patch;
    uint64_t deadline;
    unsigned phase;
    float gain, pitch;
    unsigned pan, send;
} AudioVoice;

typedef struct {
    MixerSynth *synth;
    MixerHandles *handles;
    uint64_t now;
    unsigned rate;
} AudioPlayerClock;

bool audio_voice_start(AudioPlayerClock *clock, AudioVoice *voice, AudioPatch patch,
                       float gain, float pitch, unsigned pan, unsigned send, unsigned priority);
void audio_voice_release(AudioPlayerClock *clock, AudioVoice *voice);
void audio_voice_clear(AudioPlayerClock *clock, AudioVoice *voice);
void audio_voice_update(AudioPlayerClock *clock, AudioVoice *voice);
bool audio_voice_playing(AudioPlayerClock *clock, AudioVoice *voice);
void audio_voice_service(AudioPlayerClock *clock, AudioVoice *voice);

typedef bool (*AudioSelectPatch)(const void *bank, unsigned program, unsigned channel,
                                 unsigned key, unsigned velocity, AudioPatch *patch);

typedef struct {
    AudioVoice voice;
    uint64_t end_tick;
    uint8_t channel, key, velocity;
} AudioNote;

enum { AUDIO_MUSIC_NOTES = 64 };

/* The Original sequence player (libaudio __vsVol) forms a note volume as
 * ((tremolo * velocity * envelope) >> 6) * ((sample volume * player volume * channel volume) >> 14) >> 15,
 * all with 7 bit controls and a 15 bit player volume. Every control at full scale gives 31504 of 32768,
 * not the full 32768, and the envelope mixer squares it. The note gain is scaled by that ratio so a
 * full scale note is as loud as the Original's. */
enum { AUDIO_SEQUENCE_FULL_Q15 = ((((127 * 127 * 127) >> 6) * ((127 * 32767 * 127) >> 14)) >> 15) };
#define AUDIO_SEQUENCE_FULL_SCALE ((float)AUDIO_SEQUENCE_FULL_Q15 / 32768.0f)
typedef struct {
    AudioCompact stream;
    AudioCompactEvent next;
    int pending;
    bool playing, failed;
    uint64_t tick, frame, fraction;
    uint32_t tempo;
    float volume;
    bool muted;
    AudioSelectPatch select;
    const void *bank;
    struct {
        uint8_t program, volume, expression, pan, send;
        int bend;
    } channels[16];
    AudioNote notes[AUDIO_MUSIC_NOTES];
} AudioMusic;

bool audio_music_open(AudioMusic *music, const void *data, size_t size, bool host_header);
void audio_music_start(AudioPlayerClock *clock, AudioMusic *music);
void audio_music_stop(AudioPlayerClock *clock, AudioMusic *music);
void audio_music_controls(AudioPlayerClock *clock, AudioMusic *music);
void audio_music_service(AudioPlayerClock *clock, AudioMusic *music);
#endif
