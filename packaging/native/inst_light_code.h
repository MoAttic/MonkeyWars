/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_LIGHT_CODE_H
#define INST_LIGHT_CODE_H
/**
 * @module The reader of the number stream in a tracked light file (inst_light_tiles.h). A bit is guessed from several views, such as how
 * much the texels beside one differ. Each view remembers how often the bit was set under it, and the reader learns how far to trust each
 * view. The writer learned the same way, so every number here is part of the form. It works on whole numbers alone, so every machine
 * reads the same.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    INST_LIGHT_PLACES = 40, /* the bits of one number that are told apart */
    INST_LIGHT_VIEWS = 6,   /* the most views of one model */
    INST_LIGHT_TAPS = 16,   /* the most numbers that a guess is made of */
    INST_LIGHT_CHANCES = 4096
};

/** The stream. */
typedef struct {
    const uint8_t *at, *end;
    size_t missing; /* bytes that were asked for past the end */
    uint32_t range, code;
    int16_t leanings[INST_LIGHT_CHANCES]; /* the leaning of each chance */
} InstLightReader;

/** How often a bit was set, of 65536, and how many bits that comes from. */
typedef struct {
    uint16_t set, seen;
} InstLightBit;

/** The views of one kind of number. */
typedef struct {
    InstLightBit *bits[INST_LIGHT_VIEWS];
    size_t views;
    int most; /* the bits after which a view learns no slower */
    int32_t (*trust)[INST_LIGHT_PLACES][INST_LIGHT_VIEWS];
} InstLightModel;

/** A guess that learns: a weighed sum of the numbers beside a value. 65536 is one. */
typedef struct {
    int32_t weights[INST_LIGHT_TAPS];
} InstLightGuess;

/** Starts to read a stream, which must outlive the reader. */
void inst_light_reader_open(InstLightReader *reader, const uint8_t *stream, size_t size);

/** Tells whether the stream ended where the reader stands. */
bool inst_light_reader_done(const InstLightReader *reader);

/**
 * Makes a model that knows nothing yet.
 * @param model Receives it, released with inst_light_model_free, also after a failure.
 * @param sizes How many cases each view has.
 * @param views The number of views.
 * @param mixes How many sets of trust it keeps.
 * @param most The bits after which a view learns no slower.
 * @return False when memory is gone.
 */
bool inst_light_model_make(InstLightModel *model, const int *sizes, size_t views, size_t mixes, int most);

/** Releases a model. */
void inst_light_model_free(InstLightModel *model);

/**
 * Reads one bit.
 * @param reader The stream.
 * @param model The model.
 * @param cases The case of each view, each below the size of its view.
 * @param mix The set of trust.
 * @param place Which bit of a number it is, 0 for one that stands alone.
 * @return The bit.
 */
bool inst_light_bit(InstLightReader *reader, InstLightModel *model, const int *cases, int mix, int place);

/** Reads a number. A whole stream holds those from -255 to 255, and a broken one gives no other than about four times that. */
int inst_light_number(InstLightReader *reader, InstLightModel *model, const int *cases, int mix);

/** Gives the sum of a guess in sixteenths. */
int inst_light_guess(const InstLightGuess *guess, const int *taps, size_t count);

/**
 * Learns from a value that is known now.
 * @param guess The guess.
 * @param taps The numbers that it was made of.
 * @param count Their number.
 * @param miss How much the sum was too small, in sixteenths.
 * @param haste Larger for a guess that learns faster.
 */
void inst_light_learn(InstLightGuess *guess, const int *taps, size_t count, int miss, int haste);

/** Counts the marks, which only grow, that a value lies above. */
int inst_light_above(int value, const int *marks, size_t count);
/** Gives a number as one of 9 cases, with 4 for none and those below it for less than none. */
int inst_light_side(int value);
/** Gives a size as one of 12 cases. */
int inst_light_grade(int size);
/** Gives a size as one of 5 cases. */
int inst_light_step(int size);
#endif
