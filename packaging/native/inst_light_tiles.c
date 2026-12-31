/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The reader of inst_light_tiles.h. What it looks at before a number is part of the form, down to the order. */
#include "packaging/native/inst_light_tiles.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "packaging/native/inst_light_code.h"
#include "packaging/native/inst_zip.h"

enum {
    COLOURS = INST_LIGHT_TEXEL - INST_LIGHT_CHANNELS,
    VALUES = INST_LIGHT_PROBE - 1, /* the numbers of a probe */
    SIDES = 8,                     /* the probes beside one that are read before it */
    COLOUR_MOST = 60,              /* the bits after which the views learn no slower */
    AIR_MOST = 250,
    COLOUR_HASTE = 1024, /* how fast the guesses learn */
    AIR_HASTE = 512,
    TILES_HEAD = 4 + 4 + 8 + 8 + 4 + 4 + 1,
    BUILD_BYTES = 64 + 8 + 8 + 4,
    COUNTS = 24,           /* where the counts stand in the head of the air */
    LONGEST_SIDE = 4096,   /* probes along one axis */
    MOST_PROBES = 1 << 20,
    TEXELS_MOST = 1 << 22 /* the texels of the largest image */
};

/* The colour that is read first tells most about the others, and is green. */
static const int k_order[COLOURS] = {1, 0, 2};
/* How many cases each view has. */
static const int k_colour_cases[] = {3 * 12 * 5, 3 * 12 * 12, 3 * 9 * 9 * 3, 3 * 9 * 9 * 3, 3 * 32 * 3, 3 * 9 * 9 * 9};
static const int k_open_cases[] = {INST_LIGHT_CHANNELS * 12, 9 * 9 * 9, 12 * 3 * 3, 9 * 9 * 9};
static const int k_any_cases[] = {INST_LIGHT_CHANNELS + 1};
static const int k_changed_cases[] = {16};
static const int k_change_cases[] = {INST_LIGHT_TEXEL, 9};
static const int k_mark_cases[] = {256, 64};
static const int k_air_cases[] = {VALUES * 12, VALUES * 12 * 5, VALUES * 9 * 5, 12 * 9 * 9 * 9, VALUES * 32, 12 * 12 * 12};
static const int k_air_change_cases[] = {INST_LIGHT_PROBE, 9};
#define VIEWS(cases) (sizeof(cases) / sizeof *(cases))

/** What the reader looks at before it reads a value. */
typedef struct {
    int cases[INST_LIGHT_VIEWS], mix, base; /* the value is read as what it differs from the base */
    int taps[INST_LIGHT_TAPS], from, lean;  /* the guess adds its lean, in sixteenths, to from */
    size_t tap_count;
} Look;

#define ABOVE(value, marks) inst_light_above(value, marks, VIEWS(marks))

static int clipped(int value)
{
    if (value < 0) return 0;
    return value > 255 ? 255 : value;
}

static int least_of(int a, int b) { return a < b ? a : b; }
static int most_of(int a, int b) { return a > b ? a : b; }

/** Gives the value on the slope that three neighbours make, or at the edge that runs through them. */
static int middle_of(int west, int north, int corner)
{
    const int low = least_of(west, north), high = most_of(west, north);
    if (corner >= high) return low;
    return corner <= low ? high : west + north - corner;
}

/** Rounds sixteenths to the nearest whole number. */
static int whole_of(int sixteenths) { return (sixteenths >= 0 ? sixteenths + 8 : sixteenths - 7) / 16; }

/** Asks the guess, and takes what it says as the base. */
static void ask(Look *look, const InstLightGuess *guess)
{
    look->lean = inst_light_guess(guess, look->taps, look->tap_count);
    look->base = clipped(look->from + whole_of(look->lean));
}

/* ---- The walls ---- */

/** The values beside a texel that are read before it. One that lies outside of the wall takes the value of the nearest. */
typedef struct {
    int west, north, corner, east, far_west, far_north;
} Around;

static Around around_of(const uint8_t *at, int x, int y, int wide)
{
    const ptrdiff_t row = (ptrdiff_t)wide * INST_LIGHT_TEXEL;
    Around out = {.north = y ? at[-row] : 0};
    out.west = x ? at[-INST_LIGHT_TEXEL] : out.north;
    if (!y) out.north = out.west;
    out.corner = x && y ? at[-row - INST_LIGHT_TEXEL] : out.north;
    out.east = y && x + 1 < wide ? at[-row + INST_LIGHT_TEXEL] : out.north;
    out.far_west = x > 1 ? at[-2 * INST_LIGHT_TEXEL] : out.west;
    out.far_north = y > 1 ? at[-2 * row] : out.north;
    return out;
}

