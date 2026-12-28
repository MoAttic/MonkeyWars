/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The reader of inst_light_code.h. */
#include "packaging/native/inst_light_code.h"

#include <stdlib.h>
#include <string.h>

enum {
    HALF = 32768,
    FAR = 2047, /* the largest leaning */
    RUN = 14,   /* a size up to here is that many ones */
    SPEED = 6,  /* how fast the trust in a view changes */
    TRUST_MOST = 1 << 24,
    WEIGHT_MOST = 1 << 20,
    ZERO = 0, /* the places of the bits of a number */
    BELOW = 1,
    ONES = 2,
    WIDTHS = ONES + RUN,
    RESTS = 26,
    WIDEST = 9 /* bits of the largest rest of a number */
};

/* ---- The stream ---- */

/** Gives the next byte of the stream, 0 past its end. */
static uint32_t next_byte(InstLightReader *reader)
{
    if (reader->at < reader->end) return *reader->at++;
    ++reader->missing;
    return 0;
}

/** Gives the chance of a leaning: 4096 / (1 + e^(-leaning / 256)). */
static int chance_of(int leaning)
{
    static const int marks[33] = {1,    2,    3,    6,    10,   16,   27,   45,   73,   120,  194,  310,  488,  747,  1101, 1546, 2047,
                                  2549, 2994, 3348, 3607, 3785, 3901, 3975, 4022, 4050, 4068, 4079, 4085, 4089, 4092, 4093, 4094};
    if (leaning > FAR || leaning < -FAR) return leaning > 0 ? INST_LIGHT_CHANCES - 1 : 1;
    const int at = leaning + FAR + 1, part = at % 128;
    return (marks[at / 128] * (128 - part) + marks[at / 128 + 1] * part + 64) / 128;
}

/** Gives the leaning of a chance, by looking for it. */
static int leaning_of(int chance)
{
    int low = -FAR, high = FAR;
    while (low < high) {
        const int middle = low + (high - low) / 2;
        if (chance_of(middle) >= chance)
            high = middle;
        else
            low = middle + 1;
    }
    return low;
}

void inst_light_reader_open(InstLightReader *reader, const uint8_t *stream, size_t size)
{
    reader->at = stream;
    reader->end = stream + size;
    reader->missing = 0;
    if (next_byte(reader) != 0) ++reader->missing; /* the writer always starts with an empty byte */
    reader->range = UINT32_MAX;
    reader->code = 0;
    for (int i = 0; i < 4; ++i) reader->code = reader->code << 8u | next_byte(reader);
    for (int i = 0; i < INST_LIGHT_CHANCES; ++i) reader->leanings[i] = (int16_t)leaning_of(i);
}

bool inst_light_reader_done(const InstLightReader *reader) { return !reader->missing && reader->at == reader->end; }

/** Reads a bit that is set with a chance from 1 to INST_LIGHT_CHANCES - 1. */
static bool take(InstLightReader *reader, int chance)
{
    const uint32_t bound = (reader->range >> 12u) * (uint32_t)chance;
    const bool value = reader->code < bound;
    if (value) {
        reader->range = bound;
    } else {
        reader->code -= bound;
        reader->range -= bound;
    }
    while (reader->range < 1u << 24u) {
        reader->range <<= 8u;
        reader->code = reader->code << 8u | next_byte(reader);
    }
    return value;
}

/* ---- The views ---- */

bool inst_light_model_make(InstLightModel *model, const int *sizes, size_t views, size_t mixes, int most)
{
    *model = (InstLightModel){.views = views, .most = most, .trust = calloc(mixes, sizeof *model->trust)};
    bool good = model->trust != nullptr;
    for (size_t v = 0; v < views; ++v) {
        const size_t count = (size_t)sizes[v] * INST_LIGHT_PLACES;
        model->bits[v] = calloc(count, sizeof *model->bits[v]);
        good = good && model->bits[v];
        for (size_t i = 0; good && i < count; ++i) model->bits[v][i].set = HALF;
    }
    for (size_t i = 0; good && i < mixes * INST_LIGHT_PLACES * views; ++i)
        model->trust[i / views / INST_LIGHT_PLACES][i / views % INST_LIGHT_PLACES][i % views] = 2 * 65536 / (int)(views + 2);
    return good;
}

