/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The alphabets of the cartridge text. See inst_letters.h. */
#include "packaging/native/inst_letters.h"

#include <string.h>

#include "code/qcommon/com_letters.h"

/** The slots that the text of a language uses. */
typedef struct {
    const char *language, *slots;
    bool ends_word; /* an accent stands on the last letter of a word alone */
} Alphabet;

static const Alphabet k_alphabets[] = {{"de", "ben", false}, {"fr", "cfm", false}, {"it", "fl", true}};

/* The English lines of the German cartridge that have no small letter but e and n, and so look like German ones. */
static const char *const k_english[] = {"CReATE", "INCORReCT", "NeW", "ReTRY", "YeS", "eNTeR"};

static bool small(uint8_t c)
{
    return c >= 'a' && c <= 'z';
}

static bool capital(uint8_t c)
{
    return c >= 'A' && c <= 'Z';
}

/* Tells whether a letter of ASCII stands at a place of a line, which may be its end. */
static bool letter_at(const uint8_t *line, size_t size, size_t at)
{
    if (at >= size) return false;
    return small(line[at]) || capital(line[at]);
}

/**
 * Measures the printf conversion at a place of a line.
 * @param line The line.
 * @param size Its bytes.
 * @param at The place.
 * @return Its bytes, 0 for no conversion.
 */
static size_t conversion(const uint8_t *line, size_t size, size_t at)
{
    if (line[at] != '%') return 0;
    size_t end = at + 1;
    while (end < size && line[end] != 0 && strchr("-+#.0123456789hlz", line[end])) ++end;
    const bool percent = end < size && line[end] == '%';
    return percent || letter_at(line, size, end) ? end + 1 - at : 0;
}

/**
 * Tells whether a line is one of the English ones that look like German.
 * @param line The line.
 * @param size Its bytes.
 * @return True for such a line.
 */
static bool english(const uint8_t *line, size_t size)
{
    for (size_t i = 0; i < sizeof k_english / sizeof k_english[0]; ++i)
        if (strlen(k_english[i]) == size && !memcmp(k_english[i], line, size)) return true;
    return false;
}

/**
 * Tells whether the small letters of a line are slots.
 * @param language The language code.
 * @param line The line.
 * @param size Its bytes.
 * @return True for slot text.
 */
static bool slot_text(const char *language, const uint8_t *line, size_t size)
{
    const Alphabet *alphabet = NULL;
    for (size_t i = 0; i < sizeof k_alphabets / sizeof k_alphabets[0]; ++i)
        if (!strcmp(k_alphabets[i].language, language)) alphabet = &k_alphabets[i];
    if (!alphabet) return false;
    size_t slots = 0, capitals = 0;
    for (size_t at = 0; at < size; ++at) {
        const size_t skipped = conversion(line, size, at);
        if (skipped) {
            at += skipped - 1;
            continue;
        }
        capitals += capital(line[at]);
        if (!small(line[at])) continue;
        const bool inside = alphabet->ends_word && letter_at(line, size, at + 1);
        if (inside || !strchr(alphabet->slots, line[at])) return false;
        ++slots;
    }
    return slots > 0 && capitals >= slots && !english(line, size);
}

/**
 * Gives the letter of a byte of a line.
 * @param byte The byte.
 * @param slots Whether a small letter is a slot.
 * @return The code point.
 */
static uint32_t letter_of(uint8_t byte, bool slots)
{
    enum { CARTRIDGE_OE = 0x9c, OE = 0x153 };
    if (byte == CARTRIDGE_OE) return OE;
    return slots && small(byte) ? Com_SlotLetter(byte) : byte;
}

/**
 * Turns the first bytes of a line into UTF-8.
 * @param line The line.
 * @param size Its bytes.
 * @param end How many of them to turn.
 * @param slots Whether the line is slot text.
 * @param out Receives the text, or NULL to count its bytes.
 * @return The bytes of the text.
 */
static size_t turn(const uint8_t *line, size_t size, size_t end, bool slots, char *out)
{
    size_t length = 0, kept = 0; /* the bytes left of a conversion, which are no slots */
    for (size_t at = 0; at < end; ++at) {
        char letter[COM_UTF8_MOST];
        if (!kept) kept = conversion(line, size, at);
        const size_t bytes = Com_Utf8Put(letter_of(line[at], slots && !kept), letter);
        if (out) memcpy(out + length, letter, bytes);
        length += bytes;
        if (kept) --kept;
    }
    return length;
}

size_t inst_letters_utf8(const char *language, const uint8_t *line, size_t size, char *out, int *const places[], size_t count)
{
    const bool slots = slot_text(language, line, size);
    for (size_t i = 0; i < count; ++i)
        if (*places[i] >= 0 && (size_t)*places[i] <= size) *places[i] = (int)turn(line, size, (size_t)*places[i], slots, NULL);
    return turn(line, size, size, slots, out);
}
