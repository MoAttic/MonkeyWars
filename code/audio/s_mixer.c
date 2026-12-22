/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_mixer.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "audio/s_thread.h"
#include "motech/status.h"

constexpr int64_t UNITY = 4096; /* Q12 */
constexpr uint32_t MIN_RATE = 8000;
constexpr uint32_t MAX_RATE = 192000;
constexpr uint64_t MAX_FRAMES = 1ull << 30;
constexpr size_t CHUNK_FRAMES = 512;
constexpr size_t RECENT_STARTS = 16;
constexpr uint32_t RESTART_GUARD_MS = 60; /* a one shot is not started again within this time of its last start */

typedef enum CommandKind : uint32_t {
    CMD_PLAY = 1,
    CMD_STOP,
    CMD_GAIN,
    CMD_MUSIC_PLAY,
    CMD_MUSIC_STOP,
    CMD_PAN,
    CMD_PITCH,
    CMD_MUSIC_FADE
} CommandKind;

typedef struct CmdPlay {
    const MoTechPcm *pcm;
    float gain;
    float pan;
    int32_t slot;
    int32_t id;
    uint32_t audio_class;
    uint8_t loop;
} CmdPlay;

typedef struct CmdVoice {
    int32_t slot;
    int32_t id;
    float value; /* gain, pan or pitch by command kind */
} CmdVoice;

typedef struct CmdFade {
    float target;
    uint32_t milliseconds;
} CmdFade;

typedef struct CmdMusic {
    S_MidiSong *song;
    float gain;
    uint8_t loop;
} CmdMusic;

typedef struct Voice {
    int id; /* 0 when free, owned by the audio side */
    const MoTechPcm *pcm;
    uint32_t audio_class;
    int64_t gain; /* Q12 */
    int64_t pan_l, pan_r;
    bool loop;
    uint64_t pos;  /* source frame in 32.32 fixed point */
    uint64_t base_step; /* source frames per output frame at pitch 1, 32.32 */
    uint64_t step;      /* source frames per output frame, 32.32 */
} Voice;

/* One accepted one shot start, kept so the same sound is not restarted every game frame. */
typedef struct RecentStart {
    const MoTechPcm *pcm;
    uint64_t at; /* the mixer clock at the start */
} RecentStart;

struct S_Mixer {
    uint32_t rate;
    const MoTechCvar *volume;
    const MoTechCvar *music_volume;
    S_CommandRing ring;
    _Atomic int next_id;                         /* producer only */
    _Atomic int slot_id[MOTECH_AUDIO_MAX_VOICES]; /* shared: 0 when the slot is free */
    Voice voices[MOTECH_AUDIO_MAX_VOICES];       /* audio side only */
    S_MidiPlayer *player;
    S_MidiSong *song;
    float music_level;  /* audio side, linear */
    float music_target; /* audio side, linear */
    float music_step;   /* audio side, linear change per output frame */
    uint64_t clock;     /* audio side, output frames mixed so far */
    RecentStart recent[RECENT_STARTS]; /* audio side, the latest accepted one shot starts */
    size_t recent_next;
};

/**
 * Converts a linear gain to Q12.
 *
 * @param v The gain, clamped to 0 to 1.
 * @return The Q12 value.
 */
static int64_t to_q12(float v)
{
    if (!(v > 0.0f))
        return 0;
    if (v > 1.0f)
        v = 1.0f;
    return (int64_t)lroundf(v * (float)UNITY);
}

/**
 * Limits a sum to 16 bit. A sum under the knee passes unchanged. Above it the excess bends toward full scale along a
 * curve that is continuous and has the same slope at the knee, so several loud voices at once never hit a hard clip.
 *
 * @param v The sum.
 * @return The limited sample.
 */
static int16_t limit16(int32_t v)
{
    constexpr int64_t KNEE = 20000;
    constexpr int64_t ROOM = 32767 - KNEE;
    const int64_t mag = v < 0 ? -(int64_t)v : v;
    if (mag <= KNEE)
        return (int16_t)v;
    const int64_t over = mag - KNEE;
    const int64_t bent = KNEE + over * ROOM / (over + ROOM);
    return (int16_t)(v < 0 ? -bent : bent);
}