void inst_light_model_free(InstLightModel *model)
{
    for (size_t v = 0; v < INST_LIGHT_VIEWS; ++v) free(model->bits[v]);
    free(model->trust);
    *model = (InstLightModel){0};
}

static int within(int64_t value, int most)
{
    if (value > most) return most;
    return value < -most ? -most : (int)value;
}

bool inst_light_bit(InstLightReader *reader, InstLightModel *model, const int *cases, int mix, int place)
{
    InstLightBit *bits[INST_LIGHT_VIEWS];
    int leaning[INST_LIGHT_VIEWS];
    int32_t *trust = model->trust[mix][place];
    int64_t sum = 0;
    for (size_t v = 0; v < model->views; ++v) {
        bits[v] = &model->bits[v][cases[v] * INST_LIGHT_PLACES + place];
        leaning[v] = reader->leanings[bits[v]->set / 16];
        sum += (int64_t)leaning[v] * trust[v];
    }
    const int chance = chance_of(within(sum / 65536, FAR + 1));
    const bool value = take(reader, chance);
    const int miss = ((value ? INST_LIGHT_CHANCES : 0) - chance) * SPEED;
    for (size_t v = 0; v < model->views; ++v) {
        trust[v] = within(trust[v] + (int64_t)leaning[v] * miss / 16384, TRUST_MOST);
        bits[v]->set = (uint16_t)(bits[v]->set + ((value ? 65535 : 0) - bits[v]->set) / (bits[v]->seen + 2));
        if (bits[v]->seen < model->most) ++bits[v]->seen;
    }
    return value;
}

int inst_light_number(InstLightReader *reader, InstLightModel *model, const int *cases, int mix)
{
    if (!inst_light_bit(reader, model, cases, mix, ZERO)) return 0;
    const bool below = inst_light_bit(reader, model, cases, mix, BELOW);
    int size = 0;
    while (size < RUN && inst_light_bit(reader, model, cases, mix, ONES + size)) ++size;
    if (size == RUN) {
        int wide = 0, rest = 1;
        while (wide < WIDEST && inst_light_bit(reader, model, cases, mix, WIDTHS + wide)) ++wide;
        for (int i = wide; i-- > 0;) rest = 2 * rest + inst_light_bit(reader, model, cases, mix, RESTS + i);
        size += rest - 1;
    }
    return below ? -size - 1 : size + 1;
}

/* ---- The guess ---- */

int inst_light_guess(const InstLightGuess *guess, const int *taps, size_t count)
{
    int64_t sum = 0;
    for (size_t i = 0; i < count; ++i) sum += (int64_t)guess->weights[i] * taps[i];
    return (int)(sum / 4096);
}

void inst_light_learn(InstLightGuess *guess, const int *taps, size_t count, int miss, int haste)
{
    int64_t power = 64;
    for (size_t i = 0; i < count; ++i) power += (int64_t)taps[i] * taps[i];
    for (size_t i = 0; i < count; ++i)
        guess->weights[i] = within(guess->weights[i] + (int64_t)miss * taps[i] * haste / power, WEIGHT_MOST);
}

int inst_light_above(int value, const int *marks, size_t count)
{
    size_t out = 0;
    while (out < count && value > marks[out]) ++out;
    return (int)out;
}

int inst_light_side(int value)
{
    static const int marks[] = {0, 2, 6, 17};
    const int step = inst_light_above(abs(value), marks, sizeof marks / sizeof *marks);
    return value < 0 ? 4 - step : 4 + step;
}

int inst_light_grade(int size)
{
    static const int marks[] = {0, 1, 2, 4, 6, 9, 14, 22, 36, 60, 110};
    return inst_light_above(size, marks, sizeof marks / sizeof *marks);
}

int inst_light_step(int size)
{
    const int out = inst_light_grade(size);
    return out < 4 ? out : 4;
}
