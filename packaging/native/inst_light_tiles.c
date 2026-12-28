/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The reader of inst_light_tiles.h. */
#include "packaging/native/inst_light_tiles.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    SIDE = 16,         /* texels along the longest side of a block */
    BLOCK = SIDE * SIDE,
    RUN = 14,          /* a number up to here is that many ones */
    NUMBER = RUN + 24, /* the bits that know how large a number mostly is */
    WIDEST = 22,       /* bits of the largest rest of a number */
    PLANES = 4,
    BRIGHT = PLANES - 1, /* the plane that is written first */
    GRADES = 12,
    HEAD = 4 + 4 + 64 + 5 * 4 + 4 + INST_LIGHT_PROBE * 4 + 1
};
static const double PI = 3.14159265358979323846;
static const double LEAST_OLD = 0.02; /* a wall that the cartridge left darker counts as this bright */
static const double WIDER[PLANES] = {1.6, 1.2, 1.6, 1.0}; /* the step of each plane */

/** The chance of a zero, as the mean of an estimate that learns fast and one that learns slowly. */
typedef struct {
    uint16_t fast, slow;
} Bit;

/** The stream. */
typedef struct {
    const uint8_t *at, *end;
    size_t missing; /* bytes that were asked for past the end */
    uint32_t range, code;
} Reader;

/** What the reader learned about the waves of one plane. */
typedef struct {
    Bit empty[3], last[3][NUMBER], size[4][7][NUMBER], sign;
} WaveBits;

/** What it learned about one channel of the visibility. */
typedef struct {
    Bit any, size[GRADES][NUMBER], sign;
} OpenBits;

/** A whole unpacking. */
typedef struct {
    Reader reader;
    WaveBits bits[PLANES];
    OpenBits open[INST_LIGHT_CHANNELS];
    double waves[SIDE + 1][SIDE][SIDE];
    double before[PLANES]; /* the mean of the block before */
    int emptied[PLANES];   /* how many blocks before were empty, up to 2 */
} Unpack;

/** Makes bits that know nothing yet. */
static void bits_open(Bit *bits, size_t count)
{
    for (size_t i = 0; i < count; ++i) bits[i] = (Bit){32768u, 32768u};
}

/** Gives the next byte of the stream, 0 past its end. */
static uint32_t next_byte(Reader *reader)
{
    if (reader->at < reader->end) return *reader->at++;
    ++reader->missing;
    return 0;
}

/** Reads one bit. */
static bool take(Reader *reader, Bit *bit)
{
    uint32_t chance = ((uint32_t)bit->fast + bit->slow) >> 1u;
    chance = chance < 64u ? 64u : chance > 65472u ? 65472u : chance;
    const uint32_t bound = (reader->range >> 16u) * chance;
    const bool value = reader->code >= bound;
    if (value) {
        reader->code -= bound;
        reader->range -= bound;
        bit->fast = (uint16_t)(bit->fast - (bit->fast >> 4u));
        bit->slow = (uint16_t)(bit->slow - (bit->slow >> 7u));
    } else {
        reader->range = bound;
        bit->fast = (uint16_t)(bit->fast + ((65535u - bit->fast) >> 4u));
        bit->slow = (uint16_t)(bit->slow + ((65535u - bit->slow) >> 7u));
    }
    while (reader->range < 1u << 24u) {
        reader->range <<= 8u;
        reader->code = reader->code << 8u | next_byte(reader);
    }
    return value;
}

/** Reads a bit whose two values are as likely. */
static unsigned take_even(Reader *reader)
{
    Bit even = {32768u, 32768u};
    return take(reader, &even);
}

/** Reads a whole number: up to RUN ones, and the rest as its count of bits and those. */
static unsigned take_number(Reader *reader, Bit bits[static NUMBER])
{
    unsigned value = 0, wide = 0, rest = 1;
    while (value < RUN && take(reader, &bits[value])) ++value;
    if (value < RUN) return value;
    while (wide < WIDEST && take(reader, &bits[RUN + wide])) ++wide;
    for (unsigned i = 0; i < wide; ++i) rest = rest << 1u | take_even(reader);
    return RUN + rest - 1u;
}

/* ---- The waves ---- */

