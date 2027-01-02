/* SPDX-License-Identifier: GPL-3.0-or-later */
/* UTF-8 text and the cut of a line: every code point passes through unchanged, a broken byte is one letter, and no cut
 * splits a character. */
#include "qcommon/com_utf8.h"

#include "test_check.h"

/** Every code point of Unicode writes and reads back as itself. */
static void every_code_point_passes(void)
{
    for (uint32_t code = 1; code <= 0x10FFFF; ++code) {
        if (code >= 0xD800 && code <= 0xDFFF)
            continue; /* a surrogate is no character */
        char bytes[COM_UTF8_MOST];
        const size_t length = Com_Utf8Put(code, bytes);
        size_t at = 0;
        Test_Check(motech_utf8_valid(bytes, length), "a written code point is UTF-8 as MoTech has it");
        Test_Check(motech_utf8_next(bytes, length, &at) == code && at == length, "a code point reads back");
    }
}

/** A broken byte reads as one, and the text behind it still reads. */
static void broken_bytes_are_one_letter_each(void)
{
    static const char *const broken[] = {"\x80", "\xC3", "\xC0\xAF", "\xE2\x82", "\xED\xA0\x80", "\xF4\x90\x80\x80", "\xFF"};
    for (size_t i = 0; i < sizeof broken / sizeof broken[0]; ++i) {
        char text[8] = {0};
        const size_t size = strlen(broken[i]);
        memcpy(text, broken[i], size);
        text[size] = 'A';
        size_t at = 0, seen = 0;
        uint32_t code = MOTECH_UTF8_BROKEN;
        for (; code == MOTECH_UTF8_BROKEN && at < size + 1; ++seen)
            code = motech_utf8_next(text, size + 1, &at);
        Test_Check(code == 'A' && at == size + 1 && seen == size + 1, "each broken byte is one and the A stays");
    }
}

/** A logical string gives its code points and then ends. */
static void a_view_reads_to_its_end(void)
{
    static const char text[] = "Zo\xC3\xAB \xE4\xB8\xAD\xF0\x9F\xA6\x96";
    static const uint32_t want[] = {'Z', 'o', 0xEB, ' ', 0x4E2D, 0x1F996};
    MoTechUtf8 view = {};
    size_t at = 0, count = 0;
    uint32_t code = 0;
    Test_Check(!Com_Utf8Take(view, &at, &code), "an empty string has no code point");
    Test_Check(motech_utf8_view(text, sizeof text - 1, &view) == MOTECH_OK, "the text is a logical string");
    while (Com_Utf8Take(view, &at, &code)) {
        Test_Check(count < sizeof want / sizeof want[0] && code == want[count], "the code points come in order");
        ++count;
    }
    Test_Check(count == sizeof want / sizeof want[0], "and all of them");
}

/** A line too long for its buffer ends behind a whole character, at every size. */
static void a_cut_splits_no_character(void)
{
    static const char text[] = "a\xC3\x89\xE4\xB8\xAD\xF0\x9F\xA6\x96z";
    for (size_t capacity = 1; capacity <= sizeof text + 1; ++capacity) {
        char formatted[sizeof text + 1], shown[sizeof text + 1];
        const bool whole = Com_Format(formatted, capacity, "%s", text);
        Com_Text(shown, capacity, "%s", text);
        Test_Check(whole == (capacity >= sizeof text), "the format says whether all of it fit");
        Test_Check(!strcmp(formatted, shown) && !strncmp(text, shown, strlen(shown)), "both cut the same start of the text");
        Test_Check(motech_utf8_valid(shown, strlen(shown)), "no character is split");
        Test_Check(strlen(shown) == Com_Utf8Fit(text, capacity - 1) && capacity - strlen(shown) <= 4, "and no more is lost");
    }
    Test_Check(Com_Utf8Fit("", 5) == 0 && Com_Utf8Fit("\xC3\x89", 0) == 0, "nothing fits in nothing");
    Test_Check(Com_Utf8Fit("\x80\x80\x80\x80\x80", 4) == 4, "bytes of no character are cut anywhere");
}

/** A caption has the capitals of ASCII and no control character, and keeps every other letter. */
static void a_caption_keeps_its_letters(void)
{
    char text[] = "Zo\xC3\xAB\x02\x7F {\xE4\xB8\xAD} \xFF";
    Com_Utf8Caption(text);
    Test_Check(!strcmp(text, "ZO\xC3\xAB?? {\xE4\xB8\xAD} \xFF"), "only ASCII changes");
}

int main(void)
{
    every_code_point_passes();
    broken_bytes_are_one_letter_each();
    a_view_reads_to_its_end();
    a_cut_splits_no_character();
    a_caption_keeps_its_letters();
    return EXIT_SUCCESS;
}
