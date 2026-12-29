/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_mixer.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "audio/s_reverb.h"
#include "audio/s_thread.h"
#include "motech/status.h"

constexpr uint32_t MIN_RATE = 8000;
constexpr uint32_t MAX_RATE = 192000;
constexpr uint64_t MAX_FRAMES = 1ull << 30u;
constexpr uint64_t MAX_STEP = 1ull << 48u; /* 65536 source frames an output frame, far past any audible pitch */
/* a lower pitch plays at this one, eight octaves down: a step that rounds to 0 never ends a one shot and keeps its slot */
constexpr double MIN_PITCH = 1.0 / 256.0;
constexpr size_t CHUNK_FRAMES = 128;
constexpr uint32_t GAIN_RAMP_FRAMES = 64;  /* a gain or pan change glides this long, so a moving sound never clicks */
constexpr uint32_t TAIL_FRAMES = 128;      /* a song cut off falls to silence over this many frames */
constexpr uint32_t HOLD_RAMP_FRAMES = 64;  /* a voice falls silent and comes back over this many frames of a pause */
constexpr uint32_t RELEASE_PER_SECOND = 200; /* the shortest release, and the end of a longer one, takes 1/200 second */
/* The cartridge's envelope mixer turns a volume down by one factor a step, from the full 32767 to 1 over the release. */
constexpr float RELEASE_DEPTH = 10.3971770f; /* the natural logarithm of 32767 */
constexpr float HALF_POWER = 0.70710678118f;
constexpr size_t RECENT_STARTS = 64;
constexpr uint32_t RESTART_GUARD_MS = 60; /* one emitter does not start a one shot again within this time of its last start */
constexpr float RELEASE_MOST_US = 60e6f;  /* a voice pitched far down still ends in a minute */

typedef enum CommandKind : uint32_t {
    CMD_PLAY = 1,
    CMD_STOP,
    CMD_GAIN,
    CMD_MUSIC_PLAY,
    CMD_MUSIC_STOP,
    CMD_PAN,
    CMD_PITCH,
    CMD_MUSIC_FADE,
    CMD_RELEASE,
    CMD_EFFECT,
    CMD_GAMEPLAY_HOLD,
    CMD_GLIDE_GAIN
} CommandKind;

typedef struct CmdPlay {
    const MoTechPcm *pcm;
    float gain;
    float pan;
    int32_t slot;
    int32_t id;
    uint32_t loop_start, loop_end; /* the frames a loop repeats */
    float pitch;
    uint32_t release_us; /* how long the voice falls when it is stolen, at pitch 1 */
    uint8_t audio_class;
    uint8_t loop;
} CmdPlay;

static_assert(sizeof(CmdPlay) <= S_COMMAND_PAYLOAD, "a play command fits the ring");

typedef struct CmdVoice {
    int32_t slot;
    int32_t id;
    float value; /* gain, pan, pitch or effect mix by command kind */
} CmdVoice;

typedef struct CmdFade {
    float target;
    uint32_t milliseconds;
} CmdFade;

typedef struct CmdMusic {
    S_MidiSong *song;
    float gain;       /* the song's own volume */
    float level;      /* the fade level it starts at */
    uint32_t fade_ms; /* how long a song still playing fades out before this one starts */
    uint8_t loop;
} CmdMusic;

/* What a voice adds to the left channel, the right channel and the effect send. */
typedef struct Weights {
    float left, right, send;
} Weights;

/* The one song that sounds and the one that waits for its fade. A new song always takes the place of the old one. */
typedef struct MusicSlot {
    S_MidiSong *song;
    CmdMusic next;    /* the song that waits for the fade of the current one, no song when none waits */
    float gain;       /* linear, the song's own volume, which no fade changes */
    float level;      /* linear, the fade over it */
    float target;     /* linear, where the fade goes */
    float step;       /* linear change of the level per output frame */
    bool started;     /* a song begins at its volume and glides to every later change */
    uint32_t ramp;    /* the frames until now reaches aim */
    float now, aim;   /* what the song is multiplied by: gain, level and the volumes */
    float ramp_step;
    Weights last;     /* what the song added to the last frame */
} MusicSlot;

typedef struct Voice {
    int id; /* 0 when free, owned by the audio side */
    const MoTechPcm *pcm;
    uint32_t audio_class;
    float gain;
    float pan_l, pan_r;
    bool loop;
    bool started;                  /* a voice begins at its weights and glides to every later change */
    uint32_t loop_start, loop_end; /* the frames a loop repeats */
    bool held;                     /* a pause keeps the voice at its place */
    bool glides;                   /* the latest gain came from a glide, so a gain of 0 is not a cut */
    uint32_t hold_level;           /* of HOLD_RAMP_FRAMES, the share of the voice that a pause leaves */
    uint32_t release;              /* the frames left of a release, 0 before one */
    float release_level;           /* the share a release leaves of the voice, before the glide at its end */
    float release_fall;            /* what a frame of the release multiplies that share by */
    uint32_t ramp;                 /* the frames until now reaches target */
    Weights now, target, step_w;
    uint64_t pos;  /* source frame in 32.32 fixed point */
    uint64_t base_step; /* source frames per output frame at pitch 1, 32.32 */
    uint64_t step;      /* source frames per output frame, 32.32 */
    uint32_t release_us; /* how long the voice falls when it is stolen, at pitch 1 */
    Weights last;        /* what the voice added to the last frame */
} Voice;

/* One accepted one shot start, kept so one emitter does not restart the same sound every game frame. */
typedef struct RecentStart {
    const MoTechPcm *pcm;
    S_Emitter emitter;
    uint64_t at; /* the mixer clock at the start */
} RecentStart;

/* What the producer knows of the voice in a slot, to choose the one that gives way. */
typedef struct Claim {
    float gain;
    uint32_t priority;
    uint32_t audio_class;
    bool releasing; /* it gives way before any voice that is not */
} Claim;

