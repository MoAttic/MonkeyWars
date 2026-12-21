/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_midi.h"

#include <stdlib.h>
#include <string.h>

constexpr uint32_t MIN_RATE = 8000;
constexpr uint32_t MAX_RATE = 192000;
constexpr size_t MAX_EVENTS = 1u << 22;
constexpr uint32_t DEFAULT_TEMPO_US = 500000;
constexpr int32_t ENV_ONE = 1 << 20;
constexpr int32_t ENV_SUSTAIN = (ENV_ONE / 10) * 7;
constexpr uint8_t DRUM_CHANNEL = 9;
constexpr uint8_t DEFAULT_CHANNEL_VOLUME = 100;

typedef enum EventType : uint8_t {
    EV_TEMPO = 0,
    EV_NOTE_OFF,
    EV_VOLUME,
    EV_ALL_OFF,
    EV_NOTE_ON
} EventType;

typedef struct Event {
    uint32_t tick;
    uint32_t seq;
    uint32_t value; /* EV_TEMPO: microseconds per quarter note */
    uint8_t type;
    uint8_t channel;
    uint8_t note;
    uint8_t velocity; /* EV_VOLUME: the controller value */
} Event;

struct S_MidiSong {
    Event *events;
    size_t count;
    uint32_t length;   /* ticks */
    uint32_t division; /* ticks per quarter note */
};

typedef enum Stage : uint8_t { STAGE_ATTACK = 0, STAGE_DECAY, STAGE_RELEASE } Stage;

typedef struct Voice {
    bool on;
    bool drum;
    uint8_t channel;
    uint8_t note;
    uint8_t velocity;
    Stage stage;
    uint32_t phase;
    uint32_t step;
    int32_t env;
    uint32_t hold; /* drum frames left before the release */
} Voice;

struct S_MidiPlayer {
    uint32_t rate;
    const S_MidiSong *song;
    bool playing;
    bool loop;
    size_t next;
    uint32_t tick;
    uint32_t tempo_us;
    uint64_t tick_acc;
    uint8_t channel_volume[16];
    uint32_t noise;
    int32_t attack_inc;
    int32_t decay_dec;
    int32_t release_dec;
    uint32_t drum_hold;
    Voice voices[S_MIDI_VOICES];
};

/* Frequencies of the twelve notes of the lowest octave (C0) in millihertz. */
static const uint32_t C0_MILLIHERTZ[12] = {16352, 17324, 18354, 19445, 20602, 21827,
                                           23125, 24500, 25957, 27500, 29135, 30868};

/**
 * Reads a big endian 16 bit value.
 *
 * @param p Two bytes.
 * @return The value.
 */
static uint32_t be16(const uint8_t *p)
{
    return ((uint32_t)p[0] << 8) | p[1];
}

/**
 * Reads a big endian 32 bit value.
 *
 * @param p Four bytes.
 * @return The value.
 */
static uint32_t be32(const uint8_t *p)
{
    return (be16(p) << 16) | be16(p + 2);
}

/**
 * Reads a variable length quantity inside a bounded range.
 *
 * @param b The buffer.
 * @param pos The read position, advanced.
 * @param end The first byte past the range.
 * @param value Receives the quantity.
 * @return True when a complete quantity of at most four bytes was read.
 */
static bool read_vlq(const uint8_t *b, size_t *pos, size_t end, uint32_t *value)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; i++) {
        if (*pos >= end)
            return false;
        const uint8_t c = b[(*pos)++];
        v = (v << 7) | (c & 0x7fu);
        if (!(c & 0x80u)) {
            *value = v;
            return true;
        }
    }
    return false;
}

/**
 * Appends one event to the song under construction.
 *
 * @param song The song.
 * @param cap The allocated event count, grown on demand.
 * @param ev The event, its seq is set here.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT past the event limit or MOTECH_ERR_NOMEM.
 */
static int push_event(S_MidiSong *song, size_t *cap, Event ev)
{
    if (song->count >= MAX_EVENTS)
        return MOTECH_ERR_FORMAT;
    if (song->count == *cap) {
        const size_t grown = *cap ? *cap * 2 : 256;
        Event *events = realloc(song->events, grown * sizeof *events);
        if (!events)
            return MOTECH_ERR_NOMEM;
        song->events = events;
        *cap = grown;
    }
    ev.seq = (uint32_t)song->count;
    song->events[song->count++] = ev;
    return MOTECH_OK;
}