/**
 * Reads one source frame of a voice for the interpolator, wrapping a looped voice and holding the end of a one shot.
 *
 * @param p The sound.
 * @param loop True when the voice loops.
 * @param index The frame, which may lie one before the start or past the end.
 * @param channel The channel to read.
 * @return The sample.
 */
static int64_t tap(const MoTechPcm *p, bool loop, int64_t index, unsigned channel)
{
    const int64_t n = (int64_t)p->frames;
    if (index < 0)
        index = loop ? index + n : 0;
    else if (index >= n)
        index = loop ? index - n : n - 1;
    return p->samples[(size_t)index * p->channels + channel];
}

/**
 * Interpolates one channel at a fractional source position with a four point Catmull-Rom spline. A zero order hold
 * would repeat each 22050 Hz sample two or three times at 48000 Hz and leave harsh mirror images above the source band.
 *
 * @param p The sound.
 * @param loop True when the voice loops.
 * @param index The source frame at or before the position.
 * @param frac The distance to the next frame in Q16.
 * @param channel The channel.
 * @return The sample, clamped to 16 bit.
 */
static int64_t spline(const MoTechPcm *p, bool loop, int64_t index, int64_t frac, unsigned channel)
{
    const int64_t s0 = tap(p, loop, index - 1, channel);
    const int64_t s1 = tap(p, loop, index, channel);
    const int64_t s2 = tap(p, loop, index + 1, channel);
    const int64_t s3 = tap(p, loop, index + 2, channel);
    int64_t acc = 3 * (s1 - s2) + s3 - s0;
    acc = ((acc * frac) >> 16) + 2 * s0 - 5 * s1 + 4 * s2 - s3;
    acc = ((acc * frac) >> 16) + s2 - s0;
    acc = (acc * frac) >> 16;
    acc = s1 + (acc >> 1);
    return acc > 32767 ? 32767 : (acc < -32768 ? -32768 : acc);
}

/**
 * Posts a command and tells whether the ring took it.
 *
 * @param m The mixer.
 * @param kind The command kind.
 * @param payload The payload bytes.
 * @param size The payload size.
 * @return MOTECH_OK or MOTECH_ERR_FULL.
 */
static int post(S_Mixer *m, CommandKind kind, const void *payload, size_t size)
{
    S_Command command = {.kind = kind, .size = (uint32_t)size};
    memcpy(command.payload, payload, size);
    return S_CommandRingPush(&m->ring, &command);
}

/**
 * Finds the slot of a live voice id.
 *
 * @param m The mixer.
 * @param id The voice id.
 * @return The slot, or -1 for a stale id.
 */
static int find_slot(const S_Mixer *m, int id)
{
    if (id <= 0)
        return -1;
    for (size_t i = 0; i < MOTECH_AUDIO_MAX_VOICES; i++)
        if (atomic_load_explicit(&m->slot_id[i], memory_order_acquire) == id)
            return (int)i;
    return -1;
}

/**
 * Creates a mixer.
 *
 * @param sample_rate The output rate in Hz.
 * @param volume The live s_volume cvar.
 * @param music_volume The live s_musicvolume cvar.
 * @return The mixer, or null.
 */
S_Mixer *S_MixerCreate(uint32_t sample_rate, const MoTechCvar *volume, const MoTechCvar *music_volume)
{
    if (sample_rate < MIN_RATE || sample_rate > MAX_RATE || !volume || !music_volume)
        return nullptr;
    S_Mixer *m = calloc(1, sizeof *m);
    if (!m)
        return nullptr;
    m->rate = sample_rate;
    m->volume = volume;
    m->music_volume = music_volume;
    m->player = S_MidiPlayerCreate(sample_rate);
    if (!m->player || S_CommandRingInit(&m->ring, S_COMMAND_RING_DEFAULT) != MOTECH_OK) {
        S_MidiPlayerDestroy(m->player);
        free(m);
        return nullptr;
    }
    atomic_init(&m->next_id, 0);
    for (size_t i = 0; i < MOTECH_AUDIO_MAX_VOICES; i++)
        atomic_init(&m->slot_id[i], 0);
    return m;
}