static int busy_of(const Around *near)
{
    return abs(near->west - near->corner) + abs(near->north - near->corner) + abs(near->east - near->north);
}

/**
 * Looks at a colour of a texel.
 * @param look Receives what it saw.
 * @param guess The guess of the colour.
 * @param texel The texel, whose colours before this one are known.
 * @param x Column in the wall.
 * @param y Row in it.
 * @param wide Texels across.
 * @param number Which colour it is, in k_order.
 * @param seen How far the colours before it lie from their slope.
 * @param missed What was read for this colour beside the texel.
 */
static void look_at_colour(Look *look, const InstLightGuess *guess, const uint8_t *texel, int x, int y, int wide, int number,
                           const int *seen, int missed)
{
    const Around near = around_of(texel + k_order[number], x, y, wide);
    size_t count = 0;
    look->from = (near.west + near.north) / 2;
    const int own[] = {near.west, near.north, near.corner, near.east, near.far_west, near.far_north};
    for (size_t i = 0; i < sizeof own / sizeof *own; ++i) look->taps[count++] = own[i] - look->from;
    for (int before = 0; before < number; ++before) {
        const uint8_t *other = texel + k_order[before];
        const Around there = around_of(other, x, y, wide);
        const int values[] = {*other, there.west, there.north, there.corner, there.east};
        for (size_t i = 0; i < sizeof values / sizeof *values; ++i)
            look->taps[count++] = values[i] - (there.west + there.north) / 2;
    }
    look->tap_count = count;
    ask(look, guess);
    static const int rest_marks[] = {-3, 2}, missed_marks[] = {1, 8}, busy_marks[] = {3, 14}, mix_marks[] = {1, 4, 9, 22, 60};
    const int busy = busy_of(&near), base = look->base;
    const int first = number ? seen[0] : 0;
    const int second = number > 1 ? seen[1] : 0;
    const int moved = number > 1 ? (first + second) / 2 : first;
    const int slope = clipped(middle_of(near.west, near.north, near.corner) + moved);
    const int part = ABOVE(look->lean - 16 * (base - look->from), rest_marks);
    look->cases[0] = (number * 12 + inst_light_grade(busy)) * 5 + inst_light_step(abs(first));
    look->cases[1] = (number * 12 + inst_light_grade(missed)) * 12 + inst_light_grade(abs(first) + abs(second));
    look->cases[2] = ((number * 9 + inst_light_side(near.west - base)) * 9 + inst_light_side(near.north - base)) * 3 + part;
    look->cases[3] = ((number * 9 + inst_light_side(first)) * 9 + inst_light_side(second)) * 3 + ABOVE(missed, missed_marks);
    look->cases[4] = (number * 32 + base / 8) * 3 + ABOVE(busy, busy_marks);
    look->cases[5] = ((number * 9 + inst_light_side(slope - base)) * 9 + inst_light_side(near.east - base)) * 9 +
                     inst_light_side(near.corner - base);
    look->mix = number * 6 + ABOVE(busy, mix_marks);
}

/** Tells nothing, some and all of the visibility apart. */
static int band_of(int value) { return (value > 0) + (value == 255); }

/** Looks at the visibility of a texel in one channel. */
static void look_at_open(Look *look, const uint8_t *at, int x, int y, int wide, int channel, int missed)
{
    const Around near = around_of(at, x, y, wide);
    const int base = middle_of(near.west, near.north, near.corner);
    look->base = base;
    look->cases[0] = channel * 12 + inst_light_grade(busy_of(&near));
    look->cases[1] = (inst_light_side(near.west - base) * 9 + inst_light_side(near.north - base)) * 9 + inst_light_side(near.east - base);
    look->cases[2] = (inst_light_grade(missed) * 3 + band_of(near.west)) * 3 + band_of(near.north);
    look->cases[3] = (inst_light_side(near.far_west - base) * 9 + inst_light_side(near.far_north - base)) * 9 +
                     inst_light_side(near.corner - base);
    look->mix = band_of(base);
}

/** A whole unpacking. */
typedef struct {
    InstLightReader reader;
    InstLightModel colour, open, any, changed, change;
    InstLightGuess guesses[COLOURS];
} Unpack;

