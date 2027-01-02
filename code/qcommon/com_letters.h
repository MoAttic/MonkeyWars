/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What a font draws for a text.
 *
 * Stored text is full UTF-8 and no cartridge font holds all of it. This layer stands between the two: it turns each letter of
 * a text into code points that the font has. That is the letter itself, else its other case, since the cartridge fonts have one
 * case, else its plain letters, as É reads E and Æ reads AE, else one question mark. A letter that is built of several code
 * points, such as a flag or a family emoji, counts as one. So no text is refused and no text hides the text behind it.
 *
 * The menu fonts of the cartridges eu-x and de keep their accented capitals in the places of the small letters a to x, which are
 * named slots here. The same bytes stand in their text and in the player names on a Controller Pak.
 */
#ifndef COM_LETTERS_H
#define COM_LETTERS_H

#include <stdint.h>

#include "com_utf8.h"

/* ---- the slots ------------------------------------------------------------------------------------------------------ */

/** The first slot and the slots. */
constexpr unsigned COM_SLOT_FIRST = 'a';
constexpr size_t COM_SLOT_COUNT = 24;

/** The slot without ink that holds our own Ù in an exported font. The cartridges have no Ù. */
constexpr unsigned COM_SLOT_U_GRAVE = 'y';
constexpr uint32_t COM_U_GRAVE = 0xD9;

/**
 * Gives the letter of a slot, as its pixels show it.
 * @param slot The byte.
 * @return The code point, or 0 for a byte that is no slot.
 */
static inline uint32_t Com_SlotLetter(unsigned slot)
{
    static const uint16_t letters[COM_SLOT_COUNT] = {
        0xC7, 0xDC, 0xC9, 0xC2, 0xC4,  0xC0, /* a Ç  b Ü  c É  d Â  e Ä  f À */
        0xCA, 0xCB, 0xC8, 0xCF, 0xCE,  0xCC, /* g Ê  h Ë  i È  j Ï  k Î  l Ì */
        0xD4, 0xD6, 0xD3, 0xDB, 0xDA,  0x178, /* m Ô  n Ö  o Ó  p Û  q Ú  r Ÿ */
        0xC1, 0xCD, 0xD2, 0xDA, 0xD1,  0xBF, /* s Á  t Í  u Ò  v Ú  w Ñ  x ¿ */
    };
    return slot >= COM_SLOT_FIRST && slot < COM_SLOT_FIRST + COM_SLOT_COUNT ? letters[slot - COM_SLOT_FIRST] : 0;
}

/**
 * Finds the slot of a letter. Ú stands in two slots, and the first one is its slot.
 * @param letter The code point.
 * @return The byte, or 0 for a letter that has none.
 */
static inline unsigned Com_SlotOf(uint32_t letter)
{
    for (unsigned slot = COM_SLOT_FIRST; slot < COM_SLOT_FIRST + COM_SLOT_COUNT; ++slot)
        if (Com_SlotLetter(slot) == letter)
            return slot;
    return 0;
}

/**
 * Tells whether a code point stands in a run of them.
 * @param code The code point.
 * @param first The first of the run.
 * @param last The last of the run.
 * @return True when it does.
 */
static inline bool Com_CodeWithin(uint32_t code, uint32_t first, uint32_t last)
{
    return code >= first && code <= last;
}

/* ---- the case ------------------------------------------------------------------------------------------------------- */

/**
 * Gives the other case of a letter of ASCII or Latin 1, and of Ÿ and Œ.
 * @param letter The code point.
 * @return The other case, or the code point itself for one that has none here.
 */
static inline uint32_t Com_LetterTwin(uint32_t letter)
{
    const uint32_t capital = letter & ~0x20U;
    const bool latin = Com_CodeWithin(capital, 0xC0, 0xDE) && capital != 0xD7U;
    if (latin || Com_CodeWithin(capital, 'A', 'Z'))
        return letter ^ 0x20U;
    if (letter == 0xFFU || letter == 0x178U)
        return letter == 0xFFU ? 0x178U : 0xFFU;
    return letter == 0x152U || letter == 0x153U ? letter ^ 1U : letter;
}

/**
 * Gives the capital of a letter.
 * @param letter The code point.
 * @return The capital, or the code point itself for one that is no small letter of Com_LetterTwin.
 */
static inline uint32_t Com_LetterCapital(uint32_t letter)
{
    const bool small = Com_CodeWithin(letter, 'a', 'z') || Com_CodeWithin(letter, 0xE0, 0xFF);
    return small || letter == 0x153U ? Com_LetterTwin(letter) : letter;
}

/* ---- the plain letters ------------------------------------------------------------------------------------------------ */

/** The plain letters of one letter. */
typedef struct Com_PlainLetters {
    char text[4];
} Com_PlainLetters;