/**
 * Destroys a mixer.
 *
 * @param mixer The mixer, may be null.
 */
void S_MixerDestroy(S_Mixer *mixer)
{
    if (!mixer)
        return;
    S_Command command;
    while (S_CommandRingPop(&mixer->ring, &command) == MOTECH_OK) {
        if (command.kind == CMD_MUSIC_PLAY) {
            CmdMusic music;
            memcpy(&music, command.payload, sizeof music);
            S_MidiFree(music.song);
        }
    }
    S_MidiPlayerDestroy(mixer->player);
    S_MidiFree(mixer->song);
    S_CommandRingFree(&mixer->ring);
    free(mixer);
}

/**
 * Starts a voice.
 *
 * @param mixer The mixer.
 * @param d The voice description.
 * @return A positive voice id or a negative MoTechStatus.
 */
int S_MixerPlay(S_Mixer *mixer, const MoTechPlayDesc *d)
{
    if (!mixer || !d || !d->pcm || !d->pcm->samples || d->pcm->frames == 0 || d->pcm->frames >= MAX_FRAMES ||
        (d->pcm->channels != 1 && d->pcm->channels != 2) || d->pcm->sample_rate == 0 ||
        d->pcm->sample_rate > 4 * MAX_RATE || d->audio_class > MOTECH_AUDIO_MUSIC || !isfinite(d->gain) ||
        !isfinite(d->pan))
        return MOTECH_ERR_INVALID;
    const int last = atomic_load_explicit(&mixer->next_id, memory_order_relaxed);
    if (last == INT_MAX)
        return MOTECH_ERR_FULL;
    int slot = -1;
    for (size_t i = 0; i < MOTECH_AUDIO_MAX_VOICES; i++) {
        if (atomic_load_explicit(&mixer->slot_id[i], memory_order_acquire) == 0) {
            slot = (int)i;
            break;
        }
    }
    if (slot < 0)
        return MOTECH_ERR_FULL;
    const int id = last + 1;
    const CmdPlay play = {.pcm = d->pcm,
                          .gain = d->gain,
                          .pan = d->pan,
                          .slot = slot,
                          .id = id,
                          .audio_class = d->audio_class,
                          .loop = d->loop};
    atomic_store_explicit(&mixer->slot_id[slot], id, memory_order_release);
    const int rc = post(mixer, CMD_PLAY, &play, sizeof play);
    if (rc != MOTECH_OK) {
        atomic_store_explicit(&mixer->slot_id[slot], 0, memory_order_release);
        return rc;
    }
    atomic_store_explicit(&mixer->next_id, id, memory_order_relaxed);
    return id;
}

/**
 * Stops a voice.
 *
 * @param mixer The mixer.
 * @param voice The voice id.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MixerStop(S_Mixer *mixer, int voice)
{
    if (!mixer)
        return MOTECH_ERR_INVALID;
    const int slot = find_slot(mixer, voice);
    if (slot < 0)
        return MOTECH_ERR_NOT_FOUND;
    const CmdVoice stop = {.slot = slot, .id = voice};
    const int rc = post(mixer, CMD_STOP, &stop, sizeof stop);
    if (rc != MOTECH_OK)
        return rc;
    atomic_store_explicit(&mixer->slot_id[slot], 0, memory_order_release);
    return MOTECH_OK;
}

/**
 * Sets the gain of a voice.
 *
 * @param mixer The mixer.
 * @param voice The voice id.
 * @param gain The linear gain.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MixerSetGain(S_Mixer *mixer, int voice, float gain)
{
    if (!mixer || !isfinite(gain))
        return MOTECH_ERR_INVALID;
    const int slot = find_slot(mixer, voice);
    if (slot < 0)
        return MOTECH_ERR_NOT_FOUND;
    const CmdVoice set = {.slot = slot, .id = voice, .value = gain};
    return post(mixer, CMD_GAIN, &set, sizeof set);
}

/**
 * Sets the pan of a voice.
 *
 * @param mixer The mixer.
 * @param voice The voice id.
 * @param pan The pan from -1 left to 1 right.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MixerSetPan(S_Mixer *mixer, int voice, float pan)
{
    if (!mixer || !isfinite(pan))
        return MOTECH_ERR_INVALID;
    const int slot = find_slot(mixer, voice);
    if (slot < 0)
        return MOTECH_ERR_NOT_FOUND;
    const CmdVoice set = {.slot = slot, .id = voice, .value = pan};
    return post(mixer, CMD_PAN, &set, sizeof set);
}

/**
 * Sets the pitch of a voice.
 *
 * @param mixer The mixer.
 * @param voice The voice id.
 * @param pitch The playback rate multiplier, above 0.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MixerSetPitch(S_Mixer *mixer, int voice, float pitch)
{
    if (!mixer || !isfinite(pitch) || !(pitch > 0.0f))
        return MOTECH_ERR_INVALID;
    const int slot = find_slot(mixer, voice);
    if (slot < 0)
        return MOTECH_ERR_NOT_FOUND;
    const CmdVoice set = {.slot = slot, .id = voice, .value = pitch};
    return post(mixer, CMD_PITCH, &set, sizeof set);
}

/**
 * Tells whether a voice id is live.
 *
 * @param mixer The mixer.
 * @param voice The voice id.
 * @return True while the voice plays.
 */