static void unpack_free(Unpack *unpack)
{
    if (!unpack) return;
    inst_light_model_free(&unpack->colour);
    inst_light_model_free(&unpack->open);
    inst_light_model_free(&unpack->any);
    inst_light_model_free(&unpack->changed);
    inst_light_model_free(&unpack->change);
    free(unpack);
}

static Unpack *unpack_open(const uint8_t *stream, size_t size)
{
    Unpack *out = calloc(1, sizeof *out);
    if (!out) return nullptr;
    inst_light_reader_open(&out->reader, stream, size);
    const bool colour = inst_light_model_make(&out->colour, k_colour_cases, VIEWS(k_colour_cases), (size_t)COLOURS * 6, COLOUR_MOST);
    const bool open = inst_light_model_make(&out->open, k_open_cases, VIEWS(k_open_cases), 3, COLOUR_MOST);
    const bool any = inst_light_model_make(&out->any, k_any_cases, VIEWS(k_any_cases), 1, COLOUR_MOST);
    const bool changed = inst_light_model_make(&out->changed, k_changed_cases, VIEWS(k_changed_cases), 1, AIR_MOST);
    const bool change = inst_light_model_make(&out->change, k_change_cases, VIEWS(k_change_cases), 1, COLOUR_MOST);
    for (size_t c = 0; c < COLOURS; ++c) {
        static const int32_t first[] = {49152, 49152, -32768};
        memcpy(out->guesses[c].weights, first, sizeof first);
        out->guesses[c].weights[6] = c ? 65536 : 0;
    }
    const bool walls = colour && open && any, changes = changed && change;
    if (walls && changes) return out;
    unpack_free(out);
    return nullptr;
}

/** Gives what was read beside a texel for one of its values, without its side. */
static int missed_beside(const int16_t *missed, int x, int y, int wide)
{
    int out = 0;
    if (x) out += abs(missed[-INST_LIGHT_TEXEL]);
    if (y) out += abs(missed[-(ptrdiff_t)wide * INST_LIGHT_TEXEL]);
    return out;
}

/** Reads a wall of the first build. missed has a number for each byte of texels. */
static void take_wall(Unpack *unpack, uint8_t *texels, int16_t *missed, const int size[static 2])
{
    const int wide = size[0], count = size[0] * size[1];
    Look look = {0};
    for (int i = 0; i < count; ++i) {
        uint8_t *texel = texels + (size_t)i * INST_LIGHT_TEXEL;
        const int x = i % wide, y = i / wide;
        int seen[COLOURS];
        for (int c = 0; c < COLOURS; ++c) {
            const int k = k_order[c];
            int16_t *mine = missed + (size_t)i * INST_LIGHT_TEXEL + k;
            look_at_colour(&look, &unpack->guesses[c], texel, x, y, wide, c, seen, missed_beside(mine, x, y, wide));
            *mine = (int16_t)inst_light_number(&unpack->reader, &unpack->colour, look.cases, look.mix);
            texel[k] = (uint8_t)(look.base + *mine);
            inst_light_learn(&unpack->guesses[c], look.taps, look.tap_count, 16 * (texel[k] - look.from) - look.lean, COLOUR_HASTE);
            const Around near = around_of(texel + k, x, y, wide);
            seen[c] = texel[k] - middle_of(near.west, near.north, near.corner);
        }
    }
    for (int c = 0; c < INST_LIGHT_CHANNELS; ++c) {
        if (!inst_light_bit(&unpack->reader, &unpack->any, &c, 0, 0)) continue; /* the channel is black */
        for (int i = 0; i < count; ++i) {
            const size_t at = (size_t)i * INST_LIGHT_TEXEL + COLOURS + (size_t)c;
            look_at_open(&look, texels + at, i % wide, i / wide, wide, c, missed_beside(missed + at, i % wide, i / wide, wide));
            missed[at] = (int16_t)inst_light_number(&unpack->reader, &unpack->open, look.cases, look.mix);
            texels[at] = (uint8_t)(look.base + missed[at]);
        }
    }
}

/** Reads what differs in a row of bytes, and changes them when the build is the wanted one. */
static void take_change(InstLightReader *reader, InstLightModel *model, uint8_t *bytes, int count, bool wanted)
{
    int last = 0;
    for (int k = 0; k < count; ++k) {
        const int cases[] = {k, inst_light_side(last)};
        last = inst_light_number(reader, model, cases, 0);
        if (wanted) bytes[k] = (uint8_t)(bytes[k] + last);
    }
}