/**
 * Finds the letters of ASCII that stand for a letter.
 * @param letter The code point.
 * @return Them, or a question mark for a letter that has none. A mark that shows nothing has no letters.
 */
static inline Com_PlainLetters Com_LetterPlain(uint32_t letter)
{
    /* One plain letter for each code point of a run, and a question mark for one that has none. */
    static const char latin[] =
        " !CL?Y/S?Ca'-?R-o?23'uP.,1o'?\??\?AAAAAA?CEEEEIIIIDNOOOOOxOUUUUY?\?" /* U+00A0 */
        "aaaaaa?ceeeeiiiidnooooo/ouuuuy?yAaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGg"   /* U+00E0 */
        "GgGgHhHhIiIiIiIiIi?\?JjKkkLlLlLlLlLlNnNnNnnNnOoOoOo?\?RrRrRrSsSsSs" /* U+0120 */
        "SsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzsbBBb?\??CcDDDd?\??EFfG?\??IKkl?\?Nn?"; /* U+0160 to U+019F */
    static const char more_latin[] =
        "AaBbBbBbCcDdDdDdDdDdEeEeEeEeEeFfGgHhHhHhHhHhIiIiKkKkKkLlLlLlLlMm" /* U+1E00 */
        "MmMmNnNnNnNnOoOoOoOoPpPpRrRrRrRrSsSsSsSsSsTtTtTtTtUuUuUuUuUuVvVv" /* U+1E40 */
        "WwWwWwWwWwXxXxYyZzZzZzhtwy?\?ss?\?AaAaAaAaAaAaAaAaAaAaAaAaEeEeEeEe" /* U+1E80 */
        "EeEeEeEeIiIiOoOoOoOoOoOoOoOoOoOoOoOoUuUuUuUuUuUuUuYyYyYyYy?\??\??\?"; /* U+1EC0 to U+1EFF */
    static constexpr uint32_t LATIN = 0xA0, MORE_LATIN = 0x1E00, WIDE = 0xFF01, WIDE_LAST = 0xFF5E;
    static_assert(sizeof latin == 0x100 + 1 && sizeof more_latin == 0x100 + 1, "a run has one letter for each code point");
    /* The marks of a typed text, the letters that read as two, and the marks that show nothing. */
    static const struct {
        uint16_t first, last;
        Com_PlainLetters plain;
    } others[] = {
        {'"', '"', {"'"}},        {'<', '<', {"("}},        {'>', '>', {")"}},        {'\\', '\\', {"/"}},
        {'`', '`', {"'"}},        {'{', '{', {"("}},        {'|', '|', {"/"}},        {'}', '}', {")"}},
        {0x00AD, 0x00AD, {""}},   {0x00C6, 0x00C6, {"AE"}}, {0x00DE, 0x00DE, {"TH"}}, {0x00DF, 0x00DF, {"ss"}},
        {0x00E6, 0x00E6, {"ae"}}, {0x00FE, 0x00FE, {"th"}}, {0x0132, 0x0132, {"IJ"}}, {0x0133, 0x0133, {"ij"}},
        {0x0152, 0x0152, {"OE"}}, {0x0153, 0x0153, {"oe"}}, {0x0218, 0x0218, {"S"}},  {0x0219, 0x0219, {"s"}},
        {0x021A, 0x021A, {"T"}},  {0x021B, 0x021B, {"t"}},  {0x1E9E, 0x1E9E, {"SS"}}, {0x200B, 0x200F, {""}},
        {0x2010, 0x2015, {"-"}},  {0x2018, 0x201F, {"'"}},  {0x2022, 0x2022, {"-"}},  {0x2026, 0x2026, {"..."}},
        {0x2032, 0x2033, {"'"}},  {0x2039, 0x203A, {"'"}},  {0x2060, 0x2060, {""}},   {0x20AC, 0x20AC, {"E"}},
        {0x2122, 0x2122, {"TM"}}, {0x2212, 0x2212, {"-"}},  {0x3000, 0x3000, {" "}},  {0xFEFF, 0xFEFF, {""}},
    };
    for (size_t i = 0; i < sizeof others / sizeof others[0]; ++i)
        if (Com_CodeWithin(letter, others[i].first, others[i].last))
            return others[i].plain;
    if (letter >= LATIN && letter < LATIN + 0x100U)
        return (Com_PlainLetters){{latin[letter - LATIN]}};
    if (letter >= MORE_LATIN && letter < MORE_LATIN + 0x100U)
        return (Com_PlainLetters){{more_latin[letter - MORE_LATIN]}};
    if (letter >= WIDE && letter <= WIDE_LAST)
        return (Com_PlainLetters){{(char)(letter - WIDE + '!')}};
    return (Com_PlainLetters){"?"};
}