bool S_MixerVoiceActive(const S_Mixer *mixer, int voice)
{
    return mixer && find_slot(mixer, voice) >= 0;
}

/**
 * Ramps the song gain through the ring.
 *
 * @param mixer The mixer.
 * @param gain The target gain, 0 to 1.
 * @param milliseconds The ramp time, 0 for at once.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MixerMusicFade(S_Mixer *mixer, float gain, uint32_t milliseconds)
{
    if (!mixer || !isfinite(gain) || gain < 0.0f || gain > 1.0f)
        return MOTECH_ERR_INVALID;
    const CmdFade fade = {.target = gain, .milliseconds = milliseconds};
    return post(mixer, CMD_MUSIC_FADE, &fade, sizeof fade);
}

/**
 * Starts a song through the ring.
 *
 * @param mixer The mixer.
 * @param song The parsed song, taken on success.
 * @param gain The linear gain.
 * @param loop True to loop.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MixerMusicPlay(S_Mixer *mixer, S_MidiSong *song, float gain, bool loop)
{
    if (!mixer || !song || !isfinite(gain))
        return MOTECH_ERR_INVALID;
    if (!S_MidiSongHasBank(song))
        return MOTECH_ERR_CONTRACT;
    const CmdMusic music = {.song = song, .gain = gain, .loop = loop};
    return post(mixer, CMD_MUSIC_PLAY, &music, sizeof music);
}

/**
 * Stops the song through the ring.
 *
 * @param mixer The mixer.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MixerMusicStop(S_Mixer *mixer)
{
    if (!mixer)
        return MOTECH_ERR_INVALID;
    const char none = 0;
    return post(mixer, CMD_MUSIC_STOP, &none, 0);
}

/**
 * Drops the current song after its player stopped.
 *
 * @param m The mixer.
 */
static void retire_song(S_Mixer *m)
{
    S_MidiPlayerStop(m->player);
    S_MidiFree(m->song);
    m->song = nullptr;
}

/**
 * Tells whether a one shot start repeats the same sound inside the restart guard, and records the start when it does
 * not. A game that asks for a click every frame while a key is held would otherwise stack sixty copies of a 30 ms sound
 * each second into a loud sustained buzz.
 *
 * @param m The mixer.
 * @param pcm The sound.
 * @return True when the start is refused.
 */
static bool restart_refused(S_Mixer *m, const MoTechPcm *pcm)
{
    const uint64_t guard = (uint64_t)m->rate * RESTART_GUARD_MS / 1000u;
    for (size_t i = 0; i < RECENT_STARTS; i++)
        if (m->recent[i].pcm == pcm && m->clock - m->recent[i].at < guard)
            return true;
    for (size_t i = 0; i < RECENT_STARTS; i++) {
        if (m->recent[i].pcm == pcm) {
            m->recent[i].at = m->clock;
            return false;
        }
    }
    m->recent[m->recent_next] = (RecentStart){.pcm = pcm, .at = m->clock};
    m->recent_next = (m->recent_next + 1) % RECENT_STARTS;
    return false;
}

