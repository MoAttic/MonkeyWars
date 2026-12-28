/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_midi.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "audio/s_reverb.h"

constexpr uint32_t MIN_RATE = 8000;
constexpr uint32_t MAX_RATE = 192000;
constexpr size_t MAX_EVENTS = 1u << 22u;
constexpr size_t MAX_TRACKS = 64;
constexpr size_t MAX_COUNTED_LOOPS = 256;
constexpr uint32_t DEFAULT_TEMPO_US = 500000;
constexpr uint8_t DRUM_CHANNEL = 9;
constexpr uint8_t FULL_CONTROL = 127;
constexpr uint8_t CENTRE_PAN = 64;
constexpr uint32_t BANK_VERSION = 3;
constexpr uint32_t BANK_HEAD_BYTES = 16;
constexpr uint32_t BANK_SOUND_BYTES = 48;
constexpr uint32_t BANK_PERCUSSION = 0xffff;
constexpr uint32_t BANK_MIN_RATE = 4000;
constexpr uint32_t BANK_MAX_RATE = 96000;
constexpr uint32_t LOOP_FOREVER = 0xffffffffu;
constexpr size_t MAX_SOUNDS = 1u << 16u;
constexpr size_t FIXED_ONE_BITS = 32;
constexpr float QUARTER_TURN = 1.57079632679f;
constexpr float HALF_POWER = 0.70710678118f;
constexpr uint32_t GLIDES_PER_SECOND = 300; /* a note cut short, a pan or a level glides this part of a second, so none clicks */

/* The cartridge's sequence player forms a note volume from 7 bit controls and a 15 bit song volume with truncating
 * shifts, written here as divisions of positive values, so a note with every control at full scale comes out a little under
 * full. */
constexpr int64_t SEQUENCE_FULL_Q15 = (((127 * 127 * 127) / 64) * (int64_t)((127LL * 32767 * 127) / 16384)) / 32768;
constexpr float SEQUENCE_FULL_SCALE = (float)SEQUENCE_FULL_Q15 / 32768.0f;

/* The importer's marks: a sequencer specific event that begins with these four bytes and a kind. */
static const uint8_t MARK_TAG[4] = {'M', 'W', 'S', 'Q'};
constexpr uint8_t MARK_LOOP = 0x2d;
constexpr uint8_t MARK_ID = 0x2e;
constexpr uint32_t MARK_LOOP_BYTES = 12;

typedef enum EventType : uint8_t {
    EV_NONE = 0, /* an event the player does not act on, kept because a loop counts the events at its target tick */
    EV_TEMPO,
    EV_NOTE,
    EV_KEY_PRESSURE,
    EV_CHANNEL_PRESSURE,
    EV_PROGRAM,
    EV_CONTROL,
    EV_BEND,
    EV_LOOP
} EventType;

typedef struct Event {
    uint32_t tick;
    uint32_t value; /* EV_TEMPO: microseconds per quarter note. EV_NOTE: length in ticks. EV_LOOP: the event to go back to */
    uint32_t slot;  /* EV_LOOP: the counter of a counted loop */
    uint8_t type;
    uint8_t channel;
    uint8_t a;
    uint8_t b; /* EV_LOOP: the repeats, 255 for a loop without end */
} Event;

typedef struct Track {
    Event *events;
    size_t count, cap;
} Track;

struct S_MidiSong {
    Track *tracks;
    size_t track_count;
    size_t event_count;
    size_t counted_loops;
    uint32_t length;   /* ticks */
    uint32_t division; /* ticks per quarter note */
    const S_MidiBank *bank;
};

/* One sound of an instrument: the keys and velocities it answers, its root key, envelope, loop and instrument. */
typedef struct BankSound {
    uint32_t instrument; /* the program, or BANK_PERCUSSION */
    uint32_t sample;     /* index into the bank's samples */
    uint8_t vel_min, vel_max, key_min, key_max, key_base;
    int8_t detune; /* cents */
    uint8_t pan, volume;
    int32_t attack_us, decay_us, release_us; /* a negative decay never ends */
    uint8_t attack_vol, decay_vol;
    uint32_t loop_start, loop_end, loop_count; /* loop_count 0: the sound does not loop */
    uint8_t instrument_volume, instrument_pan;
    uint16_t bend_cents; /* what a full pitch bend adds */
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
    bool percussion; /* the bank has a percussion set, which channel 10 plays instead of its program */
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
    uint64_t end_tick;
    uint32_t loops_left;
    float gain, target, gain_step;
    uint32_t ramp; /* frames until gain reaches target */
    float left, right, dry, wet;
    float last; /* the sample of the last frame, its level applied */
} Voice;

/* What a voice adds to the left channel, the right channel and the effect send. */
typedef struct Shares {
    float left, right, effect;
} Shares;

typedef struct Channel {
    uint8_t program, volume, expression, pan, effect;
    int16_t bend; /* -8192 to 8191 */
} Channel;

/* Where one track stands. A loop moves next back and adds the ticks it skipped to base, so time only goes forward. */
typedef struct Cursor {
    size_t next;
    uint64_t base;
} Cursor;

struct S_MidiPlayer {
    uint32_t rate;
    const S_MidiSong *song;
    bool playing;
    bool loop;
    uint64_t tick;
    uint32_t tempo_us;
    uint64_t tick_acc;
    Channel channels[16];
    Cursor cursors[MAX_TRACKS];
    uint8_t loop_left[MAX_COUNTED_LOOPS]; /* the repeats left of a counted loop plus one, 0 before it is met */
    Voice voices[S_MIDI_VOICES];
    Shares tail; /* what cut notes and moved pans left behind, on its way to silence */
    Shares tail_step;
    uint32_t tail_frames; /* until the tail is silent */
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
    return ((uint32_t)p[0] << 8u) | p[1];
}

/**
 * Reads a big endian 32 bit value.
 *
 * @param p Four bytes.
 * @return The value.
 */
