/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The audio cue table of inst_cues.h. */
#include "packaging/native/inst_cues.h"

#include "packaging/native/inst_json_text.h"
#include "packaging/native/inst_midi.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/**
 * Fails for a bad argument.
 * @return -1, with errno EINVAL.
 */
static int invalid(void)
{
    errno = EINVAL;
    return -1;
}

/**
 * Fails for cartridge bytes that do not read.
 * @return -1, with errno EILSEQ.
 */
static int malformed(void)
{
    errno = EILSEQ;
    return -1;
}

/**
 * Tells whether a path fits a row and is safe in JSON as it stands.
 * @param path The path.
 * @param room The bytes it must fit in with its NUL.
 * @return True for a short path with no quote, backslash or control character.
 */
static bool path_ok(const char *path, size_t room)
{
    if (strlen(path) >= room || strpbrk(path, "\"\\")) return false;
    for (const char *c = path; *c; ++c)
        if ((unsigned char)*c < 0x20) return false;
    return true;
}

/**
 * Adds a row.
 * @param list The list.
 * @param id The id.
 * @param path The pack relative file, at most 95 bytes, no quote, backslash or control character.
 * @param gain The gain, finite and not negative.
 * @param loop Whether the sound loops.
 * @return 0 on success, -1 with errno EINVAL or ENOMEM.
 */
int inst_cue_add(InstCueList *list, uint32_t id, const char *path, float gain, bool loop)
{
    if (!list || !path || !path_ok(path, sizeof list->rows->path)) return invalid();
    if (!isfinite(gain) || gain < 0.0f) return invalid();
    if (list->count == list->capacity) {
        const size_t capacity = list->capacity ? 2 * list->capacity : 256;
        InstCue *grown = realloc(list->rows, capacity * sizeof *grown);
        if (!grown) return -1;
        list->rows = grown;
        list->capacity = capacity;
    }
    InstCue *row = &list->rows[list->count++];
    *row = (InstCue){.id = id, .gain = gain, .loop = loop};
    memcpy(row->path, path, strlen(path) + 1);
    return 0;
}

/**
 * Releases a list.
 * @param list The list, may be empty.
 */
void inst_cue_free(InstCueList *list)
{
    if (list) free(list->rows);
    if (list) *list = (InstCueList){0};
}

/**
 * Writes a gain as JSON in any locale.
 * @param out Receives the number.
 * @param gain The gain.
 */
static void gain_text(char out[48], float gain)
{
    snprintf(out, 48, "%.6g", (double)gain);
    for (char *c = out; *c; ++c)
        if (*c == ',') *c = '.';
}

/**
 * Appends the rows of one array.
 * @param t The text.
 * @param cues True for the sound effect rows, false for the music rows.
 * @param list The rows.
 * @return 0 on success, -1 with errno set.
 */
static int put_rows(InstJsonText *t, bool cues, const InstCueList *list)
{
    for (size_t i = 0; i < list->count; ++i) {
        const InstCue *r = &list->rows[i];
        char gain[48];
        gain_text(gain, r->gain);
        const char *loop = r->loop ? "true" : "false";
        if (inst_json_put(t, "%s{\"id\":%u,\"path\":\"%s\",\"gain\":%s,\"loop\":%s,", i ? "," : "", r->id, r->path, gain, loop))
            return -1;
        const int bad =
            cues ? inst_json_put(t,
                                 "\"loop_start\":%u,\"loop_end\":%u,\"cents\":%d,\"swing_base\":%d,\"swing_reach\":%d,"
                                 "\"falloff\":%d,\"release_us\":%u,\"priority\":%u}",
                                 r->loop_start, r->loop_end, r->cents, r->swing_base, r->swing_reach, r->falloff,
                                 r->release_us, r->priority)
                 : inst_json_put(t, "\"fade_ms\":%u}", r->fade_ms);
        if (bad) return -1;
    }
    return 0;
}

/**
 * Tells whether a list holds a row of one id.
 * @param list The list.
 * @param id The id.
 * @return True when a row has the id.
 */
static bool has_id(const InstCueList *list, uint32_t id)
{
    for (size_t i = 0; i < list->count; ++i)
        if (list->rows[i].id == id) return true;
    return false;
}

int inst_cues_sample_path(char *out, size_t size, size_t start)
{
    if (!out || snprintf(out, size, "audio/sfx/%08zx.wav", start) >= (int)size) {
        errno = EOVERFLOW;
        return -1;
    }
    return 0;
}

int inst_cues_track_path(char *out, size_t size, uint32_t id)
{
    if (!out || snprintf(out, size, "audio/music/%04u.mid", id) >= (int)size) {
        errno = EOVERFLOW;
        return -1;
    }
    return 0;
}

