/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "det.h"

#include <malloc.h>
#include <string.h>

#include "motech/status.h"

static int poison = -1; /* the fill byte, -1 while nothing is poisoned */
/* blocks filled so far, volatile because the compiler takes malloc to change no variable */
static volatile size_t filled;

void *real_malloc(size_t size) __asm__("__real_malloc");
void *real_realloc(void *block, size_t size) __asm__("__real_realloc");
void real_free(void *block) __asm__("__real_free");
void *poisoned_malloc(size_t size) __asm__("__wrap_malloc");
void *poisoned_realloc(void *block, size_t size) __asm__("__wrap_realloc");
void poisoned_free(void *block) __asm__("__wrap_free");

void *poisoned_malloc(size_t size) {
    void *block = real_malloc(size);
    if (block && poison >= 0) {
        memset(block, poison, malloc_usable_size(block));
        filled++;
    }
    return block;
}

void *poisoned_realloc(void *block, size_t size) {
    const size_t old = block ? malloc_usable_size(block) : 0;
    unsigned char *grown = real_realloc(block, size);
    if (grown && poison >= 0) {
        const size_t now = malloc_usable_size(grown);
        if (now > old)
            memset(grown + old, poison, now - old);
    }
    return grown;
}

void poisoned_free(void *block) {
    if (block && poison >= 0)
        memset(block, poison, malloc_usable_size(block));
    real_free(block);
}

/** Leaves the poison byte on the stack the next call will use. */
[[gnu::noinline]] static void poison_stack(void) {
    volatile unsigned char area[32768];
    for (size_t i = 0; i < sizeof area; i++)
        area[i] = (unsigned char)poison;
}

void det_digest(uint64_t *hash, const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; i++)
        *hash = (*hash ^ bytes[i]) * 0x100000001b3u;
}

uint64_t det_poisoned(DetScenario scenario, const void *arg) {
    static const int fills[2] = {0xa5, 0x5a};
    uint64_t heard[2];
    for (size_t i = 0; i < 2; i++) {
        poison = fills[i];
        /* the linker did send the allocator here: a run that poisons nothing proves nothing */
        const size_t before = filled;
        void *volatile block = malloc(64);
        CHECK(block && filled > before);
        free(block);
        poison_stack();
        heard[i] = scenario(arg);
    }
    poison = -1;
    CHECK(heard[0] == heard[1]);
    return heard[0];
}

int det_fold(uint64_t *hash, const int16_t *out, size_t frames) {
    det_digest(hash, out, frames * 2 * sizeof out[0]);
    int peak = 0;
    for (size_t i = 0; i < frames * 2; i++) {
        const int magnitude = abs(out[i]);
        peak = magnitude > peak ? magnitude : peak;
    }
    return peak;
}

void det_dirty(int16_t *out, size_t frames) {
    memset(out, poison < 0 ? 0 : poison, frames * 2 * sizeof out[0]);
}

int det_render(S_Mixer *mixer, uint64_t *hash, size_t frames, size_t block) {
    static int16_t out[4096 * 2];
    CHECK(block > 0 && block <= 4096);
    int peak = 0;
    while (frames > 0) {
        const size_t n = frames < block ? frames : block;
        det_dirty(out, n);
        CHECK(S_MixerMix(mixer, out, n) == (int)n);
        const int loudest = det_fold(hash, out, n);
        peak = loudest > peak ? loudest : peak;
        frames -= n;
    }
    return peak;
}

void det_sound(DetSound *sound, uint32_t seed, uint32_t channels, uint32_t rate) {
    const size_t count = sizeof sound->samples / sizeof sound->samples[0];
    uint32_t noise = seed * 2654435761u + 1u;
    for (size_t i = 0; i < count; i++) {
        noise = noise * 1664525u + 1013904223u;
        const int32_t saw = (int32_t)(((uint32_t)i * (97u + seed * 13u)) % 16000u) - 8000;
        sound->samples[i] = (int16_t)(saw + (int32_t)(noise >> 20u) - 2048);
    }
    sound->pcm = (MoTechPcm){.samples = sound->samples,
                             .frames = count / channels,
                             .channels = channels,
                             .sample_rate = rate};
}