/** The place of a wave in a block and how short it is. */
typedef struct {
    int place, key;
} Rank;

static int by_rank(const void *left, const void *right)
{
    const Rank *a = left, *b = right;
    return a->key != b->key ? (a->key < b->key ? -1 : 1) : a->place - b->place;
}

/** Lists the waves of a block, the longest first. */
static void scan_of(int wide, int high, int out[static BLOCK])
{
    Rank ranks[BLOCK];
    for (int i = 0; i < wide * high; ++i) ranks[i] = (Rank){i, i % wide * high + i / wide * wide};
    qsort(ranks, (size_t)(wide * high), sizeof *ranks, by_rank);
    for (int i = 0; i < wide * high; ++i) out[i] = ranks[i].place;
}

/** Tells how large the waves are that lie next to one and are read already. */
static int busy_of(const int *levels, int x, int y, int wide, int high)
{
    const int *at = levels + y * wide + x;
    int near = x + 1 < wide ? 2 * abs(at[1]) : 0;
    near += y + 1 < high ? 2 * abs(at[wide]) : 0;
    near += x + 1 < wide && y + 1 < high ? abs(at[wide + 1]) : 0;
    near += x + 2 < wide ? abs(at[2]) : 0;
    near += y + 2 < high ? abs(at[2 * wide]) : 0;
    return near > 11 ? 6 : near > 7 ? 5 : near > 4 ? 4 : near > 2 ? 3 : near;
}

/**
 * Reads the waves of a block.
 * @return False for a block without any, or whose place of the last one is out of range.
 */
static bool take_waves(Unpack *unpack, int plane, int levels[static BLOCK], int wide, int high)
{
    Reader *reader = &unpack->reader;
    WaveBits *bits = &unpack->bits[plane];
    int *emptied = &unpack->emptied[plane];
    const int count = wide * high;
    if (take(reader, &bits->empty[*emptied])) {
        *emptied = *emptied < 2 ? *emptied + 1 : 2;
        return false;
    }
    *emptied = 0;
    Bit *place = bits->last[count <= 16 ? 0 : count <= 64 ? 1 : 2];
    const unsigned bucket = take_number(reader, place);
    int last = 1;
    for (unsigned i = 0; i < bucket && last <= count; ++i)
        last = last << 1 | (int)take(reader, &place[RUN + 2 + (bucket < 9u ? bucket : 9u)]);
    if (last > count) {
        reader->missing += BLOCK; /* the stream is broken, and is refused at its end */
        return false;
    }
    int scan[BLOCK];
    scan_of(wide, high, scan);
    for (int s = last; s-- > 0;) {
        const int i = scan[s], x = i % wide, y = i / wide, band = x + y == 0 ? 0 : x + y < 3 ? 1 : x + y < 7 ? 2 : 3;
        const int size = (int)take_number(reader, bits->size[band][busy_of(levels, x, y, wide, high)]) + (s == last - 1);
        const bool below = size && (band ? take_even(reader) != 0 : take(reader, &bits->sign));
        levels[i] = below ? -size : size;
    }
    return true;
}

/** Reads one block into its plane. */
static void take_block(Unpack *unpack, int number, double *plane, int stride, int wide, int high, double step)
{
    int levels[BLOCK] = {0};
    double half[BLOCK];
    if (!take_waves(unpack, number, levels, wide, high)) {
        for (int i = 0; i < wide * high; ++i) plane[i / wide * stride + i % wide] = unpack->before[number];
        return;
    }
    const double first = levels[0] * step + unpack->before[number] * sqrt(wide * high);
    for (int i = 0; i < wide * high; ++i) {
        const int x = i % wide, v = i / wide;
        half[i] = 0.0;
        for (int u = 0; u < wide; ++u)
            half[i] += (v || u ? levels[v * wide + u] * step : first) * unpack->waves[wide][u][x];
    }
    for (int i = 0; i < wide * high; ++i) {
        const int x = i % wide, y = i / wide;
        double sum = 0.0;
        for (int v = 0; v < high; ++v) sum += half[v * wide + x] * unpack->waves[high][v][y];
        plane[y * stride + x] = sum;
    }
    unpack->before[number] = first / sqrt(wide * high);
}