int inst_cues_track_meta_path(char *out, size_t size, uint32_t id)
{
    if (!out || snprintf(out, size, "data/music/%04u.json", id) >= (int)size) {
        errno = EOVERFLOW;
        return -1;
    }
    return 0;
}

/* The offset bits of a control container field, which carries flag bits above them. */
constexpr uint32_t OFFSET_MASK = 0x7FFFFF;
/* The sound player keys are halfwords. */
constexpr uint32_t SOUND_KEY_LIMIT = 0x8000;

/** A bounds checked big endian reader of the audio slice. Any read outside the slice marks it bad. */
typedef struct {
    const uint8_t *bytes;
    size_t size;
    bool bad;
} Reader;

/**
 * Reads a big endian word.
 * @param r The reader.
 * @param at The slice offset.
 * @return The word, 0 and a bad reader when it lies outside the slice.
 */
static uint32_t get32(Reader *r, size_t at)
{
    if (at > r->size || r->size - at < 4) {
        r->bad = true;
        return 0;
    }
    return (uint32_t)r->bytes[at] << 24 | (uint32_t)r->bytes[at + 1] << 16 | (uint32_t)r->bytes[at + 2] << 8 |
           r->bytes[at + 3];
}

/**
 * Reads a big endian halfword.
 * @param r The reader.
 * @param at The slice offset.
 * @return The halfword, 0 and a bad reader when it lies outside the slice.
 */
static uint32_t get16(Reader *r, size_t at)
{
    if (at > r->size || r->size - at < 2) {
        r->bad = true;
        return 0;
    }
    return (uint32_t)r->bytes[at] << 8 | r->bytes[at + 1];
}

/**
 * Reads a byte.
 * @param r The reader.
 * @param at The slice offset.
 * @return The byte, 0 and a bad reader when it lies outside the slice.
 */
static uint32_t get8(Reader *r, size_t at)
{
    if (at >= r->size) {
        r->bad = true;
        return 0;
    }
    return r->bytes[at];
}

/**
 * Finds a section of a pack: a word count, then one offset from the pack's start for each section.
 * @param r The reader.
 * @param pack The slice offset of the pack.
 * @param index The section.
 * @return The slice offset of the section, 0 and a bad reader when the pack has no such section.
 */
static size_t section(Reader *r, size_t pack, uint32_t index)
{
    const uint32_t count = get32(r, pack);
    if (r->bad || index >= count) {
        r->bad = true;
        return 0;
    }
    const uint32_t offset = get32(r, pack + 4 + 4 * (size_t)index);
    if (r->bad || offset > r->size - pack) {
        r->bad = true;
        return 0;
    }
    return pack + offset;
}

/**
 * Orders offsets.
 * @param a The first offset.
 * @param b The second offset.
 * @return Below 0, 0 or above 0.
 */
static int by_offset(const void *a, const void *b)
{
    const uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

/**
 * Finds the payload of one kind that starts at an offset.
 * @param payloads The payloads, in order of start.
 * @param count How many.
 * @param start The slice offset.
 * @param kind The kind.
 * @return The payload, nullptr when none of that kind starts there.
 */
static const InstPayload *payload_at(const InstPayload *payloads, size_t count, size_t start, const char *kind)
{
    size_t low = 0, high = count;
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        if (payloads[middle].start < start) low = middle + 1;
        else high = middle;
    }
    return low < count && payloads[low].start == start && !strcmp(payloads[low].kind, kind) ? &payloads[low] : nullptr;
}

/** The sound table of the cartridge's sound player: the sounds of the first instrument, in address order. */
typedef struct {
    uint32_t *offsets; /* container offsets, 0 for a sound the instrument leaves empty */
    size_t count;
    size_t container;  /* the slice offset of the control container */
    size_t samples;    /* the slice offset of the sample table */
    size_t samples_end;
} SoundTable;

/**
 * Finds the control container and the sample table from the slice's head.
 * @param r The reader.
 * @param slice The audio slice.
 * @param table Receives the places.
 * @return 0 on success, -1 with errno EILSEQ.
 */
static int read_places(Reader *r, const InstPackSlice *slice, SoundTable *table)
{
    const uint32_t control = get32(r, 0), samples = get32(r, 8), bank = get32(r, 12);
    if (r->bad || get32(r, 4) != samples || get32(r, 16) != bank) return malformed();
    if (control < slice->offset + 24 || control >= samples) return malformed();
    if (samples >= bank || bank - slice->offset > slice->size) return malformed();
    *table = (SoundTable){.container = control - slice->offset, .samples = samples - slice->offset,
                          .samples_end = bank - slice->offset};
    return 0;
}