/** Reads what a build has other than the first. differs has a mark for each texel of the wall. */
static void take_wall_change(Unpack *unpack, uint8_t *texels, bool *differs, const int size[static 2], bool wanted)
{
    static const int whole = INST_LIGHT_CHANNELS; /* the case of a wall as a whole, beside those of the channels */
    const size_t wide = (size_t)size[0], count = wide * (size_t)size[1];
    if (!inst_light_bit(&unpack->reader, &unpack->any, &whole, 0, 0)) return;
    for (size_t i = 0; i < count; ++i) {
        const size_t x = i % wide, y = i / wide;
        const bool west = x && differs[i - 1], north = y && differs[i - wide];
        const bool corner = x && y && differs[i - wide - 1], east = y && x + 1 < wide && differs[i - wide + 1];
        const int beside = west | north << 1 | corner << 2 | east << 3;
        differs[i] = inst_light_bit(&unpack->reader, &unpack->changed, &beside, 0, 0);
        if (differs[i]) take_change(&unpack->reader, &unpack->change, texels + i * INST_LIGHT_TEXEL, INST_LIGHT_TEXEL, wanted);
    }
}

/** Gives the texels of all walls, or 0 when they fit no image. */
static size_t texels_of(const int (*walls)[2], size_t count)
{
    size_t out = 0;
    for (size_t i = 0; i < count; ++i) {
        for (size_t k = 0; k < 2; ++k)
            if (walls[i][k] <= 0 || walls[i][k] > TEXELS_MOST) return 0;
        out += (size_t)walls[i][0] * (size_t)walls[i][1];
        if (out > TEXELS_MOST) return 0;
    }
    return out;
}

uint8_t *inst_light_tiles_unpack(const InstLightTiles *tiles, const int (*walls)[2], size_t count, size_t build)
{
    const size_t texels = texels_of(walls, count);
    if (!texels || build >= tiles->build_count) return nullptr;
    Unpack *unpack = unpack_open(tiles->stream, tiles->stream_size);
    uint8_t *out = calloc(texels, INST_LIGHT_TEXEL);
    int16_t *missed = calloc(texels, INST_LIGHT_TEXEL * sizeof *missed);
    bool *differs = calloc(texels, sizeof *differs);
    const bool room = out && missed && differs;
    bool good = unpack && room;
    for (size_t b = 0; b <= build; ++b)
        for (size_t i = 0, at = 0; good && i < count; at += (size_t)walls[i][0] * (size_t)walls[i][1], ++i) {
            if (b)
                take_wall_change(unpack, out + at * INST_LIGHT_TEXEL, differs, walls[i], b == build);
            else
                take_wall(unpack, out + at * INST_LIGHT_TEXEL, missed + at * INST_LIGHT_TEXEL, walls[i]);
            good = !unpack->reader.missing;
        }
    if (good && build + 1 == tiles->build_count) good = inst_light_reader_done(&unpack->reader);
    good = good && inst_zip_crc32(out, texels * INST_LIGHT_TEXEL) == tiles->builds[build].check;
    unpack_free(unpack);
    free(missed);
    free(differs);
    if (good) return out;
    free(out);
    return nullptr;
}

/* ---- The air ---- */

/** The probes beside one that are read before it, as how far back each lies, and which of them are open. */
typedef struct {
    ptrdiff_t back[SIDES];
    int open, far;
} Beside;

static Beside beside_of(const uint8_t *probe, size_t number, const size_t count[static 3])
{
    static const int steps[SIDES][3] = {{-1, 0, 0}, {0, -1, 0}, {0, 0, -1}, {-1, -1, 0}, {-1, 0, -1}, {0, -1, -1}, {1, -1, 0}, {1, 0, -1}};
    const size_t place[3] = {number % count[0], number / count[0] % count[1], number / count[0] / count[1]};
    const ptrdiff_t along[3] = {1, (ptrdiff_t)count[0], (ptrdiff_t)(count[0] * count[1])};
    Beside out = {0};
    for (int s = 0; s < SIDES; ++s) {
        bool inside = true;
        for (int k = 0; k < 3; ++k) {
            if (steps[s][k] < 0) inside = inside && place[k] > 0;
            if (steps[s][k] > 0) inside = inside && place[k] + 1 < count[k];
            out.back[s] += steps[s][k] * along[k];
        }
        out.open |= (inside && probe[out.back[s] * INST_LIGHT_PROBE]) << s;
    }
    for (int k = 0; k < 3; ++k) out.far |= (place[k] > 1 && probe[-2 * along[k] * INST_LIGHT_PROBE]) << k;
    out.far |= (out.open & 7) << 3;
    return out;
}

