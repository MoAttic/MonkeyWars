/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "s_players.h"
#include "s_audio_bridge.h"
#include <math.h>

enum { ATTACK = 1, DECAY, RELEASE };

static uint64_t frames(const AudioPlayerClock *clock, int32_t time)
{
    return time <= 0 ? 0 : ((uint64_t)time * clock->rate + 999999) / 1000000;
}

/* The legacy envelope mixer squares the combined voice gain before panning. */
static float envelope_gain(float gain)
{
    return gain * gain;
}

static MixerVoice *resolve(AudioPlayerClock *clock, const AudioVoice *voice)
{
    return S_HandleResolve(clock->handles, voice->key);
}

bool S_NoteVoicePlaying(AudioPlayerClock *clock, AudioVoice *voice)
{
    return S_SynthVoicePlaying(resolve(clock, voice));
}

void S_NoteVoiceClear(AudioPlayerClock *clock, AudioVoice *voice)
{
    if (voice->key.generation) S_HandleFree(clock->handles, voice->key);
    voice->key = (MixerVoiceKey){0};
    voice->phase = 0;
}

bool S_NoteVoiceStart(AudioPlayerClock *clock, AudioVoice *voice, AudioPatch patch,
                       float gain, float pitch, unsigned pan, unsigned send, unsigned priority)
{
    S_NoteVoiceClear(clock, voice);
    if (!patch.wave) return false;
    *voice = (AudioVoice){.patch = patch, .gain = gain, .pitch = pitch, .pan = pan, .send = send};
    voice->key = S_HandleAlloc(clock->handles, voice, priority, NULL);
    MixerVoice *physical = resolve(clock, voice);
    if (!physical) return false;
    uint64_t attack = frames(clock, patch.attack);
    if (!S_SynthVoiceStart(physical, patch.wave, patch.pitch * pitch,
                           envelope_gain(patch.gain * gain * patch.attack_gain), pan, 0, attack)) {
        S_NoteVoiceClear(clock, voice);
        return false;
    }
    float dry, wet;
    S_AudioMix(send, &dry, &wet);
    S_SynthVoiceSetMix(physical, dry, wet);
    voice->phase = ATTACK;
    voice->deadline = clock->now + attack + S_SynthVoiceDelay(physical);
    return true;
}

void S_NoteVoiceRelease(AudioPlayerClock *clock, AudioVoice *voice)
{
    MixerVoice *physical = resolve(clock, voice);
    if (!physical) {
        S_NoteVoiceClear(clock, voice);
        return;
    }
    if (voice->phase == RELEASE) return;
    uint64_t length = frames(clock, voice->patch.release);
    if (!length || S_SynthVoicePending(physical)) {
        S_NoteVoiceClear(clock, voice);
        return;
    }
    S_SynthVoiceSetVolume(physical, 0, length);
    voice->deadline = clock->now + length;
    voice->phase = RELEASE;
}

void S_NoteVoiceUpdate(AudioPlayerClock *clock, AudioVoice *voice)
{
    MixerVoice *physical = resolve(clock, voice);
    if (!physical) return;
    S_SynthVoiceSetPitch(physical, voice->patch.pitch * voice->pitch);
    S_SynthVoiceSetPan(physical, voice->pan);
    float dry, wet;
    S_AudioMix(voice->send, &dry, &wet);
    S_SynthVoiceSetMix(physical, dry, wet);
    if (voice->phase == RELEASE) return;
    float level = voice->patch.attack_gain;
    uint64_t ramp = 0;
    if (voice->phase == ATTACK && voice->deadline > clock->now)
        ramp = voice->deadline - clock->now;
    if (voice->phase == DECAY && voice->patch.decay >= 0) {
        level = voice->patch.decay_gain;
        if (voice->deadline > clock->now) ramp = voice->deadline - clock->now;
    }
    S_SynthVoiceSetVolume(physical, envelope_gain(voice->gain * voice->patch.gain * level), ramp);
}

void S_NoteVoiceService(AudioPlayerClock *clock, AudioVoice *voice)
{
    if (!voice->phase) return;
    if (!S_NoteVoicePlaying(clock, voice) ||
        (voice->phase == RELEASE && clock->now >= voice->deadline)) {
        S_NoteVoiceClear(clock, voice);
        return;
    }
    if (voice->phase == ATTACK && clock->now >= voice->deadline) {
        voice->phase = DECAY;
        voice->deadline = clock->now + frames(clock, voice->patch.decay);
        S_NoteVoiceUpdate(clock, voice);
    }
}

bool S_MusicOpen(AudioMusic *music, const void *data, size_t size, bool host_header)
{
    if (music->playing) return false;
    music->failed = !S_CompactOpen(&music->stream, data, size, host_header);
    if (!music->failed) {
        music->pending = S_CompactNext(&music->stream, &music->next);
        music->failed = music->pending < 0;
        music->tick = music->fraction = 0;
        music->tempo = 500000;
        music->volume = 1;
        for (unsigned ch = 0; ch < 16; ch++) {
            music->channels[ch].program = music->channels[ch].send = 0;
            music->channels[ch].volume = music->channels[ch].expression = 127;
            music->channels[ch].pan = 64;
            music->channels[ch].bend = 0;
        }
    }
    return !music->failed;
}

void S_MusicStart(AudioPlayerClock *clock, AudioMusic *music)
{
    if (music->playing || music->failed || music->pending <= 0) return;
    for (unsigned i = 0; i < AUDIO_MUSIC_NOTES; i++)
        S_NoteVoiceClear(clock, &music->notes[i].voice);
    music->frame = clock->now;
    music->playing = true;
}

