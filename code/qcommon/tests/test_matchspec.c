/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the boundary and adversarial inputs of the match seed (com_matchspec.h). The catalog of names, the demos and
 * the console commands are covered beside the console. */
#include "qcommon/com_matchspec.h"
#include "test_check.h"

#include <limits.h>
#include <string.h>

static void integers(void) {
    int out = 7;
    static const char *const bad[] = {
        "", " 5", "+5", "\t5", "5 ", "5x", "-", "0x10", "99999999999999999999", "-99999999999999999999", "2147483648",
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        Test_Check(!Com_MatchParseInt(bad[i], INT_MIN, INT_MAX, &out) && out == 7, "not a whole decimal number");
    Test_Check(!Com_MatchParseInt(NULL, 0, 1, &out) && !Com_MatchParseInt("1", 0, 1, NULL), "no text and no room");
    Test_Check(Com_MatchParseInt("2147483647", INT_MIN, INT_MAX, &out) && out == INT_MAX &&
                   Com_MatchParseInt("-2147483648", INT_MIN, INT_MAX, &out) && out == INT_MIN,
               "both ends of the range");
}

static void names(void) {
    char longest[20000];
    memset(longest, 'a', sizeof longest - 1);
    longest[sizeof longest - 1] = '\0';
    Test_Check(Com_MatchLevelFind(longest) < 0 && Com_MatchWeaponFind(longest) < 0 && Com_MatchModeFind(longest) == 0 &&
                   Com_MatchCharacterFind(longest) < 0,
               "a very long name matches nothing");
}

static void refusals(void) {
    Com_MatchSpec spec;
    Com_MatchSpecDefault(&spec);
    const Com_MatchSpec before = spec;
    char err[128] = "";
    Test_Check(!Com_MatchSpecSet(&spec, COM_MATCH_FIELDS, "1", err, sizeof err) && strstr(err, "no such match field"),
               "a field outside the list says so");
    Test_Check(!Com_MatchSpecParse(&spec, "map=1 map=2", err, sizeof err) && strstr(err, "seed given twice: \"map=2\""),
               "a seed given twice names itself");
    Test_Check(!Com_MatchSpecParse(&spec, "arena=1", err, sizeof err) && strstr(err, "not a match seed: \"arena=1\""),
               "an unknown seed names itself");
    char small[8] = "";
    Test_Check(!Com_MatchSpecParse(&spec, "a-very-long-unknown-token", small, sizeof small) && strlen(small) == 7,
               "a reason is cut to its room");
    Test_Check(!Com_MatchSpecParse(&spec, NULL, err, sizeof err) && !Com_MatchSpecParse(NULL, "map=1", NULL, 0) &&
                   !Com_MatchSpecDemo(0, NULL) && !Com_MatchSpecValidate(NULL, NULL, 0) &&
                   Com_MatchCameras(NULL) == 0,
               "no spec and no text");
    Com_MatchSpecDefault(NULL);

    int seats[COM_MATCH_SEATS] = {1, 1, 1, 1};
    Test_Check(!Com_MatchParseSeats(NULL, Com_MatchCharacterFind, seats, "list", err, sizeof err) &&
                   !Com_MatchParseSeats("1", NULL, seats, "list", err, sizeof err) &&
                   !Com_MatchParseSeats("1", Com_MatchCharacterFind, NULL, "list", err, sizeof err) &&
                   !Com_MatchParseSeats("1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,"
                                         "1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1", Com_MatchCharacterFind, seats, "list", err, sizeof err) &&
                   !Com_MatchParseSeats("1,", Com_MatchCharacterFind, seats, "list", err, sizeof err) && seats[0] == 1,
               "a refused seat list changes nothing");

    static const char *const missing[2] = {"2", NULL};
    Test_Check(!Com_MatchSpecDemoArgs(&spec, 2, missing, err, sizeof err) && strstr(err, "usage: demo"),
               "a missing demo argument is refused");
    Test_Check(memcmp(&spec, &before, sizeof spec) == 0, "no refusal changed the spec");
}

static void text_form(void) {
    Com_MatchSpec spec;
    Com_MatchSpecDefault(&spec);
    spec.frag_limit = COM_MATCH_LIMIT_MAX;
    spec.minutes = COM_MATCH_MINUTES_MAX;
    char first[256];
    char second[256];
    const size_t length = Com_MatchSpecFormat(&spec, first, sizeof first);
    Com_MatchSpec back;
    Test_Check(length == strlen(first) && length > 0 && Com_MatchSpecParse(&back, first, NULL, 0) &&
                   Com_MatchSpecFormat(&back, second, sizeof second) == length && strcmp(first, second) == 0,
               "the text form reads back to the same bytes");
    char tight[8] = "stale";
    Test_Check(Com_MatchSpecFormat(&spec, tight, sizeof tight) == 0 && tight[0] == '\0' &&
                   Com_MatchSpecFormat(NULL, tight, sizeof tight) == 0 &&
                   Com_MatchSpecFormat(&spec, NULL, sizeof tight) == 0,
               "a text form that does not fit leaves nothing");
    char seats[5] = "old";
    spec.characters[COM_MATCH_SEATS - 1] = 1;
    Test_Check(Com_MatchWeaponsFormat(spec.characters, seats, sizeof seats) == 0 && seats[0] == '\0' &&
                   Com_MatchWeaponsFormat(NULL, seats, sizeof seats) == 0 &&
                   Com_MatchWeaponsFormat(spec.characters, NULL, 0) == 0,
               "a seat list that does not fit leaves nothing");
}

static int scout_find(const char *name) {
    return strcmp(name, "fixture:scout") == 0 ? 64 : -1;
}

static const char *scout_name(int number) {
    return number == 64 ? "fixture:scout" : NULL;
}

/** A pack character is valid only while the source names it, and every text form holds its name. */
static void pack_characters(void) {
    Com_MatchSpec spec, back;
    char err[128];
    char text[COM_MATCH_TEXT_BYTES];
    Com_MatchSpecDefault(&spec);
    spec.characters[0] = 0;
    spec.characters[1] = 64;
    Test_Check(!Com_MatchSpecValidate(&spec, err, sizeof err) && Com_MatchCharacterFind("fixture:scout") < 0 &&
                   !Com_MatchSpecFormat(&spec, text, sizeof text),
               "no source, no pack character");
    Com_MatchCharactersSet(scout_find, scout_name);
    Test_Check(Com_MatchCharacterFind("fixture:scout") == 64 && Com_MatchCharacterFind("64") < 0 &&
                   Com_MatchSpecValidate(&spec, err, sizeof err),
               "the source names its character, never its number");
    Test_Check(Com_MatchSpecFormat(&spec, text, sizeof text) && strstr(text, " chars=0,fixture:scout ") &&
                   Com_MatchSpecParse(&back, text, err, sizeof err) && back.characters[1] == 64,
               "the text form writes the name and reads it back");
    spec.characters[1] = 65;
    Test_Check(!Com_MatchSpecValidate(&spec, err, sizeof err) && !Com_MatchSpecFormat(&spec, text, sizeof text),
               "a number the source does not name");
    spec.characters[1] = -1;
    spec.weapons[0] = 21;
    Test_Check(Com_MatchSpecFormat(&spec, text, sizeof text) && strstr(text, " weapons=21"),
               "a weapon stays a number");
    Com_MatchCharactersSet(NULL, NULL);
}

int main(void) {
    integers();
    pack_characters();
    names();
    refusals();
    text_form();
    return 0;
}