/**
 * Parses one track chunk into the song.
 *
 * @param song The song under construction.
 * @param cap The event capacity, grown on demand.
 * @param b The file bytes.
 * @param pos The first byte of the track data.
 * @param end The first byte past the track data.
 * @return MOTECH_OK or the first failure.
 */
static int parse_track(S_MidiSong *song, size_t *cap, const uint8_t *b, size_t pos, size_t end)
{
    uint64_t tick = 0;
    uint8_t running = 0;
    bool ended = false;
    while (pos < end && !ended) {
        uint32_t delta;
        if (!read_vlq(b, &pos, end, &delta))
            return MOTECH_ERR_FORMAT;
        tick += delta;
        if (tick > UINT32_MAX || pos >= end)
            return MOTECH_ERR_FORMAT;
        uint8_t status = b[pos];
        if (status == 0xff) {
            pos++;
            if (pos >= end)
                return MOTECH_ERR_FORMAT;
            const uint8_t type = b[pos++];
            uint32_t len;
            if (!read_vlq(b, &pos, end, &len) || len > end - pos)
                return MOTECH_ERR_FORMAT;
            if (type == 0x2f) {
                ended = true;
            } else if (type == 0x51) {
                if (len != 3)
                    return MOTECH_ERR_FORMAT;
                const uint32_t us = ((uint32_t)b[pos] << 16) | ((uint32_t)b[pos + 1] << 8) | b[pos + 2];
                if (us == 0)
                    return MOTECH_ERR_FORMAT;
                const int rc = push_event(song, cap, (Event){.tick = (uint32_t)tick, .value = us, .type = EV_TEMPO});
                if (rc != MOTECH_OK)
                    return rc;
            }
            pos += len;
            running = 0;
            continue;
        }
        if (status == 0xf0 || status == 0xf7) {
            pos++;
            uint32_t len;
            if (!read_vlq(b, &pos, end, &len) || len > end - pos)
                return MOTECH_ERR_FORMAT;
            pos += len;
            running = 0;
            continue;
        }
        if (status >= 0xf1)
            return MOTECH_ERR_FORMAT;
        if (status & 0x80u) {
            running = status;
            pos++;
        } else if (running) {
            status = running;
        } else {
            return MOTECH_ERR_FORMAT;
        }
        const uint8_t kind = status & 0xf0u;
        const size_t need = (kind == 0xc0 || kind == 0xd0) ? 1 : 2;
        if (end - pos < need)
            return MOTECH_ERR_FORMAT;
        const uint8_t d1 = b[pos];
        const uint8_t d2 = need == 2 ? b[pos + 1] : 0;
        pos += need;
        if ((d1 & 0x80u) || (d2 & 0x80u))
            return MOTECH_ERR_FORMAT;
        Event ev = {.tick = (uint32_t)tick, .channel = status & 0x0fu, .note = d1, .velocity = d2};
        if (kind == 0x90 && d2 != 0) {
            ev.type = EV_NOTE_ON;
        } else if (kind == 0x80 || kind == 0x90) {
            ev.type = EV_NOTE_OFF;
        } else if (kind == 0xb0 && d1 == 7) {
            ev.type = EV_VOLUME;
        } else if (kind == 0xb0 && (d1 == 120 || d1 == 123)) {
            ev.type = EV_ALL_OFF;
        } else {
            continue;
        }
        const int rc = push_event(song, cap, ev);
        if (rc != MOTECH_OK)
            return rc;
    }
    if (!ended)
        return MOTECH_ERR_FORMAT;
    if (tick > song->length)
        song->length = (uint32_t)tick;
    return MOTECH_OK;
}

/**
 * Orders events by tick, then by type so note offs precede note ons, then by file order.
 *
 * @param a First event.
 * @param b Second event.
 * @return Negative, zero or positive.
 */
