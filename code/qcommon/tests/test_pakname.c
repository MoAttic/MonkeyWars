/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The contract between a player name in UTF-8 and the name bytes of a Controller Pak: the way there and back for every letter, and
 * the bounds of both sides. */
#include "qcommon/com_pakname.h"

#include "test_check.h"

/** Takes a literal as a logical string. */
static MoTechUtf8 view(const char *text)
{
    MoTechUtf8 name = {};
    Test_Check(motech_utf8_view(text, strlen(text), &name) == MOTECH_OK, "a test name is UTF-8");
    return name;
}

/** Checks that a name has these bytes and comes back from them. */
static void keeps(const char *text, const char *bytes)
{
    uint8_t out[COM_PAKNAME_BYTES], want[COM_PAKNAME_BYTES] = {0};
    char back[COM_PAKNAME_TEXT];
    memcpy(want, bytes, strlen(bytes));
    memset(out, 0xA5, sizeof out);
    Test_Check(Com_PakNameEncode(view(text), out) == MOTECH_OK, "the name encodes");
    Test_Check(!memcmp(out, want, sizeof out), "to the bytes of the cartridge, and 0 behind them");
    Test_Check(Com_PakNameDecode(out, back) == MOTECH_OK && !strcmp(back, text), "and reads back as it was typed");
}

/** Checks that a name is refused and writes nothing. */
static void refuses(const char *text, int status)
{
    uint8_t out[COM_PAKNAME_BYTES];
    memset(out, 0xA5, sizeof out);
    Test_Check(Com_PakNameEncode(view(text), out) == status, "the name is refused for its reason");
    for (size_t i = 0; i < sizeof out; ++i)
        Test_Check(out[i] == 0xA5, "a refused name writes nothing");
}

static void names_go_there_and_back(void)
{
    keeps("A", "A");
    keeps("ZOË", "ZOh");
    keeps("BOB 7", "BOB 7");
    keeps("WWWWWWW", "WWWWWWW");
    keeps("ÉÉÉÉÉÉÉ", "ccccccc"); /* the longest name in bytes */
    keeps("ÇÜÉÂÄÀÊ", "abcdefg");
    keeps("ËÈÏÎÌÔÖ", "hijklmn");
    keeps("ÓÛÚŸÁÍÒ", "opqrstu");
    keeps("Ñ¿ @", "wx @");
}

static void names_a_pak_cannot_keep_are_refused(void)
{
    refuses("", MOTECH_ERR_INVALID);
    refuses("WWWWWWWW", MOTECH_ERR_FULL);
    refuses("ÉÉÉÉÉÉÉÉ", MOTECH_ERR_FULL);
    refuses("zoe", MOTECH_ERR_FORMAT); /* small letters are the accented ones of a pak */
    refuses("PIÙ", MOTECH_ERR_FORMAT); /* no cartridge has an Ù */
    refuses("ZOE🦖", MOTECH_ERR_FORMAT);
    refuses("中", MOTECH_ERR_FORMAT);
    refuses("E\xCC\x81", MOTECH_ERR_FORMAT);
    refuses("A\x01", MOTECH_ERR_FORMAT);
    refuses("[", MOTECH_ERR_FORMAT);
    Test_Check(Com_PakNameEncode(view("A"), nullptr) == MOTECH_ERR_INVALID, "nowhere to write is refused");
}

/** Every byte a record can hold: what it reads as, and the same byte back. */
static void every_byte_reads_or_is_damaged(void)
{
    int letters = 0;
    for (unsigned byte = 1; byte <= 0xFF; ++byte) {
        const uint8_t record[COM_PAKNAME_BYTES] = {'A', (uint8_t)byte, 'Z'};
        uint8_t again[COM_PAKNAME_BYTES];
        char text[COM_PAKNAME_TEXT];
        const bool held = (byte >= ' ' && byte <= 'Z') || (byte >= 'a' && byte <= 'x');
        memset(text, 'x', sizeof text);
        Test_Check(Com_PakNameDecode(record, text) == (held ? MOTECH_OK : MOTECH_ERR_FORMAT), "a byte has a letter or the name is damaged");
        if (!held) {
            for (size_t i = 0; i < sizeof text; ++i)
                Test_Check(text[i] == '\0', "a damaged name reads as none");
            continue;
        }
        ++letters;
        Test_Check(motech_utf8_valid(text, strlen(text)) && Com_PakNameEncode(view(text), again) == MOTECH_OK, "it encodes again");
        Test_Check(again[0] == 'A' && again[2] == 'Z' && again[1] == (byte == 'v' ? 'q' : byte), "to the same byte, and slot v to slot q");
    }
    Test_Check(letters == 59 + 24, "the 59 characters and the 24 slots");
}