/**
 * Finds the first instrument of the sound player's font: bank 0 of the second file of the container.
 * @param r The reader.
 * @param table The sound table, its places set.
 * @param count Receives how many sounds the instrument lists.
 * @return The slice offset of the instrument, 0 for a font that does not read.
 */
static size_t find_instrument(Reader *r, const SoundTable *table, uint32_t *count)
{
    enum { MOST_SOUNDS = 4096 };
    const size_t c = table->container;
    const uint32_t files = get32(r, c);
    const size_t file = c + (get32(r, c + 12) & OFFSET_MASK);
    const size_t bank_record = c + (get32(r, file + 4) & OFFSET_MASK);
    const size_t instrument = c + (get32(r, bank_record + 12) & OFFSET_MASK);
    const uint32_t banks = get16(r, file + 2), instruments = get16(r, bank_record), n = get16(r, instrument + 14);
    if (r->bad || files < 2) return 0;
    if (!banks || !instruments) return 0;
    if (!n || n > MOST_SOUNDS) return 0;
    if (file >= table->samples || bank_record >= table->samples || instrument >= table->samples) return 0;
    *count = n;
    return instrument;
}

/**
 * Reads the sound table.
 * @param r The reader.
 * @param slice The audio slice.
 * @param table Receives the table, its offsets freed by the caller.
 * @return 0 on success, -1 with errno EILSEQ or ENOMEM.
 */
static int read_sound_table(Reader *r, const InstPackSlice *slice, SoundTable *table)
{
    if (read_places(r, slice, table)) return -1;
    uint32_t n = 0;
    const size_t instrument = find_instrument(r, table, &n);
    if (!instrument) return malformed();
    table->offsets = malloc(n * sizeof *table->offsets);
    if (!table->offsets) return -1;
    for (uint32_t i = 0; i < n; ++i) table->offsets[i] = get32(r, instrument + 16 + 4 * (size_t)i) & OFFSET_MASK;
    if (r->bad) return malformed();
    qsort(table->offsets, n, sizeof *table->offsets, by_offset);
    table->count = n;
    return 0;
}

/**
 * Reads a big endian signed halfword.
 * @param p Two bytes.
 * @return The value.
 */
static int32_t s16(const uint8_t *p)
{
    return (int16_t)((uint32_t)p[0] << 8 | p[1]);
}

/**
 * Reads a float the cartridge keeps as its upper halfword.
 * @param p Two bytes.
 * @return The value.
 */