static int compare_events(const void *a, const void *b)
{
    const Event *x = a;
    const Event *y = b;
    if (x->tick != y->tick)
        return x->tick < y->tick ? -1 : 1;
    if (x->type != y->type)
        return x->type < y->type ? -1 : 1;
    return x->seq < y->seq ? -1 : (x->seq > y->seq);
}

/**
 * Parses a standard MIDI file.
 *
 * @param data The file bytes.
 * @param size The byte count.
 * @param out Receives the song.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MidiParse(const void *data, size_t size, S_MidiSong **out)
{
    if (!data || !out)
        return MOTECH_ERR_INVALID;
    *out = nullptr;
    const uint8_t *b = data;
    if (size < 14 || memcmp(b, "MThd", 4) != 0)
        return MOTECH_ERR_FORMAT;
    const uint32_t head_len = be32(b + 4);
    if (head_len < 6 || head_len > size - 8)
        return MOTECH_ERR_FORMAT;
    const uint32_t format = be16(b + 8);
    const uint32_t tracks = be16(b + 10);
    const uint32_t division = be16(b + 12);
    if (format > 1 || tracks == 0 || division == 0 || (division & 0x8000u))
        return MOTECH_ERR_FORMAT;
    S_MidiSong *song = calloc(1, sizeof *song);
    if (!song)
        return MOTECH_ERR_NOMEM;
    song->division = division;
    size_t cap = 0;
    size_t pos = 8 + (size_t)head_len;
    uint32_t seen = 0;
    int rc = MOTECH_OK;
    while (rc == MOTECH_OK && seen < tracks) {
        if (size - pos < 8) {
            rc = MOTECH_ERR_FORMAT;
            break;
        }
        const uint32_t len = be32(b + pos + 4);
        if (len > size - pos - 8) {
            rc = MOTECH_ERR_FORMAT;
            break;
        }
        if (memcmp(b + pos, "MTrk", 4) == 0) {
            rc = parse_track(song, &cap, b, pos + 8, pos + 8 + (size_t)len);
            seen++;
        }
        pos += 8 + (size_t)len;
    }
    if (rc == MOTECH_OK && song->length == 0)
        rc = MOTECH_ERR_FORMAT;
    if (rc != MOTECH_OK) {
        S_MidiFree(song);
        return rc;
    }
    qsort(song->events, song->count, sizeof *song->events, compare_events);
    *out = song;
    return MOTECH_OK;
}

/**
 * Frees a song.
 *
 * @param song The song, may be null.
 */
void S_MidiFree(S_MidiSong *song)
{
    if (!song)
        return;
    free(song->events);
    free(song);
}

/**
 * Counts the events of a song.
 *
 * @param song The song.
 * @return The number of merged events.
 */
size_t S_MidiEventCount(const S_MidiSong *song)
{
    return song ? song->count : 0;
}

/**
 * Gives the length of a song.
 *
 * @param song The song.
 * @return The length in ticks.
 */
uint32_t S_MidiLengthTicks(const S_MidiSong *song)
{
    return song ? song->length : 0;
}

/**
 * Creates a player.
 *
 * @param sample_rate The output rate in Hz.
 * @return The player, or null on a bad rate or no memory.
 */
S_MidiPlayer *S_MidiPlayerCreate(uint32_t sample_rate)
{
    if (sample_rate < MIN_RATE || sample_rate > MAX_RATE)
        return nullptr;
    S_MidiPlayer *p = calloc(1, sizeof *p);
    if (!p)
        return nullptr;
    p->rate = sample_rate;
    p->noise = 0x2545f491u;
    p->attack_inc = (int32_t)((int64_t)ENV_ONE * 1000 / ((int64_t)sample_rate * 5));
    p->decay_dec = (int32_t)((int64_t)ENV_ONE * 1000 / ((int64_t)sample_rate * 400));
    p->release_dec = (int32_t)((int64_t)ENV_ONE * 1000 / ((int64_t)sample_rate * 100));
    p->drum_hold = sample_rate / 12;
    p->tempo_us = DEFAULT_TEMPO_US;
    memset(p->channel_volume, DEFAULT_CHANNEL_VOLUME, sizeof p->channel_volume);
    return p;
}

/**
 * Destroys a player.
 *
 * @param player The player, may be null.
 */
void S_MidiPlayerDestroy(S_MidiPlayer *player)
{
    free(player);
}

