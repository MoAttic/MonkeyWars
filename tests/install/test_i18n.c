/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The menu text as editable language files: every supplied cartridge's string tables extracted into one
 * i18n/<bcp47>.json per language, English as the default, the fallback to English for a key a language lacks, and the
 * languages a mod supplies. The cartridges are generated archives held in memory, so no ROM data is read. */
#define _XOPEN_SOURCE 700
#include "../test_check.h"
#include "packaging/native/inst_i18n.h"
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { ARCHIVE = 0x200000, HEADER = 84, MAXIMUM_LANGUAGES = 4 };

typedef struct {
    uint8_t *bytes;
    size_t size;
} Image;

typedef struct {
    size_t languages, count;
    const char *const *table[MAXIMUM_LANGUAGES];
} Cart;

static void put32(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t)(value >> 24);
    at[1] = (uint8_t)(value >> 16);
    at[2] = (uint8_t)(value >> 8);
    at[3] = (uint8_t)value;
}

/* The menu archive of a cartridge at 0x200000: the header, the language index, then each language's strings. */
static Image build(const Cart *cart)
{
    size_t strings_size = 0;
    for (size_t l = 0; l < cart->languages; ++l)
        for (size_t i = 0; i < cart->count; ++i) strings_size += strlen(cart->table[l][i]) + 1;
    Image image = {.size = ARCHIVE + HEADER + cart->languages * 8 + strings_size};
    image.bytes = calloc(1, image.size);
    Test_Check(image.bytes != NULL, "the archive image allocates");
    uint8_t *archive = image.bytes + ARCHIVE;
    put32(archive + 32, HEADER);
    put32(archive + 36, (uint32_t)(cart->languages * 8));
    put32(archive + 40, (uint32_t)(HEADER + cart->languages * 8));
    put32(archive + 44, (uint32_t)strings_size);
    size_t at = 0;
    for (size_t l = 0; l < cart->languages; ++l) {
        put32(archive + HEADER + l * 8, (uint32_t)at);
        put32(archive + HEADER + l * 8 + 4, (uint32_t)cart->count);
        for (size_t i = 0; i < cart->count; ++i) {
            const size_t length = strlen(cart->table[l][i]) + 1;
            memcpy(archive + HEADER + cart->languages * 8 + at, cart->table[l][i], length);
            at += length;
        }
    }
    return image;
}

static int read_image(void *context, size_t offset, void *out, size_t size)
{
    const Image *image = context;
    if (offset > image->size || size > image->size - offset) return -1;
    memcpy(out, image->bytes + offset, size);
    return 0;
}

static bool find_mark(void *context, const char *cart, int language, int string, InstI18nMark *out)
{
    (void)context;
    if (strcmp(cart, "eu-x") || language != 1 || string != 3) return false;
    *out = (InstI18nMark){.glyph = 1, .from = 7, .to = 8, .word_from = 0, .word_to = 6};
    snprintf(out->key_word, sizeof out->key_word, "KEY");
    return true;
}

static size_t extract(InstI18nSet *set, const char *id, const Cart *cart)
{
    Image image = build(cart);
    size_t added = 0;
    Test_Check(inst_i18n_extract(set, id, read_image, &image, find_mark, NULL, &added) == 0, id);
    free(image.bytes);
    return added;
}

static const char *const us_rev1_en[] = {"START", "BACK", "OPTIONS", "PRESS THE 'A' BUTTON"};
static const char *const us_en[] = {"BACK", "START", "OPTIONS", "QUIT"};
static const char *const eu_en[] = {"START", "BACK", "OPTIONS"};
static const char *const eu_fr[] = {"DEMARRER", "RETOUR", "OPTIONS"};
static const char *const eu_it[] = {"INIZIA", "INDIETRO", "OPZIONI"};
static const char *const eux_en[] = {"START", "BACK", "OPTIONS", "PRESS THE 'A' BUTTON", "QUIT"};
static const char *const eux_fr[] = {"DEMARRER", "RETOUR", "OPTIONS", "APPUYEZ SUR 'A'", "QUITTER"};
static const char *const eux_it[] = {"INIZIA", "INDIETRO", "OPZIONI", "PREMI 'A'", "ESCI"};
static const char *const de_de[] = {"STARTEN", "ZURUECK", "OPTIONEN"};
static const char *const cafe_en[] = {"CAFE"};
static const char *const cafe_fr[] = {"CAF\xe9"};