static float high_float(const uint8_t *p)
{
    const uint32_t bits = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16;
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

/**
 * Tells whether a voice record's preset number is one the bank holds.
 * @param preset The number, -1 for none.
 * @param count The presets of the bank.
 * @return True for none and for a preset that is there.
 */
static bool preset_ok(int32_t preset, uint32_t count)
{
    if (preset == -1) return true;
    return preset >= 0 && (uint32_t)preset < count;
}

int inst_cue_voice(const uint8_t *record, const uint8_t *volume_presets, uint32_t volume_count,
                   const uint8_t *pitch_presets, uint32_t pitch_count, unsigned sound_volume, InstCue *cue)
{
    enum { CURVE_STEPS = 90, FLAT_FLAG = 0x800 };
    const uint32_t flags = (uint32_t)record[6] << 8 | record[7];
    const int32_t volume_preset = s16(record + 8), pitch_preset = s16(record + 10);
    if (!preset_ok(volume_preset, volume_count) || !preset_ok(pitch_preset, pitch_count) || sound_volume > 127)
        return malformed();
    const float step = volume_preset == -1 ? (float)(int8_t)record[15]
                                           : high_float(volume_presets + INST_VOICE_PRESET_BYTES * (size_t)volume_preset);
    const float cents = pitch_preset == -1 ? (float)(s16(record + 16))
                                           : high_float(pitch_presets + INST_VOICE_PRESET_BYTES * (size_t)pitch_preset);
    if (!(fabsf(step) <= (float)CURVE_STEPS) || !(fabsf(cents) <= 32767.0f)) return malformed();
    /* Audio_InitializeVoicePool: the level falls with the fifth power over ninety steps, from 32000 of 32767 */
    const float closeness = (float)(CURVE_STEPS - abs((int)step)) / (float)CURVE_STEPS;
    const float level = truncf(closeness * closeness * closeness * closeness * closeness * 32000.0f) / 32767.0f;
    const float volume = level * (float)sound_volume / 127.0f;
    const uint32_t kind = flags >> 14;
    cue->gain = volume * volume;
    cue->priority = record[4];
    cue->cents = (int32_t)lroundf(cents);
    cue->swing_base = s16(record + 18);
    cue->swing_reach = s16(record + 20);
    if (flags & FLAT_FLAG)
        cue->falloff = INST_FALLOFF_NONE;
    else
        cue->falloff = kind == 3 ? INST_FALLOFF_SILENT : (int)kind;
    return 0;
}

int inst_cue_song(const uint8_t *header, InstCue *track)
{
    const uint32_t percent =
        (uint32_t)header[0] << 24 | (uint32_t)header[1] << 16 | (uint32_t)header[2] << 8 | header[3];
    const float seconds = high_float(header + 4);
    if (percent > 100 || !(fabsf(seconds) <= 600.0f)) return malformed();
    const float volume = (float)percent / 100.0f;
    track->gain = volume * volume;
    /* the music player never fades faster than a tenth of a second, and a header with no time takes that */
    track->fade_ms = seconds < 0.1f ? 100u : (uint32_t)lroundf(seconds * 1000.0f);
    return 0;
}

/** The voice presets of the sound bank. */
typedef struct {
    size_t volumes, pitches; /* the slice offsets of the first volume and the first pitch preset */
    uint32_t volume_count, pitch_count;
} Presets;

/**
 * Finds one table of voice presets.
 * @param r The reader.
 * @param instruments The slice offset of the sound section of the bank.
 * @param index The section of the table.
 * @param count Receives how many presets it holds.
 * @return The slice offset of the first one, and a bad reader when the table runs past the slice.
 */
static size_t preset_table(Reader *r, size_t instruments, uint32_t index, uint32_t *count)
{
    const size_t table = section(r, instruments, index);
    *count = get32(r, table + 4);
    if (r->bad || r->size - table < 8 || *count > (r->size - table - 8) / INST_VOICE_PRESET_BYTES) r->bad = true;
    return table + 8;
}

/** The payloads of the audio slice, in order of start. */
typedef struct {
    const InstPayload *items;
    size_t count;
} Payloads;

/** The sample a sound names, and the volume and release time of the sound. */
typedef struct {
    size_t start; /* the slice offset of its frames */
    uint32_t loop_start, loop_end;
    bool loops;
    uint32_t volume;
    uint32_t release_us;
} Sample;

/**
 * Tells whether the loop of a sample lies in its frames.
 * @param sample The sample.
 * @param length The bytes of its frames, 9 for each 16 samples.
 * @return True for a sample with no loop and for one whose loop is inside.
 */
static bool loop_ok(const Sample *sample, uint32_t length)
{
    if (!sample->loops) return true;
    return sample->loop_start < sample->loop_end && sample->loop_end <= length / 9 * 16;
}

/**
 * Reads the release time of one sound from its envelope.
 * @param r The reader.
 * @param table The sound table.
 * @param sound The slice offset of the sound.
 * @param release_us Receives the time in microseconds.
 * @return 0 on success, -1 with errno EILSEQ for a sound with no envelope or a time past ten seconds.
 */
static int read_release(Reader *r, const SoundTable *table, size_t sound, uint32_t *release_us)
{
    enum { RELEASE_MOST_US = 10'000'000 }; /* the game's cue table takes no longer one */
    const uint32_t envelope = get32(r, sound) & OFFSET_MASK;
    *release_us = get32(r, table->container + envelope + 8);
    if (r->bad || !envelope || *release_us > RELEASE_MOST_US) return malformed();
    return 0;
}

/**
 * Reads the sample of one sound.
 * @param r The reader.
 * @param table The sound table.
 * @param number The sound's number in the table.
 * @param payloads The payloads of the slice.
 * @param sample Receives the sample.
 * @return 0 on success, -1 with errno EILSEQ.
 */
static int read_sample(Reader *r, const SoundTable *table, uint32_t number, const Payloads *payloads, Sample *sample)
{
    const size_t sound = table->container + table->offsets[number];
    const size_t wave = table->container + (get32(r, sound + 8) & OFFSET_MASK);
    const uint32_t base = get32(r, wave), length = get32(r, wave + 4), type = get8(r, wave + 8);
    const uint32_t loop = get32(r, wave + 12) & OFFSET_MASK;
    const uint32_t repeats = loop ? get32(r, table->container + loop + 8) : 0;
    *sample = (Sample){.start = table->samples + base, .loops = repeats != 0};
    if (repeats) {
        sample->loop_start = get32(r, table->container + loop);
        sample->loop_end = get32(r, table->container + loop + 4);
    }
    const size_t room = table->samples_end - table->samples;
    if (r->bad || sound >= table->samples || wave >= table->samples) return malformed();
    if (type != 0 || !length || length % 9) return malformed();
    if (!loop_ok(sample, length)) return malformed();
    if (base > room || length > room - base) return malformed();
    if (!payload_at(payloads->items, payloads->count, sample->start, "adpcm")) return malformed();
    sample->volume = get8(r, sound + 13);
    return read_release(r, table, sound, &sample->release_us);
}

/**
 * Adds the row of one voice record of a sound id.
 * @param r The reader.
 * @param table The sound table.
 * @param presets The voice presets.
 * @param payloads The payloads of the slice.
 * @param id The sound id.
 * @param group The voice group of the variant.
 * @param place The record's place in the group.
 * @param cues Receives the row.
 * @return 0 on success, -1 with errno EILSEQ or ENOMEM.
 */
static int add_sound(Reader *r, const SoundTable *table, const Presets *presets, const Payloads *payloads, uint32_t id,
                     size_t group, uint32_t place, InstCueList *cues)
{
    const uint32_t stride = get32(r, group), records = get32(r, group + 4);
    const size_t record = group + 8 + (size_t)place * stride;
    const uint32_t number = get16(r, record);
    (void)get16(r, record + INST_VOICE_RECORD_BYTES - 2);
    if (r->bad || place >= records || stride < INST_VOICE_RECORD_BYTES) return malformed();
    if (number >= table->count || !table->offsets[number]) return malformed();
    Sample sample;
    if (read_sample(r, table, number, payloads, &sample)) return -1;
    InstCue voice = {0};
    if (inst_cue_voice(r->bytes + record, r->bytes + presets->volumes, presets->volume_count, r->bytes + presets->pitches,
                       presets->pitch_count, sample.volume, &voice))
        return -1;
    char path[96];
    if (inst_cues_sample_path(path, sizeof path, sample.start) || inst_cue_add(cues, id, path, voice.gain, sample.loops))
        return -1;
    InstCue *row = &cues->rows[cues->count - 1];
    row->loop_start = sample.loop_start;
    row->loop_end = sample.loop_end;
    row->cents = voice.cents;
    row->swing_base = voice.swing_base;
    row->swing_reach = voice.swing_reach;
    row->falloff = voice.falloff;
    row->release_us = sample.release_us;
    row->priority = voice.priority;
    row->source = sample.start;
    return 0;
}

/**
 * Finds the heaviest of the variants of one sound id, the first on a tie. A negative weight makes the reader bad.
 * @param r The reader.
 * @param weights The slice offset of the weight table.
 * @param first The first variant.
 * @param last The last variant.
 * @return The variant.
 */
static uint32_t heaviest_variant(Reader *r, size_t weights, uint32_t first, uint32_t last)
{
    uint32_t best = first;
    int32_t heaviest = -1;
    for (uint32_t i = first; i <= last; ++i) {
        const int32_t weight = (int32_t)get32(r, weights + 8 + 4 * (size_t)i);
        if (weight < 0) r->bad = true;
        if (weight > heaviest) {
            heaviest = weight;
            best = i;
        }
    }
    return best;
}

/**
 * Tells whether an id comes after the last row of a list.
 * @param list The list.
 * @param id The id.
 * @return True when the list is empty or its last id is lower.
 */
static bool ascends(const InstCueList *list, uint32_t id)
{
    return !list->count || id > list->rows[list->count - 1].id;
}

/**
 * Reads the sound ids of the bank into the cue rows.
 * @param r The reader.
 * @param table The sound table.
 * @param bank The slice offset of the sound bank.
 * @param payloads The payloads of the slice.
 * @param cues Receives one row for each id.
 * @return 0 on success, -1 with errno EILSEQ or ENOMEM.
 */
static int read_sounds(Reader *r, const SoundTable *table, size_t bank, const Payloads *payloads, InstCueList *cues)
{
    const size_t instruments = section(r, bank, 0);
    const size_t keys = section(r, instruments, 0), weights = section(r, instruments, 1), index = section(r, instruments, 2);
    const uint32_t n = get32(r, keys + 4);
    Presets presets = {0};
    presets.volumes = preset_table(r, instruments, 3, &presets.volume_count);
    presets.pitches = preset_table(r, instruments, 4, &presets.pitch_count);
    /* the keys lie in the slice: a count past them would walk billions of zero words */
    if (r->bad || !n || n > (r->size - keys - 8) / 4) return malformed();
    if (get32(r, weights + 4) != n || get32(r, index) != n) return malformed();
    for (uint32_t first = 0; first < n;) {
        const uint32_t id = get32(r, keys + 8 + 4 * (size_t)first);
        uint32_t last = first;
        while (last + 1 < n && get32(r, keys + 8 + 4 * (size_t)(last + 1)) == id) ++last;
        const uint32_t best = heaviest_variant(r, weights, first, last);
        if (r->bad || id >= SOUND_KEY_LIMIT || !ascends(cues, id)) return malformed();
        const size_t variant = section(r, index, best);
        if (add_sound(r, table, &presets, payloads, id, section(r, variant, 1), 0, cues)) return -1;
        first = last + 1;
    }
    return 0;
}

/**
 * Adds the row of one song.
 * @param r The reader.
 * @param header The slice offset of the song header.
 * @param payloads The payloads of the slice.
 * @param id The song key.
 * @param tracks Receives the row.
 * @return 0 on success, -1 with errno EILSEQ or ENOMEM.
 */
static int add_song(Reader *r, size_t header, const Payloads *payloads, uint32_t id, InstCueList *tracks)
{
    const InstPayload *song = r->bad ? nullptr : payload_at(payloads->items, payloads->count, header, "sequence");
    if (!song || !ascends(tracks, id)) return malformed();
    if (song->size <= INST_SONG_HEADER_BYTES || song->size > r->size - header) return malformed();
    InstCue words = {0};
    const int loops = inst_midi_loops(r->bytes + header + INST_SONG_HEADER_BYTES, song->size - INST_SONG_HEADER_BYTES);
    if (loops < 0) return malformed();
    char path[96];
    if (inst_cue_song(r->bytes + header, &words) || inst_cues_track_path(path, sizeof path, id) ||
        inst_cue_add(tracks, id, path, words.gain, loops != 0))
        return -1;
    tracks->rows[tracks->count - 1].fade_ms = words.fade_ms;
    tracks->rows[tracks->count - 1].source = header;
    return 0;
}

/**
 * Reads the song keys of the bank into the track rows.
 * @param r The reader.
 * @param bank The slice offset of the sound bank.
 * @param payloads The payloads of the slice.
 * @param tracks Receives one row for each song.
 * @return 0 on success, -1 with errno EILSEQ or ENOMEM.
 */
static int read_songs(Reader *r, size_t bank, const Payloads *payloads, InstCueList *tracks)
{
    const size_t songs = section(r, bank, 1);
    const size_t keys = section(r, songs, 0), index = section(r, songs, 1);
    const uint32_t n = get32(r, keys + 4);
    if (r->bad || !n || get32(r, index) != 2 * (size_t)n) return malformed();
    for (uint32_t i = 0; i < n; ++i) {
        const uint32_t id = get32(r, keys + 8 + 4 * (size_t)i);
        if (add_song(r, section(r, index, 2 * i), payloads, id, tracks)) return -1;
    }
    return 0;
}

/**
 * Tells whether the slice arguments of a public call are there.
 * @param slice The audio slice.
 * @param audio Its bytes.
 * @param payloads Its payloads.
 * @return True when all are.
 */
static bool slice_given(const InstPackSlice *slice, const uint8_t *audio, const Payloads *payloads)
{
    const bool bytes = slice && audio;
    return bytes && payloads->items && payloads->count;
}

int inst_cues_decode(const InstPackSlice *slice, const uint8_t *audio, const InstPayload *payloads, size_t count,
                     InstCueList *cues, InstCueList *tracks)
{
    const Payloads list = {payloads, count};
    if (!slice_given(slice, audio, &list) || !cues || !tracks) return invalid();
    if (cues->count || tracks->count) return invalid();
    Reader r = {.bytes = audio, .size = slice->size};
    SoundTable table = {0};
    const int bad = read_sound_table(&r, slice, &table) || read_sounds(&r, &table, table.samples_end, &list, cues) ||
                    read_songs(&r, table.samples_end, &list, tracks);
    free(table.offsets);
    return bad ? -1 : 0;
}

/**
 * Appends cartridge bytes as a JSON string of hex digits.
 * @param t The text.
 * @param r The reader.
 * @param at The slice offset.
 * @param size The bytes.
 * @return 0 on success, -1 with errno set.
 */
static int bank_hex(InstJsonText *t, const Reader *r, size_t at, size_t size)
{
    if (at > r->size || size > r->size - at) return malformed();
    if (inst_json_put(t, "\"")) return -1;
    for (size_t i = 0; i < size; ++i)
        if (inst_json_put(t, "%02x", r->bytes[at + i])) return -1;
    return inst_json_put(t, "\"");
}

/**
 * Appends one voice record.
 * @param t The text.
 * @param r The reader.
 * @param row The record's sound, as the cue table describes it.
 * @param at The record's slice offset.
 * @param stride Its bytes.
 * @return 0 on success, -1 with errno set.
 */
static int bank_voice(InstJsonText *t, Reader *r, const InstCue *row, size_t at, size_t stride)
{
    char gain[48];
    gain_text(gain, row->gain);
    const char *loop = row->loop ? "true" : "false";
    if (inst_json_put(t, "{\"sound\":%u,\"path\":\"%s\",\"gain\":%s,\"loop\":%s,\"loop_start\":%u,\"loop_end\":%u,", get16(r, at),
                      row->path, gain, loop, row->loop_start, row->loop_end) ||
        inst_json_put(t, "\"cents\":%d,\"swing_base\":%d,\"swing_reach\":%d,\"falloff\":%d,\"release_us\":%u,\"record\":",
                      row->cents, row->swing_base, row->swing_reach, row->falloff, row->release_us))
        return -1;
    if (bank_hex(t, r, at, stride)) return -1;
    return inst_json_put(t, "}");
}

/**
 * Appends one preset table.
 * @param t The text.
 * @param r The reader.
 * @param name The member's name.
 * @param at The slice offset of the first preset.
 * @param count The presets.
 * @return 0 on success, -1 with errno set.
 */
static int bank_presets(InstJsonText *t, const Reader *r, const char *name, size_t at, uint32_t count)
{
    if (inst_json_put(t, ",\n\"%s\":[", name)) return -1;
    for (uint32_t i = 0; i < count; ++i) {
        if (i && inst_json_put(t, ",")) return -1;
        if (bank_hex(t, r, at + (size_t)i * INST_VOICE_PRESET_BYTES, INST_VOICE_PRESET_BYTES)) return -1;
    }
    return inst_json_put(t, "]");
}

/** What every variant of the sound bank is read with. */
typedef struct {
    const SoundTable *table;
    const Presets *presets;
    const Payloads *payloads;
} Bank;

/**
 * Appends one voice record of a variant.
 * @param t The text.
 * @param r The reader.
 * @param bank The bank.
 * @param id The sound id.
 * @param group The slice offset of the voice group.
 * @param place The record's place in the group.
 * @return 0 on success, -1 with errno set.
 */
static int bank_record(InstJsonText *t, Reader *r, const Bank *bank, uint32_t id, size_t group, uint32_t place)
{
    const uint32_t stride = get32(r, group);
    InstCueList one = {0};
    int bad = add_sound(r, bank->table, bank->presets, bank->payloads, id, group, place, &one);
    if (!bad && place) bad = inst_json_put(t, ",");
    if (!bad) bad = bank_voice(t, r, one.rows, group + 8 + (size_t)place * stride, stride);
    inst_cue_free(&one);
    return bad;
}

/**
 * Appends one variant with each of its voice records.
 * @param t The text.
 * @param r The reader.
 * @param bank The bank.
 * @param variant The slice offset of the variant.
 * @param id The sound id.
 * @param weight The variant's weight.
 * @return 0 on success, -1 with errno set.
 */
static int bank_variant(InstJsonText *t, Reader *r, const Bank *bank, size_t variant, uint32_t id, int32_t weight)
{
    const size_t head = section(r, variant, 0), group = section(r, variant, 1);
    const uint32_t records = get32(r, group + 4);
    if (r->bad || group < head || !records) return malformed();
    if (inst_json_put(t, "\n{\"id\":%u,\"weight\":%d,\"head\":", id, weight) || bank_hex(t, r, head, group - head) ||
        inst_json_put(t, ",\"voices\":["))
        return -1;
    for (uint32_t k = 0; k < records; ++k)
        if (bank_record(t, r, bank, id, group, k)) return -1;
    return inst_json_put(t, "]}");
}

/**
 * Appends every variant of the sound bank.
 * @param t The text.
 * @param r The reader.
 * @param bank The bank.
 * @param instruments The slice offset of the bank's sound section.
 * @return 0 on success, -1 with errno set.
 */
static int bank_variants(InstJsonText *t, Reader *r, const Bank *bank, size_t instruments)
{
    const size_t keys = section(r, instruments, 0), weights = section(r, instruments, 1), index = section(r, instruments, 2);
    const uint32_t n = get32(r, keys + 4);
    if (r->bad || !n) return malformed();
    if (get32(r, weights + 4) != n || get32(r, index) != n) return malformed();
    for (uint32_t i = 0; i < n; ++i) {
        const uint32_t id = get32(r, keys + 8 + 4 * (size_t)i), weight = get32(r, weights + 8 + 4 * (size_t)i);
        if (i && inst_json_put(t, ",")) return -1;
        if (bank_variant(t, r, bank, section(r, index, i), id, (int32_t)weight)) return -1;
    }
    return 0;
}

/**
 * Appends the whole sound bank.
 * @param t The text.
 * @param r The reader.
 * @param table The sound table.
 * @param payloads The payloads of the slice.
 * @return 0 on success, -1 with errno set.
 */
static int bank_document(InstJsonText *t, Reader *r, const SoundTable *table, const Payloads *payloads)
{
    const size_t instruments = section(r, table->samples_end, 0);
    Presets presets = {0};
    uint32_t distance_count = 0;
    presets.volumes = preset_table(r, instruments, 3, &presets.volume_count);
    presets.pitches = preset_table(r, instruments, 4, &presets.pitch_count);
    const size_t distances = preset_table(r, instruments, 5, &distance_count);
    if (r->bad) return malformed();
    const Bank bank = {table, &presets, payloads};
    if (inst_json_put(t, "{\"variants\":[") || bank_variants(t, r, &bank, instruments) || inst_json_put(t, "]")) return -1;
    if (bank_presets(t, r, "volume_presets", presets.volumes, presets.volume_count) ||
        bank_presets(t, r, "pitch_presets", presets.pitches, presets.pitch_count) ||
        bank_presets(t, r, "section_5_presets", distances, distance_count))
        return -1;
    return inst_json_put(t, "}\n");
}

int inst_cues_bank_build(const InstPackSlice *slice, const uint8_t *audio, const InstPayload *payloads, size_t count,
                         char **out, size_t *size)
{
    const Payloads list = {payloads, count};
    if (!slice_given(slice, audio, &list) || !out || !size) return invalid();
    Reader r = {.bytes = audio, .size = slice->size};
    SoundTable table = {0};
    InstJsonText t = {0};
    const int bad = read_sound_table(&r, slice, &table) || bank_document(&t, &r, &table, &list);
    free(table.offsets);
    if (bad) {
        free(t.bytes);
        return -1;
    }
    *out = t.bytes;
    *size = t.size;
    return 0;
}

/**
 * Builds the JSON text of the table.
 * @param cues The sound effect rows.
 * @param tracks The music rows.
 * @param out Receives a malloc'd NUL terminated text, freed by the caller.
 * @param size Receives its length without the NUL.
 * @return 0 on success, -1 with errno EINVAL for an empty list, EILSEQ for a table without a required id, ENOMEM.
 */
int inst_cues_build(const InstCueList *cues, const InstCueList *tracks, char **out, size_t *size)
{
    const bool given = cues && tracks;
    if (!given || !out || !size) return invalid();
    if (!cues->count || !tracks->count) return invalid();
    static const uint32_t required[] = INST_CUES_REQUIRED_CUES;
    bool complete = has_id(tracks, INST_CUES_REQUIRED_TRACK);
    for (size_t i = 0; i < sizeof required / sizeof required[0]; ++i) complete = complete && has_id(cues, required[i]);
    if (!complete) return malformed(); /* a table without a cue the screens play is refused, never a silent cue */
    InstJsonText t = {0};
    int bad = inst_json_put(&t, "{\"cues\":[") || put_rows(&t, true, cues) || inst_json_put(&t, "],\"tracks\":[");
    bad = bad || put_rows(&t, false, tracks) || inst_json_put(&t, "]}");
    if (bad) {
        free(t.bytes);
        errno = ENOMEM;
        return -1;
    }
    *out = t.bytes;
    *size = t.size;
    return 0;
}

/**
 * Makes one folder below the staging folder, which may already exist.
 * @param stage The staging folder.
 * @param name The folder's path below it.
 * @return 0 when the folder is there, -1 with errno set.
 */
static int make_dir(const char *stage, const char *name)
{
    char dir[4096];
    if (snprintf(dir, sizeof dir, "%s/%s", stage, name) >= (int)sizeof dir) {
        errno = ENAMETOOLONG;
        return -1;
    }
    return mkdir(dir, 0755) && errno != EEXIST ? -1 : 0;
}

/**
 * Writes data/audio/cues.json below the staging folder.
 * @param stage The staging folder.
 * @param cues The sound effect rows.
 * @param tracks The music rows.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
int inst_cues_write(const char *stage, const InstCueList *cues, const InstCueList *tracks, InstWriteFile write)
{
    char path[4096];
    char *text;
    size_t size;
    if (!stage || !write) return invalid();
    if (make_dir(stage, "data") || make_dir(stage, "data/audio")) return -1;
    if (snprintf(path, sizeof path, "%s/" INST_CUES_FILE, stage) >= (int)sizeof path || inst_cues_build(cues, tracks, &text, &size))
        return -1;
    const int result = write(path, (const uint8_t *)text, size);
    free(text);
    return result;
}