/**
 * Starts the release of a voice.
 *
 * @param v The voice.
 */
static void release_voice(Voice *v)
{
    if (v->on)
        v->stage = STAGE_RELEASE;
}

/**
 * Releases every sounding voice, or only those of one channel.
 *
 * @param p The player.
 * @param channel The channel, or 16 for all.
 */
static void release_all(S_MidiPlayer *p, unsigned channel)
{
    for (size_t i = 0; i < S_MIDI_VOICES; i++)
        if (channel == 16 || p->voices[i].channel == channel)
            release_voice(&p->voices[i]);
}

/**
 * Computes the phase step of a note.
 *
 * @param p The player.
 * @param note The MIDI note.
 * @return The step in 32.0 fixed point per output frame, capped under the Nyquist limit.
 */
static uint32_t note_step(const S_MidiPlayer *p, uint8_t note)
{
    const unsigned octave = note / 12u;
    const uint64_t mhz = octave >= 1 ? (uint64_t)C0_MILLIHERTZ[note % 12u] << (octave - 1)
                                     : (uint64_t)C0_MILLIHERTZ[note % 12u] >> 1;
    const uint64_t step = (mhz << 32) / ((uint64_t)p->rate * 1000u);
    return step > 0x7fffffffu ? 0x7fffffffu : (uint32_t)step;
}

/**
 * Starts a note on a free voice, stealing the quietest one when none is free.
 *
 * @param p The player.
 * @param ev The note on event.
 */
static void note_on(S_MidiPlayer *p, const Event *ev)
{
    Voice *pick = &p->voices[0];
    for (size_t i = 0; i < S_MIDI_VOICES; i++) {
        Voice *v = &p->voices[i];
        if (!v->on) {
            pick = v;
            break;
        }
        if (v->env < pick->env)
            pick = v;
    }
    *pick = (Voice){.on = true,
                    .drum = ev->channel == DRUM_CHANNEL,
                    .channel = ev->channel,
                    .note = ev->note,
                    .velocity = ev->velocity,
                    .stage = STAGE_ATTACK,
                    .step = note_step(p, ev->note),
                    .hold = p->drum_hold};
}

/**
 * Applies one event to the player.
 *
 * @param p The player.
 * @param ev The event.
 */
static void apply_event(S_MidiPlayer *p, const Event *ev)
{
    switch (ev->type) {
    case EV_TEMPO:
        p->tempo_us = ev->value;
        break;
    case EV_NOTE_ON:
        note_on(p, ev);
        break;
    case EV_NOTE_OFF:
        for (size_t i = 0; i < S_MIDI_VOICES; i++) {
            Voice *v = &p->voices[i];
            if (v->on && !v->drum && v->stage != STAGE_RELEASE && v->channel == ev->channel && v->note == ev->note) {
                release_voice(v);
                break;
            }
        }
        break;
    case EV_VOLUME:
        p->channel_volume[ev->channel] = ev->velocity;
        break;
    case EV_ALL_OFF:
        release_all(p, ev->channel);
        break;
    default:
        break;
    }
}

/**
 * Applies every event due at the current tick and handles the end of the song.
 *
 * @param p The player.
 */
static void dispatch(S_MidiPlayer *p)
{
    const S_MidiSong *song = p->song;
    while (p->next < song->count && song->events[p->next].tick <= p->tick)
        apply_event(p, &song->events[p->next++]);
    if (p->tick < song->length)
        return;
    release_all(p, 16);
    if (!p->loop) {
        p->playing = false;
        return;
    }
    p->next = 0;
    p->tick = 0;
    p->tick_acc = 0;
    p->tempo_us = DEFAULT_TEMPO_US;
    memset(p->channel_volume, DEFAULT_CHANNEL_VOLUME, sizeof p->channel_volume);
    while (p->next < song->count && song->events[p->next].tick <= p->tick)
        apply_event(p, &song->events[p->next++]);
}

/**
 * Starts a song.
 *
 * @param player The player.
 * @param song The song, borrowed.
 * @param loop True to restart at the end.
 * @return MOTECH_OK or MOTECH_ERR_INVALID.
 */
