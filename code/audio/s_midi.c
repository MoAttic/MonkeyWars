/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_midi.h"

#include <stdlib.h>
#include <string.h>

constexpr uint32_t MIN_RATE = 8000;
constexpr uint32_t MAX_RATE = 192000;
constexpr size_t MAX_EVENTS = 1u << 22;
constexpr uint32_t DEFAULT_TEMPO_US = 500000;
constexpr int32_t ENV_ONE = 1 << 20;
constexpr uint8_t DRUM_CHANNEL = 9;
constexpr uint8_t DEFAULT_CHANNEL_VOLUME = 100;
constexpr uint32_t BANK_VERSION = 2;
constexpr uint32_t BANK_HEAD_BYTES = 16;
constexpr uint32_t BANK_SOUND_BYTES = 44;
constexpr uint32_t BANK_PERCUSSION = 0xffff;
constexpr uint32_t BANK_MIN_RATE = 4000;
constexpr uint32_t BANK_MAX_RATE = 96000;
constexpr uint32_t LOOP_FOREVER = 0xffffffffu;
constexpr uint32_t TIME_FOREVER = 60u * 1000000u; /* an envelope time at or above this never ends */
constexpr size_t MAX_SOUNDS = 1u << 16;
constexpr size_t FIXED_ONE_BITS = 32;

typedef enum EventType : uint8_t {
    EV_TEMPO = 0,
    EV_NOTE_OFF,
    EV_VOLUME,
    EV_ALL_OFF,
    EV_PROGRAM,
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
    const S_MidiBank *bank;
};

/* One sound of an instrument: the keys and velocities it answers, its root key, envelope and loop. */
typedef struct BankSound {
    uint32_t instrument; /* the program, or BANK_PERCUSSION */
    uint32_t sample;     /* index into the bank's samples */
    uint8_t vel_min, vel_max, key_min, key_max, key_base;
    int8_t detune; /* cents */
    uint8_t pan, volume;
    uint32_t attack_us, decay_us, release_us;
    uint8_t attack_vol, decay_vol;
    uint32_t loop_start, loop_end, loop_count; /* loop_count 0: the sound does not loop */
} BankSound;

typedef struct BankSample {
    uint32_t id;
    int16_t *pcm;
    size_t frames;
    uint32_t rate; /* the rate the sample plays at for its root key: the cartridge synth's output rate */
} BankSample;

/* The cartridge's synth never reads the bank's own sampleRate field: it pitches a sound by its key distance and detune
 * alone, at the synth's output rate. Each sample therefore carries the rate from its own WAV header. */
struct S_MidiBank {
    BankSound *sounds;
    size_t sound_count;
    BankSample *samples;
    size_t sample_count;
};

typedef enum Stage : uint8_t { STAGE_ATTACK = 0, STAGE_DECAY, STAGE_SUSTAIN, STAGE_RELEASE } Stage;

typedef struct Voice {
    bool on;
    uint8_t channel;
    uint8_t note;
    uint8_t velocity;
    Stage stage;
    const BankSound *sound;
    const BankSample *sample;
    uint64_t pos;  /* the read position in samples, 32.32 fixed point */
    uint64_t step; /* samples per output frame, 32.32 fixed point */
    uint32_t loops_left;
    int32_t env;
    int32_t peak;    /* the envelope level at the end of the attack */
    int32_t sustain; /* the envelope level the decay settles at */
    int32_t attack_inc;
    int32_t decay_step; /* positive: the amount the decay moves toward the sustain each frame */
    int32_t release_dec;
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
    uint8_t channel_program[16];
    Voice voices[S_MIDI_VOICES];
};

/* 2 to the power of k twelfths in Q24, k from 0 to 12. */
static const uint32_t SEMITONE_Q24[13] = {16777216, 17774841, 18831788, 19951585, 21137968, 22394897, 23726566,
                                          25137421, 26632170, 28215802, 29893600, 31671166, 33554432};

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
 * Reads a little endian 16 bit value.
 *
 * @param p Two bytes.
 * @return The value.
 */
static uint32_t le16(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8);
}

/**
 * Reads a little endian 32 bit value.
 *
 * @param p Four bytes.
 * @return The value.
 */
static uint32_t le32(const uint8_t *p)
{
    return le16(p) | (le16(p + 2) << 16);
}