static uint32_t be32(const uint8_t *p)
{
    return (be16(p) << 16u) | be16(p + 2);
}

/**
 * Reads a little endian 16 bit value.
 *
 * @param p Two bytes.
 * @return The value.
 */
static uint32_t le16(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8u);
}

/**
 * Reads a little endian 32 bit value.
 *
 * @param p Four bytes.
 * @return The value.
 */
static uint32_t le32(const uint8_t *p)
{
    return le16(p) | (le16(p + 2) << 16u);
}

/**
 * Tells whether a file starts as a WAV file does.
 *
 * @param b The file bytes.
 * @param size The byte count.
 * @return True for the head of a WAV file.
 */
static bool wav_headed(const uint8_t *b, size_t size)
{
    return size >= 12 && memcmp(b, "RIFF", 4) == 0 && memcmp(b + 8, "WAVE", 4) == 0;
}

/**
 * Reads a fmt chunk.
 *
 * @param chunk Its first 16 bytes.
 * @param rate Receives the sample rate.
 * @return True for mono 16 bit PCM of a rate the bank plays.
 */
static bool wav_format(const uint8_t *chunk, uint32_t *rate)
{
    *rate = le32(chunk + 4);
    const bool mono16 = le16(chunk) == 1 && le16(chunk + 2) == 1 && le16(chunk + 14) == 16;
    return mono16 && *rate >= BANK_MIN_RATE && *rate <= BANK_MAX_RATE;
}

/**
 * Copies the samples of a data chunk.
 *
 * @param chunk Its bytes.
 * @param count The sample count.
 * @return A malloc'd buffer, or null without memory.
 */
