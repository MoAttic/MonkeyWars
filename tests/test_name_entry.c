/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Keyboard typing for the name page (code/ui/name_entry.c): what is taken, refused, dropped and kept, at input rates of
 * 984 and 37 Hz against a game frame of 30 Hz. */
#include "ui/name_entry.h"

#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

static int g_checks;
static int g_failures;

static void check(bool cond, const char *msg)
{
    ++g_checks;
    if (!cond) {
        (void)fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failures;
    }
}

static void test_characters(void)
{
    check(name_entry_char('a') == 'A' && name_entry_char('z') == 'Z' && name_entry_char('Q') == 'Q' &&
              name_entry_char('7') == '7' && name_entry_char(' ') == ' ',
          "letters go upper case, digits and space stay");
    for (int ch = '0'; ch <= '9'; ++ch)
        check(name_entry_char(ch) == ch, "every digit is kept");
    for (int ch = 'A'; ch <= 'Z'; ++ch)
        check(name_entry_char(ch) == ch && name_entry_char(ch - 'A' + 'a') == ch, "every letter is kept in upper case");
    static const int accented[][2] = {{0xC9, 0xC9}, {0xE9, 0xC9}, {0xEB, 0xCB}, {0xF1, 0xD1}, {0xFF, 0x178}, {0x178, 0x178}};
    for (size_t i = 0; i < sizeof accented / sizeof accented[0]; ++i)
        check(name_entry_char(accented[i][0]) == accented[i][1], "an accented letter of the cartridge is kept in upper case");
    static const int unsupported[] = {0x7F, 0x80, 0xA0, 0xBF, 0xD9, 0xDF, 0xF9, 0x301, 0x200D, 0x2019, 0x4E2D, 0xFF21, 0xFFFD, 0x1F600};
    for (size_t i = 0; i < sizeof unsupported / sizeof unsupported[0]; ++i)
        check(!name_entry_char(unsupported[i]), "an unsupported codepoint is dropped");
    check(!name_entry_char('-') && !name_entry_char(0) && !name_entry_char(-97) && !name_entry_char(INT_MIN) &&
              !name_entry_char(INT_MAX),
          "anything else types nothing");
}

/* Many or few input ticks a game frame keep every key, in order. */
static void test_rates(void)
{
    static const int rates[] = {984, 37};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        name_entry_reset();
        int typed = 0, taken = 0, due = 0;
        for (int frame = 0; frame < 30; ++frame) {
            name_entry_set_active(1u << 2u);
            for (due += rates[r]; due >= 30; due -= 30) {
                name_entry_tick(2);
                if (typed < frame + 1)
                    typed += name_entry_offer(NAME_KEY_CHAR, 'a' + typed % 26);
            }
            NameKey key;
            while (name_entry_take(2, &key)) {
                check(key.kind == NAME_KEY_CHAR && key.ch == 'A' + taken % 26, "keys arrive in the order typed");
                ++taken;
            }
        }
        check(typed == 30 && taken == typed, "every key typed is taken at either rate");
    }
}

static void test_refusals_and_drops(void)
{
    NameKey key;
    name_entry_reset();
    name_entry_tick(0);
    check(!name_entry_screen_up() && !name_entry_offer(NAME_KEY_CONFIRM, 0), "no panel up takes no key");
    name_entry_set_active(1u);
    check(name_entry_screen_up(), "a panel of the keyboard's player is up");
    check(!name_entry_offer(NAME_KEY_CHAR, '!') && !name_entry_offer(99, 'a') && !name_entry_offer(-1, 'a'),
          "a character or a kind out of range is not taken");

    int queued = 0;
    for (int i = 0; i < 64; ++i)
        queued += name_entry_offer(UI_NAME_KEY_BACKSPACE, 'x');
    check(queued == 31, "a full queue leaves further keys to the binds");
    check(!name_entry_take(0, nullptr) && !name_entry_take(-1, &key) && !name_entry_take(NAME_ENTRY_PLAYERS, &key) &&
              !name_entry_take(1, &key),
          "no destination, a bad player or another player takes nothing");
    int drained = 0;
    while (name_entry_take(0, &key))
        drained += key.kind == UI_NAME_KEY_BACKSPACE && key.ch == 0;
    check(drained == queued, "and the refused takes lost no key");

    check(name_entry_offer(NAME_KEY_CONFIRM, 'x'), "a key queues");
    name_entry_tick(1);
    check(!name_entry_screen_up() && !name_entry_take(0, &key), "the keyboard leaving a player drops the player's keys");
    name_entry_tick(0);
    check(!name_entry_take(0, &key), "and they stay dropped when it returns");
    check(name_entry_offer(UI_NAME_KEY_CANCEL, 0), "a new key queues");
    name_entry_set_active(0u);
    name_entry_set_active(1u);
    check(!name_entry_take(0, &key), "a panel that left and came back does not see old keys");

    name_entry_set_active(~0u);
    name_entry_tick(NAME_ENTRY_PLAYERS);
    check(!name_entry_screen_up(), "a keyboard player out of range is nobody");
    name_entry_tick(INT_MIN);
    check(!name_entry_screen_up(), "as is any negative one");
}

int main(void)
{
    test_characters();
    test_rates();
    test_refusals_and_drops();
    name_entry_reset();
    (void)printf("name_entry: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