int S_MidiPlayerStart(S_MidiPlayer *player, const S_MidiSong *song, bool loop)
{
    if (!player || !song || song->length == 0)
        return MOTECH_ERR_INVALID;
    S_MidiPlayerStop(player);
    player->song = song;
    player->loop = loop;
    player->playing = true;
    player->next = 0;
    player->tick = 0;
    player->tick_acc = 0;
    player->tempo_us = DEFAULT_TEMPO_US;
    memset(player->channel_volume, DEFAULT_CHANNEL_VOLUME, sizeof player->channel_volume);
    dispatch(player);
    return MOTECH_OK;
}

/**
 * Stops the song and silences every note.
 *
 * @param player The player.
 */
void S_MidiPlayerStop(S_MidiPlayer *player)
{
    if (!player)
        return;
    player->playing = false;
    player->song = nullptr;
    memset(player->voices, 0, sizeof player->voices);
}

/**
 * Tells whether a song or a note is still sounding.
 *
 * @param player The player.
 * @return True while the song runs or a voice is on.
 */
bool S_MidiPlayerActive(const S_MidiPlayer *player)
{
    if (!player)
        return false;
    if (player->playing)
        return true;
    for (size_t i = 0; i < S_MIDI_VOICES; i++)
        if (player->voices[i].on)
            return true;
    return false;
}

/**
 * Advances the song clock by one output frame.
 *
 * @param p The player.
 */
static void step_clock(S_MidiPlayer *p)
{
    p->tick_acc += (uint64_t)p->song->division * 1000000u;
    const uint64_t per_tick = (uint64_t)p->tempo_us * p->rate;
    while (p->playing && p->tick_acc >= per_tick) {
        p->tick_acc -= per_tick;
        p->tick++;
        dispatch(p);
        if (!p->playing)
            return;
    }
}

/**
 * Makes one sample of a voice and moves its envelope.
 *
 * @param p The player.
 * @param v The voice.
 * @return The sample before the channel mix scale.
 */
static int32_t voice_sample(S_MidiPlayer *p, Voice *v)
{
    int32_t s;
    if (v->drum) {
        p->noise ^= p->noise << 13;
        p->noise ^= p->noise >> 17;
        p->noise ^= p->noise << 5;
        s = (int32_t)(p->noise >> 16) - 32768;
        if (v->hold && --v->hold == 0)
            release_voice(v);
    } else {
        v->phase += v->step;
        const int32_t saw = (int32_t)(v->phase >> 16) - 32768;
        const int32_t square = (v->phase & 0x80000000u) ? 16384 : -16384;
        s = (saw / 2 + square) / 2;
    }
    s = s * ((int32_t)v->velocity * p->channel_volume[v->channel]) / (127 * 127);
    s = (int32_t)(((int64_t)s * v->env) >> 20);
    switch (v->stage) {
    case STAGE_ATTACK:
        v->env += p->attack_inc;
        if (v->env >= ENV_ONE) {
            v->env = ENV_ONE;
            v->stage = STAGE_DECAY;
        }
        break;
    case STAGE_DECAY:
        if (v->env > ENV_SUSTAIN)
            v->env -= p->decay_dec;
        break;
    case STAGE_RELEASE:
        v->env -= p->release_dec;
        if (v->env <= 0)
            v->on = false;
        break;
    }
    return s;
}

/**
 * Renders frames into a stereo accumulator and advances the song.
 *
 * @param player The player.
 * @param acc Interleaved stereo int32 frames, added to.
 * @param frames The frame count.
 * @param gain_q12 Gain in Q12.
 */
void S_MidiRender(S_MidiPlayer *player, int32_t *acc, size_t frames, int32_t gain_q12)
{
    if (!player || !acc || !S_MidiPlayerActive(player))
        return;
    for (size_t f = 0; f < frames; f++) {
        if (player->playing)
            step_clock(player);
        int32_t mix = 0;
        for (size_t i = 0; i < S_MIDI_VOICES; i++)
            if (player->voices[i].on)
                mix += voice_sample(player, &player->voices[i]);
        const int32_t out = (int32_t)(((int64_t)(mix >> 2) * gain_q12) >> 12);
        acc[f * 2u] += out;
        acc[f * 2u + 1u] += out;
    }
}
