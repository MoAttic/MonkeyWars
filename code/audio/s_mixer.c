/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_mixer.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "audio/s_reverb.h"
#include "audio/s_sample.h"
#include "audio/s_thread.h"
#include "motech/music.h"
#include "motech/status.h"

constexpr uint32_t MIN_RATE = 8000;
constexpr uint32_t MAX_RATE = 192000;
constexpr uint64_t MAX_FRAMES = 1ull << 30u;
constexpr uint64_t MAX_STEP = 1ull << 48u; /* 65536 source frames an output frame, far past any audible pitch */
/* a lower pitch plays at this one, eight octaves down: a step that rounds to 0 never ends a one shot and keeps its slot */
constexpr double MIN_PITCH = 1.0 / 256.0;
constexpr size_t CHUNK_FRAMES = 128;
constexpr uint32_t GAIN_RAMP_FRAMES = 64;  /* a gain or pan change glides this long, so a moving sound never clicks */
constexpr uint32_t HOLD_RAMP_FRAMES = 64;  /* a voice falls silent and comes back over this many frames of a pause */
constexpr uint32_t RELEASE_PER_SECOND = 200; /* the shortest release, and the end of a longer one, takes 1/200 second */
/* The cartridge's envelope mixer turns a volume down by one factor a step, from the full 32767 to 1 over the release. */
constexpr float RELEASE_DEPTH = 10.3971770f; /* the natural logarithm of 32767 */
constexpr float HALF_POWER = 0.70710678118f;
constexpr float FULL_SCALE_16 = 32768.0f; /* the voices and songs mix in 16 bit units, 1.0 of the whole mix is this */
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
    CMD_GLIDE_GAIN,
    CMD_MUSIC_GAIN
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
    float level;
    uint32_t frames;
} CmdFade;

/* One song handed to the music transport, which renders it from its own player, so two songs never share notes. */
typedef struct Song {
    MoTechMusicSource source; /* what the transport borrows, its self is this song */
    S_MidiSong *midi;
    S_MidiPlayer *player;
    size_t place; /* in the songs of the mixer */
    float gain;   /* the song's own volume, which no fade changes */
    bool loop;
} Song;

typedef struct CmdMusic {
    const MoTechMusicSource *source;
    uint32_t fade_frames; /* how long a song still playing fades out before this one starts */
} CmdMusic;

/* The volumes the audio side reads. */
typedef enum Volume : uint32_t {
    VOLUME_MASTER,
    VOLUME_SFX,
    VOLUME_MUSIC,
    VOLUME_VOICE,
    VOLUME_COUNT
} Volume;

/* What a voice adds to the left channel, the right channel and the effect send. */
typedef struct Weights {
    float left, right, send;
} Weights;

/* The buses of the mix, in the order of S_Buses. */
typedef enum BusName : uint32_t {
    BUS_GAME,
    BUS_MUSIC,
    BUS_COUNT
} BusName;

/* What a bus keeps from chunk to chunk. An echo stays on the bus of the sound it comes from. */
typedef struct Bus {
    S_Reverb *reverb;
    Weights cut;       /* what tails cut short left behind */
    uint32_t cut_left; /* the frames until that is silent */
} Bus;

/* One chunk of a bus while it is mixed. */
typedef struct BusChunk {
    float *mix;               /* interleaved stereo frames */
    float send[CHUNK_FRAMES]; /* one effect send sample a frame */
} BusChunk;

/* The volumes over the music. A change of them glides here, since the transport takes a gain as it is. */
typedef struct MusicVolume {
    bool started;   /* a song begins at the volume and glides to every later change */
    uint32_t ramp;  /* the frames until now reaches aim */
    float now, aim; /* linear */
    float step;     /* linear change per output frame */
} MusicVolume;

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