/**
 * Decodes a mono 16 bit PCM WAV file.
 *
 * @param wav The file bytes.
 * @param size The byte count.
 * @param pcm Receives a malloc'd buffer.
 * @param frames Receives the sample count.
 * @param rate Receives the sample rate of the fmt chunk.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
int S_MidiWavDecode(const void *wav, size_t size, int16_t **pcm, size_t *frames, uint32_t *rate)
{
    if (!wav || !pcm || !frames || !rate)
        return MOTECH_ERR_INVALID;
    *pcm = nullptr;
    *frames = 0;
    *rate = 0;
    const uint8_t *b = wav;
    if (size < 12 || memcmp(b, "RIFF", 4) != 0 || memcmp(b + 8, "WAVE", 4) != 0)
        return MOTECH_ERR_FORMAT;
    bool fmt_ok = false;
    uint32_t fmt_rate = 0;
    for (size_t at = 12; size - at >= 8;) {
        const uint8_t *chunk = b + at + 8;
        const size_t room = size - at - 8;
        size_t len = le32(b + at + 4);
        if (len > room)
            return MOTECH_ERR_FORMAT;
        if (memcmp(b + at, "fmt ", 4) == 0) {
            if (len < 16)
                return MOTECH_ERR_FORMAT;
            fmt_rate = le32(chunk + 4);
            fmt_ok = le16(chunk) == 1 && le16(chunk + 2) == 1 && le16(chunk + 14) == 16 && fmt_rate >= BANK_MIN_RATE &&
                     fmt_rate <= BANK_MAX_RATE;
        } else if (memcmp(b + at, "data", 4) == 0) {
            if (!fmt_ok || len < 2)
                return MOTECH_ERR_FORMAT;
            const size_t count = len / 2;
            int16_t *out = malloc(count * sizeof *out);
            if (!out)
                return MOTECH_ERR_NOMEM;
            for (size_t i = 0; i < count; i++)
                out[i] = (int16_t)le16(chunk + 2 * i);
            *pcm = out;
            *frames = count;
            *rate = fmt_rate;
            return MOTECH_OK;
        }
        at += 8 + len + (len & 1u);
        if (at > size)
            break;
    }
    return MOTECH_ERR_FORMAT;
}

/**
 * Frees a bank.
 *
 * @param bank The bank, may be null.
 */
void S_MidiBankFree(S_MidiBank *bank)
{
    if (!bank)
        return;
    for (size_t i = 0; i < bank->sample_count; i++)
        free(bank->samples[i].pcm);
    free(bank->samples);
    free(bank->sounds);
    free(bank);
}

/**
 * Finds a sample of the bank by its id, loading it when it is new.
 *
 * @param bank The bank under construction.
 * @param load The sample loader.
 * @param user The loader context.
 * @param id The sample id.
 * @param index Receives the sample index.
 * @return MOTECH_OK or the failure.
 */
static int bank_sample(S_MidiBank *bank, S_MidiSampleLoader load, void *user, uint32_t id, uint32_t *index)
{
    for (size_t i = 0; i < bank->sample_count; i++) {
        if (bank->samples[i].id == id) {
            *index = (uint32_t)i;
            return MOTECH_OK;
        }
    }
    int16_t *pcm = nullptr;
    size_t frames = 0;
    uint32_t rate = 0;
    int rc = load(user, id, &pcm, &frames, &rate);
    if (rc != MOTECH_OK)
        return rc;
    if (!pcm || frames == 0 || rate < BANK_MIN_RATE || rate > BANK_MAX_RATE) {
        free(pcm);
        return MOTECH_ERR_FORMAT;
    }
    BankSample *grown = realloc(bank->samples, (bank->sample_count + 1) * sizeof *grown);
    if (!grown) {
        free(pcm);
        return MOTECH_ERR_NOMEM;
    }
    bank->samples = grown;
    bank->samples[bank->sample_count] = (BankSample){.id = id, .pcm = pcm, .frames = frames, .rate = rate};
    *index = (uint32_t)bank->sample_count++;
    return MOTECH_OK;
}