void S_MusicStop(AudioPlayerClock *clock, AudioMusic *music)
{
    music->playing = false;
    for (unsigned i = 0; i < AUDIO_MUSIC_NOTES; i++)
        S_NoteVoiceRelease(clock, &music->notes[i].voice);
}

static void note_controls(AudioMusic *music, AudioNote *note, const AudioPatch *patch)
{
    unsigned ch = note->channel;
    note->voice.gain = (music->muted ? 0.f : music->volume) * (note->velocity / 127.0f) *
                       (music->channels[ch].volume / 127.0f) * (music->channels[ch].expression / 127.0f) *
                       AUDIO_SEQUENCE_FULL_SCALE;
    int pan = patch->pan + music->channels[ch].pan - 64;
    note->voice.pan = pan < 0 ? 0 : pan > 127 ? 127 : pan;
    note->voice.pitch = exp2f(music->channels[ch].bend * (patch->bend_cents / (8192.0f * 1200)));
    note->voice.send = music->channels[ch].send;
}

void S_MusicControls(AudioPlayerClock *clock, AudioMusic *music)
{
    for (unsigned i = 0; i < AUDIO_MUSIC_NOTES; i++) {
        AudioNote *note = &music->notes[i];
        if (!note->voice.phase) continue;
        note_controls(music, note, &note->voice.patch);
        S_NoteVoiceUpdate(clock, &note->voice);
    }
}

static void midi_event(AudioPlayerClock *clock, AudioMusic *music, AudioCompactEvent event)
{
    unsigned ch = event.status & 15;
    switch (event.status >> 4) {
    case 8:
    case 9: {
        AudioNote *free_note = NULL;
        for (unsigned i = 0; i < AUDIO_MUSIC_NOTES; i++) {
            AudioNote *note = &music->notes[i];
            if (!note->voice.phase && !free_note) free_note = note;
            if (note->channel == ch && note->key == event.a)
                S_NoteVoiceRelease(clock, &note->voice);
        }
        AudioPatch patch;
        if ((event.status >> 4) != 9 || !event.b || !free_note || !music->select ||
            !music->select(music->bank, music->channels[ch].program, ch, event.a, event.b, &patch)) break;
        free_note->channel = ch;
        free_note->key = event.a;
        free_note->velocity = event.b;
        free_note->end_tick = (uint64_t)event.tick + event.value;
        note_controls(music, free_note, &patch);
        AudioVoice *voice = &free_note->voice;
        S_NoteVoiceStart(clock, voice, patch, voice->gain, voice->pitch, voice->pan, voice->send, patch.priority);
        break;
    }
    case 0xa:
    case 0xd:
        for (unsigned i = 0; i < AUDIO_MUSIC_NOTES; i++) {
            AudioNote *note = &music->notes[i];
            if (!note->voice.phase || note->channel != ch) continue;
            if ((event.status >> 4) == 0xa && note->key != event.a) continue;
            note->velocity = (event.status >> 4) == 0xa ? event.b : event.a;
            note_controls(music, note, &note->voice.patch);
            S_NoteVoiceUpdate(clock, &note->voice);
        }
        break;
    case 0xb:
        switch (event.a) {
        case 7: music->channels[ch].volume = event.b; break;
        case 10: music->channels[ch].pan = event.b; break;
        case 11: music->channels[ch].expression = event.b; break;
        case 91: music->channels[ch].send = event.b; break;
        default: return;
        }
        S_MusicControls(clock, music);
        break;
    case 0xc:
        music->channels[ch].program = event.a;
        break;
    case 0xe:
        music->channels[ch].bend = (event.a | event.b << 7) - 8192;
        S_MusicControls(clock, music);
        break;
    case 0xf:
        if (event.a == 0x51) music->tempo = event.value;
        break;
    }
}

void S_MusicService(AudioPlayerClock *clock, AudioMusic *music)
{
    for (unsigned i = 0; i < AUDIO_MUSIC_NOTES; i++)
        S_NoteVoiceService(clock, &music->notes[i].voice);
    if (!music->playing) return;

    uint64_t divisor = (uint64_t)music->stream.division * 1000000;
    uint64_t per_tick = (uint64_t)music->tempo * clock->rate;
    /* Every event due by now plays. The stream gives a finite number of events at one tick (S_CompactNext), so
     * the walk ends at the first event or note end after now, at the stream's end, or at a malformed event. */
    for (;;) {
        AudioNote *ending = NULL;
        uint64_t tick = music->pending > 0 ? music->next.tick : UINT64_MAX;
        for (unsigned i = 0; i < AUDIO_MUSIC_NOTES; i++) {
            AudioNote *note = &music->notes[i];
            if (note->voice.phase && note->voice.phase != RELEASE && note->end_tick <= tick) {
                ending = note;
                tick = note->end_tick;
            }
        }
        if (tick == UINT64_MAX) {
            music->playing = false;
            return;
        }
        /* Split before multiplication so large tick gaps cannot overflow. */
        uint64_t elapsed = tick - music->tick;
        uint64_t units = elapsed * (per_tick % divisor) + music->fraction;
        uint64_t frame = music->frame + elapsed * (per_tick / divisor) + units / divisor;
        if (frame > clock->now) return;
        music->frame = frame;
        music->fraction = units % divisor;
        music->tick = tick;
        if (ending) {
            S_NoteVoiceRelease(clock, &ending->voice);
            continue;
        }
        midi_event(clock, music, music->next);
        per_tick = (uint64_t)music->tempo * clock->rate;
        music->pending = S_CompactNext(&music->stream, &music->next);
        if (music->pending < 0) break;
    }
    /* A malformed event: the song stops and its player reports it once (S_GamePlayersRender). */
    music->failed = true;
    S_MusicStop(clock, music);
}