/** Reads one plane of a wall. */
static void take_plane(Unpack *unpack, int number, double *plane, int wide, int high, double step)
{
    const int columns = (wide + SIDE - 1) / SIDE, rows = (high + SIDE - 1) / SIDE;
    for (int i = 0; i < rows * columns; ++i) {
        const int c = i % columns, r = i / columns, left = c * wide / columns, top = r * high / rows;
        take_block(unpack, number, plane + (size_t)top * (size_t)wide + left, wide, (c + 1) * wide / columns - left,
                   (r + 1) * high / rows - top, step * WIDER[number]);
    }
}

/**
 * Reads the light of a wall and writes its texels.
 * @param unpack The unpacking.
 * @param wall The wall.
 * @param old Its old light.
 * @param planes Room for PLANES numbers for each texel of the wall.
 * @param step Step of the waves.
 * @param width Texels in a row of the image.
 * @param light The image.
 */
static void take_wall(Unpack *unpack, const InstLightTile *wall, const float (*old)[3], double *planes, double step,
                      size_t width, uint8_t *light)
{
    const size_t size = (size_t)wall->wide * (size_t)wall->high;
    double sum = 0.0;
    for (size_t i = 0; i < size; ++i)
        for (int k = 0; k < 3; ++k) sum += (double)old[i][k] * (double)old[i][k];
    const double whole = fmax(LEAST_OLD, sqrt(sum / (3.0 * (double)size)));
    take_plane(unpack, BRIGHT, planes + BRIGHT * size, wall->wide, wall->high, step);
    for (int k = 0; k < BRIGHT; ++k) take_plane(unpack, k, planes + (size_t)k * size, wall->wide, wall->high, step);
    for (size_t i = 0; i < size; ++i) {
        const size_t x = (size_t)wall->left + i % (size_t)wall->wide, y = (size_t)wall->top + i / (size_t)wall->wide;
        for (size_t k = 0; k < 3; ++k) {
            const double value = planes[k * size + i] + planes[BRIGHT * size + i] * (double)old[i][k] / whole;
            light[3 * (y * width + x) + k] = (uint8_t)(fmin(255.0, fmax(0.0, value)) + 0.5);
        }
    }
}

/* ---- The visibility ---- */

/** Tells what a texel most likely holds, by those before it: the edge that runs through them, or their slope. */
static int guess(int west, int north, int corner)
{
    const int low = west < north ? west : north, high = west < north ? north : west;
    return corner >= high ? low : corner <= low ? high : west + north - corner;
}

/** Grades how much the texels before one differ. */
static int grade_of(int busy)
{
    static const int marks[GRADES - 1] = {0, 1, 2, 4, 6, 9, 14, 22, 36, 60, 110};
    int out = 0;
    while (out < GRADES - 1 && busy > marks[out]) ++out;
    return out;
}

/** Reads one channel of a wall. at is its first byte, and a row and a texel are that many bytes apart. */
static void take_open(Reader *reader, OpenBits *bits, uint8_t *at, int wide, int high, size_t row)
{
    if (!take(reader, &bits->any)) return;
    const size_t texel = INST_LIGHT_CHANNELS;
    for (int i = 0; i < wide * high; ++i) {
        const int x = i % wide, y = i / wide;
        uint8_t *here = at + (size_t)y * row + (size_t)x * texel;
        const int west = x ? here[-(ptrdiff_t)texel] : y ? here[-(ptrdiff_t)row] : 0, north = y ? here[-(ptrdiff_t)row] : west;
        const int corner = x && y ? here[-(ptrdiff_t)(row + texel)] : north;
        const int east = y && x + 1 < wide ? here[-(ptrdiff_t)row + (ptrdiff_t)texel] : north;
        const int busy = abs(west - corner) + abs(north - corner) + abs(east - north);
        int miss = (int)take_number(reader, bits->size[grade_of(busy)]);
        if (miss && take(reader, &bits->sign)) miss = -miss;
        *here = (uint8_t)(guess(west, north, corner) + miss);
    }
}

/* ---- The file ---- */

static uint32_t word(const uint8_t *at)
{
    return (uint32_t)at[0] | (uint32_t)at[1] << 8u | (uint32_t)at[2] << 16u | (uint32_t)at[3] << 24u;
}