struct S_Mixer {
    uint32_t rate;
    S_MixerVolumes volumes; /* producer only: the thread that sets a cvar is the one that reads it */
    _Atomic float levels[VOLUME_COUNT]; /* shared: the volumes as the producer read them last, 0 to 1 */
    S_CommandRing ring;
    _Atomic int next_id;                         /* producer only */
    _Atomic int slot_id[MOTECH_AUDIO_MAX_VOICES]; /* shared: 0 when the slot is free */
    Voice voices[MOTECH_AUDIO_MAX_VOICES];       /* audio side only */
    Voice tails[MOTECH_AUDIO_MAX_VOICES];        /* audio side only, stolen voices in their release */
    Bus buses[BUS_COUNT];                        /* audio side only */
    bool gameplay_held;                          /* audio side only */
    bool hold_asked;                             /* producer only */
    Claim claims[MOTECH_AUDIO_MAX_VOICES];       /* producer only */
    float effect_dry, effect_wet; /* audio side, how the sound effects split between the direct mix and the effect bus */
    MoTechMusic music;        /* audio side, the one song that sounds and the one that waits for its fade */
    MusicVolume music_volume; /* audio side */
    MoTechMusicDrain *drain;  /* the way back of a song from the audio side to the producer */
    _Atomic int song_status;  /* shared: the first failure of a song not yet told, MOTECH_OK for none */
    Song *songs[MOTECH_MUSIC_DRAIN_SONGS]; /* producer only, every song not yet freed, null for a free place */
    const Song *latest;       /* producer only, the song asked for last while it is not over, or null */
    _Atomic uint64_t clock; /* output frames mixed so far, written by the audio side */
    uint64_t posted;            /* producer only, the commands the ring took */
    uint64_t taken;             /* audio side only, the commands applied */
    _Atomic uint64_t settled;   /* shared: the commands applied by the mixes that are over */
    _Atomic uint32_t tails_left; /* shared: the tails that the last mix left, stored before settled */
    S_FinalStage final;         /* audio side, the end of the 16 bit mix */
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
 * Interpolates between the middle two of four source samples with a Catmull-Rom spline. A zero order hold would repeat each
 * 22050 Hz sample two or three times at 48000 Hz and leave harsh mirror images above the source band.
 *
 * @param s0 The sample before the two.
 * @param s1 The first of the two.
 * @param s2 The second.
 * @param s3 The sample after them.
 * @param frac The distance from s1 in Q16.
 * @return The sample, clamped to 16 bit.
 */
static int64_t curve(int64_t s0, int64_t s1, int64_t s2, int64_t s3, int64_t frac)
{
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
 * Reads one channel at a fractional source position, anywhere in the sound.
 *
 * @param v The voice.
 * @param index The source frame at or before the position.
 * @param frac The distance to the next frame in Q16.
 * @param channel The channel.
 * @return The sample, clamped to 16 bit.
 */
static int64_t spline(const Voice *v, int64_t index, int64_t frac, unsigned channel)
{
    return curve(tap(v, index - 1, channel), tap(v, index, channel), tap(v, index + 1, channel), tap(v, index + 2, channel),
                 frac);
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
    const int rc = S_CommandRingPush(&m->ring, &command);
    m->posted += rc == MOTECH_OK;
    return rc;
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
 * Renders the next block of a song for the transport, on the audio side. S_MidiRender works in floats.
 *
 * @param self The Song.
 * @param block Where the frames go. It says when the song starts over.
 * @return The frames of the block, 0 once the song is over, or the status of a song that cannot start.
 */
static int render_song(void *self, const MoTechMusicBlock *block)
{
    const Song *song = self;
    if (block->starts) {
        const int rc = S_MidiPlayerStart(song->player, song->midi, song->loop);
        if (rc != MOTECH_OK)
            return rc;
    }
    if (!S_MidiPlayerActive(song->player))
        return 0;
    float mix[MOTECH_MUSIC_RENDER_FRAMES * 2] = {0};
    float send[MOTECH_MUSIC_RENDER_FRAMES] = {0};
    S_MidiRender(song->player, mix, send, block->frames, song->gain);
    for (size_t f = 0; f < block->frames; f++) {
        block->stereo[f * 2u] = (int32_t)lroundf(mix[f * 2u]);
        block->stereo[f * 2u + 1u] = (int32_t)lroundf(mix[f * 2u + 1u]);
        block->send[f] = (int32_t)lroundf(send[f]);
    }
    return (int)block->frames;
}

/**
 * Frees a song and its place. Producer only, once the audio side has let the song go.
 *
 * @param m The mixer.
 * @param place The place of the song, which may be free.
 */
static void free_song(S_Mixer *m, size_t place)
{
    Song *song = m->songs[place];
    if (!song)
        return;
    if (m->latest == song)
        m->latest = nullptr;
    m->songs[place] = nullptr;
    S_MidiPlayerDestroy(song->player);
    S_MidiFree(song->midi);
    free(song);
}

/**
 * Frees every song the transport has let go. Producer only.
 *
 * @param m The mixer.
 */
static void free_ended_songs(S_Mixer *m)
{
    const MoTechMusicSource *source;
    while ((source = motech_music_drain_next(m->drain)) != nullptr) {
        const Song *song = source->self;
        free_song(m, song->place);
    }
}

void S_MixerReadVolumes(S_Mixer *mixer)
{
    if (!mixer)
        return;
    const MoTechCvar *const cvars[VOLUME_COUNT] = {[VOLUME_MASTER] = mixer->volumes.master,
                                                   [VOLUME_SFX] = mixer->volumes.sfx,
                                                   [VOLUME_MUSIC] = mixer->volumes.music,
                                                   [VOLUME_VOICE] = mixer->volumes.voice};
    for (size_t i = 0; i < VOLUME_COUNT; i++)
        atomic_store_explicit(&mixer->levels[i], unit(cvars[i]->value), memory_order_relaxed);
}

/**
 * Starts the transport of the music with the drain that gives its songs back.
 *
 * @param m The mixer.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int music_open(S_Mixer *m)
{
    m->drain = motech_music_drain_create();
    if (!m->drain)
        return MOTECH_ERR_NOMEM;
    const int rc = motech_music_init(&m->music, m->rate);
    return rc == MOTECH_OK ? motech_music_set_drain(&m->music, m->drain) : rc;
}

/**
 * Makes the reverb of every bus.
 *
 * @param m The mixer. It keeps what was made when one fails.
 * @return True when every bus has one.
 */
static bool open_reverbs(S_Mixer *m)
{
    bool made = true;
    for (size_t i = 0; i < BUS_COUNT; i++) {
        m->buses[i].reverb = S_ReverbCreate(m->rate);
        made = made && m->buses[i].reverb;
    }
    return made;
}

/**
 * Frees the reverb of every bus.
 *
 * @param m The mixer. A bus may have none.
 */
static void close_reverbs(S_Mixer *m)
{
    for (size_t i = 0; i < BUS_COUNT; i++)
        S_ReverbDestroy(m->buses[i].reverb);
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
    S_MixerReadVolumes(m);
    m->effect_dry = 1.0f;
    const bool staged = open_reverbs(m) && S_FinalStageOpen(&m->final, 2, sample_rate) == MOTECH_OK;
    if (!staged || music_open(m) != MOTECH_OK || S_CommandRingInit(&m->ring, S_COMMAND_RING_DEFAULT) != MOTECH_OK) {
        close_reverbs(m);
        motech_music_drain_destroy(m->drain);
        free(m);
        return nullptr;
    }
    atomic_init(&m->song_status, MOTECH_OK);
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
    for (size_t i = 0; i < MOTECH_MUSIC_DRAIN_SONGS; i++)
        free_song(mixer, i);
    motech_music_drain_destroy(mixer->drain);
    close_reverbs(mixer);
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
 * Gives a volume as the producer read it last.
 *
 * @param m The mixer.
 * @param volume Which one.
 * @return The volume, 0 to 1.
 */
static float level_of(const S_Mixer *m, Volume volume)
{
    return atomic_load_explicit(&m->levels[volume], memory_order_relaxed);
}

/**
 * Gives the volume of a voice class.
 *
 * @param m The mixer.
 * @param audio_class The MoTechAudioClass.
 * @return The volume, 0 to 1.
 */
static float class_level(const S_Mixer *m, uint32_t audio_class)
{
    if (audio_class == MOTECH_AUDIO_MUSIC)
        return level_of(m, VOLUME_MUSIC);
    return level_of(m, audio_class == MOTECH_AUDIO_VOICE ? VOLUME_VOICE : VOLUME_SFX);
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
 * Ranks a voice by its priority and the gain that is heard with the volume of its class.
 *
 * @param m The mixer.
 * @param claim The voice.
 * @param id Its voice id.
 * @return The rank.
 */
static MoTechAudioRank rank_of(const S_Mixer *m, const Claim *claim, int id)
{
    const float level = unit(claim->gain) * class_level(m, claim->audio_class);
    return (MoTechAudioRank){.priority = claim->priority, .level = level, .started = (uint64_t)id};
}

/**
 * Finds the slot of a new voice: a free one, else that of the oldest releasing voice, else that of the voice
 * motech_audio_steal names, the quietest of the lowest priority and the oldest of equal ones.
 *
 * @param m The mixer.
 * @param next The new voice.
 * @return The slot, or MOTECH_ERR_FULL when the new voice is of a lower priority than every voice, or of the same and
 * quieter.
 */
static int claim_slot(const S_Mixer *m, const Claim *next)
{
    MoTechAudioRank ranks[MOTECH_AUDIO_MAX_VOICES];
    int releasing = -1;
    int release_id = INT_MAX;
    for (size_t i = 0; i < MOTECH_AUDIO_MAX_VOICES; i++) {
        const int live = atomic_load_explicit(&m->slot_id[i], memory_order_acquire);
        if (live == 0)
            return (int)i;
        if (m->claims[i].releasing && live < release_id) {
            releasing = (int)i;
            release_id = live;
        }
        ranks[i] = rank_of(m, &m->claims[i], live);
    }
    if (releasing >= 0)
        return releasing;
    const MoTechAudioRank rank = rank_of(m, next, 0); /* the age of the new voice is not read */
    return motech_audio_steal(ranks, MOTECH_AUDIO_MAX_VOICES, &rank);
}

/**
 * Tells whether a voice can start.
 *
 * @param d The voice description, or null.
 * @param start The rest of the start, or null.
 * @return True for a sound in range, a class, finite controls, a pitch above 0 and, for a loop, frames of the sound.
 */
static bool start_valid(const MoTechPlayDesc *d, const S_VoiceStart *start)
{
    if (!d || !start || !pcm_valid(d->pcm))
        return false;
    const bool placed = isfinite(d->gain) && isfinite(d->pan);
    const bool pitched = isfinite(start->pitch) && start->pitch > 0.0f;
    const bool ranged = start->loop_start < start->loop_end && start->loop_end <= d->pcm->frames;
    const bool looped = !d->loop || ranged;
    const bool controlled = placed && pitched;
    return d->audio_class <= MOTECH_AUDIO_UI && controlled && looped;
}

/**
 * Tells whether nobody would hear a one shot: a silent one, one that starts during a hold, so a release plays no burst of
 * old sounds, and one that its emitter started a moment ago.
 *
 * @param m The mixer.
 * @param d The voice description.
 * @param emitter Who starts it.
 * @return True when the start takes an id and no voice. Never for a loop.
 */
static bool unheard(const S_Mixer *m, const MoTechPlayDesc *d, const S_Emitter *emitter)
{
    if (d->loop)
        return false;
    const bool held = m->hold_asked && gameplay_class(d->audio_class);
    return held || !(d->gain > 0.0f) || guarded(m, d->pcm, emitter);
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
    if (!mixer || !start_valid(d, start))
        return MOTECH_ERR_INVALID;
    const int last = atomic_load_explicit(&mixer->next_id, memory_order_relaxed);
    if (last == INT_MAX)
        return MOTECH_ERR_FULL;
    const int id = last + 1;
    if (unheard(mixer, d, &start->emitter)) {
        atomic_store_explicit(&mixer->next_id, id, memory_order_relaxed);
        return id;
    }
    /* only this side pushes, so the room seen here stays until the push below, and a claimed slot never goes back */
    if (S_CommandRingFull(&mixer->ring))
        return MOTECH_ERR_FULL;
    const Claim claim = {.gain = d->gain, .priority = start->priority, .audio_class = d->audio_class};
    const int slot = claim_slot(mixer, &claim);
    if (slot < 0)
        return slot;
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
 * Starts a voice over the whole sound, at its own pitch and of no emitter.
 *
 * @param mixer The mixer.
 * @param d The voice description.
 * @return A positive voice id or a negative MoTechStatus.
 */
int S_MixerPlay(S_Mixer *mixer, const MoTechPlayDesc *d)
{
    if (!d || !d->pcm || d->pcm->frames >= MAX_FRAMES)
        return MOTECH_ERR_INVALID;
    const S_VoiceStart whole = {.loop_end = (uint32_t)d->pcm->frames,
                                .pitch = 1.0f,
                                .priority = d->priority,
                                .release_us = d->release_us};
    return S_MixerStart(mixer, d, &whole);
}

/**
 * Stops a voice: its id is stale at once and it falls to silence over its own release time without a slot.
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
 * Counts the output frames of a time.
 *
 * @param m The mixer.
 * @param milliseconds The time.
 * @return The frames, held at the most a fade can take.
 */
static uint32_t frames_of(const S_Mixer *m, uint32_t milliseconds)
{
    const uint64_t frames = (uint64_t)milliseconds * m->rate / 1000u;
    return frames < UINT32_MAX ? (uint32_t)frames : UINT32_MAX;
}

/**
 * Fades the song to a level through the ring.
 *
 * @param mixer The mixer.
 * @param gain The target level, 0 to 1. At 0 the song is over.
 * @param milliseconds The ramp time, 0 for the shortest.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MixerMusicFade(S_Mixer *mixer, float gain, uint32_t milliseconds)
{
    const bool within = gain >= 0.0f && gain <= 1.0f;
    if (!mixer || !within)
        return MOTECH_ERR_INVALID;
    free_ended_songs(mixer);
    if (!mixer->latest)
        return MOTECH_ERR_NOT_FOUND;
    const CmdFade fade = {.level = gain, .frames = frames_of(mixer, milliseconds)};
    const int rc = post(mixer, CMD_MUSIC_FADE, &fade, sizeof fade);
    if (rc == MOTECH_OK && gain == 0.0f)
        mixer->latest = nullptr;
    return rc;
}

/**
 * Sets the gain of the music transport through the ring.
 *
 * @param mixer The mixer.
 * @param gain The target gain, 0 to 1. At 0 the song plays on unheard.
 * @param milliseconds The ramp time, 0 for the shortest.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MixerMusicGain(S_Mixer *mixer, float gain, uint32_t milliseconds)
{
    const bool within = gain >= 0.0f && gain <= 1.0f;
    if (!mixer || !within)
        return MOTECH_ERR_INVALID;
    const CmdFade set = {.level = gain, .frames = frames_of(mixer, milliseconds)};
    return post(mixer, CMD_MUSIC_GAIN, &set, sizeof set);
}

/**
 * Finds a free place for a song.
 *
 * @param mixer The mixer.
 * @return The place, or MOTECH_MUSIC_DRAIN_SONGS when as many songs live as the transport and its drain hold.
 */
static size_t free_place(const S_Mixer *mixer)
{
    size_t place = 0;
    while (place < MOTECH_MUSIC_DRAIN_SONGS && mixer->songs[place])
        place++;
    return place;
}

bool S_MixerMusicRoom(S_Mixer *mixer)
{
    if (!mixer)
        return false;
    free_ended_songs(mixer);
    return free_place(mixer) < MOTECH_MUSIC_DRAIN_SONGS && !S_CommandRingFull(&mixer->ring);
}

/**
 * Starts a song through the ring.
 *
 * @param mixer The mixer.
 * @param midi The parsed song, taken on success.
 * @param gain The linear gain.
 * @param loop True to loop.
 * @param fade_ms How long a song still playing fades out first, 0 for the shortest fade.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MixerMusicPlay(S_Mixer *mixer, S_MidiSong *midi, float gain, bool loop, uint32_t fade_ms)
{
    if (!mixer || !midi || !isfinite(gain))
        return MOTECH_ERR_INVALID;
    if (!S_MidiSongHasBank(midi))
        return MOTECH_ERR_CONTRACT;
    free_ended_songs(mixer);
    /* the transport refuses a play past this count on the audio side, where the caller no longer waits for an answer */
    const size_t place = free_place(mixer);
    if (place == MOTECH_MUSIC_DRAIN_SONGS)
        return MOTECH_ERR_FULL;
    S_MidiPlayer *player = S_MidiPlayerCreate(mixer->rate);
    Song *song = player ? calloc(1, sizeof *song) : nullptr;
    if (!song) {
        S_MidiPlayerDestroy(player);
        return MOTECH_ERR_NOMEM;
    }
    *song = (Song){.source = {.table = MOTECH_TABLE_HEADER(MoTechMusicSource), .self = song, .render = render_song},
                   .midi = midi,
                   .player = player,
                   .place = place,
                   .gain = unit(gain),
                   .loop = loop};
    const CmdMusic music = {.source = &song->source, .fade_frames = frames_of(mixer, fade_ms)};
    const int rc = post(mixer, CMD_MUSIC_PLAY, &music, sizeof music);
    if (rc != MOTECH_OK) {
        S_MidiPlayerDestroy(player);
        free(song);
        return rc;
    }
    mixer->songs[place] = song;
    mixer->latest = song;
    return MOTECH_OK;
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
    const int rc = post(mixer, CMD_MUSIC_STOP, &none, 0);
    if (rc == MOTECH_OK)
        mixer->latest = nullptr;
    return rc;
}

bool S_MixerMusicLives(S_Mixer *mixer)
{
    if (!mixer)
        return false;
    free_ended_songs(mixer);
    return mixer->latest != nullptr;
}

/**
 * Frees the songs the audio side has let go.
 *
 * @param mixer The mixer.
 * @return MOTECH_OK, or the first failure of a song since the last call.
 */
int S_MixerMusicDrain(S_Mixer *mixer)
{
    if (!mixer)
        return MOTECH_ERR_INVALID;
    free_ended_songs(mixer);
    return atomic_exchange_explicit(&mixer->song_status, MOTECH_OK, memory_order_acq_rel);
}

/**
 * Keeps the first failure of a song for the producer. A failed song is cut and the mix goes on.
 *
 * @param m The mixer.
 * @param status What a music call returned, negative for a failure.
 */
static void note_song(S_Mixer *m, int status)
{
    int none = MOTECH_OK;
    if (status < 0)
        atomic_compare_exchange_strong_explicit(&m->song_status, &none, status, memory_order_acq_rel,
                                                memory_order_acquire);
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
 * Names the bus of a voice.
 *
 * @param audio_class The class of the voice.
 * @return The music bus for the music class, else the game bus.
 */
static BusName bus_of(uint32_t audio_class)
{
    return audio_class == MOTECH_AUDIO_MUSIC ? BUS_MUSIC : BUS_GAME;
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
    Bus *bus = &m->buses[bus_of(quietest->audio_class)];
    const float rest = (float)bus->cut_left / (float)shortest;
    bus->cut = (Weights){bus->cut.left * rest + quietest->last.left, bus->cut.right * rest + quietest->last.right,
                         bus->cut.send * rest + quietest->last.send};
    bus->cut_left = shortest;
    return quietest;
}

/**
 * Takes a stolen or stopped voice out of its slot and lets it fall to silence over its release time, which the cartridge
 * divides by the pitch. A voice that a hold has silenced just ends.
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
        if (v->started)
            retire_voice(m, v);
        v->id = 0; /* a voice that no one heard yet has nothing to fade */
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
        note_song(m, motech_music_fade(&m->music, fade.level, fade.frames));
        break;
    }
    case CMD_MUSIC_GAIN: {
        CmdFade gain;
        memcpy(&gain, command->payload, sizeof gain);
        note_song(m, motech_music_set_gain(&m->music, gain.level, gain.level, gain.frames));
        break;
    }
    case CMD_MUSIC_PLAY: {
        CmdMusic music;
        memcpy(&music, command->payload, sizeof music);
        const MoTechMusicTrack track = {.source = music.source};
        note_song(m, motech_music_play_after(&m->music, &track, music.fade_frames));
        break;
    }
    case CMD_MUSIC_STOP:
        note_song(m, motech_music_stop(&m->music, 0));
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
    const float g = v->gain * level_of(m, VOLUME_MASTER) * class_level(m, v->audio_class);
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
 * Tells whether nothing changes a mono voice in the frames to come: no fade, no release, no pause and no end of its sound.
 *
 * @param v The voice.
 * @param end Where the sound or its loop ends, in 32.32 source frames.
 * @param frames The frame count, above 0.
 * @return True when steady_voice may mix them.
 */
static bool runs_steady(const Voice *v, uint64_t end, size_t frames)
{
    const bool changes = v->ramp || v->release || v->held;
    const bool whole = v->hold_level == HOLD_RAMP_FRAMES && v->pcm->channels == 1;
    const bool inside = v->pos >> 32u != 0 && v->pos < end;
    if (changes || !whole || !inside)
        return false;
    /* The spline reads two frames past the last position. The step is held under MAX_STEP, so the product fits. */
    const uint64_t way = v->step * frames;
    return end - v->pos > way && end - v->pos - way > (uint64_t)2 << 32u;
}

/**
 * Mixes frames of a voice that runs_steady spoke for, as mix_voice does.
 *
 * @param v The voice.
 * @param chunk The chunk of its bus, added to.
 * @param frames The frame count, above 0.
 */
static void steady_voice(Voice *v, BusChunk *chunk, size_t frames)
{
    const int16_t *samples = v->pcm->samples;
    const Weights w = v->now;
    const uint64_t step = v->step;
    uint64_t pos = v->pos;
    float heard = 0.0f;
    for (size_t f = 0; f < frames; f++) {
        const int16_t *s = samples + (size_t)(pos >> 32u) - 1;
        const int64_t sample = curve(s[0], s[1], s[2], s[3], (int64_t)((pos >> 16u) & 0xffffu));
        heard = (float)sample;
        chunk->mix[f * 2u] += heard * w.left;
        chunk->mix[f * 2u + 1u] += heard * w.right;
        chunk->send[f] += heard * w.send;
        pos += step;
    }
    v->pos = pos;
    v->last = (Weights){heard * w.left, heard * w.right, heard * w.send};
}

/**
 * Mixes one chunk of one voice into its bus. A voice that a pause silences in the chunk stands from there on.
 *
 * @param v The voice.
 * @param glide_frames The frames of the glide that ends a release.
 * @param chunk The chunk of its bus, added to.
 * @param frames The frame count.
 * @return True when the voice is over.
 */
static bool mix_voice(Voice *v, float glide_frames, BusChunk *chunk, size_t frames)
{
    const MoTechPcm *p = v->pcm;
    const uint64_t end = (uint64_t)(v->loop ? v->loop_end : p->frames) << 32u;
    const uint64_t back = (uint64_t)(v->loop_end - v->loop_start) << 32u;
    if (runs_steady(v, end, frames)) {
        steady_voice(v, chunk, frames);
        return false;
    }
    for (size_t f = 0; f < frames && !stands(v); f++) {
        if (v->pos >= end) {
            if (!v->loop)
                return true;
            v->pos -= ((v->pos - end) / back + 1) * back;
        }
        const int64_t idx = (int64_t)(v->pos >> 32u);
        const int64_t frac = (int64_t)((v->pos >> 16u) & 0xffffu);
        const float share = hold_share(v);
        float l = (float)(spline(v, idx, frac, 0)) * share;
        float r = p->channels == 1 ? l : (float)(spline(v, idx, frac, 1)) * share;
        bool released = false;
        if (v->release) {
            const float left = release_share(v, glide_frames);
            l *= left;
            r *= left;
            released = v->release == 0;
        }
        v->last = (Weights){l * v->now.left, r * v->now.right, (l + r) * 0.5f * v->now.send};
        chunk->mix[f * 2u] += v->last.left;
        chunk->mix[f * 2u + 1u] += v->last.right;
        chunk->send[f] += v->last.send;
        glide(v);
        v->pos += v->step;
        if (released)
            return true;
    }
    return !v->loop && v->pos >= end;
}

/**
 * Mixes one chunk of every voice into its bus.
 *
 * @param m The mixer.
 * @param glide_frames The frames of the glide that ends a release.
 * @param chunks One chunk for each bus, zeroed by the caller.
 * @param frames The frame count, at most CHUNK_FRAMES.
 */
static void mix_voices(S_Mixer *m, float glide_frames, BusChunk chunks[BUS_COUNT], size_t frames)
{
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
        if (mix_voice(v, glide_frames, &chunks[bus_of(v->audio_class)], frames))
            end_voice(m, vi);
    }
    /* a tail has no slot: it just ends */
    for (size_t i = 0; i < MOTECH_AUDIO_MAX_VOICES; i++) {
        Voice *v = &m->tails[i];
        if (v->id == 0)
            continue;
        if (!stands(v))
            aim(m, v);
        if (stands(v) || mix_voice(v, glide_frames, &chunks[bus_of(v->audio_class)], frames))
            v->id = 0;
    }
}

/**
 * Mixes one chunk of the music. The transport ramps its fades, and a change of the volume cvars glides over the length of a
 * chunk, so none of them makes a step in the sound.
 *
 * @param m The mixer.
 * @param chunk The chunk of the music bus, added to.
 * @param frames The frame count, at most CHUNK_FRAMES.
 */
static void mix_music(S_Mixer *m, BusChunk *chunk, size_t frames)
{
    MusicVolume *volume = &m->music_volume;
    if (!motech_music_active(&m->music)) {
        volume->started = false;
        return;
    }
    const float aim = level_of(m, VOLUME_MASTER) * level_of(m, VOLUME_MUSIC);
    if (!volume->started) {
        *volume = (MusicVolume){.started = true, .now = aim, .aim = aim};
    } else if (aim != volume->aim) {
        volume->aim = aim;
        volume->ramp = (uint32_t)CHUNK_FRAMES;
        volume->step = (aim - volume->now) / (float)CHUNK_FRAMES;
    }
    int32_t song[CHUNK_FRAMES * 2] = {0};
    int32_t effect[CHUNK_FRAMES] = {0};
    note_song(m, motech_music_mix_send(&m->music, song, effect, frames, 1.0f));
    for (size_t f = 0; f < frames; f++) {
        if (volume->ramp)
            volume->now = --volume->ramp ? volume->now + volume->step : volume->aim;
        chunk->mix[f * 2u] += (float)song[f * 2u] * volume->now;
        chunk->mix[f * 2u + 1u] += (float)song[f * 2u + 1u] * volume->now;
        chunk->send[f] += (float)effect[f] * volume->now;
    }
}

/**
 * Applies every posted command.
 *
 * @param m The mixer.
 */
static void take_commands(S_Mixer *m)
{
    S_Command command;
    while (S_CommandRingPop(&m->ring, &command) == MOTECH_OK) {
        apply(m, &command);
        m->taken++;
    }
}

/**
 * Tells the producer how far the mix that ends here came and how many tails still read their sound.
 *
 * @param m The mixer.
 */
static void settle(S_Mixer *m)
{
    uint32_t tails = 0;
    for (size_t i = 0; i < MOTECH_AUDIO_MAX_VOICES; i++)
        tails += m->tails[i].id != 0;
    atomic_store_explicit(&m->tails_left, tails, memory_order_relaxed);
    atomic_store_explicit(&m->settled, m->taken, memory_order_release);
}

/**
 * Ends one chunk of a bus: adds what tails cut short left behind and the echo, and brings the sum to a full scale of 1.0.
 *
 * @param bus The bus.
 * @param glide_frames The frames over which a cut tail falls to silence.
 * @param chunk The chunk, mixed.
 * @param frames The frame count, at most CHUNK_FRAMES.
 */
static void finish_bus(Bus *bus, float glide_frames, BusChunk *chunk, size_t frames)
{
    for (size_t f = 0; f < frames; f++) {
        float *frame = &chunk->mix[f * 2u];
        if (bus->cut_left) {
            const float share = (float)--bus->cut_left / glide_frames;
            frame[0] += bus->cut.left * share;
            frame[1] += bus->cut.right * share;
            chunk->send[f] += bus->cut.send * share;
        }
        const float wet = S_ReverbSample(bus->reverb, chunk->send[f]);
        frame[0] = (frame[0] + wet) / FULL_SCALE_16;
        frame[1] = (frame[1] + wet) / FULL_SCALE_16;
    }
}

/**
 * Mixes the next chunk. Chunks end on a grid of the mixer clock, so a glide steps at the same frames however the pulls are
 * cut.
 *
 * @param m The mixer.
 * @param out The two buses.
 * @param at The frame of the buses where the chunk goes, with room for CHUNK_FRAMES or for most.
 * @param most The most frames to mix, above 0.
 * @return The frames mixed.
 */
static size_t mix_chunk(S_Mixer *m, const S_Buses *out, size_t at, size_t most)
{
    const size_t room = CHUNK_FRAMES - (size_t)(m->clock % CHUNK_FRAMES);
    const size_t n = most < room ? most : room;
    const uint32_t glide_total = m->rate / RELEASE_PER_SECOND;
    const float glide_frames = (float)glide_total;
    BusChunk chunks[BUS_COUNT] = {[BUS_GAME] = {.mix = out->game + at * 2u}, [BUS_MUSIC] = {.mix = out->music + at * 2u}};
    for (size_t i = 0; i < BUS_COUNT; i++)
        memset(chunks[i].mix, 0, n * 2u * sizeof chunks[i].mix[0]);
    mix_voices(m, glide_frames, chunks, n);
    mix_music(m, &chunks[BUS_MUSIC], n);
    for (size_t i = 0; i < BUS_COUNT; i++)
        finish_bus(&m->buses[i], glide_frames, &chunks[i], n);
    m->clock += n;
    return n;
}

/**
 * Tells whether a mix can run.
 *
 * @param mixer The mixer, or null.
 * @param out The buffer, or null.
 * @param frames The frame count.
 * @return True for a mixer, a count in range and a buffer when there are frames.
 */
static bool can_mix(const S_Mixer *mixer, const void *out, size_t frames)
{
    const bool placed = frames == 0 || out;
    return mixer && frames <= (size_t)INT_MAX && placed;
}

/**
 * Mixes interleaved stereo frames into the two buses and leaves them in floats.
 *
 * @param mixer The mixer.
 * @param out Receives 2 * frames samples in each bus, where 1.0 is full scale.
 * @param frames The frame count.
 * @return The frame count or a negative MoTechStatus.
 */
int S_MixerMixFloat(S_Mixer *mixer, const S_Buses *out, size_t frames)
{
    const bool placed = out && out->game && out->music;
    if (!placed || !can_mix(mixer, out->game, frames))
        return MOTECH_ERR_INVALID;
    take_commands(mixer);
    for (size_t done = 0; done < frames;)
        done += mix_chunk(mixer, out, done, frames - done);
    settle(mixer);
    return (int)frames;
}

/**
 * Mixes interleaved stereo frames in 16 bit, both buses in one.
 *
 * @param mixer The mixer.
 * @param out Receives 2 * frames samples.
 * @param frames The frame count.
 * @return The frame count or a negative MoTechStatus.
 */
int S_MixerMix(S_Mixer *mixer, int16_t *out, size_t frames)
{
    if (!can_mix(mixer, out, frames))
        return MOTECH_ERR_INVALID;
    take_commands(mixer);
    int status = MOTECH_OK;
    float game[CHUNK_FRAMES * 2];
    float music[CHUNK_FRAMES * 2];
    const S_Buses buses = {.game = game, .music = music};
    for (size_t done = 0; done < frames && status >= 0;) {
        const size_t n = mix_chunk(mixer, &buses, 0, frames - done);
        S_BusAdd(game, music, n);
        status = S_FinalStageRun(&mixer->final, game, out + done * 2u, n);
        done += n;
    }
    settle(mixer);
    return status < 0 ? status : (int)frames;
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
 * Tells whether the audio side may still read a sound.
 *
 * @param mixer The mixer.
 * @return True while a voice or a tail plays or a command waits.
 */
bool S_MixerBorrows(const S_Mixer *mixer)
{
    if (!mixer)
        return false;
    /* once every posted command was applied by a mix that is over, only a new command makes a tail */
    const bool behind = atomic_load_explicit(&mixer->settled, memory_order_acquire) != mixer->posted;
    const bool tails = atomic_load_explicit(&mixer->tails_left, memory_order_relaxed) != 0;
    return behind || tails || S_MixerActiveVoices(mixer) > 0;
}