/**
 * Loads the music bank.
 *
 * @param def The bank file bytes.
 * @param size The byte count.
 * @param load Reads each sample.
 * @param user The loader context.
 * @param out Receives the bank.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int S_MidiBankLoad(const void *def, size_t size, S_MidiSampleLoader load, void *user, S_MidiBank **out)
{
    if (!def || !load || !out)
        return MOTECH_ERR_INVALID;
    *out = nullptr;
    const uint8_t *b = def;
    if (size < BANK_HEAD_BYTES || memcmp(b, "MWIB", 4) != 0 || le32(b + 4) != BANK_VERSION)
        return MOTECH_ERR_FORMAT;
    const uint32_t instruments = le32(b + 8);
    const uint32_t sounds = le32(b + 12);
    if (sounds == 0 || sounds > MAX_SOUNDS || size != BANK_HEAD_BYTES + (size_t)sounds * BANK_SOUND_BYTES)
        return MOTECH_ERR_FORMAT;
    S_MidiBank *bank = calloc(1, sizeof *bank);
    if (!bank)
        return MOTECH_ERR_NOMEM;
    bank->sounds = calloc(sounds, sizeof *bank->sounds);
    if (!bank->sounds) {
        S_MidiBankFree(bank);
        return MOTECH_ERR_NOMEM;
    }
    int rc = MOTECH_OK;
    for (uint32_t i = 0; i < sounds && rc == MOTECH_OK; i++) {
        const uint8_t *r = b + BANK_HEAD_BYTES + (size_t)i * BANK_SOUND_BYTES;
        BankSound *s = &bank->sounds[i];
        s->instrument = le32(r);
        s->vel_min = r[8];
        s->vel_max = r[9];
        s->key_min = r[10];
        s->key_max = r[11];
        s->key_base = r[12];
        s->detune = (int8_t)r[13];
        s->pan = r[14];
        s->volume = r[15];
        s->attack_us = le32(r + 16);
        s->decay_us = le32(r + 20);
        s->release_us = le32(r + 24);
        s->attack_vol = r[28];
        s->decay_vol = r[29];
        s->loop_start = le32(r + 32);
        s->loop_end = le32(r + 36);
        s->loop_count = le32(r + 40);
        if ((s->instrument >= instruments && s->instrument != BANK_PERCUSSION) || s->key_min > s->key_max ||
            s->vel_min > s->vel_max || s->key_base > 127 || s->attack_vol > 127 || s->decay_vol > 127 || s->volume > 127) {
            rc = MOTECH_ERR_FORMAT;
            break;
        }
        rc = bank_sample(bank, load, user, le32(r + 4), &s->sample);
        if (rc == MOTECH_OK && s->loop_count &&
            (s->loop_start >= s->loop_end || s->loop_end > bank->samples[s->sample].frames))
            rc = MOTECH_ERR_FORMAT;
    }
    if (rc != MOTECH_OK) {
        S_MidiBankFree(bank);
        return rc;
    }
    bank->sound_count = sounds;
    *out = bank;
    return MOTECH_OK;
}

/**
 * Binds the bank of a song.
 *
 * @param song The song.
 * @param bank The bank, borrowed.
 */
void S_MidiSongSetBank(S_MidiSong *song, const S_MidiBank *bank)
{
    if (song)
        song->bank = bank;
}

/**
 * Tells whether a song has a bank.
 *
 * @param song The song.
 * @return True when the song can start.
 */