static int16_t *wav_samples(const uint8_t *chunk, size_t count)
{
    int16_t *out = malloc(count * sizeof *out);
    for (size_t i = 0; out && i < count; i++)
        out[i] = (int16_t)le16(chunk + 2 * i);
    return out;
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
    const bool asked = pcm && frames && rate;
    if (!wav || !asked)
        return MOTECH_ERR_INVALID;
    *pcm = nullptr;
    *frames = 0;
    *rate = 0;
    const uint8_t *b = wav;
    if (!wav_headed(b, size))
        return MOTECH_ERR_FORMAT;
    bool fmt_ok = false;
    uint32_t fmt_rate = 0;
    for (size_t at = 12; at <= size && size - at >= 8;) {
        const uint8_t *chunk = b + at + 8;
        const size_t len = le32(b + at + 4);
        if (len > size - at - 8)
            return MOTECH_ERR_FORMAT;
        if (memcmp(b + at, "fmt ", 4) == 0) {
            if (len < 16)
                return MOTECH_ERR_FORMAT;
            fmt_ok = wav_format(chunk, &fmt_rate);
        } else if (memcmp(b + at, "data", 4) == 0) {
            if (!fmt_ok || len < 2)
                return MOTECH_ERR_FORMAT;
            *pcm = wav_samples(chunk, len / 2);
            if (!*pcm)
                return MOTECH_ERR_NOMEM;
            *frames = len / 2;
            *rate = fmt_rate;
            return MOTECH_OK;
        }
        at += 8 + len + (len & 1u);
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
    const bool filled = pcm && frames > 0 && frames <= INT32_MAX;
    if (!filled || rate < BANK_MIN_RATE || rate > BANK_MAX_RATE) {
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
 * Reads one sound record of the bank file.
 *
 * @param r The BANK_SOUND_BYTES bytes.
 * @return The sound, its sample index not set.
 */
static BankSound read_sound(const uint8_t *r)
{
    return (BankSound){.instrument = le32(r),
                       .vel_min = r[8],
                       .vel_max = r[9],
                       .key_min = r[10],
                       .key_max = r[11],
                       .key_base = r[12],
                       .detune = (int8_t)r[13],
                       .pan = r[14],
                       .volume = r[15],
                       .attack_us = (int32_t)le32(r + 16),
                       .decay_us = (int32_t)le32(r + 20),
                       .release_us = (int32_t)le32(r + 24),
                       .attack_vol = r[28],
                       .decay_vol = r[29],
                       .loop_start = le32(r + 32),
                       .loop_end = le32(r + 36),
                       .loop_count = le32(r + 40),
                       .instrument_volume = r[44],
                       .instrument_pan = r[45],
                       .bend_cents = (uint16_t)le16(r + 46)};
}

/**
 * Checks one sound record.
 *
 * @param s The sound.
 * @param instruments The instruments of the bank.
 * @return True when its instrument is one of them or the percussion set and every control is inside its range.
 */
static bool sound_valid(const BankSound *s, uint32_t instruments)
{
    if (s->instrument >= instruments && s->instrument != BANK_PERCUSSION)
        return false;
    if (s->key_min > s->key_max || s->vel_min > s->vel_max)
        return false;
    const uint8_t controls[] = {s->key_base, s->attack_vol,        s->decay_vol,     s->volume,
                                s->pan,      s->instrument_volume, s->instrument_pan};
    for (size_t i = 0; i < sizeof controls; i++)
        if (controls[i] > 127)
            return false;
    return true;
}

/**
 * Reads the sounds of a bank and the samples they play.
 *
 * @param bank The bank under construction, with room for the sounds.
 * @param records The sound records.
 * @param instruments The instruments of the bank.
 * @param sounds The sound count.
 * @param load Reads each sample.
 * @param user The loader context.
 * @return MOTECH_OK or the first failure.
 */
static int load_sounds(S_MidiBank *bank, const uint8_t *records, uint32_t instruments, uint32_t sounds,
                       S_MidiSampleLoader load, void *user)
{
    for (uint32_t i = 0; i < sounds; i++) {
        const uint8_t *r = records + (size_t)i * BANK_SOUND_BYTES;
        BankSound *s = &bank->sounds[i];
        *s = read_sound(r);
        if (!sound_valid(s, instruments))
            return MOTECH_ERR_FORMAT;
        bank->percussion = bank->percussion || s->instrument == BANK_PERCUSSION;
        const int rc = bank_sample(bank, load, user, le32(r + 4), &s->sample);
        if (rc != MOTECH_OK)
            return rc;
        const bool looped = s->loop_start < s->loop_end && s->loop_end <= bank->samples[s->sample].frames;
        if (s->loop_count && !looped)
            return MOTECH_ERR_FORMAT;
    }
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
    const int rc =
        bank->sounds ? load_sounds(bank, b + BANK_HEAD_BYTES, instruments, sounds, load, user) : MOTECH_ERR_NOMEM;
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
        v = (v << 7u) | (c & 0x7fu);
        if (!(c & 0x80u)) {
            *value = v;
            return true;
        }
    }
    return false;
}

/**
 * Appends one event to a track under construction.
 *
 * @param song The song, whose event count is bounded.
 * @param track The track.
 * @param ev The event.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT past the event limit or MOTECH_ERR_NOMEM.
 */
static int push_event(S_MidiSong *song, Track *track, Event ev)
{
    if (song->event_count >= MAX_EVENTS)
        return MOTECH_ERR_FORMAT;
    if (track->count == track->cap) {
        const size_t grown = track->cap ? track->cap * 2 : 256;
        Event *events = realloc(track->events, grown * sizeof *events);
        if (!events)
            return MOTECH_ERR_NOMEM;
        track->events = events;
        track->cap = grown;
    }
    track->events[track->count++] = ev;
    song->event_count++;
    return MOTECH_OK;
}

/* What the header of a file says. */
typedef struct Head {
    size_t end; /* the first byte past the header */
    uint32_t tracks, division;
} Head;

/* Where the reader of one track stands. */
typedef struct TrackReader {
    const uint8_t *b;
    size_t pos, end;
    uint64_t tick;
    uint8_t running; /* the status byte a message without one takes, 0 for none */
    bool ended;
} TrackReader;

/* The notes of a track that wait for their note off. Each key keeps a queue linked through the events' value fields,
 * so an off ends the oldest note of its key. Links are event indexes plus one, 0 for none. */
typedef struct OpenNotes {
    uint32_t first[16][128];
    uint32_t last[16][128];
} OpenNotes;

/**
 * Adds the track's newest event, a note, to the open notes of its key.
 *
 * @param open The open notes.
 * @param track The track.
 */
static void note_opened(OpenNotes *open, Track *track)
{
    const uint32_t link = (uint32_t)track->count;
    const Event *ev = &track->events[link - 1];
    uint32_t *last = &open->last[ev->channel][ev->a];
    if (*last)
        track->events[*last - 1].value = link;
    else
        open->first[ev->channel][ev->a] = link;
    *last = link;
}

/**
 * Ends the oldest open note of a key.
 *
 * @param open The open notes.
 * @param track The track.
 * @param channel The channel.
 * @param key The key.
 * @param tick The tick of the note off.
 */
static void note_closed(OpenNotes *open, Track *track, uint8_t channel, uint8_t key, uint32_t tick)
{
    uint32_t *first = &open->first[channel][key];
    if (!*first)
        return;
    Event *ev = &track->events[*first - 1];
    *first = ev->value;
    if (!*first)
        open->last[channel][key] = 0;
    ev->value = tick - ev->tick;
}

/**
 * Gives the tick a loop goes back to. A compact loop goes back to the delta time in front of an event, so the rest before
 * that event is part of every repeat, and the clock stands at the event before it. Without the rest each track would come
 * back after a time of its own and the parts of a song would drift over each other.
 *
 * @param track The track.
 * @param target The event the loop goes back to.
 * @return The tick.
 */
static uint32_t loop_start(const Track *track, size_t target)
{
    return target ? track->events[target - 1].tick : 0;
}

/**
 * Drops the earlier loops without end that go back to the same event as a later one. The end of the track is its last mark:
 * a stray one before it would cut the notes in between and turn that track in a shorter time than the others.
 *
 * @param track The track.
 * @param target The event the later loop goes back to.
 */
static void drop_stray_loops(Track *track, uint32_t target)
{
    for (size_t i = target; i < track->count; i++) {
        Event *ev = &track->events[i];
        if (ev->type == EV_LOOP && ev->b == 255 && ev->value == target)
            *ev = (Event){.tick = ev->tick, .type = EV_NONE};
    }
}

/**
 * Finds the event a loop mark goes back to.
 *
 * @param track The track.
 * @param target The tick of the event.
 * @param nth Its place among the events of that tick.
 * @param at Receives the event.
 * @return True when the track has it.
 */
static bool loop_target(const Track *track, uint32_t target, uint8_t nth, size_t *at)
{
    size_t i = 0;
    while (i < track->count && track->events[i].tick < target)
        i++;
    *at = i + nth;
    return *at < track->count && track->events[*at].tick == target;
}

/**
 * Reads one of the importer's marks.
 *
 * @param song The song.
 * @param track The track.
 * @param body The bytes of the sequencer specific event.
 * @param len Their count.
 * @param tick The tick of the event.
 * @return MOTECH_OK or the failure.
 */
static int parse_mark(S_MidiSong *song, Track *track, const uint8_t *body, uint32_t len, uint32_t tick)
{
    if (len < 5 || memcmp(body, MARK_TAG, 4) != 0)
        return MOTECH_OK;
    if (body[4] == MARK_ID)
        return push_event(song, track, (Event){.tick = tick, .type = EV_NONE});
    if (body[4] != MARK_LOOP)
        return MOTECH_OK;
    if (len != MARK_LOOP_BYTES)
        return MOTECH_ERR_FORMAT;
    /* the format documents zero for a loop without end and the cartridge's songs write 255 in both count bytes */
    const bool uncounted = body[5] == 0 && body[6] == 0;
    const bool forever = uncounted || body[6] == 255;
    size_t at;
    if (!loop_target(track, be32(body + 7), body[11], &at))
        return MOTECH_ERR_FORMAT;
    if (forever && loop_start(track, at) == tick)
        return MOTECH_ERR_FORMAT;
    Event ev = {.tick = tick, .value = (uint32_t)at, .type = EV_LOOP, .b = forever ? 255 : body[6]};
    if (!forever) {
        if (song->counted_loops == MAX_COUNTED_LOOPS)
            return MOTECH_ERR_FORMAT;
        ev.slot = (uint32_t)song->counted_loops++;
    } else {
        drop_stray_loops(track, ev.value);
    }
    return push_event(song, track, ev);
}

/**
 * Turns a channel message into an event. A note off only ends its note.
 *
 * @param song The song.
 * @param track The track.
 * @param open The open notes of the track.
 * @param status The status byte.
 * @param a The first data byte.
 * @param b The second data byte, 0 when the message has none.
 * @param tick The tick of the message.
 * @return MOTECH_OK or the failure.
 */
static int parse_channel(S_MidiSong *song, Track *track, OpenNotes *open, uint8_t status, uint8_t a, uint8_t b,
                         uint32_t tick)
{
    Event ev = {.tick = tick, .channel = status & 0x0fu, .a = a, .b = b};
    switch (status & 0xf0u) {
    case 0x80:
        note_closed(open, track, ev.channel, a, tick);
        return MOTECH_OK;
    case 0x90:
        if (b == 0) {
            note_closed(open, track, ev.channel, a, tick);
            break;
        }
        ev.type = EV_NOTE;
        const int rc = push_event(song, track, ev);
        if (rc == MOTECH_OK)
            note_opened(open, track);
        return rc;
    case 0xa0:
        ev.type = EV_KEY_PRESSURE;
        break;
    case 0xb0:
        ev.type = EV_CONTROL;
        break;
    case 0xc0:
        ev.type = EV_PROGRAM;
        break;
    case 0xd0:
        ev.type = EV_CHANNEL_PRESSURE;
        break;
    default:
        ev.type = EV_BEND;
        break;
    }
    return push_event(song, track, ev);
}

/**
 * Reads the length of a block of bytes that must lie inside the track.
 *
 * @param r The reader, moved to the block.
 * @param len Receives the length.
 * @return True when the whole block is there.
 */
static bool read_block(TrackReader *r, uint32_t *len)
{
    return read_vlq(r->b, &r->pos, r->end, len) && *len <= r->end - r->pos;
}

/**
 * Reads a change of tempo.
 *
 * @param song The song.
 * @param track The track.
 * @param body The bytes of the event.
 * @param len Their count.
 * @param tick The tick of the event.
 * @return MOTECH_OK or the failure.
 */
static int parse_tempo(S_MidiSong *song, Track *track, const uint8_t *body, uint32_t len, uint32_t tick)
{
    if (len != 3)
        return MOTECH_ERR_FORMAT;
    const uint32_t us = ((uint32_t)body[0] << 16u) | ((uint32_t)body[1] << 8u) | body[2];
    /* under a microsecond a tick, one output frame would have to run thousands of ticks */
    if (us < song->division)
        return MOTECH_ERR_FORMAT;
    return push_event(song, track, (Event){.tick = tick, .value = us, .type = EV_TEMPO});
}

/**
 * Reads a meta event.
 *
 * @param song The song.
 * @param track The track.
 * @param r The reader, at the status byte.
 * @return MOTECH_OK or the failure.
 */
static int parse_meta(S_MidiSong *song, Track *track, TrackReader *r)
{
    r->pos++;
    if (r->pos >= r->end)
        return MOTECH_ERR_FORMAT;
    const uint8_t type = r->b[r->pos++];
    uint32_t len;
    if (!read_block(r, &len))
        return MOTECH_ERR_FORMAT;
    const uint8_t *body = r->b + r->pos;
    int rc = MOTECH_OK;
    if (type == 0x2f)
        r->ended = true;
    else if (type == 0x51)
        rc = parse_tempo(song, track, body, len, (uint32_t)r->tick);
    else if (type == 0x7f)
        rc = parse_mark(song, track, body, len, (uint32_t)r->tick);
    r->pos += len;
    r->running = 0;
    return rc;
}

/**
 * Skips a system exclusive event.
 *
 * @param r The reader, at the status byte.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT.
 */
static int skip_exclusive(TrackReader *r)
{
    r->pos++;
    uint32_t len;
    if (!read_block(r, &len))
        return MOTECH_ERR_FORMAT;
    r->pos += len;
    r->running = 0;
    return MOTECH_OK;
}

/**
 * Reads a channel message, whose status byte may be left out when it is that of the message before.
 *
 * @param song The song.
 * @param track The track.
 * @param open The open notes of the track.
 * @param r The reader, at the status byte or the first data byte.
 * @return MOTECH_OK or the failure.
 */
static int parse_message(S_MidiSong *song, Track *track, OpenNotes *open, TrackReader *r)
{
    if (r->b[r->pos] & 0x80u)
        r->running = r->b[r->pos++];
    const uint8_t status = r->running;
    if (!status)
        return MOTECH_ERR_FORMAT;
    const uint8_t kind = status & 0xf0u;
    const size_t need = (kind == 0xc0 || kind == 0xd0) ? 1 : 2;
    if (r->end - r->pos < need)
        return MOTECH_ERR_FORMAT;
    const uint8_t d1 = r->b[r->pos];
    const uint8_t d2 = need == 2 ? r->b[r->pos + 1] : 0;
    r->pos += need;
    if ((d1 & 0x80u) || (d2 & 0x80u))
        return MOTECH_ERR_FORMAT;
    return parse_channel(song, track, open, status, d1, d2, (uint32_t)r->tick);
}

/**
 * Reads one event of any kind and the time before it.
 *
 * @param song The song.
 * @param track The track.
 * @param open The open notes of the track.
 * @param r The reader.
 * @return MOTECH_OK or the failure.
 */
static int parse_event(S_MidiSong *song, Track *track, OpenNotes *open, TrackReader *r)
{
    uint32_t delta;
    if (!read_vlq(r->b, &r->pos, r->end, &delta))
        return MOTECH_ERR_FORMAT;
    r->tick += delta;
    if (r->tick > UINT32_MAX || r->pos >= r->end)
        return MOTECH_ERR_FORMAT;
    const uint8_t status = r->b[r->pos];
    if (status == 0xff)
        return parse_meta(song, track, r);
    if (status == 0xf0 || status == 0xf7)
        return skip_exclusive(r);
    return status >= 0xf1 ? MOTECH_ERR_FORMAT : parse_message(song, track, open, r);
}

/**
 * Parses one track chunk.
 *
 * @param song The song under construction.
 * @param track The empty track.
 * @param open Zeroed room for the open notes.
 * @param b The file bytes.
 * @param pos The first byte of the track data.
 * @param end The first byte past the track data.
 * @return MOTECH_OK or the first failure.
 */
static int parse_track(S_MidiSong *song, Track *track, OpenNotes *open, const uint8_t *b, size_t pos, size_t end)
{
    TrackReader r = {.b = b, .pos = pos, .end = end};
    while (r.pos < end && !r.ended) {
        const int rc = parse_event(song, track, open, &r);
        if (rc != MOTECH_OK)
            return rc;
    }
    if (!r.ended)
        return MOTECH_ERR_FORMAT;
    /* a note the file never ends lasts to the end of its track */
    for (uint8_t channel = 0; channel < 16; channel++)
        for (uint8_t key = 0; key < 128; key++)
            while (open->first[channel][key])
                note_closed(open, track, channel, key, (uint32_t)r.tick);
    if (r.tick > song->length)
        song->length = (uint32_t)r.tick;
    return MOTECH_OK;
}

/**
 * Reads the header of a standard MIDI file.
 *
 * @param b The file bytes.
 * @param size The byte count.
 * @param head Receives it.
 * @return True for a header the player supports.
 */
static bool read_head(const uint8_t *b, size_t size, Head *head)
{
    if (size < 14 || memcmp(b, "MThd", 4) != 0)
        return false;
    const uint32_t head_len = be32(b + 4);
    if (head_len < 6 || head_len > size - 8)
        return false;
    head->end = 8 + (size_t)head_len;
    head->tracks = be16(b + 10);
    head->division = be16(b + 12);
    const bool counted = head->tracks > 0 && head->tracks <= MAX_TRACKS;
    const bool ticked = head->division > 0 && (head->division & 0x8000u) == 0;
    return be16(b + 8) <= 1 && counted && ticked;
}

/**
 * Parses the track chunks of a file. Chunks of another kind between them are skipped.
 *
 * @param song The song, with room for the tracks.
 * @param open Room for the open notes.
 * @param b The file bytes.
 * @param size The byte count.
 * @param head The header.
 * @return MOTECH_OK or the first failure.
 */
static int parse_tracks(S_MidiSong *song, OpenNotes *open, const uint8_t *b, size_t size, const Head *head)
{
    size_t pos = head->end;
    while (song->track_count < head->tracks) {
        if (size - pos < 8)
            return MOTECH_ERR_FORMAT;
        const uint32_t len = be32(b + pos + 4);
        if (len > size - pos - 8)
            return MOTECH_ERR_FORMAT;
        if (memcmp(b + pos, "MTrk", 4) == 0) {
            memset(open, 0, sizeof *open);
            const int rc = parse_track(song, &song->tracks[song->track_count++], open, b, pos + 8, pos + 8 + (size_t)len);
            if (rc != MOTECH_OK)
                return rc;
        }
        pos += 8 + (size_t)len;
    }
    return song->length ? MOTECH_OK : MOTECH_ERR_FORMAT;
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
    Head head;
    if (!read_head(data, size, &head))
        return MOTECH_ERR_FORMAT;
    S_MidiSong *song = calloc(1, sizeof *song);
    OpenNotes *open = malloc(sizeof *open);
    if (song)
        song->tracks = calloc(head.tracks, sizeof *song->tracks);
    if (!song || !open || !song->tracks) {
        free(open);
        S_MidiFree(song);
        return MOTECH_ERR_NOMEM;
    }
    song->division = head.division;
    const int rc = parse_tracks(song, open, data, size, &head);
    free(open);
    if (rc != MOTECH_OK) {
        S_MidiFree(song);
        return rc;
    }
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
    for (size_t i = 0; i < song->track_count; i++)
        free(song->tracks[i].events);
    free(song->tracks);
    free(song);
}

/**
 * Counts the events of a song.
 *
 * @param song The song.
 * @return The number of events of every track, a note and its end counted once.
 */
size_t S_MidiEventCount(const S_MidiSong *song)
{
    return song ? song->event_count : 0;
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
 * Puts every channel at the cartridge's song start: program 0, full volume and expression, centre pan, no effect.
 *
 * @param p The player.
 */
static void reset_channels(S_MidiPlayer *p)
{
    for (size_t i = 0; i < 16; i++)
        p->channels[i] = (Channel){.volume = FULL_CONTROL, .expression = FULL_CONTROL, .pan = CENTRE_PAN};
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
    reset_channels(p);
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
 * Converts an envelope time to output frames, rounded up.
 *
 * @param p The player.
 * @param microseconds The time.
 * @return The frame count, 0 for a time that is not positive.
 */
static uint32_t time_frames(const S_MidiPlayer *p, int32_t microseconds)
{
    return microseconds <= 0 ? 0 : (uint32_t)(((uint64_t)microseconds * p->rate + 999999) / 1000000);
}

/**
 * Moves the gain of a voice to a new level.
 *
 * @param v The voice.
 * @param level The level, held inside 0 to 1.
 * @param frames The frames the move takes, 0 for at once.
 */
static void ramp_to(Voice *v, float level, uint32_t frames)
{
    float target = 0.0f;
    if (level > 0.0f)
        target = level < 1.0f ? level : 1.0f;
    v->target = target;
    v->ramp = frames;
    if (frames)
        v->gain_step = (v->target - v->gain) / (float)frames;
    else
        v->gain = v->target;
}

/**
 * Gives the level of a voice for the stage of its envelope. The cartridge's envelope mixer squares the product of every
 * volume control, so a control at half scale is a quarter as strong.
 *
 * @param p The player.
 * @param v The voice.
 * @return The linear gain, 0 to 1.
 */
static float voice_level(const S_MidiPlayer *p, const Voice *v)
{
    const BankSound *s = v->sound;
    const Channel *c = &p->channels[v->channel];
    const uint8_t envelope = v->stage == STAGE_ATTACK || s->decay_us < 0 ? s->attack_vol : s->decay_vol;
    const float level = (float)v->velocity / 127.0f * (float)c->volume / 127.0f * (float)c->expression / 127.0f *
                        (float)s->volume / 127.0f * (float)s->instrument_volume / 127.0f * (float)envelope / 127.0f *
                        SEQUENCE_FULL_SCALE;
    return level * level;
}

/**
 * Adds two pans around the centre.
 *
 * @param a A pan, 0 to 127.
 * @param b A pan, 0 to 127.
 * @return The pan, 0 to 127.
 */
static int32_t add_pan(int32_t a, int32_t b)
{
    const int32_t pan = a + b - CENTRE_PAN;
    if (pan < 0)
        return 0;
    return pan > 127 ? 127 : pan;
}

/**
 * Computes how fast a voice reads its sample: the sample's rate over the output rate, shifted by a pitch in cents, as
 * the cartridge's sequence player pitches a voice by its cents ratio alone.
 *
 * @param sample_rate The rate the sample plays at for its root key.
 * @param output_rate The output rate.
 * @param cents The note distance from the root key in cents plus the detune.
 * @return The step in 32.32 fixed point samples per output frame, 0 for a rate outside its range.
 */
uint64_t S_MidiPitchStep(uint32_t sample_rate, uint32_t output_rate, int32_t cents)
{
    const bool sample_known = sample_rate >= BANK_MIN_RATE && sample_rate <= BANK_MAX_RATE;
    const bool output_known = output_rate >= MIN_RATE && output_rate <= MAX_RATE;
    if (!sample_known || !output_known)
        return 0;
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
        step <<= (uint32_t)(octave > 8 ? 8 : octave);
    else
        step >>= (uint32_t)(octave < -16 ? 16 : -octave);
    return step;
}

/**
 * Sets the pitch, the pan and the effect send of a voice from its sound and its channel.
 *
 * @param p The player.
 * @param v The voice.
 */
static void place_voice(const S_MidiPlayer *p, Voice *v)
{
    const BankSound *s = v->sound;
    const Channel *c = &p->channels[v->channel];
    const int32_t cents = ((int32_t)v->note - (int32_t)s->key_base) * 100 + s->detune +
                          (int32_t)c->bend * (int32_t)s->bend_cents / 8192;
    v->step = S_MidiPitchStep(v->sample->rate, p->rate, cents);
    const int32_t pan = add_pan(add_pan(s->pan, s->instrument_pan), c->pan);
    const float angle = (float)pan * (QUARTER_TURN / 127.0f);
    v->left = pan == 127 ? 0.0f : cosf(angle);
    v->right = pan == 127 ? 1.0f : sinf(angle);
    S_ReverbSplit(c->effect, &v->dry, &v->wet);
}

/**
 * Gives what a voice added to the mix in the last frame.
 *
 * @param v The voice.
 * @return The shares, all 0 for a voice that is off.
 */
static Shares voice_shares(const Voice *v)
{
    if (!v->on)
        return (Shares){0};
    return (Shares){v->last * v->left * v->dry, v->last * v->right * v->dry,
                    v->last * v->wet * (v->left + v->right) * HALF_POWER};
}

/**
 * Lets what a voice no longer adds fall to silence over a glide in place of a step, which is heard as a click.
 *
 * @param p The player.
 * @param before The shares before the change.
 * @param after The shares after it.
 */
static void leave_tail(S_MidiPlayer *p, Shares before, Shares after)
{
    if (before.left == after.left && before.right == after.right && before.effect == after.effect)
        return;
    p->tail.left += before.left - after.left;
    p->tail.right += before.right - after.right;
    p->tail.effect += before.effect - after.effect;
    p->tail_frames = p->rate / GLIDES_PER_SECOND;
    const float frames = (float)p->tail_frames;
    p->tail_step = (Shares){p->tail.left / frames, p->tail.right / frames, p->tail.effect / frames};
}

/**
 * Moves the tail one frame nearer to silence.
 *
 * @param p The player.
 * @return The tail of this frame.
 */
static Shares next_tail(S_MidiPlayer *p)
{
    if (p->tail_frames == 0)
        return (Shares){0};
    if (--p->tail_frames == 0) {
        p->tail = (Shares){0};
    } else {
        p->tail.left -= p->tail_step.left;
        p->tail.right -= p->tail_step.right;
        p->tail.effect -= p->tail_step.effect;
    }
    return p->tail;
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
    const uint32_t frames = time_frames(p, v->sound->release_us);
    const uint32_t floor_frames = p->rate / 500;
    v->stage = STAGE_RELEASE;
    ramp_to(v, 0.0f, frames < floor_frames ? floor_frames : frames);
}

/**
 * Releases the voices of one channel, or of all.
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
 * Carries a change of a channel's controls to its sounding voices. A held note glides to its new level.
 *
 * @param p The player.
 * @param channel The channel.
 */
static void update_channel(S_MidiPlayer *p, uint8_t channel)
{
    for (size_t i = 0; i < S_MIDI_VOICES; i++) {
        Voice *v = &p->voices[i];
        if (!v->on || v->channel != channel)
            continue;
        const Shares before = voice_shares(v);
        place_voice(p, v);
        leave_tail(p, before, voice_shares(v));
        const uint32_t glide = p->rate / GLIDES_PER_SECOND;
        if (v->stage != STAGE_RELEASE)
            ramp_to(v, voice_level(p, v), v->stage == STAGE_SUSTAIN && v->ramp < glide ? glide : v->ramp);
    }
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
        const bool keyed = note >= s->key_min && note <= s->key_max;
        const bool struck = velocity >= s->vel_min && velocity <= s->vel_max;
        if (s->instrument == instrument && keyed && struck)
            return s;
    }
    return nullptr;
}

/**
 * Tells whether a voice is a better one to take for a new note: a free voice first, else the quietest voice that is already
 * dying, else the quietest of all.
 *
 * @param v The voice.
 * @param pick The best one so far.
 * @return True when the voice goes before it.
 */
static bool better_pick(const Voice *v, const Voice *pick)
{
    if (!v->on)
        return true;
    const bool dying = v->stage == STAGE_RELEASE;
    if (dying != (pick->stage == STAGE_RELEASE))
        return dying;
    return v->gain < pick->gain;
}

/**
 * Releases the sounding notes of a key and picks the voice for its new note.
 *
 * @param p The player.
 * @param ev The note event.
 * @return The voice.
 */
static Voice *pick_voice(S_MidiPlayer *p, const Event *ev)
{
    Voice *pick = &p->voices[0];
    for (size_t i = 0; i < S_MIDI_VOICES; i++) {
        Voice *v = &p->voices[i];
        if (v->on && v->channel == ev->channel && v->note == ev->a)
            release_voice(p, v);
        if (pick->on && better_pick(v, pick))
            pick = v;
    }
    return pick;
}

/**
 * Starts a note on a free voice, taking the quietest one when none is free, whose sound glides to silence under the new
 * note. A note of the same key still sounding is released first.
 *
 * @param p The player.
 * @param ev The note event.
 */
static void note_on(S_MidiPlayer *p, const Event *ev)
{
    const S_MidiBank *bank = p->song->bank;
    /* channel 10 plays the percussion set of a bank that has one and its own program in a bank that has none */
    const uint32_t instrument =
        ev->channel == DRUM_CHANNEL && bank->percussion ? BANK_PERCUSSION : p->channels[ev->channel].program;
    Voice *pick = pick_voice(p, ev);
    const BankSound *sound = find_sound(bank, instrument, ev->a, ev->b);
    if (!sound)
        return;
    leave_tail(p, voice_shares(pick), (Shares){0});
    *pick = (Voice){.on = true,
                    .channel = ev->channel,
                    .note = ev->a,
                    .velocity = ev->b,
                    .stage = STAGE_ATTACK,
                    .sound = sound,
                    .sample = &bank->samples[sound->sample],
                    .end_tick = p->tick + ev->value,
                    .loops_left = sound->loop_count};
    place_voice(p, pick);
    ramp_to(pick, voice_level(p, pick), time_frames(p, sound->attack_us));
}

/**
 * Sets the strength of sounding notes from a pressure message.
 *
 * @param p The player.
 * @param ev The event: the key and pressure of one note, or the pressure of the channel.
 */
static void pressure(S_MidiPlayer *p, const Event *ev)
{
    for (size_t i = 0; i < S_MIDI_VOICES; i++) {
        Voice *v = &p->voices[i];
        const bool pressed = ev->type == EV_CHANNEL_PRESSURE || v->note == ev->a;
        if (v->on && v->channel == ev->channel && pressed)
            v->velocity = ev->type == EV_CHANNEL_PRESSURE ? ev->a : ev->b;
    }
    update_channel(p, ev->channel);
}

/**
 * Applies a controller change.
 *
 * @param p The player.
 * @param ev The event.
 */
static void control(S_MidiPlayer *p, const Event *ev)
{
    Channel *c = &p->channels[ev->channel];
    switch (ev->a) {
    case 7:
        c->volume = ev->b;
        break;
    case 10:
        c->pan = ev->b;
        break;
    case 11:
        c->expression = ev->b;
        break;
    case 91:
        c->effect = ev->b;
        break;
    case 120:
    case 123:
        release_all(p, ev->channel);
        return;
    default:
        return;
    }
    update_channel(p, ev->channel);
}

/**
 * Follows a loop mark: back to its target while repeats remain.
 *
 * @param p The player.
 * @param track The track.
 * @param cursor Where the track stands, already past the mark.
 * @param ev The mark.
 */
static void follow_loop(S_MidiPlayer *p, const Track *track, Cursor *cursor, const Event *ev)
{
    if (ev->b != 255) {
        uint8_t *left = &p->loop_left[ev->slot];
        if (*left == 0)
            *left = (uint8_t)(ev->b + 1);
        if (--*left == 0)
            return;
    }
    const uint32_t span = ev->tick - loop_start(track, ev->value);
    /* a loop over no time adds nothing to hear, and nested ones would multiply their repeats inside one output frame */
    if (span == 0)
        return;
    cursor->base += span;
    cursor->next = ev->value;
}

/**
 * Applies one event to the player.
 *
 * @param p The player.
 * @param ev The event, any but a loop.
 */
static void apply_event(S_MidiPlayer *p, const Event *ev)
{
    switch (ev->type) {
    case EV_TEMPO:
        p->tempo_us = ev->value;
        break;
    case EV_NOTE:
        note_on(p, ev);
        break;
    case EV_PROGRAM:
        p->channels[ev->channel].program = ev->a;
        break;
    case EV_CONTROL:
        control(p, ev);
        break;
    case EV_KEY_PRESSURE:
    case EV_CHANNEL_PRESSURE:
        pressure(p, ev);
        break;
    case EV_BEND:
        p->channels[ev->channel].bend = (int16_t)((int32_t)ev->b * 128 + ev->a - 8192);
        update_channel(p, ev->channel);
        break;
    default:
        break;
    }
}

/**
 * Applies every event due at the current tick.
 *
 * @param p The player.
 * @return True when every track has ended.
 */
static bool run_tracks(S_MidiPlayer *p)
{
    bool ended = true;
    for (size_t t = 0; t < p->song->track_count; t++) {
        const Track *track = &p->song->tracks[t];
        Cursor *cursor = &p->cursors[t];
        while (cursor->next < track->count && cursor->base + track->events[cursor->next].tick <= p->tick) {
            const Event *ev = &track->events[cursor->next++];
            if (ev->type == EV_LOOP)
                follow_loop(p, track, cursor, ev);
            else
                apply_event(p, ev);
        }
        ended = ended && cursor->next == track->count;
    }
    return ended;
}

/**
 * Puts the song at its first tick.
 *
 * @param p The player.
 */
static void rewind_song(S_MidiPlayer *p)
{
    p->tick = 0;
    p->tick_acc = 0;
    p->tempo_us = DEFAULT_TEMPO_US;
    memset(p->cursors, 0, sizeof p->cursors);
    memset(p->loop_left, 0, sizeof p->loop_left);
    reset_channels(p);
}

/**
 * Ends the notes and applies the events due at the current tick, and handles the end of the song.
 *
 * @param p The player.
 */
static void dispatch(S_MidiPlayer *p)
{
    for (size_t i = 0; i < S_MIDI_VOICES; i++)
        if (p->voices[i].on && p->voices[i].end_tick <= p->tick)
            release_voice(p, &p->voices[i]);
    if (!run_tracks(p) || p->tick < p->song->length)
        return;
    release_all(p, 16);
    if (!p->loop) {
        p->playing = false;
        return;
    }
    rewind_song(p);
    (void)run_tracks(p);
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
    rewind_song(player);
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
    player->tail_frames = 0;
    player->tail = (Shares){0};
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
    uint64_t per_tick = (uint64_t)p->tempo_us * p->rate;
    while (p->playing && p->tick_acc >= per_tick) {
        p->tick_acc -= per_tick;
        p->tick++;
        dispatch(p);
        per_tick = (uint64_t)p->tempo_us * p->rate;
    }
}

/**
 * Moves a voice to the next stage of its envelope once its ramp is over.
 *
 * @param p The player.
 * @param v The voice.
 */
static void next_stage(const S_MidiPlayer *p, Voice *v)
{
    if (v->stage == STAGE_ATTACK) {
        v->stage = STAGE_DECAY;
        ramp_to(v, voice_level(p, v), v->sound->decay_us < 0 ? 0 : time_frames(p, v->sound->decay_us));
    }
    if (v->stage == STAGE_DECAY && v->ramp == 0)
        v->stage = STAGE_SUSTAIN;
    else if (v->stage == STAGE_RELEASE)
        v->on = false;
}

/**
 * Makes one sample of a voice and moves its envelope and its read position.
 *
 * @param p The player.
 * @param v The voice.
 * @return The sample with the voice's level applied.
 */
static float voice_sample(const S_MidiPlayer *p, Voice *v)
{
    const BankSample *smp = v->sample;
    const BankSound *snd = v->sound;
    const uint64_t index = v->pos >> FIXED_ONE_BITS;
    /* the sample after the last one of a loop is the loop's first, so the wrap has no step */
    const uint64_t after = v->loops_left && index + 1 == snd->loop_end ? snd->loop_start : index + 1;
    const float a = smp->pcm[index];
    const float b = after < smp->frames ? (float)smp->pcm[after] : 0.0f;
    const float frac = (float)(v->pos & UINT32_MAX) / 4294967296.0f;
    const float out = (a + (b - a) * frac) * v->gain;
    v->last = out;
    if (v->ramp)
        v->gain = --v->ramp ? v->gain + v->gain_step : v->target;
    if (v->ramp == 0 && v->stage != STAGE_SUSTAIN)
        next_stage(p, v);
    v->pos += v->step;
    /* a looped sound wraps while loops remain, then plays out to its end */
    while (v->loops_left && (v->pos >> FIXED_ONE_BITS) >= snd->loop_end) {
        v->pos -= (uint64_t)(snd->loop_end - snd->loop_start) << FIXED_ONE_BITS;
        if (v->loops_left != LOOP_FOREVER)
            v->loops_left--;
    }
    if ((v->pos >> FIXED_ONE_BITS) >= smp->frames)
        v->on = false;
    return out;
}

/**
 * Renders frames into the direct mix and the effect send and advances the song.
 *
 * @param player The player.
 * @param mix Interleaved stereo frames in 16 bit units, added to.
 * @param send One effect send sample a frame, added to.
 * @param frames The frame count.
 * @param gain Linear gain.
 */
void S_MidiRender(S_MidiPlayer *player, float *mix, float *send, size_t frames, float gain)
{
    if (!player || !mix || !send)
        return;
    const bool silent = !S_MidiPlayerActive(player) && player->tail_frames == 0;
    if (silent || !isfinite(gain))
        return;
    for (size_t f = 0; f < frames; f++) {
        if (player->playing)
            step_clock(player);
        const Shares tail = next_tail(player);
        float left = tail.left, right = tail.right, effect = tail.effect;
        for (size_t i = 0; i < S_MIDI_VOICES; i++) {
            Voice *v = &player->voices[i];
            if (!v->on)
                continue;
            const float s = voice_sample(player, v);
            left += s * v->left * v->dry;
            right += s * v->right * v->dry;
            effect += s * v->wet * (v->left + v->right) * HALF_POWER;
        }
        mix[f * 2u] += left * gain;
        mix[f * 2u + 1u] += right * gain;
        send[f] += effect * gain;
    }
}