/* The members and the order of MoTechAudioRank. */
typedef struct Rank {
    uint32_t priority;
    float level;
    uint64_t started; /* a lower one started earlier */
} Rank;

struct S_Mixer {
    uint32_t rate;
    S_MixerVolumes volumes;
    S_CommandRing ring;
    _Atomic int next_id;                         /* producer only */
    _Atomic int slot_id[MOTECH_AUDIO_MAX_VOICES]; /* shared: 0 when the slot is free */
    Voice voices[MOTECH_AUDIO_MAX_VOICES];       /* audio side only */
    Voice tails[MOTECH_AUDIO_MAX_VOICES];        /* audio side only, stolen voices in their release */
    Weights cut;                                 /* audio side, what tails cut short left behind */
    uint32_t cut_left;                           /* audio side, the frames until that is silent */
    bool gameplay_held;                          /* audio side only */
    bool hold_asked;                             /* producer only */
    Claim claims[MOTECH_AUDIO_MAX_VOICES];       /* producer only */
    S_MidiPlayer *player;
    S_Reverb *reverb;
    float effect_dry, effect_wet; /* audio side, how the sound effects split between the direct mix and the effect bus */
    MusicSlot music;    /* audio side */
    Weights tail;       /* audio side, what cut songs left behind, on its way to silence */
    Weights tail_step;
    uint32_t tail_frames; /* until the tail is silent */
    _Atomic uint64_t clock; /* output frames mixed so far, written by the audio side */
    RecentStart recent[RECENT_STARTS]; /* producer only, the latest accepted one shot starts */
    size_t recent_next;
};

/**
 * Holds a linear gain inside its range.
 *
 * @param v The gain.
 * @return The gain, 0 to 1.
 */
static float unit(float v)
{
    if (!(v > 0.0f))
        return 0.0f;
    return v < 1.0f ? v : 1.0f;
}

/**
 * Sets the channel gains of a voice from its pan.
 *
 * @param v The voice.
 * @param pan The pan, held inside -1 left to 1 right.
 */
static void set_pan(Voice *v, float pan)
{
    v->pan_l = pan > 0.0f ? unit(1.0f - pan) : 1.0f;
    v->pan_r = pan < 0.0f ? unit(1.0f + pan) : 1.0f;
}

/**
 * Limits a sum to 16 bit. A sum under the knee passes unchanged. Above it the excess bends toward full scale along a
 * curve that is continuous and has the same slope at the knee, so several loud voices at once never hit a hard clip.
 *
 * @param v The sum.
 * @return The limited sample.
 */
static int16_t limit16(float v)
{
    constexpr float KNEE = 20000.0f;
    constexpr float ROOM = 32767.0f - KNEE;
    const float mag = fabsf(v);
    if (mag <= KNEE)
        return (int16_t)lroundf(v);
    const float over = mag - KNEE;
    const float bent = floorf(KNEE + over * ROOM / (over + ROOM));
    return (int16_t)(v < 0.0f ? -bent : bent);
}

/**
 * Reads one source frame of a voice for the interpolator, wrapping a looped voice at its loop and holding the end of a
 * one shot.
 *
 * @param v The voice.
 * @param index The frame, which may lie one before the start or past the end.
 * @param channel The channel to read.
 * @return The sample.
 */
static int64_t tap(const Voice *v, int64_t index, unsigned channel)
{
    const MoTechPcm *p = v->pcm;
    const int64_t end = v->loop ? (int64_t)v->loop_end : (int64_t)p->frames;
    if (index < 0)
        index = v->loop && v->loop_start == 0 ? index + end : 0;
    while (index >= end)
        index = v->loop ? index - (end - (int64_t)v->loop_start) : end - 1;
    return p->samples[(size_t)index * p->channels + channel];
}

/**
 * Divides and rounds toward minus infinity.
 *
 * @param v The dividend.
 * @param d The divisor, above 0.
 * @return The quotient.
 */
static int64_t floor_div(int64_t v, int64_t d)
{
    return v / d - (v % d < 0);
}

/**
 * Interpolates one channel at a fractional source position with a four point Catmull-Rom spline. A zero order hold
 * would repeat each 22050 Hz sample two or three times at 48000 Hz and leave harsh mirror images above the source band.
 *
 * @param v The voice.
 * @param index The source frame at or before the position.
 * @param frac The distance to the next frame in Q16.
 * @param channel The channel.
 * @return The sample, clamped to 16 bit.
 */