static const Cart us_rev1 = {1, 4, {us_rev1_en}};
static const Cart us = {1, 4, {us_en}};
static const Cart eu = {3, 3, {eu_en, eu_fr, eu_it}};
static const Cart eu_x = {3, 5, {eux_en, eux_fr, eux_it}};
static const Cart de = {1, 3, {de_de}};
static const Cart cafe = {2, 1, {cafe_en, cafe_fr}};

static void spit(const char *file, const char *text)
{
    FILE *f = fopen(file, "wb");
    Test_Check(f && fputs(text, f) >= 0 && !fclose(f), file);
}

static char *slurp(const char *file)
{
    FILE *f = fopen(file, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    const long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *bytes = calloc(1, (size_t)size + 1);
    Test_Check(bytes && fread(bytes, 1, (size_t)size, f) == (size_t)size, "a language file reads");
    fclose(f);
    return bytes;
}

static size_t json_files(const char *dir)
{
    size_t found = 0;
    DIR *folder = opendir(dir);
    Test_Check(folder != NULL, "the language folder opens");
    for (struct dirent *entry; (entry = readdir(folder));) {
        const size_t length = strlen(entry->d_name);
        found += length > 5 && !strcmp(entry->d_name + length - 5, ".json");
        Test_Check(length < 4 || strcmp(entry->d_name + length - 4, ".tmp"), "a write leaves no temporary file");
    }
    closedir(folder);
    return found;
}

static void clear(const char *dir)
{
    DIR *folder = opendir(dir);
    if (!folder) return;
    for (struct dirent *entry; (entry = readdir(folder));) {
        char child[1024];
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..")) continue;
        snprintf(child, sizeof child, "%s/%s", dir, entry->d_name);
        if (unlink(child)) clear(child);
    }
    closedir(folder);
    rmdir(dir);
}

static void put(char *out, size_t size, const char *dir, const char *name)
{
    Test_Check(snprintf(out, size, "%s/%s", dir, name) < (int)size, "a test path fits");
}

/* Every supplied cartridge lands in the one file of its language, with no table of a cart's own. */
static void multi_rom_extraction(const char *root)
{
    char folder[1024], file[1100];
    put(folder, sizeof folder, root, "i18n");
    InstI18nSet *set = inst_i18n_set_new();
    Test_Check(set != NULL && inst_i18n_set_count(set) == 0, "a new set holds no language");
    const size_t first = extract(set, "us-rev1", &us_rev1);
    Test_Check(first == 5 && inst_i18n_set_count(set) == 1 && inst_i18n_set_size(set, "en") == 5,
               "the US cart gives English, with the Expansion Pak prompt it keeps outside its table");
    Test_Check(extract(set, "us", &us) == 1 && inst_i18n_set_size(set, "en") == 6,
               "the US Rev 0 cart adds only the English string the first lacks, in another order");
    Test_Check(extract(set, "us", &us) == 0, "the same cart again adds nothing");
    extract(set, "eu", &eu);
    Test_Check(inst_i18n_set_count(set) == 3 && inst_i18n_set_size(set, "fr") == 4 &&
                   inst_i18n_set_size(set, "it") == 4 && inst_i18n_set_size(set, "en") == 6,
               "the EU cart adds French and Italian to the same English");
    const size_t exact = extract(set, "eu-x", &eu_x);
    Test_Check(exact > 0 && inst_i18n_set_count(set) == 3 && inst_i18n_set_size(set, "fr") == 6 && inst_i18n_set_size(set, "it") == 6 &&
                   inst_i18n_set_size(set, "en") == 6,
               "the EU-X cart completes French and Italian and adds Spanish, its English already held");
    Test_Check(extract(set, "de", &de) == 3 && inst_i18n_set_count(set) == 4 && inst_i18n_set_size(set, "de") == 3,
               "the German cart gives German, keyed by its own text");
    Test_Check(!strcmp(inst_i18n_set_get(set, "fr", "START"), "DEMARRER") &&
                   !strcmp(inst_i18n_set_get(set, "it", "QUIT"), "ESCI") &&
                   !strcmp(inst_i18n_set_get(set, "fr", "PRESS ANY BUTTON"), "APPUYEZ SUR UN BOUTON") &&
                   !strcmp(inst_i18n_set_get(set, "it", "PRESS ANY BUTTON"), "PREMI UN BOTTONE") &&
                   !inst_i18n_set_get(set, "de", "PRESS ANY BUTTON") && !inst_i18n_set_get(set, "fr", "NO SUCH"),
               "each string is found by its English text in its language");
    Test_Check(!inst_i18n_set_write(set, folder) && json_files(folder) == 4,
               "the write makes one file per language and none per cart");
    for (const char *const *name = (const char *const[]){"en", "fr", "it", "de", NULL}; *name; ++name) {
        char leaf[32];
        snprintf(leaf, sizeof leaf, "%s.json", *name);
        put(file, sizeof file, folder, leaf);
        Test_Check(access(file, F_OK) == 0, leaf);
    }
    inst_i18n_set_free(set);

    /* The files read back whole, marks and names with them. */
    set = inst_i18n_set_new();
    size_t skipped = 0;
    Test_Check(!inst_i18n_set_load(set, folder, false, &skipped) && !skipped && inst_i18n_set_count(set) == 4 &&
                   inst_i18n_set_size(set, "fr") == 6 && !strcmp(inst_i18n_set_name(set, "fr"), "FRANCAIS") &&
                   !strcmp(inst_i18n_set_name(set, "it"), "ITALIANO") && !strcmp(inst_i18n_set_name(set, "de"), "DEUTSCH"),
               "the language files read back with their names");
    Test_Check(extract(set, "eu-x", &eu_x) == 0 && extract(set, "eu", &eu) == 0 && extract(set, "us", &us) == 0,
               "extracting the carts again adds nothing to the files");
    Test_Check(!inst_i18n_set_write(set, folder), "a set with nothing new writes nothing");
    inst_i18n_set_free(set);
}

/* The language of the running cartridge: English by default, the others by tag, and the cart's own text where a
 * language has no different one. */
static void locale_and_fallback(const char *root)
{
    char folder[1024];
    put(folder, sizeof folder, root, "i18n");
    InstI18nSet *set = inst_i18n_set_new();
    Test_Check(!inst_i18n_set_load(set, folder, false, NULL), "the language folder loads");
    const char *const keys[] = {"START", "BACK", "OPTIONS", "PRESS THE 'A' BUTTON"};
    InstI18nLocale *locale = inst_i18n_locale_new(set, keys, 4);
    Test_Check(locale != NULL, "the locale of the US cart builds");
    Test_Check(inst_i18n_locale_count(locale) == 3 && !strcmp(inst_i18n_locale_code(locale, 0), "en") &&
                   !strcmp(inst_i18n_locale_code(locale, 1), "fr") && !strcmp(inst_i18n_locale_code(locale, 2), "it") &&
                   !inst_i18n_locale_code(locale, 3),
               "English is first, the others by tag, and the German cart's text names no string of this cart");
    Test_Check(!strcmp(inst_i18n_locale_name(locale, 1), "FRANCAIS"), "a language carries its name");
    InstI18nString served;
    Test_Check(!inst_i18n_translate(locale, "en", 0, &served), "English is the cart's own text by default");
    Test_Check(inst_i18n_translate(locale, "fr", 0, &served) && !strcmp(served.text, "DEMARRER") && !served.has_mark,
               "French serves the French text of a string");
    Test_Check(inst_i18n_translate(locale, "fr", 3, &served) && !strcmp(served.text, "APPUYEZ SUR 'A'") &&
                   served.has_mark && served.mark.glyph == 1 && served.mark.from == 7 && served.mark.to == 8 &&
                   served.mark.word_to == 6 && !strcmp(served.mark.key_word, "KEY"),
               "a string's mark comes back with its text from the file");
    Test_Check(!inst_i18n_translate(locale, "fr", 2, &served), "a text the same as the cart's leaves the cart's text");
    Test_Check(!inst_i18n_translate(locale, "fr", 4, &served) && !inst_i18n_translate(locale, "fr", -1, &served),
               "a string outside the cart's table is not served");
    Test_Check(inst_i18n_translate_key(locale, "fr", "PRESS ANY BUTTON", &served) &&
                   !strcmp(served.text, "APPUYEZ SUR UN BOUTON"),
               "text a cart keeps outside its table is found by its English words");
    Test_Check(inst_i18n_translate_key(locale, "xx", "PRESS ANY BUTTON", &served) &&
                   !strcmp(served.text, "PRESS ANY BUTTON"),
               "a language that lacks a key serves English's");
    Test_Check(!inst_i18n_translate_key(locale, "fr", "NO SUCH", &served), "a key no file holds is not served");

    /* English is a file like any other: an edit shows, and a language that lacks the key falls back to it. */
    inst_i18n_locale_free(locale);
    char file[1100], edit[1100];
    put(edit, sizeof edit, root, "edit");
    Test_Check(mkdir(edit, 0755) == 0, "the edit folder is made");
    put(file, sizeof file, edit, "en.json");
    spit(file, "{\"language\": \"en\", \"strings\": {\"BACK\": \"GO BACK\", \"OPTIONS\": \"SETTINGS\"}}");
    put(file, sizeof file, edit, "fr.json");
    spit(file, "{\"language\": \"fr\", \"strings\": {\"START\": \"ALLONS-Y\"}}");
    InstI18nSet *only = inst_i18n_set_new();
    Test_Check(!inst_i18n_set_load(only, edit, false, NULL) && inst_i18n_set_count(only) == 2, "two edited files load");
    locale = inst_i18n_locale_new(only, keys, 4);
    Test_Check(locale && inst_i18n_translate(locale, "en", 1, &served) && !strcmp(served.text, "GO BACK"),
               "an edit of English's text shows in English");
    Test_Check(inst_i18n_translate(locale, "fr", 1, &served) && !strcmp(served.text, "GO BACK"),
               "French, lacking the key, falls back to English's text");
    Test_Check(inst_i18n_translate(locale, "fr", 0, &served) && !strcmp(served.text, "ALLONS-Y"),
               "French's own text wins where it has one");
    Test_Check(inst_i18n_translate(locale, "xx", 2, &served) && !strcmp(served.text, "SETTINGS"),
               "a tag with no file reads as English");
    Test_Check(!inst_i18n_translate(locale, "fr", 3, &served), "a key neither language holds leaves the cart's text");
    inst_i18n_locale_free(locale);

    /* The German cart names its strings by its own text, so only German is among its languages. */
    set = inst_i18n_set_new();
    Test_Check(!inst_i18n_set_load(set, folder, false, NULL), "the language folder loads for the German cart");
    const char *const german[] = {"STARTEN", "ZURUECK", "OPTIONEN"};
    locale = inst_i18n_locale_new(set, german, 3);
    Test_Check(locale && inst_i18n_locale_count(locale) == 1 && !strcmp(inst_i18n_locale_code(locale, 0), "de") &&
                   !inst_i18n_translate(locale, "de", 0, &served),
               "the German cart lists German alone and shows its own text");
    inst_i18n_locale_free(locale);
}

/* A cartridge text kept as bytes: a byte above 0x7f is written as an escape and read back as that byte. */
static void bytes_round_trip(const char *root)
{
    char folder[1024], file[1100];
    put(folder, sizeof folder, root, "bytes");
    InstI18nSet *set = inst_i18n_set_new();
    extract(set, "eu", &cafe);
    Test_Check(!inst_i18n_set_write(set, folder), "the byte test writes");
    put(file, sizeof file, folder, "fr.json");
    char *text = slurp(file);
    Test_Check(text && strstr(text, "CAF\\u00e9") && !strchr(text, '\xe9'), "a high byte is written as an escape");
    free(text);
    inst_i18n_set_free(set);
    set = inst_i18n_set_new();
    Test_Check(!inst_i18n_set_load(set, folder, false, NULL) && !strcmp(inst_i18n_set_get(set, "fr", "CAFE"), "CAF\xe9"),
               "the escape reads back as the cartridge's byte");
    inst_i18n_set_free(set);
}

/* A file the player edited stands and a file lacking strings gains them. */
static void edits_stand(const char *root)
{
    char folder[1024], file[1100];
    put(folder, sizeof folder, root, "partial");
    Test_Check(mkdir(folder, 0755) == 0, "the partial folder is made");
    put(file, sizeof file, folder, "fr.json");
    spit(file, "{\"language\": \"fr\", \"name\": \"FRANCAIS (CANADA)\", \"strings\": {\"START\": \"ALLONS-Y\"}}");
    InstI18nSet *set = inst_i18n_set_new();
    Test_Check(!inst_i18n_set_load(set, folder, false, NULL), "the edited file loads");
    extract(set, "eu-x", &eu_x);
    Test_Check(!strcmp(inst_i18n_set_get(set, "fr", "START"), "ALLONS-Y") &&
                   !strcmp(inst_i18n_set_get(set, "fr", "BACK"), "RETOUR") &&
                   !strcmp(inst_i18n_set_name(set, "fr"), "FRANCAIS (CANADA)"),
               "the player's text and name stand and the cart's text fills what the file lacks");
    Test_Check(!inst_i18n_set_write(set, folder), "the partial folder writes");
    char *text = slurp(file);
    Test_Check(text && strstr(text, "ALLONS-Y") && strstr(text, "RETOUR") && strstr(text, "FRANCAIS (CANADA)"),
               "the file on disk keeps the edit and the new strings");
    free(text);
    inst_i18n_set_free(set);
}

/* A mod adds languages and overrides strings with its own i18n folder. */
static void mod_languages(const char *root)
{
    char folder[1024], mod[1100], file[1200];
    put(folder, sizeof folder, root, "i18n");
    put(mod, sizeof mod, root, "mod");
    Test_Check(mkdir(mod, 0755) == 0, "the mod folder is made");
    put(mod, sizeof mod, root, "mod/i18n");
    Test_Check(mkdir(mod, 0755) == 0, "the mod language folder is made");
    put(file, sizeof file, mod, "pt-BR.json");
    spit(file, "{\"language\": \"pt-BR\", \"name\": \"PORTUGUES\", \"strings\": {\"START\": \"COMECAR\", \"BACK\": \"VOLTAR\"}}");
    put(file, sizeof file, mod, "tlh.json");
    spit(file, "{\"name\": \"KLINGON\", \"extra\": [1, 2, {\"x\": null}], \"strings\": {\"START\": \"yIchu'\"}}");
    put(file, sizeof file, mod, "fr.json");
    spit(file, "{\"strings\": {\"BACK\": \"ARRIERE\"}}");
    put(file, sizeof file, mod, "en.json");
    spit(file, "{\"strings\": {\"BACK\": \"GO BACK\"}}");
    put(file, sizeof file, mod, "broken.json");
    spit(file, "{ \"strings\": { nope");
    put(file, sizeof file, mod, "not a tag.json");
    spit(file, "{\"strings\": {\"START\": \"X\"}}");
    put(file, sizeof file, mod, "readme.txt");
    spit(file, "not a language");

    InstI18nSet *set = inst_i18n_set_new();
    size_t skipped = 0;
    Test_Check(!inst_i18n_set_load(set, folder, false, &skipped) && !skipped, "the pack's languages load first");
    Test_Check(!inst_i18n_set_load(set, mod, true, &skipped) && skipped == 2,
               "the mod's files load over them, the two that are no language file counted and left out");
    Test_Check(!strcmp(inst_i18n_set_get(set, "fr", "BACK"), "ARRIERE") &&
                   !strcmp(inst_i18n_set_get(set, "fr", "START"), "DEMARRER") &&
                   !strcmp(inst_i18n_set_get(set, "en", "BACK"), "GO BACK"),
               "a mod's string overrides the pack's and leaves the rest");
    const char *const keys[] = {"START", "BACK", "OPTIONS", "PRESS THE 'A' BUTTON"};
    InstI18nLocale *locale = inst_i18n_locale_new(set, keys, 4);
    Test_Check(locale && inst_i18n_locale_count(locale) == 5 && !strcmp(inst_i18n_locale_code(locale, 0), "en") &&
                   !strcmp(inst_i18n_locale_code(locale, 3), "pt-BR") && !strcmp(inst_i18n_locale_code(locale, 4), "tlh") &&
                   !strcmp(inst_i18n_locale_name(locale, 3), "PORTUGUES") &&
                   !strcmp(inst_i18n_locale_name(locale, 4), "KLINGON"),
               "every mod's language file is found and listed under its own name");
    InstI18nString served;
    Test_Check(inst_i18n_translate(locale, "pt-BR", 1, &served) && !strcmp(served.text, "VOLTAR") &&
                   inst_i18n_translate(locale, "tlh", 0, &served) && !strcmp(served.text, "yIchu'"),
               "the mod's text serves");
    Test_Check(inst_i18n_translate(locale, "tlh", 1, &served) && !strcmp(served.text, "GO BACK") &&
                   !inst_i18n_translate(locale, "tlh", 2, &served),
               "a mod language lacking a key falls back to English, then to the cart's text");
    inst_i18n_locale_free(locale);
    Test_Check(inst_i18n_code_valid("pt-BR") && inst_i18n_code_valid("zh-Hant-TW") && inst_i18n_code_valid("en") &&
                   !inst_i18n_code_valid("") && !inst_i18n_code_valid("-en") && !inst_i18n_code_valid("en-") &&
                   !inst_i18n_code_valid("en_US") && !inst_i18n_code_valid("not a tag") &&
                   !inst_i18n_code_valid("abcdefghi") && !inst_i18n_code_valid(NULL),
               "a language tag is groups of letters and digits joined by hyphens");
}

/* The US cart keeps some capitals as lower case glyph codes, so its text is one string with the other carts' capitals. */
static const char *const quirk_en[] = {"GO baCK", "2 PLaYER LaYOUT:"};
static const char *const wide_en[] = {"GO BACK", "2 PLAYER LAYOUT:"};
static const char *const wide_fr[] = {"REVENIR", "DISPOSITION 2 JOUEURS:"};
static const Cart quirk = {1, 2, {quirk_en}};
static const Cart wide = {2, 2, {wide_en, wide_fr}};

static void case_folding(void)
{
    InstI18nSet *set = inst_i18n_set_new();
    extract(set, "us", &quirk);
    extract(set, "eu", &wide);
    Test_Check(inst_i18n_set_size(set, "en") == 3 && !strcmp(inst_i18n_set_get(set, "en", "GO BACK"), "GO baCK") &&
                   !strcmp(inst_i18n_set_get(set, "fr", "go back"), "REVENIR"),
               "a string with a lower case glyph code and the same with capitals are one key");
    InstI18nLocale *locale = inst_i18n_locale_new(set, quirk_en, 2);
    InstI18nString served;
    Test_Check(locale && inst_i18n_translate(locale, "fr", 1, &served) && !strcmp(served.text, "DISPOSITION 2 JOUEURS:") &&
                   !inst_i18n_translate(locale, "en", 0, &served),
               "the US cart's text is translated from the EU cart's and its own text stands in English");
    inst_i18n_locale_free(locale);
}

static void edge_cases(const char *root)
{
    InstI18nSet *set = inst_i18n_set_new();
    InstI18nSet *absent = inst_i18n_set_new();
    char folder[1024];
    put(folder, sizeof folder, root, "no-such-folder");
    Test_Check(!inst_i18n_set_load(absent, folder, false, NULL) && inst_i18n_set_count(absent) == 0,
               "a folder that does not exist holds no language and is no error");
    Image empty = {calloc(1, ARCHIVE + HEADER), ARCHIVE + HEADER};
    Test_Check(empty.bytes && inst_i18n_extract(set, "us", read_image, &empty, NULL, NULL, NULL) != 0 &&
                   inst_i18n_set_count(set) == 0,
               "an archive with no languages gives nothing");
    free(empty.bytes);
    Test_Check(!inst_i18n_cart_code("unknown", 0) && !inst_i18n_cart_code(NULL, 0) &&
                   !strcmp(inst_i18n_cart_code("us", 0), "en") && !strcmp(inst_i18n_cart_code("eu-x", 2), "it") &&
                   !inst_i18n_cart_code("eu-x", 3) && !strcmp(inst_i18n_cart_code("de", 0), "de") &&
                   !inst_i18n_cart_code("de", 1),
               "a cartridge's archive names its languages by index");
    Image known = build(&us_rev1);
    size_t added = 7;
    Test_Check(inst_i18n_extract(set, "unknown", read_image, &known, NULL, NULL, &added) == 0 && added == 0 &&
                   inst_i18n_set_count(set) == 0,
               "a cartridge the catalogue does not name gives no text");
    Test_Check(inst_i18n_extract(set, "us", read_image, &known, NULL, NULL, NULL) == 0 && inst_i18n_set_count(set) == 1,
               "extracting with no mark finder and no count works");
    free(known.bytes);
    inst_i18n_set_free(absent);
    inst_i18n_set_free(set);
}

int main(int argc, char **argv)
{
    Test_Check(argc == 2, "usage: test_i18n <work folder>");
    char root[1024];
    snprintf(root, sizeof root, "%s/i18n-XXXXXX", argv[1]);
    Test_Check(mkdir(argv[1], 0755) == 0 || access(argv[1], F_OK) == 0, "the work folder exists");
    Test_Check(mkdtemp(root) != NULL, "a private work folder is made");
    multi_rom_extraction(root);
    locale_and_fallback(root);
    bytes_round_trip(root);
    edits_stand(root);
    mod_languages(root);
    case_folding();
    edge_cases(root);
    clear(root);
    puts("i18n module: ok");
    return 0;
}
