/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What a font draws for a text: its glyph, the other case, the plain letter or one question mark, and the slots of the cartridge. */
#include "qcommon/com_letters.h"

#include "test_check.h"

/** A font of the capitals, digits and marks of ASCII. */
static bool american(const void *font, uint32_t code)
{
    (void)font;
    return code >= ' ' && code <= '`';
}

/** The same with the accented capitals of the slots. */
static bool european(const void *font, uint32_t code)
{
    return american(font, code) || (code > 0x7F && Com_SlotOf(code) != 0);
}

/** A font with nothing at all. */
static bool empty(const void *font, uint32_t code)
{
    (void)font;
    (void)code;
    return false;
}

/** Checks what a font draws for a text. */
static void draws(Com_FontHas has, const char *text, const char *want)
{
    char out[256];
    size_t length = 0;
    Com_Letters letters = Com_LettersOf(text, strlen(text), has, nullptr);
    for (uint32_t code = 0; Com_LettersTake(&letters, &code);) {
        Test_Check(length + COM_UTF8_MOST < sizeof out && (has(nullptr, code) || code == '?'), "only what the font has");
        length += Com_Utf8Put(code, out + length);
    }
    out[length] = '\0';
    if (strcmp(out, want) != 0)
        (void)fprintf(stderr, "\"%s\" draws \"%s\", not \"%s\"\n", text, out, want);
    Test_Check(!strcmp(out, want), "the text draws as it should");
}

/** The signed off choice: a plain letter, and a question mark for a letter without one. */
static void a_missing_letter_is_plain_or_a_question_mark(void)
{
    draws(american, "ŁÓDŹ", "LODZ");
    draws(european, "ŁÓDŹ", "LÓDZ");
    draws(american, "CAFÉ", "CAFE");
    draws(european, "CAFÉ", "CAFÉ");
    draws(european, "café", "CAFÉ");
    draws(european, "PIÙ", "PIU");
    draws(american, "Æon Œuvre Straße Þor", "AEON OEUVRE STRASSE THOR");
    draws(american, "“It’s – fine…”", "'IT'S - FINE...'");
    draws(american, "中文", "??");
    draws(american, "ＡＢＣ　１", "ABC 1");
    draws(american, "Nguyễn Ș", "NGUYEN S");
    draws(american, "", "");
    draws(empty, "Aé", "??");
}

/** A letter of several code points is one letter. */
static void joined_codes_are_one_letter(void)
{
    draws(american, "A🦖B", "A?B");
    draws(american, "👨‍👩‍👧‍👦!", "?!");        /* a family of four, joined */
    draws(american, "👍🏽👍", "??");       /* a thumb with a skin color and one without */
    draws(american, "🇨🇦🇫🇷", "??");       /* two flags of two letters each */
    draws(american, "❤️", "?");           /* a heart with the look of an emoji */
    draws(american, "1️⃣", "1");           /* a key with a digit */
    draws(american, "E\xCC\x81T", "ET"); /* an accent of its own */
    draws(american, "A\u200BB\u00ADC\uFEFF", "ABC");
}

/** A broken byte and a control character are one question mark each. */
static void broken_text_still_draws(void)
{
    draws(american, "A\xFF\x42", "A?B");
    draws(american, "\xC3", "?");
    draws(american, "A\x01\nB", "A??B");
}

/** Each slot has the letter of its pixels, and the letter finds the slot. */
static void slots_name_their_letters(void)
{
    static const char want[] = "ÇÜÉÂÄÀÊËÈÏÎÌÔÖÓÛÚŸÁÍÒÚÑ¿";
    size_t at = 0;
    for (unsigned slot = 'a'; slot <= 'x'; ++slot) {
        const uint32_t letter = motech_utf8_next(want, sizeof want - 1, &at);
        Test_Check(Com_SlotLetter(slot) == letter, "o is Ó, u is Ò, and q and v are Ú");
        Test_Check(Com_SlotOf(letter) == (slot == 'v' ? 'q' : slot), "a letter has one slot");
    }
    Test_Check(at == sizeof want - 1 && Com_SlotLetter('y') == 0 && Com_SlotLetter('z') == 0 && Com_SlotLetter('A') == 0 &&
                   Com_SlotLetter(0) == 0 && Com_SlotLetter(~0U) == 0,
               "no other byte is a slot");
    Test_Check(Com_SlotOf(COM_U_GRAVE) == 0 && Com_SlotOf('A') == 0 && Com_SlotOf(0) == 0, "no cartridge has an Ù");
}

/** The other case goes there and back, and the signs between the letters have none. */
static void cases_go_both_ways(void)
{
    for (uint32_t code = 0; code < 0x200; ++code) {
        Test_Check(Com_LetterTwin(Com_LetterTwin(code)) == code, "the case comes back");
        Test_Check(Com_LetterCapital(Com_LetterCapital(code)) == Com_LetterCapital(code), "a capital stays");
    }
    Test_Check(Com_LetterCapital('z') == 'Z' && Com_LetterCapital(0xE9) == 0xC9 && Com_LetterCapital(0xFF) == 0x178 &&
                   Com_LetterCapital(0x153) == 0x152,
               "small letters have capitals");
    Test_Check(Com_LetterTwin(0xD7) == 0xD7 && Com_LetterTwin(0xF7) == 0xF7 && Com_LetterTwin(0xDF) == 0xDF &&
                   Com_LetterTwin('@') == '@' && Com_LetterTwin('{') == '{',
               "a sign has no other case");
}

/** The first letters of a text are counted by letters and not by bytes. */
static void first_letters_are_whole(void)
{
    static const char text[] = "É🇨🇦x";
    Test_Check(Com_LettersFirst(text, 0) == 0 && Com_LettersFirst(text, 1) == 2 && Com_LettersFirst(text, 2) == 10 &&
                   Com_LettersFirst(text, 3) == 11 && Com_LettersFirst(text, 99) == 11,
               "a flag is one letter");
}

int main(void)
{
    a_missing_letter_is_plain_or_a_question_mark();
    joined_codes_are_one_letter();
    broken_text_still_draws();
    slots_name_their_letters();
    cases_go_both_ways();
    first_letters_are_whole();
    return EXIT_SUCCESS;
}