MoTechCvar det_cvar(float value) {
    return (MoTechCvar){.name = "det", .string = "", .reset = "", .value = value};
}

static void put32le(uint8_t *p, uint32_t v) {
    for (unsigned i = 0; i < 4; i++)
        p[i] = (uint8_t)(v >> (8u * i));
}

size_t det_wav(uint8_t *out, const int16_t *samples, size_t count, uint32_t rate) {
    const uint32_t bytes = (uint32_t)(count * 2);
    const uint8_t head[44] = {'R', 'I', 'F', 'F', 0, 0, 0,  0, 'W', 'A', 'V', 'E', 'f', 'm',
                              't', ' ', 16,  0,   0, 0, 1,  0, 1,   0,   0,   0,   0,   0,
                              0,   0,   0,   0,   2, 0, 16, 0, 'd', 'a', 't', 'a'};
    memcpy(out, head, sizeof head);
    put32le(out + 4, 36 + bytes);
    put32le(out + 24, rate);
    put32le(out + 28, rate * 2);
    put32le(out + 40, bytes);
    for (size_t i = 0; i < count; i++) {
        out[44 + i * 2] = (uint8_t)(uint16_t)samples[i];
        out[45 + i * 2] = (uint8_t)((uint16_t)samples[i] >> 8u);
    }
    return 44 + bytes;
}

void det_bank_wave(int16_t samples[DET_BANK_FRAMES], uint32_t id) {
    const size_t period = (size_t)16 << (id % 3u);
    for (size_t i = 0; i < DET_BANK_FRAMES; i++) {
        const int32_t phase = (int32_t)(i % period);
        samples[i] = (int16_t)(phase * 24000 / (int32_t)period - 12000);
    }
}

static int load_sample(void *user, uint32_t id, int16_t **pcm, size_t *frames, uint32_t *rate) {
    (void)user;
    int16_t *data = malloc(DET_BANK_FRAMES * sizeof *data);
    if (!data)
        return MOTECH_ERR_NOMEM;
    det_bank_wave(data, id);
    *pcm = data;
    *frames = DET_BANK_FRAMES;
    *rate = DET_RATE;
    return MOTECH_OK;
}

void det_bank_file(uint8_t file[DET_BANK_BYTES]) {
    memset(file, 0, DET_BANK_BYTES);
    static const uint8_t tag[4] = {'M', 'W', 'I', 'B'};
    memcpy(file, tag, sizeof tag);
    put32le(file + 4, 3);
    put32le(file + 8, 2);
    put32le(file + 12, 3);
    static const uint32_t instruments[3] = {0, 1, 0xffff};
    for (size_t i = 0; i < 3; i++) {
        uint8_t *r = file + 16 + i * 48;
        put32le(r, instruments[i]);
        put32le(r + 4, (uint32_t)i);
        r[9] = 127;
        r[11] = 127;
        r[12] = 60;
        r[14] = 64;
        r[15] = 127;
        put32le(r + 16, 2000);
        put32le(r + 20, i == 1 ? 40000u : 0xffffffffu);
        put32le(r + 24, 20000);
        r[28] = 127;
        r[29] = i == 1 ? 60 : 127;
        if (i < 2) {
            put32le(r + 36, DET_BANK_FRAMES);
            put32le(r + 40, 0xffffffffu);
        }
        r[44] = 127;
        r[45] = 64;
        r[46] = 200;
    }
}

S_MidiBank *det_bank(void) {
    uint8_t file[DET_BANK_BYTES];
    det_bank_file(file);
    S_MidiBank *bank = nullptr;
    CHECK(S_MidiBankLoad(file, sizeof file, load_sample, nullptr, &bank) == MOTECH_OK);
    return bank;
}

