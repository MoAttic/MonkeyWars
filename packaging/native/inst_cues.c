/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The audio cue table of inst_cues.h. */
#include "packaging/native/inst_cues.h"

#include "packaging/native/inst_midi.h"

#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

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
    if (!list || !path || strlen(path) >= sizeof list->rows->path || strpbrk(path, "\"\\") || !isfinite(gain) || gain < 0.0f) {
        errno = EINVAL;
        return -1;
    }
    for (const char *c = path; *c; ++c)
        if ((unsigned char)*c < 0x20) {
            errno = EINVAL;
            return -1;
        }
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
 * Appends one array of rows to the text.
 * @param text The text, grown here.
 * @param size The text length so far.
 * @param capacity The text capacity so far.
 * @param name The array name.
 * @param cues True for the sound effect rows, false for the music rows.
 * @param list The rows.
 * @return 0 on success, -1 when memory is gone.
 */
static int append_rows(char **text, size_t *size, size_t *capacity, const char *name, bool cues, const InstCueList *list)
{
    for (size_t i = 0; i <= list->count; ++i) {
        char piece[512];
        int n;
        if (i == 0) n = snprintf(piece, sizeof piece, "%s\"%s\":[", (*text)[*size - 1] == '{' ? "" : ",", name);
        else {
            const InstCue *r = &list->rows[i - 1];
            char gain[48];
            gain_text(gain, r->gain);
            char rest[192];
            if (cues)
                snprintf(rest, sizeof rest,
                         "\"loop_start\":%u,\"loop_end\":%u,\"cents\":%d,\"swing_base\":%d,\"swing_reach\":%d,\"falloff\":%d",
                         r->loop_start, r->loop_end, r->cents, r->swing_base, r->swing_reach, r->falloff);
            else snprintf(rest, sizeof rest, "\"fade_ms\":%u", r->fade_ms);
            const char *separator = i > 1 ? "," : "";
            n = snprintf(piece, sizeof piece, "%s{\"id\":%u,\"path\":\"%s\",\"gain\":%s,\"loop\":%s,%s}", separator,
                         r->id, r->path, gain, r->loop ? "true" : "false", rest);
        }
        if (n < 0 || (size_t)n >= sizeof piece) return -1;
        if (*size + (size_t)n + 4 > *capacity) {
            size_t grown = *capacity ? 2 * *capacity : 4096;
            while (grown < *size + (size_t)n + 4) grown *= 2;
            char *bigger = realloc(*text, grown);
            if (!bigger) return -1;
            *text = bigger;
            *capacity = grown;
        }
        memcpy(*text + *size, piece, (size_t)n + 1);
        *size += (size_t)n;
    }
    memcpy(*text + *size, "]", 2);
    ++*size;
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
 * Reads the sound table.
 * @param r The reader.
 * @param slice The audio slice.
 * @param table Receives the table, its offsets freed by the caller.
 * @return 0 on success, -1 with errno EILSEQ or ENOMEM.
 */
static int read_sound_table(Reader *r, const InstPackSlice *slice, SoundTable *table)
{
    const uint32_t control = get32(r, 0), samples = get32(r, 8), bank = get32(r, 12);
    if (r->bad || get32(r, 4) != samples || get32(r, 16) != bank || control < slice->offset + 24 || control >= samples ||
        samples >= bank || bank - slice->offset > slice->size) {
        errno = EILSEQ;
        return -1;
    }
    *table = (SoundTable){.container = control - slice->offset, .samples = samples - slice->offset,
                          .samples_end = bank - slice->offset};
    /* the sound player's font: bank 0 of the second file of the container */
    const size_t c = table->container;
    const uint32_t files = get32(r, c);
    const size_t file = c + (get32(r, c + 12) & OFFSET_MASK);
    const size_t bank_record = c + (get32(r, file + 4) & OFFSET_MASK);
    const size_t instrument = c + (get32(r, bank_record + 12) & OFFSET_MASK);
    const uint32_t banks = get16(r, file + 2), instruments = get16(r, bank_record), n = get16(r, instrument + 14);
    if (r->bad || files < 2 || !banks || !instruments || !n || n > 4096 || file >= table->samples ||
        bank_record >= table->samples || instrument >= table->samples) {
        errno = EILSEQ;
        return -1;
    }
    table->offsets = malloc(n * sizeof *table->offsets);
    if (!table->offsets) return -1;
    for (uint32_t i = 0; i < n; ++i) table->offsets[i] = get32(r, instrument + 16 + 4 * (size_t)i) & OFFSET_MASK;
    if (r->bad) {
        errno = EILSEQ;
        return -1;
    }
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

int inst_cue_voice(const uint8_t *record, const uint8_t *volume_presets, uint32_t volume_count,
                   const uint8_t *pitch_presets, uint32_t pitch_count, unsigned sound_volume, InstCue *cue)
{
    enum { CURVE_STEPS = 90, FLAT_FLAG = 0x800 };
    const uint32_t flags = (uint32_t)record[6] << 8 | record[7];
    const int32_t volume_preset = s16(record + 8), pitch_preset = s16(record + 10);
    if ((volume_preset != -1 && (volume_preset < 0 || (uint32_t)volume_preset >= volume_count)) ||
        (pitch_preset != -1 && (pitch_preset < 0 || (uint32_t)pitch_preset >= pitch_count)) || sound_volume > 127) {
        errno = EILSEQ;
        return -1;
    }
    const float step = volume_preset == -1 ? (float)(int8_t)record[15]
                                           : high_float(volume_presets + INST_VOICE_PRESET_BYTES * (size_t)volume_preset);
    const float cents = pitch_preset == -1 ? (float)s16(record + 16)
                                           : high_float(pitch_presets + INST_VOICE_PRESET_BYTES * (size_t)pitch_preset);
    if (!(fabsf(step) <= (float)CURVE_STEPS) || !(fabsf(cents) <= 32767.0f)) {
        errno = EILSEQ;
        return -1;
    }
    /* Audio_InitializeVoicePool: the level falls with the fifth power over ninety steps, from 32000 of 32767 */
    const float closeness = (float)(CURVE_STEPS - abs((int)step)) / (float)CURVE_STEPS;
    const float level = truncf(closeness * closeness * closeness * closeness * closeness * 32000.0f) / 32767.0f;
    const float volume = level * (float)sound_volume / 127.0f;
    const uint32_t kind = flags >> 14;
    cue->gain = volume * volume;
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
    if (percent > 100 || !(fabsf(seconds) <= 600.0f)) {
        errno = EILSEQ;
        return -1;
    }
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

/**
 * Adds the row of one voice record of a sound id.
 * @param r The reader.
 * @param table The sound table.
 * @param presets The voice presets.
 * @param payloads The payloads of the slice.
 * @param count How many.
 * @param id The sound id.
 * @param group The voice group of the variant.
 * @param place The record's place in the group.
 * @param cues Receives the row.
 * @return 0 on success, -1 with errno EILSEQ or ENOMEM.
 */
static int add_sound(Reader *r, const SoundTable *table, const Presets *presets, const InstPayload *payloads, size_t count,
                     uint32_t id, size_t group, uint32_t place, InstCueList *cues)
{
    const uint32_t stride = get32(r, group), records = get32(r, group + 4);
    const size_t record = group + 8 + (size_t)place * stride;
    const uint32_t number = get16(r, record);
    (void)get16(r, record + INST_VOICE_RECORD_BYTES - 2);
    if (r->bad || place >= records || stride < INST_VOICE_RECORD_BYTES || number >= table->count || !table->offsets[number]) {
        errno = EILSEQ;
        return -1;
    }
    const size_t sound = table->container + table->offsets[number];
    const size_t wave = table->container + (get32(r, sound + 8) & OFFSET_MASK);
    const uint32_t base = get32(r, wave), length = get32(r, wave + 4), type = get8(r, wave + 8);
    const uint32_t loop = get32(r, wave + 12) & OFFSET_MASK;
    const uint32_t repeats = loop ? get32(r, table->container + loop + 8) : 0;
    const uint32_t loop_start = repeats ? get32(r, table->container + loop) : 0;
    const uint32_t loop_end = repeats ? get32(r, table->container + loop + 4) : 0;
    const size_t start = table->samples + base;
    if (r->bad || sound >= table->samples || wave >= table->samples || type != 0 || !length || length % 9 ||
        (repeats && (loop_start >= loop_end || loop_end > length / 9 * 16)) ||
        base > table->samples_end - table->samples || length > table->samples_end - table->samples - base ||
        !payload_at(payloads, count, start, "adpcm")) {
        errno = EILSEQ;
        return -1;
    }
    InstCue voice = {0};
    if (inst_cue_voice(r->bytes + record, r->bytes + presets->volumes, presets->volume_count, r->bytes + presets->pitches,
                       presets->pitch_count, get8(r, sound + 13), &voice))
        return -1;
    char path[96];
    if (inst_cues_sample_path(path, sizeof path, start) || inst_cue_add(cues, id, path, voice.gain, repeats != 0)) return -1;
    InstCue *row = &cues->rows[cues->count - 1];
    row->loop_start = loop_start;
    row->loop_end = loop_end;
    row->cents = voice.cents;
    row->swing_base = voice.swing_base;
    row->swing_reach = voice.swing_reach;
    row->falloff = voice.falloff;
    row->source = start;
    return 0;
}

/**
 * Reads the sound ids of the bank into the cue rows.
 * @param r The reader.
 * @param table The sound table.
 * @param bank The slice offset of the sound bank.
 * @param payloads The payloads of the slice.
 * @param count How many.
 * @param cues Receives one row for each id.
 * @return 0 on success, -1 with errno EILSEQ or ENOMEM.
 */
static int read_sounds(Reader *r, const SoundTable *table, size_t bank, const InstPayload *payloads, size_t count,
                       InstCueList *cues)
{
    const size_t instruments = section(r, bank, 0);
    const size_t keys = section(r, instruments, 0), weights = section(r, instruments, 1), index = section(r, instruments, 2);
    const uint32_t n = get32(r, keys + 4);
    Presets presets = {0};
    presets.volumes = preset_table(r, instruments, 3, &presets.volume_count);
    presets.pitches = preset_table(r, instruments, 4, &presets.pitch_count);
    /* the keys lie in the slice: a count past them would walk billions of zero words */
    if (r->bad || !n || n > (r->size - keys - 8) / 4 || get32(r, weights + 4) != n || get32(r, index) != n) {
        errno = EILSEQ;
        return -1;
    }
    for (uint32_t first = 0; first < n;) {
        const uint32_t id = get32(r, keys + 8 + 4 * (size_t)first);
        uint32_t last = first, best = first;
        int32_t heaviest = -1;
        while (last + 1 < n && get32(r, keys + 8 + 4 * (size_t)(last + 1)) == id) ++last;
        for (uint32_t i = first; i <= last; ++i) {
            const int32_t weight = (int32_t)get32(r, weights + 8 + 4 * (size_t)i);
            if (weight < 0) r->bad = true;
            if (weight > heaviest) {
                heaviest = weight;
                best = i;
            }
        }
        if (r->bad || id >= SOUND_KEY_LIMIT || (cues->count && id <= cues->rows[cues->count - 1].id)) {
            errno = EILSEQ;
            return -1;
        }
        const size_t variant = section(r, index, best);
        if (add_sound(r, table, &presets, payloads, count, id, section(r, variant, 1), 0, cues)) return -1;
        first = last + 1;
    }
    return 0;
}

/**
 * Reads the song keys of the bank into the track rows.
 * @param r The reader.
 * @param bank The slice offset of the sound bank.
 * @param payloads The payloads of the slice.
 * @param count How many.
 * @param tracks Receives one row for each song.
 * @return 0 on success, -1 with errno EILSEQ or ENOMEM.
 */
static int read_songs(Reader *r, size_t bank, const InstPayload *payloads, size_t count, InstCueList *tracks)
{
    const size_t songs = section(r, bank, 1);
    const size_t keys = section(r, songs, 0), index = section(r, songs, 1);
    const uint32_t n = get32(r, keys + 4);
    if (r->bad || !n || get32(r, index) != 2 * (size_t)n) {
        errno = EILSEQ;
        return -1;
    }
    for (uint32_t i = 0; i < n; ++i) {
        const uint32_t id = get32(r, keys + 8 + 4 * (size_t)i);
        const size_t header = section(r, index, 2 * i);
        const InstPayload *song = r->bad ? nullptr : payload_at(payloads, count, header, "sequence");
        if (!song || song->size <= INST_SONG_HEADER_BYTES || song->size > r->size - header ||
            (tracks->count && id <= tracks->rows[tracks->count - 1].id)) {
            errno = EILSEQ;
            return -1;
        }
        InstCue words = {0};
        const int loops = inst_midi_loops(r->bytes + header + INST_SONG_HEADER_BYTES, song->size - INST_SONG_HEADER_BYTES);
        if (loops < 0) {
            errno = EILSEQ;
            return -1;
        }
        char path[96];
        if (inst_cue_song(r->bytes + header, &words) || inst_cues_track_path(path, sizeof path, id) ||
            inst_cue_add(tracks, id, path, words.gain, loops != 0))
            return -1;
        tracks->rows[tracks->count - 1].fade_ms = words.fade_ms;
        tracks->rows[tracks->count - 1].source = header;
    }
    return 0;
}

int inst_cues_decode(const InstPackSlice *slice, const uint8_t *audio, const InstPayload *payloads, size_t count,
                     InstCueList *cues, InstCueList *tracks)
{
    if (!slice || !audio || !payloads || !count || !cues || !tracks || cues->count || tracks->count) {
        errno = EINVAL;
        return -1;
    }
    Reader r = {.bytes = audio, .size = slice->size};
    SoundTable table = {0};
    int result = read_sound_table(&r, slice, &table);
    if (!result) {
        const size_t bank = table.samples_end;
        result = read_sounds(&r, &table, bank, payloads, count, cues) || read_songs(&r, bank, payloads, count, tracks) ? -1 : 0;
    }
    free(table.offsets);
    return result;
}

/** A growing text. */
typedef struct {
    char *bytes;
    size_t size, capacity;
} BankText;

/**
 * Appends formatted text.
 * @param t The text.
 * @param format The text to add, 511 bytes at most.
 * @return 0 on success, -1 with errno ENOMEM or EOVERFLOW.
 */
[[gnu::format(printf, 2, 3)]] static int bank_put(BankText *t, const char *format, ...)
{
    char piece[512];
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(piece, sizeof piece, format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= sizeof piece) {
        errno = EOVERFLOW;
        return -1;
    }
    if (t->size + (size_t)n + 1 > t->capacity) {
        const size_t capacity = t->capacity ? 2 * t->capacity : (size_t)1 << 14;
        char *grown = realloc(t->bytes, capacity);
        if (!grown) return -1;
        t->bytes = grown;
        t->capacity = capacity;
    }
    memcpy(t->bytes + t->size, piece, (size_t)n + 1);
    t->size += (size_t)n;
    return 0;
}

/**
 * Appends cartridge bytes as a JSON string of hex digits.
 * @param t The text.
 * @param r The reader.
 * @param at The slice offset.
 * @param size The bytes.
 * @return 0 on success, -1 with errno set.
 */
static int bank_hex(BankText *t, Reader *r, size_t at, size_t size)
{
    if (at > r->size || size > r->size - at) {
        errno = EILSEQ;
        return -1;
    }
    if (bank_put(t, "\"")) return -1;
    for (size_t i = 0; i < size; ++i)
        if (bank_put(t, "%02x", r->bytes[at + i])) return -1;
    return bank_put(t, "\"");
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
static int bank_voice(BankText *t, Reader *r, const InstCue *row, size_t at, size_t stride)
{
    char gain[48];
    gain_text(gain, row->gain);
    const char *loop = row->loop ? "true" : "false";
    return bank_put(t, "{\"sound\":%u,\"path\":\"%s\",\"gain\":%s,\"loop\":%s,\"loop_start\":%u,\"loop_end\":%u,", get16(r, at),
                    row->path, gain, loop, row->loop_start, row->loop_end) ||
                   bank_put(t, "\"cents\":%d,\"swing_base\":%d,\"swing_reach\":%d,\"falloff\":%d,\"record\":", row->cents,
                            row->swing_base, row->swing_reach, row->falloff) ||
                   bank_hex(t, r, at, stride) || bank_put(t, "}")
               ? -1
               : 0;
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
static int bank_presets(BankText *t, Reader *r, const char *name, size_t at, uint32_t count)
{
    if (bank_put(t, ",\n\"%s\":[", name)) return -1;
    for (uint32_t i = 0; i < count; ++i)
        if ((i && bank_put(t, ",")) || bank_hex(t, r, at + (size_t)i * INST_VOICE_PRESET_BYTES, INST_VOICE_PRESET_BYTES))
            return -1;
    return bank_put(t, "]");
}

/**
 * Appends every variant of the sound bank.
 * @param t The text.
 * @param r The reader.
 * @param table The sound table.
 * @param instruments The slice offset of the bank's sound section.
 * @param presets The voice presets.
 * @param payloads The payloads of the slice.
 * @param count How many.
 * @return 0 on success, -1 with errno set.
 */
static int bank_variants(BankText *t, Reader *r, const SoundTable *table, size_t instruments, const Presets *presets,
                         const InstPayload *payloads, size_t count)
{
    const size_t keys = section(r, instruments, 0), weights = section(r, instruments, 1), index = section(r, instruments, 2);
    const uint32_t n = get32(r, keys + 4);
    if (r->bad || !n || get32(r, weights + 4) != n || get32(r, index) != n) {
        errno = EILSEQ;
        return -1;
    }
    for (uint32_t i = 0; i < n; ++i) {
        const uint32_t id = get32(r, keys + 8 + 4 * (size_t)i), weight = get32(r, weights + 8 + 4 * (size_t)i);
        const size_t variant = section(r, index, i), head = section(r, variant, 0), group = section(r, variant, 1);
        const uint32_t stride = get32(r, group), records = get32(r, group + 4);
        if (r->bad || group < head || !records) {
            errno = EILSEQ;
            return -1;
        }
        if (bank_put(t, "%s\n{\"id\":%u,\"weight\":%d,\"head\":", i ? "," : "", id, (int32_t)weight) ||
            bank_hex(t, r, head, group - head) || bank_put(t, ",\"voices\":["))
            return -1;
        for (uint32_t k = 0; k < records; ++k) {
            InstCueList one = {0};
            const int bad = add_sound(r, table, presets, payloads, count, id, group, k, &one) || (k && bank_put(t, ",")) ||
                            bank_voice(t, r, one.rows, group + 8 + (size_t)k * stride, stride);
            inst_cue_free(&one);
            if (bad) return -1;
        }
        if (bank_put(t, "]}")) return -1;
    }
    return 0;
}

int inst_cues_bank_build(const InstPackSlice *slice, const uint8_t *audio, const InstPayload *payloads, size_t count,
                         char **out, size_t *size)
{
    if (!slice || !audio || !payloads || !count || !out || !size) {
        errno = EINVAL;
        return -1;
    }
    Reader r = {.bytes = audio, .size = slice->size};
    SoundTable table = {0};
    BankText t = {0};
    if (read_sound_table(&r, slice, &table)) {
        free(table.offsets);
        return -1;
    }
    const size_t instruments = section(&r, table.samples_end, 0);
    Presets presets = {0};
    uint32_t distance_count = 0;
    presets.volumes = preset_table(&r, instruments, 3, &presets.volume_count);
    presets.pitches = preset_table(&r, instruments, 4, &presets.pitch_count);
    const size_t distances = preset_table(&r, instruments, 5, &distance_count);
    int bad = r.bad ? -1 : 0;
    if (bad) errno = EILSEQ;
    bad = bad || bank_put(&t, "{\"variants\":[") || bank_variants(&t, &r, &table, instruments, &presets, payloads, count) ||
          bank_put(&t, "]") || bank_presets(&t, &r, "volume_presets", presets.volumes, presets.volume_count) ||
          bank_presets(&t, &r, "pitch_presets", presets.pitches, presets.pitch_count) ||
          bank_presets(&t, &r, "section_5_presets", distances, distance_count) || bank_put(&t, "}\n");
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
    char *text = nullptr;
    size_t length = 0, capacity = 0;
    if (!cues || !tracks || !out || !size || !cues->count || !tracks->count) {
        errno = EINVAL;
        return -1;
    }
    static const uint32_t required[] = INST_CUES_REQUIRED_CUES;
    bool complete = has_id(tracks, INST_CUES_REQUIRED_TRACK);
    for (size_t i = 0; i < sizeof required / sizeof required[0]; ++i) complete = complete && has_id(cues, required[i]);
    if (!complete) {
        errno = EILSEQ; /* a table without a cue the screens play is refused, never a silent cue */
        return -1;
    }
    /* the opening brace, then the two arrays, then the closing brace */
    capacity = 4096;
    text = malloc(capacity);
    if (!text) return -1;
    text[length++] = '{';
    text[length] = 0;
    if (append_rows(&text, &length, &capacity, "cues", true, cues) ||
        append_rows(&text, &length, &capacity, "tracks", false, tracks)) {
        free(text);
        errno = ENOMEM;
        return -1;
    }
    if (length + 2 > capacity) {
        char *bigger = realloc(text, length + 2);
        if (!bigger) {
            free(text);
            errno = ENOMEM;
            return -1;
        }
        text = bigger;
    }
    text[length++] = '}';
    text[length] = 0;
    *out = text;
    *size = length;
    return 0;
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
    char dir[4096], path[4096];
    char *text;
    size_t size;
    if (!stage || !write) {
        errno = EINVAL;
        return -1;
    }
    if (snprintf(dir, sizeof dir, "%s/data", stage) >= (int)sizeof dir) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if (mkdir(dir, 0755) && errno != EEXIST) return -1;
    if (snprintf(dir, sizeof dir, "%s/data/audio", stage) >= (int)sizeof dir) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if ((mkdir(dir, 0755) && errno != EEXIST) || snprintf(path, sizeof path, "%s/" INST_CUES_FILE, stage) >= (int)sizeof path ||
        inst_cues_build(cues, tracks, &text, &size))
        return -1;
    const int result = write(path, (const uint8_t *)text, size);
    free(text);
    return result;
}