/**
 * Applies one command on the audio side.
 *
 * @param m The mixer.
 * @param command The command.
 */
static void apply(S_Mixer *m, const S_Command *command)
{
    switch (command->kind) {
    case CMD_PLAY: {
        CmdPlay play;
        memcpy(&play, command->payload, sizeof play);
        Voice *v = &m->voices[play.slot];
        if (!play.loop && restart_refused(m, play.pcm)) {
            int expected = play.id;
            atomic_compare_exchange_strong_explicit(&m->slot_id[play.slot], &expected, 0, memory_order_acq_rel,
                                                    memory_order_acquire);
            break;
        }
        const float pan = play.pan < -1.0f ? -1.0f : (play.pan > 1.0f ? 1.0f : play.pan);
        *v = (Voice){.id = play.id,
                     .pcm = play.pcm,
                     .audio_class = play.audio_class,
                     .gain = to_q12(play.gain),
                     .pan_l = pan > 0.0f ? to_q12(1.0f - pan) : UNITY,
                     .pan_r = pan < 0.0f ? to_q12(1.0f + pan) : UNITY,
                     .loop = play.loop != 0,
                     .base_step = ((uint64_t)play.pcm->sample_rate << 32) / m->rate,
                     .step = ((uint64_t)play.pcm->sample_rate << 32) / m->rate};
        break;
    }
    case CMD_STOP: {
        CmdVoice stop;
        memcpy(&stop, command->payload, sizeof stop);
        if (m->voices[stop.slot].id == stop.id)
            m->voices[stop.slot].id = 0;
        break;
    }
    case CMD_GAIN: {
        CmdVoice set;
        memcpy(&set, command->payload, sizeof set);
        if (m->voices[set.slot].id == set.id)
            m->voices[set.slot].gain = to_q12(set.value);
        break;
    }
    case CMD_PAN: {
        CmdVoice set;
        memcpy(&set, command->payload, sizeof set);
        if (m->voices[set.slot].id == set.id) {
            const float pan = set.value < -1.0f ? -1.0f : (set.value > 1.0f ? 1.0f : set.value);
            m->voices[set.slot].pan_l = pan > 0.0f ? to_q12(1.0f - pan) : UNITY;
            m->voices[set.slot].pan_r = pan < 0.0f ? to_q12(1.0f + pan) : UNITY;
        }
        break;
    }
    case CMD_PITCH: {
        CmdVoice set;
        memcpy(&set, command->payload, sizeof set);
        if (m->voices[set.slot].id == set.id)
            m->voices[set.slot].step = (uint64_t)((double)m->voices[set.slot].base_step * (double)set.value);
        break;
    }
    case CMD_MUSIC_FADE: {
        CmdFade fade;
        memcpy(&fade, command->payload, sizeof fade);
        const double frames = (double)fade.milliseconds * (double)m->rate / 1000.0;
        m->music_target = fade.target;
        if (frames < 1.0) {
            m->music_level = fade.target;
            m->music_step = 0.0f;
        } else {
            m->music_step = fabsf(fade.target - m->music_level) / (float)frames;
        }
        break;
    }
    case CMD_MUSIC_PLAY: {
        CmdMusic music;
        memcpy(&music, command->payload, sizeof music);
        retire_song(m);
        m->song = music.song;
        m->music_level = music.gain;
        m->music_target = music.gain;
        m->music_step = 0.0f;
        (void)S_MidiPlayerStart(m->player, m->song, music.loop != 0);
        break;
    }
    case CMD_MUSIC_STOP:
        retire_song(m);
        break;
    default:
        break;
    }
}

/**
 * Mixes one chunk of every voice into the accumulator.
 *
 * @param m The mixer.
 * @param acc Interleaved stereo accumulator, zeroed by the caller.
 * @param frames The frame count, at most CHUNK_FRAMES.
 */