static float real(const uint8_t *at)
{
    const uint32_t bits = word(at);
    float out;
    static_assert(sizeof out == sizeof bits, "a float is one word");
    memcpy(&out, &bits, sizeof out);
    return out;
}

bool inst_light_tiles_open(const uint8_t *bytes, size_t size, InstLightTiles *out)
{
    *out = (InstLightTiles){0};
    if (size < HEAD || memcmp(bytes, "MTLT", 4) != 0 || word(bytes + 4) != 1u) return false;
    memcpy(out->source, bytes + 8, 64);
    const uint8_t *at = bytes + 72, *end = bytes + size;
    float *const numbers[] = {&out->density, &out->exposure, &out->ceiling, &out->scale, &out->step};
    for (size_t i = 0; i < sizeof numbers / sizeof *numbers; ++i, at += 4) {
        *numbers[i] = real(at);
        if (!isfinite(*numbers[i]) || !(*numbers[i] > 0.0f)) return false;
    }
    out->walls = word(at);
    at += 4;
    for (size_t i = 0; i < INST_LIGHT_PROBE; ++i, at += 4) {
        out->probe[i] = real(at);
        if (!isfinite(out->probe[i]) || out->probe[i] < 0.0f) return false;
    }
    out->named_count = *at++;
    if (out->named_count > INST_LIGHT_NAMED) return false;
    for (size_t i = 0; i < out->named_count; ++i) {
        const size_t length = at < end ? *at++ : 0;
        if (!length || length >= INST_LIGHT_NAME_BYTES || (size_t)(end - at) < length + 1) return false;
        memcpy(out->named[i].name, at, length);
        at += length;
        out->named[i].channel = *at++;
        if (out->named[i].channel >= INST_LIGHT_CHANNELS) return false;
    }
    if (end - at < 4) return false;
    out->stream_size = word(at);
    out->stream = at + 4;
    return (size_t)(end - out->stream) == out->stream_size;
}

bool inst_light_tiles_unpack(const InstLightTiles *tiles, const InstLightTile *walls, size_t count,
                             const float (*(*look)(void *context, size_t wall))[3], void *context, size_t width,
                             uint8_t *light, uint8_t *open)
{
    size_t most = 1;
    for (size_t i = 0; i < count; ++i) {
        const size_t size = (size_t)walls[i].wide * (size_t)walls[i].high;
        most = size > most ? size : most;
    }
    Unpack *unpack = calloc(1, sizeof *unpack);
    double *planes = calloc(most, PLANES * sizeof *planes);
    bool good = unpack && planes;
    if (good) {
        unpack->reader = (Reader){.at = tiles->stream, .end = tiles->stream + tiles->stream_size, .range = UINT32_MAX};
        for (int i = 0; i < 5; ++i) unpack->reader.code = unpack->reader.code << 8u | next_byte(&unpack->reader);
        bits_open((Bit *)unpack->bits, sizeof unpack->bits / (sizeof(Bit)));
        bits_open((Bit *)unpack->open, sizeof unpack->open / (sizeof(Bit)));
        for (int n = 1; n <= SIDE; ++n)
            for (int u = 0; u < n; ++u)
                for (int x = 0; x < n; ++x)
                    unpack->waves[n][u][x] = sqrt((u ? 2.0 : 1.0) / n) * cos(PI * (x + 0.5) * u / n);
    }
    for (size_t i = 0; good && i < count; ++i) {
        const float (*old)[3] = look(context, i);
        good = old && !unpack->reader.missing;
        if (good) take_wall(unpack, &walls[i], old, planes, (double)tiles->step, width, light);
    }
    for (size_t i = 0; good && i < INST_LIGHT_CHANNELS * count; ++i) {
        const InstLightTile *wall = &walls[i / INST_LIGHT_CHANNELS];
        const size_t channel = i % INST_LIGHT_CHANNELS, row = width * INST_LIGHT_CHANNELS;
        uint8_t *at = open + (size_t)wall->top * row + (size_t)wall->left * INST_LIGHT_CHANNELS + channel;
        take_open(&unpack->reader, &unpack->open[channel], at, wall->wide, wall->high, row);
        good = !unpack->reader.missing;
    }
    good = good && unpack->reader.at == unpack->reader.end;
    free(planes);
    free(unpack);
    return good;
}