static void a_record_ends_where_its_bytes_do(void)
{
    static const uint8_t full[COM_PAKNAME_BYTES] = {'c', 'c', 'c', 'c', 'c', 'c', 'c', 'c'}, free_place[COM_PAKNAME_BYTES] = {0},
                         after[COM_PAKNAME_BYTES] = {'A', 0, 0x01, 'B'};
    char text[COM_PAKNAME_TEXT];
    Test_Check(Com_PakNameDecode(full, text) == MOTECH_OK && !strcmp(text, "ÉÉÉÉÉÉÉÉ") && strlen(text) == COM_PAKNAME_TEXT - 1,
               "a name that fills every byte reads and fits");
    Test_Check(Com_PakNameDecode(free_place, text) == MOTECH_OK && text[0] == '\0', "a free place has no name");
    Test_Check(Com_PakNameDecode(after, text) == MOTECH_OK && !strcmp(text, "A"), "what stands behind the end is no name");
}

/** A font with every letter, one of ASCII alone, one that also has Ü, and one with nothing. */
static bool has_all(const void *font, uint32_t letter)
{
    (void)font;
    (void)letter;
    return true;
}

static bool has_ascii_and(const void *font, uint32_t letter)
{
    return letter < 0x80 || (font && letter == *(const uint32_t *)font);
}

static bool has_none(const void *font, uint32_t letter)
{
    return !has_all(font, letter);
}

/** The pad passes by the letters the font cannot draw. */
static void the_order_passes_what_the_font_lacks(void)
{
    static const uint32_t u_diaeresis = 0xDC;
    Test_Check(Com_PakNameStep('@', 1, has_ascii_and, nullptr) == 'A' && Com_PakNameStep('A', -1, has_ascii_and, nullptr) == '@',
               "a font without accents wraps behind the marks");
    Test_Check(Com_PakNameStep('@', 1, has_ascii_and, &u_diaeresis) == 0xDC && Com_PakNameStep(0xDC, 1, has_ascii_and, &u_diaeresis) == 'A',
               "a letter the font has is offered");
    Test_Check(Com_PakNameStep(0xC9, 1, has_ascii_and, nullptr) == 'A' && Com_PakNameStep(0xC9, -1, has_ascii_and, nullptr) == '@',
               "a name with an accent steps off it");
    Test_Check(Com_PakNameStep('B', 1, has_none, nullptr) == 'A', "a font with no letter of the order starts at A");
}

/** The pad steps through every letter of the contract once and back. */
static void the_order_has_every_letter_once(void)
{
    uint32_t letter = 'A';
    bool seen[256] = {false};
    int steps = 0;
    do {
        const uint8_t byte = Com_PakNameByte(letter);
        const uint32_t next = Com_PakNameStep(letter, 1, has_all, nullptr);
        Test_Check(byte != 0 && !seen[byte], "a letter comes once");
        seen[byte] = true;
        Test_Check(Com_PakNameStep(next, -1, has_all, nullptr) == letter, "a step back undoes a step");
        letter = next;
    } while (++steps < 200 && letter != 'A');
    Test_Check(steps == 59 + 23, "the 59 characters and the 23 letters of the slots");
    Test_Check(Com_PakNameStep('Z', 1, has_all, nullptr) == ' ' && Com_PakNameStep('/', 1, has_all, nullptr) == '0' &&
                   Com_PakNameStep('@', 1, has_all, nullptr) == 0xC7 && Com_PakNameStep(0xBF, 1, has_all, nullptr) == 'A' &&
                   Com_PakNameStep('A', -1, has_all, nullptr) == 0xBF,
               "the accented letters stand between the marks and A");
    Test_Check(Com_PakNameStep(0x4E2D, 1, has_all, nullptr) == 'A' && Com_PakNameStep(0, -1, has_all, nullptr) == 'A',
               "a letter of no order starts at A");
}

int main(void)
{
    names_go_there_and_back();
    names_a_pak_cannot_keep_are_refused();
    every_byte_reads_or_is_damaged();
    a_record_ends_where_its_bytes_do();
    the_order_has_every_letter_once();
    the_order_passes_what_the_font_lacks();
    return EXIT_SUCCESS;
}
