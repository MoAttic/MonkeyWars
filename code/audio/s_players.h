/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef S_PLAYERS_H
#define S_PLAYERS_H
#include "s_compact.h"
#include "s_handles.h"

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

bool S_NoteVoiceStart(AudioPlayerClock *clock, AudioVoice *voice, AudioPatch patch,
                       float gain, float pitch, unsigned pan, unsigned send, unsigned priority);
void S_NoteVoiceRelease(AudioPlayerClock *clock, AudioVoice *voice);
void S_NoteVoiceClear(AudioPlayerClock *clock, AudioVoice *voice);
void S_NoteVoiceUpdate(AudioPlayerClock *clock, AudioVoice *voice);
bool S_NoteVoicePlaying(AudioPlayerClock *clock, AudioVoice *voice);
void S_NoteVoiceService(AudioPlayerClock *clock, AudioVoice *voice);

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

bool S_MusicOpen(AudioMusic *music, const void *data, size_t size, bool host_header);
void S_MusicStart(AudioPlayerClock *clock, AudioMusic *music);
void S_MusicStop(AudioPlayerClock *clock, AudioMusic *music);
void S_MusicControls(AudioPlayerClock *clock, AudioMusic *music);
void S_MusicService(AudioPlayerClock *clock, AudioMusic *music);
#endif