bool S_MidiSongHasBank(const S_MidiSong *song)
{
    return song && song->bank;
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
        } else if (kind == 0xc0) {
            ev.type = EV_PROGRAM;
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
 * Converts an envelope time to output frames.
 *
 * @param p The player.
 * @param microseconds The time.
 * @return The frame count, at least 1.
 */
static int64_t time_frames(const S_MidiPlayer *p, uint32_t microseconds)
{
    const int64_t frames = (int64_t)microseconds * p->rate / 1000000;
    return frames < 1 ? 1 : frames;
}

/**
 * Starts the release of a voice. The level falls to silence over the sound's release time, but never faster than two
 * milliseconds, so an instrument with no release does not click.
 *
 * @param p The player.
 * @param v The voice.
 */
static void release_voice(const S_MidiPlayer *p, Voice *v)
{
    if (!v->on || v->stage == STAGE_RELEASE)
        return;
    int64_t frames = time_frames(p, v->sound->release_us);
    const int64_t floor_frames = p->rate / 500;
    if (frames < floor_frames)
        frames = floor_frames;
    int64_t dec = v->env / frames;
    v->release_dec = dec < 1 ? 1 : (int32_t)dec;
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
            release_voice(p, &p->voices[i]);
}

/**
 * Computes how fast a voice reads its sample: the sample's rate over the output rate, shifted by a pitch in cents, as
 * the cartridge's sequence player pitches a voice by its cents ratio alone.
 *
 * @param sample_rate The rate the sample plays at for its root key.
 * @param output_rate The output rate.
 * @param cents The note distance from the root key in cents plus the detune.
 * @return The step in 32.32 fixed point samples per output frame.
 */
uint64_t S_MidiPitchStep(uint32_t sample_rate, uint32_t output_rate, int32_t cents)
{
    int32_t semis = cents / 100;
    int32_t frac = cents % 100;
    if (frac < 0) {
        frac += 100;
        semis--;
    }
    int32_t octave = semis / 12;
    int32_t key = semis % 12;
    if (key < 0) {
        key += 12;
        octave--;
    }
    const uint64_t lo = SEMITONE_Q24[key];
    const uint64_t hi = SEMITONE_Q24[key + 1];
    const uint64_t ratio = lo + (hi - lo) * (uint64_t)frac / 100u; /* Q24 */
    uint64_t step = ((ratio << (FIXED_ONE_BITS - 24)) * sample_rate) / output_rate;
    if (octave >= 0)
        step <<= octave > 8 ? 8 : octave;
    else
        step >>= octave < -16 ? 16 : -octave;
    return step;
}

/**
 * Computes how fast a sound reads its sample for a note, from the sound's root key, detune and sample.
 *
 * @param p The player.
 * @param bank The bank.
 * @param sound The sound.
 * @param note The MIDI note.
 * @return The step in 32.32 fixed point samples per output frame.
 */
static uint64_t sound_step(const S_MidiPlayer *p, const S_MidiBank *bank, const BankSound *sound, uint8_t note)
{
    const int32_t cents = ((int32_t)note - (int32_t)sound->key_base) * 100 + sound->detune;
    return S_MidiPitchStep(bank->samples[sound->sample].rate, p->rate, cents);
}

/**
 * Finds the sound of an instrument that answers a key and velocity.
 *
 * @param bank The bank.
 * @param instrument The program, or BANK_PERCUSSION.
 * @param note The key.
 * @param velocity The velocity.
 * @return The sound, or null when the instrument has none for the key, which plays nothing.
 */
static const BankSound *find_sound(const S_MidiBank *bank, uint32_t instrument, uint8_t note, uint8_t velocity)
{
    for (size_t i = 0; i < bank->sound_count; i++) {
        const BankSound *s = &bank->sounds[i];
        if (s->instrument == instrument && note >= s->key_min && note <= s->key_max && velocity >= s->vel_min &&
            velocity <= s->vel_max)
            return s;
    }
    return nullptr;
}

/**
 * Starts a note on a free voice, stealing the quietest one when none is free.
 *
 * @param p The player.
 * @param ev The note on event.
 */
static void note_on(S_MidiPlayer *p, const Event *ev)
{
    const S_MidiBank *bank = p->song->bank;
    const uint32_t instrument = ev->channel == DRUM_CHANNEL ? BANK_PERCUSSION : p->channel_program[ev->channel];
    const BankSound *sound = find_sound(bank, instrument, ev->note, ev->velocity);
    if (!sound)
        return;
    /* a free voice first, else the quietest voice that is already dying, else the quietest of all */
    Voice *pick = nullptr;
    for (size_t i = 0; i < S_MIDI_VOICES; i++) {
        Voice *v = &p->voices[i];
        if (!v->on) {
            pick = v;
            break;
        }
        const bool better = !pick || (v->stage == STAGE_RELEASE && pick->stage != STAGE_RELEASE) ||
                            ((v->stage == STAGE_RELEASE) == (pick->stage == STAGE_RELEASE) && v->env < pick->env);
        if (better)
            pick = v;
    }
    const int32_t peak = (int32_t)((int64_t)ENV_ONE * sound->attack_vol / 127);
    const int32_t sustain = sound->decay_us >= TIME_FOREVER ? peak : (int32_t)((int64_t)ENV_ONE * sound->decay_vol / 127);
    /* an attack under two milliseconds still ramps, so the first sample of a note never steps from silence */
    int64_t attack_frames = time_frames(p, sound->attack_us);
    if (attack_frames < p->rate / 500)
        attack_frames = p->rate / 500;
    const int64_t decay_frames = time_frames(p, sound->decay_us);
    int64_t decay = (peak > sustain ? peak - sustain : sustain - peak) / decay_frames;
    *pick = (Voice){.on = true,
                    .channel = ev->channel,
                    .note = ev->note,
                    .velocity = ev->velocity,
                    .stage = STAGE_ATTACK,
                    .sound = sound,
                    .sample = &bank->samples[sound->sample],
                    .step = sound_step(p, bank, sound, ev->note),
                    .loops_left = sound->loop_count,
                    .peak = peak,
                    .sustain = sustain,
                    .attack_inc = (int32_t)(peak / attack_frames > 0 ? peak / attack_frames : 1),
                    .decay_step = (int32_t)(decay > 0 ? decay : 1)};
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
            if (v->on && v->stage != STAGE_RELEASE && v->channel == ev->channel && v->note == ev->note) {
                release_voice(p, v);
                break;
            }
        }
        break;
    case EV_PROGRAM:
        p->channel_program[ev->channel] = ev->note;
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
    memset(p->channel_program, 0, sizeof p->channel_program);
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
    if (!song->bank)
        return MOTECH_ERR_CONTRACT;
    S_MidiPlayerStop(player);
    player->song = song;
    player->loop = loop;
    player->playing = true;
    player->next = 0;
    player->tick = 0;
    player->tick_acc = 0;
    player->tempo_us = DEFAULT_TEMPO_US;
    memset(player->channel_volume, DEFAULT_CHANNEL_VOLUME, sizeof player->channel_volume);
    memset(player->channel_program, 0, sizeof player->channel_program);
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
    const BankSample *smp = v->sample;
    const BankSound *snd = v->sound;
    /* a looped sound wraps while loops remain, then plays out to its end */
    if (snd->loop_count && (v->pos >> FIXED_ONE_BITS) >= snd->loop_end && v->loops_left) {
        v->pos -= (uint64_t)(snd->loop_end - snd->loop_start) << FIXED_ONE_BITS;
        if (v->loops_left != LOOP_FOREVER)
            v->loops_left--;
    }
    const uint64_t index = v->pos >> FIXED_ONE_BITS;
    if (index >= smp->frames) {
        v->on = false;
        return 0;
    }
    const int32_t a = smp->pcm[index];
    const int32_t b = index + 1 < smp->frames ? smp->pcm[index + 1] : a;
    const int32_t frac = (int32_t)((v->pos >> (FIXED_ONE_BITS - 16)) & 0xffffu);
    int32_t s = a + (int32_t)(((int64_t)(b - a) * frac) >> 16);
    v->pos += v->step;
    s = s * ((int32_t)v->velocity * p->channel_volume[v->channel]) / (127 * 127);
    s = s * snd->volume / 127;
    s = (int32_t)(((int64_t)s * v->env) >> 20) / 2;
    switch (v->stage) {
    case STAGE_ATTACK:
        v->env += v->attack_inc;
        if (v->env >= v->peak) {
            v->env = v->peak;
            v->stage = STAGE_DECAY;
        }
        break;
    case STAGE_DECAY:
        if (v->env > v->sustain) {
            v->env -= v->decay_step;
            if (v->env <= v->sustain) {
                v->env = v->sustain;
                v->stage = STAGE_SUSTAIN;
            }
        } else if (v->env < v->sustain) {
            v->env += v->decay_step;
            if (v->env >= v->sustain) {
                v->env = v->sustain;
                v->stage = STAGE_SUSTAIN;
            }
        } else {
            v->stage = STAGE_SUSTAIN;
        }
        break;
    case STAGE_SUSTAIN:
        break;
    case STAGE_RELEASE:
        v->env -= v->release_dec;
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
        /* No extra headroom shift here: the voice already halves its sample and the mixer's soft limiter takes the sum. */
        const int32_t out = (int32_t)(((int64_t)mix * gain_q12) >> 12);
        acc[f * 2u] += out;
        acc[f * 2u + 1u] += out;
    }
}