/* ---- the letters of a text -------------------------------------------------------------------------------------------- */

/**
 * Tells whether a code point only changes the letter before it: an accent of its own, a look or a skin color, or a tag.
 * @param code The code point.
 * @return True for such a one.
 */
static inline bool Com_LetterJoins(uint32_t code)
{
    static const uint32_t runs[][2] = {
        {0x0300, 0x036F}, {0x20D0, 0x20F0}, {0xFE00, 0xFE0F}, {0x1F3FB, 0x1F3FF}, {0xE0020, 0xE01EF}};
    for (size_t i = 0; i < sizeof runs / sizeof runs[0]; ++i)
        if (Com_CodeWithin(code, runs[i][0], runs[i][1]))
            return true;
    return false;
}

/**
 * Reads the next letter of a text, with every code point that belongs to it.
 * @param bytes The text, which may be broken.
 * @param size Its bytes, more than *at.
 * @param at The place to read, moved behind the letter.
 * @return Its first code point, or MOTECH_UTF8_BROKEN for a byte that belongs to no character.
 */
static inline uint32_t Com_LetterNext(const char *bytes, size_t size, size_t *at)
{
    static constexpr uint32_t JOINER = 0x200D, FLAG_FIRST = 0x1F1E6, FLAG_LAST = 0x1F1FF;
    const uint32_t letter = motech_utf8_next(bytes, size, at);
    bool half_flag = Com_CodeWithin(letter, FLAG_FIRST, FLAG_LAST); /* two letters of a country make one flag */
    while (*at < size) {
        size_t behind = *at;
        const uint32_t code = motech_utf8_next(bytes, size, &behind);
        const bool flag = half_flag && Com_CodeWithin(code, FLAG_FIRST, FLAG_LAST);
        if (code != JOINER && !flag && !Com_LetterJoins(code))
            break;
        half_flag = false;
        if (code == JOINER && behind < size)
            (void)motech_utf8_next(bytes, size, &behind);
        *at = behind;
    }
    return letter;
}

/**
 * Counts the bytes of the first letters of a text.
 * @param text The text.
 * @param most How many letters.
 * @return The bytes, those of the whole text when it has no more letters.
 */
static inline size_t Com_LettersFirst(const char *text, size_t most)
{
    const size_t size = strlen(text);
    size_t at = 0;
    for (size_t letter = 0; letter < most && at < size; ++letter)
        (void)Com_LetterNext(text, size, &at);
    return at;
}

/**
 * Tells whether a font has a picture for a code point.
 * @param font The font, as the caller of Com_LettersOf named it.
 * @param code The code point.
 * @return True when it has.
 */
typedef bool (*Com_FontHas)(const void *font, uint32_t code);

/** The letters of a text on their way to a font. */
typedef struct Com_Letters {
    const char *bytes;
    size_t size, at;
    Com_FontHas has;
    const void *font;
    Com_PlainLetters plain; /* the letters that stand for the last one read */
    size_t plain_at;        /* how many of them were given */
} Com_Letters;

/**
 * Starts to read the letters of a text.
 * @param bytes The text, which outlives the reading. It may be broken, as a file name can be.
 * @param size Its bytes.
 * @param has Tells what the font has.
 * @param font The font.
 * @return The reading.
 */
static inline Com_Letters Com_LettersOf(const char *bytes, size_t size, Com_FontHas has, const void *font)
{
    return (Com_Letters){.bytes = bytes, .size = size, .has = has, .font = font};
}

/**
 * Finds a letter in a font, in the case the font has.
 * @param letters The reading.
 * @param letter The letter.
 * @param code Receives the code point to draw.
 * @return False for a letter the font has in no case.
 */
static inline bool Com_LettersFind(const Com_Letters *letters, uint32_t letter, uint32_t *code)
{
    const uint32_t cases[] = {letter, Com_LetterTwin(letter)};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i)
        if (letters->has(letters->font, cases[i])) {
            *code = cases[i];
            return true;
        }
    return false;
}

/**
 * Gives the next code point to draw.
 * @param letters The reading.
 * @param code Receives a code point the font has, or a question mark.
 * @return False at the end of the text.
 */
static inline bool Com_LettersTake(Com_Letters *letters, uint32_t *code)
{
    for (;;) {
        const unsigned char plain = (unsigned char)letters->plain.text[letters->plain_at];
        if (plain != '\0') {
            ++letters->plain_at;
            if (!Com_LettersFind(letters, plain, code))
                *code = '?';
            return true;
        }
        if (letters->at >= letters->size)
            return false;
        const uint32_t letter = Com_LetterNext(letters->bytes, letters->size, &letters->at);
        if (Com_LettersFind(letters, letter, code))
            return true;
        letters->plain = Com_LetterPlain(letter);
        letters->plain_at = 0;
    }
}

#endif
