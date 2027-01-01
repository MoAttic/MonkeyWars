/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The alphabets of the cartridge text: slot text becomes accented letters, and an English line keeps its small letters. The lines are
 * those the cartridges eu-x and de hold. */
#include <string.h>

#include "../test_check.h"
#include "packaging/native/inst_letters.h"

/** Checks the text of a line. */
static void reads(const char *language, const char *line, const char *want)
{
    char out[256];
    const size_t size = strlen(line);
    Test_Check(size * INST_LETTERS_GROWTH < sizeof out, "a test line fits");
    const size_t length = inst_letters_utf8(language, (const uint8_t *)line, size, out, nullptr, 0);
    out[length] = '\0';
    if (strcmp(out, want) != 0)
        (void)fprintf(stderr, "%s \"%s\" reads \"%s\", not \"%s\"\n", language, line, out, want);
    Test_Check(!strcmp(out, want), "a line reads as its language has it");
}

static void slot_text_has_accents(void)
{
    reads("de", "ZURbCK", "ZURÜCK");
    reads("de", "KnNNEN", "KÖNNEN");
    reads("de", "WAFFE WeHLEN:", "WAFFE WÄHLEN:");
    reads("de", "bBER DIE", "ÜBER DIE");
    reads("de", "DURCHGEFbHRT: FIRST TRIAL", "DURCHGEFÜHRT: FIRST TRIAL");
    reads("de", "RAMI FbR ALLES, WAS SIE bBER AFFEN WEISS", "RAMI FÜR ALLES, WAS SIE ÜBER AFFEN WEISS");
    reads("fr", "REVENIR f L'ARBORESCENCE", "REVENIR À L'ARBORESCENCE");
    reads("fr", "ScLECTIONNc", "SÉLECTIONNÉ");
    reads("fr", "CONTRmLES:", "CONTRÔLES:");
    reads("it", "MODALITf EXTRA:", "MODALITÀ EXTRA:");
    reads("it", "Sl", "SÌ");
}

/** The English lines the translated cartridges left, whose small letters are letters. */
static void english_lines_keep_their_letters(void)
{
    static const struct {
        const char *language, *line;
    } lines[] = {
        {"de", "CoNTRolleR pAK"}, {"de", "CReATE"},         {"de", "INCORReCT"},
        {"de", "NeW"},            {"de", "ReTRY"},          {"de", "YeS"},
        {"de", "eNTeR"},          {"de", "awARDS"},         {"fr", "CoNTRolleR pAK"},
        {"fr", "CONTINUE WITHOUT SaVING"},                  {"fr", "NO CONTROLLER pAK FOUND"},
        {"fr", "TO SaVE"},        {"fr", "UPdaTING"},       {"fr", "gAmE SAVE"},
        {"it", "AllOWS All "},    {"it", "ClEAR"},          {"it", "INSERT CONTROllER PAK"},
        {"it", "KIllS"},          {"it", "NO CONTROllER"},  {"it", "PlAYERS"},
        {"en", "GO baCK"},        {"en", "ACQUIRED HALF EAGLE TALISMAN. ANoTHER GIVES 1 UP"},
    };
    for (size_t i = 0; i < sizeof lines / sizeof lines[0]; ++i)
        reads(lines[i].language, lines[i].line, lines[i].line);
}

static void messages_are_latin_1(void)
{
    reads("de", "fl\xfcster talisman", "flüster talisman");
    reads("de", "eben", "eben");
    reads("de", "Ebene", "Ebene");
    reads("fr", "c\x9cur de feu", "cœur de feu");
    reads("es", "<VAC\xcdO>", "<VACÍO>");
    reads("", "abc", "abc");
}

/** A printf conversion keeps its letters in slot text and makes none of a plain line. */
static void conversions_stay(void)
{
    reads("de", "SPIELER%d", "SPIELER%d");
    reads("de", "DU HAST %s ENTRIEGELT", "DU HAST %s ENTRIEGELT");
    reads("de", "%-3ld FbR %b", "%-3ld FÜR %b");
    reads("fr", "HIT%", "HIT%");
    reads("fr", "100%% c", "100%% c");
    reads("fr", "%f MISE f JOUR", "%f MISE À JOUR");
}

static void places_move_with_their_letters(void)
{
    static const char line[] = "DRbCKEN 'A' bBER";
    char out[2 * sizeof line];
    int start = 0, letter = 2, behind = 3, mark = 8, end = (int)sizeof line - 1, none = -1, outside = 99;
    int *const places[] = {&start, &letter, &behind, &mark, &end, &none, &outside};
    const size_t size = inst_letters_utf8("de", (const uint8_t *)line, sizeof line - 1, out, places, sizeof places / sizeof places[0]);
    Test_Check(size == sizeof line - 1 + 2 && !memcmp(out, "DRÜCKEN 'A' ÜBER", size), "two letters grow by a byte each");
    Test_Check(start == 0 && letter == 2 && behind == 4 && mark == 9 && end == (int)size, "each place stays at its letter");
    Test_Check(none == -1 && outside == 99, "a place outside the line stays");
}

int main(void)
{
    slot_text_has_accents();
    english_lines_keep_their_letters();
    messages_are_latin_1();
    conversions_stay();
    places_move_with_their_letters();
    return EXIT_SUCCESS;
}