static int64_t spline(const Voice *v, int64_t index, int64_t frac, unsigned channel)
{
    const int64_t s0 = tap(v, index - 1, channel);
    const int64_t s1 = tap(v, index, channel);
    const int64_t s2 = tap(v, index + 1, channel);
    const int64_t s3 = tap(v, index + 2, channel);
    int64_t acc = 3 * (s1 - s2) + s3 - s0;
    acc = floor_div(acc * frac, 65536) + 2 * s0 - 5 * s1 + 4 * s2 - s3;
    acc = floor_div(acc * frac, 65536) + s2 - s0;
    acc = floor_div(acc * frac, 65536);
    acc = s1 + floor_div(acc, 2);
    if (acc > 32767)
        return 32767;
    return acc < -32768 ? -32768 : acc;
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
 * @param volumes The live volume cvars, copied.
 * @return The mixer, or null.
 */
S_Mixer *S_MixerCreate(uint32_t sample_rate, const S_MixerVolumes *volumes)
{
    if (sample_rate < MIN_RATE || sample_rate > MAX_RATE || !volumes)
        return nullptr;
    const bool effects = volumes->sfx && volumes->voice;
    if (!volumes->master || !volumes->music || !effects)
        return nullptr;
    S_Mixer *m = calloc(1, sizeof *m);
    if (!m)
        return nullptr;
    m->rate = sample_rate;
    m->volumes = *volumes;
    m->effect_dry = 1.0f;
    m->player = S_MidiPlayerCreate(sample_rate);
    m->reverb = S_ReverbCreate(sample_rate);
    if (!m->player || !m->reverb || S_CommandRingInit(&m->ring, S_COMMAND_RING_DEFAULT) != MOTECH_OK) {
        S_ReverbDestroy(m->reverb);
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
    S_ReverbDestroy(mixer->reverb);
    S_MidiFree(mixer->music.song);
    S_MidiFree(mixer->music.next.song);
    S_CommandRingFree(&mixer->ring);
    free(mixer);
}

/**
 * Tells whether the mixer can play a sound.
 *
 * @param pcm The sound, or null.
 * @return True for one or two channels of samples at a rate in range.
 */
static bool pcm_valid(const MoTechPcm *pcm)
{
    if (!pcm || !pcm->samples)
        return false;
    const bool held = pcm->frames > 0 && pcm->frames < MAX_FRAMES;
    const bool rated = pcm->sample_rate > 0 && pcm->sample_rate <= 4 * MAX_RATE;
    const bool placed = pcm->channels == 1 || pcm->channels == 2;
    return held && rated && placed;
}

/**
 * Gives the volume cvar of a voice class.
 *
 * @param m The mixer.
 * @param audio_class The MoTechAudioClass.
 * @return The cvar.
 */
static const MoTechCvar *class_volume(const S_Mixer *m, uint32_t audio_class)
{
    if (audio_class == MOTECH_AUDIO_MUSIC)
        return m->volumes.music;
    return audio_class == MOTECH_AUDIO_VOICE ? m->volumes.voice : m->volumes.sfx;
}

/**
 * Tells whether a gameplay hold silences a voice class.
 *
 * @param audio_class The MoTechAudioClass.
 * @return True for an effect or a voice line, false for music and a menu cue.
 */
static bool gameplay_class(uint32_t audio_class)
{
    return audio_class == MOTECH_AUDIO_SFX || audio_class == MOTECH_AUDIO_VOICE;
}

/**
 * Tells whether two starts come from one emitter. A named owner is its own emitter. Without one a placed sound belongs to
 * the emitter within S_EMITTER_RADIUS of it, and all sounds with no place belong to one.
 *
 * @param a The first emitter.
 * @param b The second emitter.
 * @return True for one emitter.
 */
static bool same_emitter(const S_Emitter *a, const S_Emitter *b)
{
    if (a->owner || b->owner)
        return a->owner == b->owner;
    if (!a->placed || !b->placed)
        return a->placed == b->placed;
    float apart = 0.0f;
    for (size_t i = 0; i < 3; i++)
        apart += (a->position[i] - b->position[i]) * (a->position[i] - b->position[i]);
    return apart < S_EMITTER_RADIUS * S_EMITTER_RADIUS;
}

/**
 * Tells whether an emitter started a sound inside the restart guard. A game that asks for a click every frame while a key
 * is held would otherwise stack sixty copies of a 30 ms sound each second into a loud sustained buzz.
 *
 * @param m The mixer.
 * @param pcm The sound.
 * @param emitter Who starts it.
 * @return True when the start repeats one.
 */
static bool guarded(const S_Mixer *m, const MoTechPcm *pcm, const S_Emitter *emitter)
{
    const uint64_t guard = (uint64_t)m->rate * RESTART_GUARD_MS / 1000u;
    const uint64_t now = atomic_load_explicit(&m->clock, memory_order_acquire);
    for (size_t i = 0; i < RECENT_STARTS; i++) {
        const RecentStart *recent = &m->recent[i];
        if (recent->pcm == pcm && now - recent->at < guard && same_emitter(&recent->emitter, emitter))
            return true;
    }
    return false;
}

/**
 * Records an accepted one shot start for the restart guard.
 *
 * @param m The mixer.
 * @param pcm The sound.
 * @param emitter Who started it.
 */
static void remember_start(S_Mixer *m, const MoTechPcm *pcm, const S_Emitter *emitter)
{
    const uint64_t now = atomic_load_explicit(&m->clock, memory_order_acquire);
    m->recent[m->recent_next] = (RecentStart){.pcm = pcm, .emitter = *emitter, .at = now};
    m->recent_next = (m->recent_next + 1) % RECENT_STARTS;
}

/**
 * Tells whether the first voice gives way before the second one, their age left aside.
 *
 * @param a The first rank.
 * @param b The second rank.
 * @return True for a lower priority, or the same and quieter.
 */
static bool ranks_below(const Rank *a, const Rank *b)
{
    return a->priority != b->priority ? a->priority < b->priority : a->level < b->level;
}

/**
 * Ranks a voice by its priority and the gain that is heard with the volume of its class.
 *
 * @param m The mixer.
 * @param claim The voice.
 * @param id Its voice id.
 * @return The rank.
 */
static Rank rank_of(const S_Mixer *m, const Claim *claim, int id)
{
    const float level = unit(claim->gain) * unit(class_volume(m, claim->audio_class)->value);
    return (Rank){.priority = claim->priority, .level = level, .started = (uint64_t)id};
}

/**
 * Finds the slot of a new voice: a free one, else that of the oldest releasing voice, else that of the voice
 * motech_audio_steal would name, the quietest of the lowest priority and the oldest of equal ones.
 *
 * @param m The mixer.
 * @param next The new voice.
 * @param id Its voice id.
 * @return The slot, or -1 when the new voice is of a lower priority than every voice, or of the same and quieter.
 */
static int claim_slot(const S_Mixer *m, const Claim *next, int id)
{
    int releasing = -1;
    int release_id = INT_MAX;
    int lowest = -1;
    Rank least = {0};
    for (size_t i = 0; i < MOTECH_AUDIO_MAX_VOICES; i++) {
        const int live = atomic_load_explicit(&m->slot_id[i], memory_order_acquire);
        if (live == 0)
            return (int)i;
        if (m->claims[i].releasing && live < release_id) {
            releasing = (int)i;
            release_id = live;
        }
        const Rank rank = rank_of(m, &m->claims[i], live);
        const bool older = lowest >= 0 && !ranks_below(&least, &rank) && rank.started < least.started;
        if (lowest < 0 || older || ranks_below(&rank, &least)) {
            lowest = (int)i;
            least = rank;
        }
    }
    if (releasing >= 0)
        return releasing;
    const Rank rank = rank_of(m, next, id);
    return ranks_below(&rank, &least) ? -1 : lowest;
}

/**
 * Starts a voice with its loop, pitch, priority, release time and emitter.
 *
 * @param mixer The mixer.
 * @param d The voice description. A voice that does not loop plays to its end.
 * @param start The rest of the start.
 * @return A positive voice id or a negative MoTechStatus.
 */
int S_MixerStart(S_Mixer *mixer, const MoTechPlayDesc *d, const S_VoiceStart *start)
{
    if (!mixer || !d || !start || !pcm_valid(d->pcm))
        return MOTECH_ERR_INVALID;
    if (d->audio_class > MOTECH_AUDIO_UI || !isfinite(d->gain) || !isfinite(d->pan))
        return MOTECH_ERR_INVALID;
    if (!isfinite(start->pitch) || !(start->pitch > 0.0f))
        return MOTECH_ERR_INVALID;
    const bool loops = start->loop_start < start->loop_end && start->loop_end <= d->pcm->frames;
    if (d->loop && !loops)
        return MOTECH_ERR_INVALID;
    const int last = atomic_load_explicit(&mixer->next_id, memory_order_relaxed);
    if (last == INT_MAX)
        return MOTECH_ERR_FULL;
    const int id = last + 1;
    /* A one shot that nobody would hear takes an id and no voice: a silent one, one that starts during a hold, so a release
     * plays no burst of old sounds, and one that its emitter started a moment ago. */
    const bool unheard = !d->loop && (!(d->gain > 0.0f) || (mixer->hold_asked && gameplay_class(d->audio_class)) ||
                                      guarded(mixer, d->pcm, &start->emitter));
    if (unheard) {
        atomic_store_explicit(&mixer->next_id, id, memory_order_relaxed);
        return id;
    }
    /* only this side pushes, so the room seen here stays until the push below, and a claimed slot never goes back */
    if (S_CommandRingCount(&mixer->ring) >= S_CommandRingCapacity(&mixer->ring))
        return MOTECH_ERR_FULL;
    const Claim claim = {.gain = d->gain, .priority = start->priority, .audio_class = d->audio_class};
    const int slot = claim_slot(mixer, &claim, id);
    if (slot < 0)
        return MOTECH_ERR_FULL;
    const CmdPlay play = {.pcm = d->pcm,
                          .gain = d->gain,
                          .pan = d->pan,
                          .slot = slot,
                          .id = id,
                          .loop_start = start->loop_start,
                          .loop_end = start->loop_end,
                          .pitch = start->pitch,
                          .release_us = start->release_us,
                          .audio_class = (uint8_t)d->audio_class,
                          .loop = d->loop};
    mixer->claims[slot] = claim;
    atomic_store_explicit(&mixer->slot_id[slot], id, memory_order_release);
    const int rc = post(mixer, CMD_PLAY, &play, sizeof play);
    if (rc != MOTECH_OK)
        return rc;
    atomic_store_explicit(&mixer->next_id, id, memory_order_relaxed);
    if (!d->loop)
        remember_start(mixer, d->pcm, &start->emitter);
    return id;
}

/**
 * Starts a voice over the whole sound, at its own pitch, of priority 0 and of no emitter.
 *
 * @param mixer The mixer.
 * @param d The voice description.
 * @return A positive voice id or a negative MoTechStatus.
 */
int S_MixerPlay(S_Mixer *mixer, const MoTechPlayDesc *d)
{
    if (!d || !d->pcm || d->pcm->frames >= MAX_FRAMES)
        return MOTECH_ERR_INVALID;
    const S_VoiceStart whole = {.loop_end = (uint32_t)d->pcm->frames, .pitch = 1.0f};
    return S_MixerStart(mixer, d, &whole);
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
 * Releases a voice: it falls to silence over its release time and then ends.
 *
 * @param mixer The mixer.
 * @param voice The voice id.
 * @param release_us The release time in microseconds.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MixerRelease(S_Mixer *mixer, int voice, uint32_t release_us)
{
    if (!mixer)
        return MOTECH_ERR_INVALID;
    const int slot = find_slot(mixer, voice);
    if (slot < 0)
        return MOTECH_ERR_NOT_FOUND;
    const CmdVoice release = {.slot = slot, .id = voice, .value = (float)release_us};
    const int rc = post(mixer, CMD_RELEASE, &release, sizeof release);
    if (rc == MOTECH_OK)
        mixer->claims[slot].releasing = true;
    return rc;
}

/**
 * Sets how much of every sound effect goes to the effect bus.
 *
 * @param mixer The mixer.
 * @param mix The effect mix, 0 for none to 1 for all.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MixerSetEffect(S_Mixer *mixer, float mix)
{
    const bool within = mix >= 0.0f && mix <= 1.0f;
    if (!mixer || !within)
        return MOTECH_ERR_INVALID;
    const CmdVoice set = {.value = mix};
    return post(mixer, CMD_EFFECT, &set, sizeof set);
}

/**
 * Holds or releases the gameplay voices.
 *
 * @param mixer The mixer.
 * @param held True to hold.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MixerGameplayHold(S_Mixer *mixer, bool held)
{
    if (!mixer)
        return MOTECH_ERR_INVALID;
    const uint8_t hold = held;
    const int rc = post(mixer, CMD_GAMEPLAY_HOLD, &hold, sizeof hold);
    if (rc == MOTECH_OK)
        mixer->hold_asked = held;
    return rc;
}

/** Posts a new gain of a voice as a cut or a glide to silence. */
static int post_gain(S_Mixer *mixer, CommandKind kind, int voice, float gain)
{
    if (!mixer || !isfinite(gain))
        return MOTECH_ERR_INVALID;
    const int slot = find_slot(mixer, voice);
    if (slot < 0)
        return MOTECH_ERR_NOT_FOUND;
    const CmdVoice set = {.slot = slot, .id = voice, .value = gain};
    const int rc = post(mixer, kind, &set, sizeof set);
    if (rc == MOTECH_OK)
        mixer->claims[slot].gain = gain;
    return rc;
}

int S_MixerSetGain(S_Mixer *mixer, int voice, float gain)
{
    return post_gain(mixer, CMD_GAIN, voice, gain);
}

int S_MixerGlideGain(S_Mixer *mixer, int voice, float gain)
{
    return post_gain(mixer, CMD_GLIDE_GAIN, voice, gain);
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
 * @param pitch The playback rate multiplier, above 0. A pitch under MIN_PITCH plays at MIN_PITCH.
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
    const bool within = gain >= 0.0f && gain <= 1.0f;
    if (!mixer || !within)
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
 * @param fade_ms How long a song still playing fades out first, 0 to replace it at once.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MixerMusicPlay(S_Mixer *mixer, S_MidiSong *song, float gain, bool loop, uint32_t fade_ms)
{
    if (!mixer || !song || !isfinite(gain))
        return MOTECH_ERR_INVALID;
    if (!S_MidiSongHasBank(song))
        return MOTECH_ERR_CONTRACT;
    const CmdMusic music = {.song = song, .gain = unit(gain), .level = 1.0f, .fade_ms = fade_ms, .loop = loop};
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
 * Lets a song that is cut off fall to silence over a few milliseconds in place of a step, which is heard as a pop.
 *
 * @param m The mixer.
 * @param last What the song added to the last frame.
 */
static void leave_tail(S_Mixer *m, const Weights *last)
{
    constexpr float FRAMES = (float)TAIL_FRAMES;
    if (last->left == 0.0f && last->right == 0.0f && last->send == 0.0f)
        return;
    m->tail.left += last->left;
    m->tail.right += last->right;
    m->tail.send += last->send;
    m->tail_step = (Weights){m->tail.left / FRAMES, m->tail.right / FRAMES, m->tail.send / FRAMES};
    m->tail_frames = TAIL_FRAMES;
}

/**
 * Adds the tail to one chunk.
 *
 * @param m The mixer.
 * @param mix Interleaved stereo frames, added to.
 * @param send One effect send sample a frame, added to.
 * @param frames The frame count.
 */
static void mix_tail(S_Mixer *m, float *mix, float *send, size_t frames)
{
    for (size_t f = 0; f < frames && m->tail_frames; f++) {
        if (--m->tail_frames == 0) {
            m->tail = (Weights){0};
            return;
        }
        m->tail.left -= m->tail_step.left;
        m->tail.right -= m->tail_step.right;
        m->tail.send -= m->tail_step.send;
        mix[f * 2u] += m->tail.left;
        mix[f * 2u + 1u] += m->tail.right;
        send[f] += m->tail.send;
    }
}

/**
 * Empties the music slot of the song that sounds: every note ends and the sound left over falls to silence.
 *
 * @param m The mixer.
 */
static void retire_song(S_Mixer *m)
{
    leave_tail(m, &m->music.last);
    m->music.last = (Weights){0};
    S_MidiPlayerStop(m->player);
    S_MidiFree(m->music.song);
    m->music.song = nullptr;
}

/**
 * Drops the song that waits for the fade of the current one.
 *
 * @param m The mixer.
 */
static void retire_next(S_Mixer *m)
{
    S_MidiFree(m->music.next.song);
    m->music.next = (CmdMusic){0};
}

/**
 * Starts a song in place of the current one.
 *
 * @param m The mixer.
 * @param music The song, taken.
 */
static void start_song(S_Mixer *m, const CmdMusic *music)
{
    retire_song(m);
    m->music.song = music->song;
    m->music.gain = music->gain;
    m->music.level = music->level;
    m->music.target = music->level;
    m->music.step = 0.0f;
    m->music.started = false;
    (void)S_MidiPlayerStart(m->player, m->music.song, music->loop != 0);
}

/**
 * Moves the song gain to a level over a time.
 *
 * @param m The mixer.
 * @param target The level.
 * @param milliseconds The time, 0 for at once.
 */
static void fade_song(S_Mixer *m, float target, uint32_t milliseconds)
{
    const float frames = (float)milliseconds * (float)m->rate / 1000.0f;
    m->music.target = target;
    if (frames < 1.0f)
        m->music.level = target;
    m->music.step = frames < 1.0f ? 0.0f : fabsf(target - m->music.level) / frames;
}

/**
 * Ends a voice on the audio side and frees its slot, unless the slot already serves a newer voice.
 *
 * @param m The mixer.
 * @param slot The slot.
 */
static void end_voice(S_Mixer *m, size_t slot)
{
    int expected = m->voices[slot].id;
    m->voices[slot].id = 0;
    atomic_compare_exchange_strong_explicit(&m->slot_id[slot], &expected, 0, memory_order_acq_rel, memory_order_acquire);
}

/**
 * Holds one live effect or voice line, or lets it go on. A voice that was not heard yet waits for its first frame.
 *
 * @param v The voice, which may be free.
 * @param held True to hold.
 */
static void hold_voice(Voice *v, bool held)
{
    if (v->id == 0 || !gameplay_class(v->audio_class))
        return;
    v->held = held;
    if (!v->started)
        v->hold_level = held ? 0 : HOLD_RAMP_FRAMES;
}

/**
 * Holds every live effect and voice line, or lets them go on, and remembers the hold for the loops that start during it.
 *
 * @param m The mixer.
 * @param held True to hold.
 */
static void hold_voices(S_Mixer *m, bool held)
{
    m->gameplay_held = held;
    for (size_t i = 0; i < MOTECH_AUDIO_MAX_VOICES; i++) {
        hold_voice(&m->voices[i], held);
        hold_voice(&m->tails[i], held);
    }
}

/**
 * Tells whether a pause has silenced a voice. Its place does not move then.
 *
 * @param v The voice.
 * @return True while it stands.
 */
static bool stands(const Voice *v)
{
    return v->held && v->hold_level == 0;
}

/**
 * Sets the pitch of a voice.
 *
 * @param v The voice.
 * @param value The pitch, 1 for the rate of the sound.
 */
static void set_pitch(Voice *v, float value)
{
    /* held before the conversion: a product past the range of the step has no defined value */
    const double pitch = (double)value > MIN_PITCH ? (double)value : MIN_PITCH;
    const double step = (double)v->base_step * pitch;
    v->step = step < (double)MAX_STEP ? (uint64_t)step : MAX_STEP;
}

/**
 * Starts the release of a voice, unless one runs. A time at or under the shortest one is a glide alone.
 *
 * @param m The mixer.
 * @param v The voice.
 * @param release_us The release time in microseconds.
 */
static void begin_release(const S_Mixer *m, Voice *v, float release_us)
{
    if (v->release)
        return;
    const uint32_t shortest = m->rate / RELEASE_PER_SECOND;
    const double frames = (double)release_us * (double)m->rate / 1e6;
    const bool longer = frames > (double)shortest;
    v->release = shortest;
    if (longer)
        v->release = frames < (double)UINT32_MAX ? (uint32_t)frames : UINT32_MAX;
    v->release_level = 1.0f;
    v->release_fall = longer ? expf(-RELEASE_DEPTH / (float)v->release) : 1.0f;
}

/**
 * Gives how loud a tail is heard now.
 *
 * @param v The tail.
 * @param glide_frames The frames of the glide that ends a release.
 * @return The louder channel times the share the release leaves.
 */
static float loudness(const Voice *v, float glide_frames)
{
    return fmaxf(v->now.left, v->now.right) * v->release_level * unit((float)v->release / glide_frames);
}

/**
 * Finds the place of one more tail. With every place in use the quietest tail is cut short, and what it last added falls
 * to silence over the shortest release.
 *
 * @param m The mixer.
 * @return The place.
 */
static Voice *tail_place(S_Mixer *m)
{
    const uint32_t shortest = m->rate / RELEASE_PER_SECOND;
    Voice *quietest = &m->tails[0];
    for (size_t i = 0; i < MOTECH_AUDIO_MAX_VOICES; i++) {
        if (m->tails[i].id == 0)
            return &m->tails[i];
        if (loudness(&m->tails[i], (float)shortest) < loudness(quietest, (float)shortest))
            quietest = &m->tails[i];
    }
    const float rest = (float)m->cut_left / (float)shortest;
    m->cut = (Weights){m->cut.left * rest + quietest->last.left, m->cut.right * rest + quietest->last.right,
                       m->cut.send * rest + quietest->last.send};
    m->cut_left = shortest;
    return quietest;
}

/**
 * Takes a stolen voice out of its slot and lets it fall to silence over its release time, which the cartridge divides by
 * the pitch. A voice that a hold has silenced just ends.
 *
 * @param m The mixer.
 * @param v The voice of the slot.
 */
static void retire_voice(S_Mixer *m, Voice *v)
{
    if (!stands(v)) {
        Voice *tail = tail_place(m);
        *tail = *v;
        const float pitch = (float)((double)v->step / (double)v->base_step);
        begin_release(m, tail, fminf((float)v->release_us / pitch, RELEASE_MOST_US));
    }
    v->id = 0;
}

/**
 * Starts a voice on the audio side. A slot that still holds a voice was stolen for this one.
 *
 * @param m The mixer.
 * @param play The voice.
 */
static void apply_play(S_Mixer *m, const CmdPlay *play)
{
    const bool held = m->gameplay_held && gameplay_class(play->audio_class);
    Voice *v = &m->voices[play->slot];
    if (v->id != 0)
        retire_voice(m, v);
    *v = (Voice){.id = play->id,
                 .pcm = play->pcm,
                 .audio_class = play->audio_class,
                 .gain = unit(play->gain),
                 .loop = play->loop != 0,
                 .loop_start = play->loop_start,
                 .loop_end = play->loop_end,
                 .held = held,
                 .hold_level = held ? 0 : HOLD_RAMP_FRAMES,
                 .base_step = ((uint64_t)play->pcm->sample_rate << 32u) / m->rate,
                 .release_us = play->release_us};
    set_pan(v, play->pan);
    set_pitch(v, play->pitch);
}

/**
 * Applies a command to the voice it names. A voice that has ended since takes none.
 *
 * @param m The mixer.
 * @param kind The command.
 * @param set The voice and the value.
 */
static void apply_voice(S_Mixer *m, uint32_t kind, const CmdVoice *set)
{
    Voice *v = &m->voices[set->slot];
    if (v->id != set->id)
        return;
    switch (kind) {
    case CMD_RELEASE:
        begin_release(m, v, set->value);
        break;
    case CMD_STOP:
        v->id = 0;
        break;
    case CMD_GAIN:
    case CMD_GLIDE_GAIN:
        v->gain = unit(set->value);
        v->glides = kind == CMD_GLIDE_GAIN;
        break;
    case CMD_PAN:
        set_pan(v, set->value);
        break;
    case CMD_PITCH:
        set_pitch(v, set->value);
        break;
    default:
        break;
    }
}

/**
 * Starts a song, or lets it wait for the fade of the one that sounds.
 *
 * @param m The mixer.
 * @param music The song, taken.
 */
static void apply_music(S_Mixer *m, const CmdMusic *music)
{
    const bool fading = m->music.next.song != nullptr;
    retire_next(m);
    if (music->fade_ms == 0 || m->music.level <= 0.0f || !S_MidiPlayerActive(m->player)) {
        start_song(m, music);
        return;
    }
    m->music.next = *music;
    if (!fading)
        fade_song(m, 0.0f, music->fade_ms);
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
        apply_play(m, &play);
        break;
    }
    case CMD_EFFECT: {
        CmdVoice set;
        memcpy(&set, command->payload, sizeof set);
        S_ReverbSplit((unsigned)lroundf(set.value * 127.0f), &m->effect_dry, &m->effect_wet);
        break;
    }
    case CMD_GAMEPLAY_HOLD:
        hold_voices(m, command->payload[0] != 0);
        break;
    case CMD_RELEASE:
    case CMD_STOP:
    case CMD_GAIN:
    case CMD_GLIDE_GAIN:
    case CMD_PAN:
    case CMD_PITCH: {
        CmdVoice set;
        memcpy(&set, command->payload, sizeof set);
        apply_voice(m, command->kind, &set);
        break;
    }
    case CMD_MUSIC_FADE: {
        CmdFade fade;
        memcpy(&fade, command->payload, sizeof fade);
        /* while a song waits, the current one is already on its way out: the level is the waiting song's */
        if (m->music.next.song)
            m->music.next.level = fade.target;
        else
            fade_song(m, fade.target, fade.milliseconds);
        break;
    }
    case CMD_MUSIC_PLAY: {
        CmdMusic music;
        memcpy(&music, command->payload, sizeof music);
        apply_music(m, &music);
        break;
    }
    case CMD_MUSIC_STOP:
        retire_next(m);
        retire_song(m);
        break;
    default:
        break;
    }
}

/**
 * Gives the weight a glide starts from.
 *
 * @param started True for a voice already heard.
 * @param now Its weight.
 * @param aim The weight it glides to.
 * @return The weight now, or the aim for a new voice and for a cut to silence.
 */
static float glide_start(bool started, bool soft, float now, float aim)
{
    const bool cut = aim == 0.0f && !soft;
    return !started || cut ? aim : now;
}

/**
 * Aims a voice at the weights its gain, pan, class and the volumes give it. A new voice stands there at once, a voice
 * already heard glides there. A weight of 0 is silent at once, unless a gain glide asked for it.
 *
 * @param m The mixer.
 * @param v The voice.
 */
static void aim(const S_Mixer *m, Voice *v)
{
    const bool music = v->audio_class == MOTECH_AUDIO_MUSIC;
    const MoTechCvar *own = class_volume(m, v->audio_class);
    const float g = v->gain * unit(m->volumes.master->value) * unit(own->value);
    const bool dead = music || v->audio_class == MOTECH_AUDIO_UI; /* music and menu cues sound in no arena */
    const float dry = dead ? 1.0f : m->effect_dry;
    const float wet = dead ? 0.0f : m->effect_wet;
    const Weights w = {g * v->pan_l * dry, g * v->pan_r * dry, g * (v->pan_l + v->pan_r) * HALF_POWER * wet};
    const bool aimed = w.left == v->target.left && w.right == v->target.right && w.send == v->target.send;
    if (v->started && aimed)
        return;
    v->target = w;
    v->ramp = v->started ? GAIN_RAMP_FRAMES : 0;
    const bool soft = v->glides && v->gain == 0.0f;
    v->now = (Weights){glide_start(v->started, soft, v->now.left, w.left),
                       glide_start(v->started, soft, v->now.right, w.right),
                       glide_start(v->started, soft, v->now.send, w.send)};
    v->started = true;
    v->step_w = (Weights){(w.left - v->now.left) / (float)GAIN_RAMP_FRAMES,
                          (w.right - v->now.right) / (float)GAIN_RAMP_FRAMES,
                          (w.send - v->now.send) / (float)GAIN_RAMP_FRAMES};
}

/**
 * Moves the weights of a voice by one frame of their glide.
 *
 * @param v The voice.
 */
static void glide(Voice *v)
{
    if (v->ramp == 0)
        return;
    if (--v->ramp == 0) {
        v->now = v->target;
        return;
    }
    v->now.left += v->step_w.left;
    v->now.right += v->step_w.right;
    v->now.send += v->step_w.send;
}

/**
 * Moves the share that a pause leaves of a voice by one frame. The voice does not stand.
 *
 * @param v The voice.
 * @return The share of this frame, 1 for a voice no pause touches.
 */
static float hold_share(Voice *v)
{
    if (v->held)
        return (float)v->hold_level-- / (float)HOLD_RAMP_FRAMES;
    if (v->hold_level < HOLD_RAMP_FRAMES)
        v->hold_level++;
    return (float)v->hold_level / (float)HOLD_RAMP_FRAMES;
}

/**
 * Moves a release by one frame. The voice is in a release.
 *
 * @param v The voice.
 * @param glide_frames The frames of the glide that ends a release.
 * @return The share of this frame.
 */
static float release_share(Voice *v, float glide_frames)
{
    const float left = (float)v->release / glide_frames;
    const float share = v->release_level * unit(left);
    v->release_level *= v->release_fall;
    v->release--;
    return share;
}

/**
 * Mixes one chunk of one voice into the direct mix and the effect send. A voice that a pause silences in the chunk stands
 * from there on.
 *
 * @param v The voice.
 * @param glide_frames The frames of the glide that ends a release.
 * @param mix Interleaved stereo frames, added to.
 * @param send One effect send sample a frame, added to.
 * @param frames The frame count.
 * @return True when the voice is over.
 */
static bool mix_voice(Voice *v, float glide_frames, float *mix, float *send, size_t frames)
{
    const MoTechPcm *p = v->pcm;
    const uint64_t end = (uint64_t)(v->loop ? v->loop_end : p->frames) << 32u;
    const uint64_t back = (uint64_t)(v->loop_end - v->loop_start) << 32u;
    for (size_t f = 0; f < frames && !stands(v); f++) {
        if (v->pos >= end) {
            if (!v->loop)
                return true;
            v->pos -= ((v->pos - end) / back + 1) * back;
        }
        const int64_t idx = (int64_t)(v->pos >> 32u);
        const int64_t frac = (int64_t)((v->pos >> 16u) & 0xffffu);
        const float share = hold_share(v);
        float l = (float)spline(v, idx, frac, 0) * share;
        float r = p->channels == 1 ? l : (float)spline(v, idx, frac, 1) * share;
        bool released = false;
        if (v->release) {
            const float left = release_share(v, glide_frames);
            l *= left;
            r *= left;
            released = v->release == 0;
        }
        v->last = (Weights){l * v->now.left, r * v->now.right, (l + r) * 0.5f * v->now.send};
        mix[f * 2u] += v->last.left;
        mix[f * 2u + 1u] += v->last.right;
        send[f] += v->last.send;
        glide(v);
        v->pos += v->step;
        if (released)
            return true;
    }
    return !v->loop && v->pos >= end;
}

/**
 * Mixes one chunk of every voice into the direct mix and the effect send.
 *
 * @param m The mixer.
 * @param mix Interleaved stereo frames, zeroed by the caller.
 * @param send One effect send sample a frame, zeroed by the caller.
 * @param frames The frame count, at most CHUNK_FRAMES.
 */
static void mix_voices(S_Mixer *m, float *mix, float *send, size_t frames)
{
    const uint32_t glide_total = m->rate / RELEASE_PER_SECOND;
    const float glide_frames = (float)glide_total;
    for (size_t vi = 0; vi < MOTECH_AUDIO_MAX_VOICES; vi++) {
        Voice *v = &m->voices[vi];
        if (v->id == 0)
            continue;
        if (stands(v)) {
            if (v->release)
                end_voice(m, vi); /* it is silent already */
            continue;
        }
        aim(m, v);
        if (mix_voice(v, glide_frames, mix, send, frames))
            end_voice(m, vi);
    }
    /* a tail has no slot: it just ends */
    for (size_t i = 0; i < MOTECH_AUDIO_MAX_VOICES; i++) {
        Voice *v = &m->tails[i];
        if (v->id == 0)
            continue;
        if (!stands(v))
            aim(m, v);
        if (stands(v) || mix_voice(v, glide_frames, mix, send, frames))
            v->id = 0;
    }
    for (size_t f = 0; f < frames && m->cut_left; f++) {
        const float share = (float)--m->cut_left / glide_frames;
        mix[f * 2u] += m->cut.left * share;
        mix[f * 2u + 1u] += m->cut.right * share;
        send[f] += m->cut.send * share;
    }
}

/**
 * Mixes one chunk of the song. A pause, a fade and a volume change glide over the length of a chunk, so none of them makes
 * a step in the sound.
 *
 * @param m The mixer.
 * @param mix Interleaved stereo frames, added to.
 * @param send One effect send sample a frame, added to.
 * @param frames The frame count, at most CHUNK_FRAMES.
 */
static void mix_song(S_Mixer *m, float *mix, float *send, size_t frames)
{
    MusicSlot *slot = &m->music;
    float song[CHUNK_FRAMES * 2] = {0};
    float effect[CHUNK_FRAMES] = {0};
    const float aim = slot->gain * slot->level * (unit(m->volumes.master->value) * unit(m->volumes.music->value));
    if (!slot->started) {
        slot->started = true;
        slot->now = aim;
        slot->aim = aim;
        slot->ramp = 0;
    } else if (aim != slot->aim) {
        slot->aim = aim;
        slot->ramp = (uint32_t)CHUNK_FRAMES;
        slot->ramp_step = (aim - slot->now) / (float)CHUNK_FRAMES;
    }
    S_MidiRender(m->player, song, effect, frames, 1.0f);
    for (size_t f = 0; f < frames; f++) {
        if (slot->ramp)
            slot->now = --slot->ramp ? slot->now + slot->ramp_step : slot->aim;
        slot->last = (Weights){song[f * 2u] * slot->now, song[f * 2u + 1u] * slot->now, effect[f] * slot->now};
        mix[f * 2u] += slot->last.left;
        mix[f * 2u + 1u] += slot->last.right;
        send[f] += slot->last.send;
    }
}

/**
 * Moves the song gain toward its fade target by one chunk, and starts the waiting song once the current one is silent.
 *
 * @param m The mixer.
 */
static void advance_song(S_Mixer *m)
{
    MusicSlot *slot = &m->music;
    const bool faded = slot->level <= 0.0f && slot->ramp == 0;
    const bool over = faded || !S_MidiPlayerActive(m->player);
    if (slot->next.song && over) {
        const CmdMusic next = slot->next;
        slot->next = (CmdMusic){0};
        start_song(m, &next);
        return;
    }
    if (slot->level != slot->target) {
        const float delta = slot->step * (float)CHUNK_FRAMES;
        if (slot->level < slot->target)
            slot->level = slot->level + delta > slot->target ? slot->target : slot->level + delta;
        else
            slot->level = slot->level - delta < slot->target ? slot->target : slot->level - delta;
    }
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
    const bool lost = frames > 0 && !out;
    if (!mixer || frames > (size_t)INT_MAX || lost)
        return MOTECH_ERR_INVALID;
    S_Command command;
    while (S_CommandRingPop(&mixer->ring, &command) == MOTECH_OK)
        apply(mixer, &command);
    float mix[CHUNK_FRAMES * 2];
    float send[CHUNK_FRAMES];
    for (size_t done = 0; done < frames;) {
        /* chunks end on a grid of the mixer clock, so a fade steps at the same frames however the pulls are cut */
        const size_t room = CHUNK_FRAMES - (size_t)(mixer->clock % CHUNK_FRAMES);
        const size_t n = frames - done < room ? frames - done : room;
        memset(mix, 0, n * 2u * sizeof mix[0]);
        memset(send, 0, n * sizeof send[0]);
        mix_voices(mixer, mix, send, n);
        mix_song(mixer, mix, send, n);
        mix_tail(mixer, mix, send, n);
        for (size_t i = 0; i < n; i++) {
            const float wet = S_ReverbSample(mixer->reverb, send[i]);
            out[(done + i) * 2u] = limit16(mix[i * 2u] + wet);
            out[(done + i) * 2u + 1u] = limit16(mix[i * 2u + 1u] + wet);
        }
        mixer->clock += n;
        if (mixer->clock % CHUNK_FRAMES == 0)
            advance_song(mixer);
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