static void mix_voices(S_Mixer *m, int32_t *acc, size_t frames)
{
    const int64_t master = to_q12(m->volume->value);
    const int64_t music = to_q12(m->music_volume->value);
    for (size_t vi = 0; vi < MOTECH_AUDIO_MAX_VOICES; vi++) {
        Voice *v = &m->voices[vi];
        if (v->id == 0)
            continue;
        int64_t g = v->gain * master / UNITY;
        if (v->audio_class == MOTECH_AUDIO_MUSIC)
            g = g * music / UNITY;
        const int64_t wl = g * v->pan_l / UNITY;
        const int64_t wr = g * v->pan_r / UNITY;
        const MoTechPcm *p = v->pcm;
        const uint64_t end = (uint64_t)p->frames << 32;
        for (size_t f = 0; f < frames; f++) {
            if (v->pos >= end) {
                if (!v->loop)
                    break;
                v->pos %= end;
            }
            const int64_t idx = (int64_t)(v->pos >> 32);
            const int64_t frac = (int64_t)((v->pos >> 16) & 0xffffu);
            int64_t l, r;
            if (p->channels == 1) {
                l = r = spline(p, v->loop, idx, frac, 0);
            } else {
                l = spline(p, v->loop, idx, frac, 0);
                r = spline(p, v->loop, idx, frac, 1);
            }
            acc[f * 2u] += (int32_t)(l * wl / UNITY);
            acc[f * 2u + 1u] += (int32_t)(r * wr / UNITY);
            v->pos += v->step;
        }
        if (!v->loop && v->pos >= end) {
            const int ended = v->id;
            v->id = 0;
            int expected = ended;
            atomic_compare_exchange_strong_explicit(&m->slot_id[vi], &expected, 0, memory_order_acq_rel,
                                                    memory_order_acquire);
        }
    }
}

/**
 * Moves the song gain toward its fade target by a number of frames.
 *
 * @param m The mixer.
 * @param frames The frames just mixed.
 */
static void advance_music_gain(S_Mixer *m, size_t frames)
{
    if (m->music_level == m->music_target)
        return;
    const float delta = m->music_step * (float)frames;
    if (m->music_level < m->music_target)
        m->music_level = m->music_level + delta > m->music_target ? m->music_target : m->music_level + delta;
    else
        m->music_level = m->music_level - delta < m->music_target ? m->music_target : m->music_level - delta;
}

/**
 * Mixes interleaved stereo frames.
 *
 * @param mixer The mixer.
 * @param out Receives 2 * frames samples.
 * @param frames The frame count.
 * @return The frame count or a negative MoTechStatus.
 */
int S_MixerMix(S_Mixer *mixer, int16_t *out, size_t frames)
{
    if (!mixer || frames > (size_t)INT_MAX || (frames > 0 && !out))
        return MOTECH_ERR_INVALID;
    S_Command command;
    while (S_CommandRingPop(&mixer->ring, &command) == MOTECH_OK)
        apply(mixer, &command);
    const int64_t master = to_q12(mixer->volume->value);
    const int64_t music = to_q12(mixer->music_volume->value);
    int32_t acc[CHUNK_FRAMES * 2];
    for (size_t done = 0; done < frames;) {
        const size_t n = frames - done < CHUNK_FRAMES ? frames - done : CHUNK_FRAMES;
        memset(acc, 0, n * 2u * sizeof acc[0]);
        mix_voices(mixer, acc, n);
        const int32_t music_q12 = (int32_t)(to_q12(mixer->music_level) * master / UNITY * music / UNITY);
        S_MidiRender(mixer->player, acc, n, music_q12);
        for (size_t i = 0; i < n * 2u; i++)
            out[done * 2u + i] = limit16(acc[i]);
        advance_music_gain(mixer, n);
        mixer->clock += n;
        done += n;
    }
    return (int)frames;
}

/**
 * Counts live voice slots.
 *
 * @param mixer The mixer.
 * @return The number of slots in use.
 */
size_t S_MixerActiveVoices(const S_Mixer *mixer)
{
    size_t n = 0;
    for (size_t i = 0; mixer && i < MOTECH_AUDIO_MAX_VOICES; i++)
        n += atomic_load_explicit(&mixer->slot_id[i], memory_order_acquire) != 0;
    return n;
}

/**
 * Tells whether music is audible.
 *
 * @param mixer The mixer.
 * @return True while a song plays or its notes fade.
 */
bool S_MixerMusicActive(const S_Mixer *mixer)
{
    return mixer && S_MidiPlayerActive(mixer->player);
}