static void put(DetSmf *smf, const uint8_t *bytes, size_t count) {
    CHECK(smf->size + count <= sizeof smf->data);
    memcpy(smf->data + smf->size, bytes, count);
    smf->size += count;
}

static void put_delta(DetSmf *smf, uint32_t tick) {
    CHECK(tick >= smf->tick && tick - smf->tick < 0x200000u);
    const uint32_t delta = tick - smf->tick;
    smf->tick = tick;
    const uint8_t bytes[3] = {(uint8_t)(0x80u | (delta >> 14u)),
                              (uint8_t)(0x80u | ((delta >> 7u) & 0x7fu)), (uint8_t)(delta & 0x7fu)};
    const size_t skip = delta >= 0x4000u ? 0 : (delta >= 0x80u ? 1 : 2);
    put(smf, bytes + skip, 3 - skip);
}

void det_smf_begin(DetSmf *smf, uint16_t tracks) {
    *smf = (DetSmf){0};
    const uint8_t head[14] = {
        'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 1, (uint8_t)(tracks >> 8u), (uint8_t)tracks, 0, 96};
    put(smf, head, sizeof head);
}

void det_smf_track(DetSmf *smf) {
    static const uint8_t head[8] = {'M', 'T', 'r', 'k', 0, 0, 0, 0};
    put(smf, head, sizeof head);
    smf->track_start = smf->size;
    smf->tick = 0;
}

void det_smf_message(DetSmf *smf, uint32_t tick, uint8_t status, uint8_t a, uint8_t b) {
    put_delta(smf, tick);
    const uint8_t bytes[3] = {status, a, b};
    put(smf, bytes, (status & 0xf0u) == 0xc0 || (status & 0xf0u) == 0xd0 ? 2 : 3);
}

void det_smf_note(DetSmf *smf, uint32_t tick, uint8_t channel, uint8_t key, uint8_t velocity,
                  uint32_t length) {
    det_smf_message(smf, tick, (uint8_t)(0x90u | channel), key, velocity);
    det_smf_message(smf, tick + length, (uint8_t)(0x80u | channel), key, 0);
}

void det_smf_tempo(DetSmf *smf, uint32_t tick, uint32_t microseconds) {
    put_delta(smf, tick);
    const uint8_t bytes[6] = {0xff,
                              0x51,
                              3,
                              (uint8_t)(microseconds >> 16u),
                              (uint8_t)(microseconds >> 8u),
                              (uint8_t)microseconds};
    put(smf, bytes, sizeof bytes);
}

void det_smf_loop(DetSmf *smf, uint32_t tick, uint32_t target, uint8_t repeats) {
    put_delta(smf, tick);
    const uint8_t bytes[15] = {0xff,
                               0x7f,
                               12,
                               'M',
                               'W',
                               'S',
                               'Q',
                               0x2d,
                               0,
                               repeats,
                               (uint8_t)(target >> 24u),
                               (uint8_t)(target >> 16u),
                               (uint8_t)(target >> 8u),
                               (uint8_t)target,
                               0};
    put(smf, bytes, sizeof bytes);
}

void det_smf_end(DetSmf *smf, uint32_t tick) {
    put_delta(smf, tick);
    static const uint8_t end[3] = {0xff, 0x2f, 0};
    put(smf, end, sizeof end);
    const size_t length = smf->size - smf->track_start;
    for (unsigned i = 0; i < 4; i++)
        smf->data[smf->track_start - 1 - i] = (uint8_t)(length >> (8u * i));
}

S_MidiSong *det_smf_song(const DetSmf *smf, const S_MidiBank *bank) {
    S_MidiSong *song = nullptr;
    CHECK(S_MidiParse(smf->data, smf->size, &song) == MOTECH_OK);
    S_MidiSongSetBank(song, bank);
    return song;
}