/** What the reader knows of a probe at work. */
typedef struct {
    int above[VALUES]; /* how much each value lies above the mean of those beside it */
    int recent;        /* how much was missed of late, in quarters */
} Kept;

/** What the probes beside one tell about one of its numbers. */
typedef struct {
    int from;   /* their mean, where the guess starts */
    int spread; /* how far the nearest ones lie apart */
    int around; /* how much was missed in them */
} Neighbourhood;

static Neighbourhood neighbourhood_of(const uint8_t *values, const int16_t *missed, const Beside *beside, int v)
{
    int sum = 0, near = 0, least = 255, most = 0, around = 0;
    for (int s = 0; s < 3; ++s) {
        const bool open = beside->open >> s & 1;
        const int value = open ? values[beside->back[s] * INST_LIGHT_PROBE + v] : 0;
        sum += value;
        near += open;
        least = open ? least_of(value, least) : least;
        most = most_of(value, most);
        around += open ? abs(missed[beside->back[s] * VALUES + v]) : 2;
    }
    const int spread = near > 1 ? most - least : 6;
    for (int s = 3; !(beside->open & 7) && s < SIDES; ++s) {
        sum += beside->open >> s & 1 ? values[beside->back[s] * INST_LIGHT_PROBE + v] : 0;
        near += beside->open >> s & 1;
    }
    int from = v ? values[v - 1] : 0;
    if (near) from = (2 * sum + near) / (2 * near);
    return (Neighbourhood){.from = from, .spread = spread, .around = around};
}

/** Fills the taps of the guess of one number, from the values beside it and before it. */
static void air_taps(Look *look, const uint8_t *values, const Beside *beside, const Kept *kept, int v)
{
    size_t count = 0;
    for (int s = 0; s < SIDES; ++s)
        look->taps[count++] = beside->open >> s & 1 ? values[beside->back[s] * INST_LIGHT_PROBE + v] - look->from : 0;
    const int k = v % 3, inside = v % (VALUES / 2);
    look->taps[count++] = k ? kept->above[v - 1] : 0;
    look->taps[count++] = k > 1 ? kept->above[v - 2] : 0;
    for (int back = 3; back < VALUES / 2; back += 3) look->taps[count++] = inside >= back ? kept->above[v - back] : 0;
    look->tap_count = count;
}

/** Looks at one number of a probe. values and missed point at its first number. */
static void look_at_air(Look *look, const InstLightGuess *guess, const uint8_t *values, const int16_t *missed, const Beside *beside,
                        const Kept *kept, int v)
{
    const Neighbourhood by = neighbourhood_of(values, missed, beside, v);
    look->from = by.from;
    air_taps(look, values, beside, kept, v);
    ask(look, guess);
    const int k = v % 3, spread = by.spread, around = by.around;
    static const int rest_marks[] = {-5, -2, 1, 4};
    const int part = ABOVE(look->lean - 16 * (look->base - look->from), rest_marks);
    const int before = k ? abs(missed[v - 1]) : 0;
    const int face = v >= 3 ? abs(missed[v - 3]) : 0;
    const int first = inst_light_side(k ? kept->above[v - 1] : 0);
    const int second = inst_light_side(k > 1 ? kept->above[v - 2] : 0);
    const int other = inst_light_side(v >= 3 ? kept->above[v - 3] : 0);
    look->cases[0] = v * 12 + inst_light_grade(spread);
    look->cases[1] = (v * 12 + inst_light_grade(around)) * 5 + inst_light_step(before);
    look->cases[2] = (v * 9 + inst_light_side(look->from - look->base)) * 5 + part;
    look->cases[3] = ((v / 3 * 9 + first) * 9 + second) * 9 + other;
    look->cases[4] = v * 32 + look->base / 8;
    look->cases[5] = (inst_light_grade(kept->recent / 4) * 12 + inst_light_grade(around)) * 12 + inst_light_grade(face + before);
    look->mix = v;
}

/** Reads the probes of the first build. */
static bool take_air(InstLightReader *reader, uint8_t *probes, const size_t count[static 3])
{
    const size_t all = count[0] * count[1] * count[2];
    InstLightModel marks = {0}, model = {0};
    int16_t *missed = calloc(all, VALUES * sizeof *missed);
    InstLightGuess guesses[VALUES] = {0};
    for (size_t i = 0; i < (size_t)3 * VALUES; ++i) guesses[i / 3].weights[i % 3] = 65536 / 3;
    const bool marked = inst_light_model_make(&marks, k_mark_cases, VIEWS(k_mark_cases), 1, AIR_MOST);
    const bool made = inst_light_model_make(&model, k_air_cases, VIEWS(k_air_cases), VALUES, AIR_MOST);
    const bool good = made && marked && missed;
    Look look = {0};
    for (size_t i = 0; good && i < all && !reader->missing; ++i) {
        uint8_t *probe = probes + i * INST_LIGHT_PROBE;
        const Beside beside = beside_of(probe, i, count);
        *probe = inst_light_bit(reader, &marks, (const int[]){beside.open, beside.far}, 0, 0);
        Kept kept = {0};
        for (int v = 0; *probe && v < VALUES; ++v) {
            int16_t *mine = missed + i * VALUES;
            look_at_air(&look, &guesses[v], probe + 1, mine, &beside, &kept, v);
            mine[v] = (int16_t)inst_light_number(reader, &model, look.cases, look.mix);
            probe[1 + v] = (uint8_t)(look.base + mine[v]);
            inst_light_learn(&guesses[v], look.taps, look.tap_count, 16 * (probe[1 + v] - look.from) - look.lean, AIR_HASTE);
            kept.above[v] = probe[1 + v] - look.from;
            kept.recent += 4 * abs(mine[v]) - kept.recent / 4;
        }
    }
    inst_light_model_free(&marks);
    inst_light_model_free(&model);
    free(missed);
    return good && !reader->missing;
}

/** Reads the changes of the other builds up to the wanted one. */
static bool take_air_changes(InstLightReader *reader, uint8_t *probes, const size_t count[static 3], size_t build)
{
    const size_t row = count[0], layer = count[0] * count[1], all = layer * count[2];
    InstLightModel changed = {0}, change = {0};
    bool *differs = calloc(all, sizeof *differs);
    const bool marked = inst_light_model_make(&changed, k_changed_cases, VIEWS(k_changed_cases), 1, AIR_MOST);
    const bool made = inst_light_model_make(&change, k_air_change_cases, VIEWS(k_air_change_cases), 1, COLOUR_MOST);
    const bool good = made && marked && differs;
    for (size_t b = 1; good && b <= build; ++b)
        for (size_t i = 0; i < all && !reader->missing; ++i) {
            const bool west = i % row && differs[i - 1], north = i % layer >= row && differs[i - row], below = i >= layer && differs[i - layer];
            const int beside = west | north << 1 | below << 2;
            differs[i] = inst_light_bit(reader, &changed, &beside, 0, 0);
            if (differs[i]) take_change(reader, &change, probes + i * INST_LIGHT_PROBE, INST_LIGHT_PROBE, b == build);
        }
    inst_light_model_free(&changed);
    inst_light_model_free(&change);
    free(differs);
    return good && !reader->missing;
}

uint8_t *inst_light_air_unpack(const InstLightAir *air, size_t build)
{
    if (build >= air->build_count) return nullptr;
    InstLightReader *reader = calloc(1, sizeof *reader);
    uint8_t *out = calloc(air->probe_count, INST_LIGHT_PROBE);
    bool good = reader && out;
    if (good) {
        inst_light_reader_open(reader, air->stream, air->stream_size);
        good = take_air(reader, out, air->along);
    }
    if (good && build) good = take_air_changes(reader, out, air->along, build);
    if (good && build + 1 == air->build_count) good = inst_light_reader_done(reader);
    good = good && inst_zip_crc32(out, air->probe_count * INST_LIGHT_PROBE) == air->builds[build].check;
    free(reader);
    if (good) return out;
    free(out);
    return nullptr;
}

/* ---- The heads ---- */

static uint32_t word(const uint8_t *at)
{
    return (uint32_t)at[0] | (uint32_t)at[1] << 8u | (uint32_t)at[2] << 16u | (uint32_t)at[3] << 24u;
}

/** Reads a double, and tells whether it is above 0. */
static bool real(const uint8_t *at, double *out)
{
    const uint64_t bits = (uint64_t)word(at) | (uint64_t)word(at + 4) << 32u;
    static_assert(sizeof *out == sizeof bits, "a double is two words");
    memcpy(out, &bits, sizeof *out);
    return isfinite(*out) && *out > 0.0;
}

/** Tells whether a file starts with a name and the version 1. */
static bool is_named(const uint8_t *bytes, size_t size, size_t least, const char *name)
{
    return size >= least && memcmp(bytes, name, 4) == 0 && word(bytes + 4) == 1u;
}

/** Finds the stream, which ends the file. */
static bool stream_at(const uint8_t *at, const uint8_t *end, const uint8_t **stream, size_t *size)
{
    if (end - at < 4) return false;
    *size = word(at);
    *stream = at + 4;
    return (size_t)(end - *stream) == *size;
}

/** Reads the named lights. Gives the place after them, or nullptr when they are broken. */
static const uint8_t *read_names(const uint8_t *at, const uint8_t *end, InstLightTiles *out)
{
    out->named_count = *at++;
    if (out->named_count > INST_LIGHT_NAMED) return nullptr;
    for (size_t i = 0; i < out->named_count; ++i) {
        const size_t length = at < end ? *at++ : 0;
        const bool named = length && length < INST_LIGHT_NAME_BYTES;
        if (!named || (size_t)(end - at) < length + 1) return nullptr;
        memcpy(out->named[i].name, at, length);
        at += length;
        out->named[i].channel = *at++;
        if (out->named[i].channel >= INST_LIGHT_CHANNELS) return nullptr;
    }
    return at;
}

/** Reads the builds. Gives the place after them, or nullptr when they are broken. */
static const uint8_t *read_builds(const uint8_t *at, const uint8_t *end, InstLightTiles *out)
{
    out->build_count = at < end ? *at++ : 0;
    const bool counted = out->build_count && out->build_count <= INST_LIGHT_BUILDS;
    if (!counted || (size_t)(end - at) < out->build_count * BUILD_BYTES) return nullptr;
    for (size_t i = 0; i < out->build_count; ++i, at += BUILD_BYTES) {
        memcpy(out->builds[i].source, at, 64);
        if (!real(at + 64, &out->builds[i].exposure) || !real(at + 72, &out->builds[i].scale)) return nullptr;
        out->builds[i].check = word(at + 80);
    }
    return at;
}

bool inst_light_tiles_open(const uint8_t *bytes, size_t size, InstLightTiles *out)
{
    *out = (InstLightTiles){0};
    if (!is_named(bytes, size, TILES_HEAD, "MTLT")) return false;
    if (!real(bytes + 8, &out->density) || !real(bytes + 16, &out->ceiling)) return false;
    out->rows = word(bytes + 24);
    out->walls = word(bytes + 28);
    const uint8_t *at = bytes + 32, *end = bytes + size;
    at = read_names(at, end, out);
    if (at) at = read_builds(at, end, out);
    return at && stream_at(at, end, &out->stream, &out->stream_size);
}

bool inst_light_air_open(const uint8_t *bytes, size_t size, InstLightAir *out)
{
    *out = (InstLightAir){0};
    if (!is_named(bytes, size, 9, "MTLA")) return false;
    const uint8_t *at = bytes + 9, *end = bytes + size;
    out->build_count = bytes[8];
    const bool counted = out->build_count && out->build_count <= INST_LIGHT_BUILDS;
    if (!counted || (size_t)(end - at) < out->build_count * (INST_LIGHT_AIR_HEAD + 4)) return false;
    for (size_t i = 0; i < out->build_count; ++i, at += INST_LIGHT_AIR_HEAD + 4) {
        memcpy(out->builds[i].head, at, INST_LIGHT_AIR_HEAD);
        out->builds[i].check = word(at + INST_LIGHT_AIR_HEAD);
        if (memcmp(out->builds[i].head + COUNTS, out->builds[0].head + COUNTS, 12) != 0) return false;
    }
    out->probe_count = 1;
    for (size_t k = 0; k < 3; ++k) {
        out->along[k] = word(out->builds[0].head + COUNTS + 4 * k);
        if (!out->along[k] || out->along[k] > LONGEST_SIDE) return false;
        out->probe_count *= out->along[k];
        if (out->probe_count > MOST_PROBES) return false;
    }
    return stream_at(at, end, &out->stream, &out->stream_size);
}
