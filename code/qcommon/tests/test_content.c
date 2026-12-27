/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the content header (com_content.h), its rules, its JSON text and every answer of the comparison. */
#include "qcommon/com_content.h"
#include "test_check.h"

#include <stdlib.h>
#include <string.h>

#define DIGEST_A "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
#define DIGEST_B "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"

enum { GAME, TUROK, ARENAS, MOST = 5 };

/** A header with room for more packs. */
typedef struct {
    Com_ContentManifest header;
    Com_ContentPack packs[MOST];
} Side;

/**
 * Fills a side with the game, a rompack and a modpak.
 * @param side The side.
 */
static void fill(Side *side)
{
    *side = (Side){
        .header = {.engine_version = "1.1.0", .net_protocol = 1, .sim_abi = DIGEST_A, .pack_count = 3},
        .packs = {
            [GAME] = {COM_CONTENT_GAME, "ragewars", "ragewars", DIGEST_A, DIGEST_B},
            [TUROK] = {COM_CONTENT_ROMPACK, "turok1", "Turok", DIGEST_A, DIGEST_B},
            [ARENAS] = {COM_CONTENT_MODPAK, "arenas", "More Arenas", DIGEST_A, DIGEST_B},
        },
    };
    side->header.packs = side->packs;
}

/**
 * Adds a pack to a side.
 * @param side The side.
 * @param kind The kind of the pack.
 * @param id Its id and title.
 * @param gameplay Its gameplay digest.
 */
static void add(Side *side, Com_ContentKind kind, const char *id, const char *gameplay)
{
    Com_ContentPack *pack = &side->packs[side->header.pack_count++];
    *pack = (Com_ContentPack){.kind = kind, .cosmetic = DIGEST_A};
    memcpy(pack->id, id, strlen(id) + 1);
    memcpy(pack->title, id, strlen(id) + 1);
    memcpy(pack->gameplay, gameplay, sizeof pack->gameplay);
}

/**
 * Compares two sides and checks the answer.
 * @param wanted The side of the match.
 * @param mine The side of the player.
 * @param verdict The verdict to expect.
 * @param id The id of the pack that is the cause.
 * @param message A part of the message for the player.
 */
static void expect(const Side *wanted, const Side *mine, Com_ContentVerdict verdict, const char *id, const char *message)
{
    Com_ContentAnswer answer;
    const Com_ContentVerdict got = Com_ContentCompare(&wanted->header, &mine->header, &answer);
    if (got != verdict || answer.verdict != verdict || strcmp(answer.id, id) != 0 || !strstr(answer.message, message))
        (void)fprintf(stderr, "%s for %s: %s\n", Com_ContentVerdictName(got), answer.id, answer.message);
    Test_Check(got == verdict && answer.verdict == verdict, Com_ContentVerdictName(verdict));
    Test_Check(!strcmp(answer.id, id), "the pack that is the cause");
    Test_Check(strstr(answer.message, message) != nullptr, message);
}

/** The builds decide first, and the version alone decides nothing. */
static void builds(void)
{
    Side wanted, mine;
    fill(&wanted);
    fill(&mine);
    expect(&wanted, &mine, COM_CONTENT_MATCH, "", "");
    memcpy(mine.header.engine_version, "1.1.1", sizeof "1.1.1");
    expect(&wanted, &mine, COM_CONTENT_MATCH, "", "");
    mine.header.net_protocol = 2;
    mine.header.pack_count = 1; /* the protocol is named before the missing packs */
    expect(&wanted, &mine, COM_CONTENT_PROTOCOL_MISMATCH, "", "runs on MonkeyWars 1.1.0 and you have 1.1.1");
    fill(&mine);
    memcpy(mine.header.sim_abi, DIGEST_B, sizeof DIGEST_B);
    expect(&wanted, &mine, COM_CONTENT_PROTOCOL_MISMATCH, "", "another build");
}

/** A missing pack is named by its kind, and a pack that only the player has is no cause. */
static void missing_packs(void)
{
    Side wanted, mine;
    fill(&wanted);
    fill(&mine);
    mine.header.pack_count = TUROK;
    expect(&wanted, &mine, COM_CONTENT_MISSING_ROMPACK, "turok1", "Put your own ROM of that game in the roms folder");
    mine.header.pack_count = ARENAS;
    expect(&wanted, &mine, COM_CONTENT_MISSING_MODPAK, "arenas", "packs/arenas/arenas.modpak");
    expect(&mine, &wanted, COM_CONTENT_MATCH, "", "");
    fill(&mine);
    mine.packs[TUROK].kind = COM_CONTENT_MODPAK;
    expect(&wanted, &mine, COM_CONTENT_MISSING_ROMPACK, "turok1", "nobody can send it");
    Test_Check(Com_ContentMayTransfer(COM_CONTENT_MODPAK), "a modpak may travel");
    static const Com_ContentKind kept[] = {COM_CONTENT_GAME, COM_CONTENT_ROMPACK, COM_CONTENT_OVERRIDES, COM_CONTENT_MOD};
    for (size_t i = 0; i < sizeof kept / sizeof kept[0]; ++i)
        Test_Check(!Com_ContentMayTransfer(kept[i]), Com_ContentKindName(kept[i]));
}

/** Gameplay is exact everywhere. A cosmetic difference counts on a strict match alone. */
static void changed_packs(void)
{
    Side wanted, mine;
    static const char *const messages[] = {[GAME] = "games/ragewars", [TUROK] = "Your copy of Turok",
                                           [ARENAS] = "Your copy of More Arenas"};
    for (size_t i = GAME; i <= ARENAS; ++i) {
        fill(&wanted);
        fill(&mine);
        memcpy(mine.packs[i].gameplay, DIGEST_B, sizeof DIGEST_B);
        expect(&wanted, &mine, COM_CONTENT_CONTENT_MISMATCH, mine.packs[i].id, messages[i]);
        fill(&mine);
        memcpy(mine.packs[i].cosmetic, DIGEST_A, sizeof DIGEST_A);
        expect(&wanted, &mine, COM_CONTENT_MATCH, "", "");
        mine.header.strict = true; /* the match decides, not the player */
        expect(&wanted, &mine, COM_CONTENT_MATCH, "", "");
        wanted.header.strict = true;
        expect(&wanted, &mine, COM_CONTENT_CONTENT_MISMATCH, mine.packs[i].id, "pictures or sounds");
    }
    fill(&mine);
    memcpy(mine.packs[GAME].id, "othergame", sizeof "othergame");
    expect(&wanted, &mine, COM_CONTENT_CONTENT_MISMATCH, "ragewars", "same cartridge versions");
}

/** Overrides that only change the look pass, unless the match is strict. Gameplay in them never passes unseen. */
static void overrides(void)
{
    Side wanted, mine;
    fill(&wanted);
    fill(&mine);
    add(&mine, COM_CONTENT_OVERRIDES, "ragewars", COM_CONTENT_NO_FILES);
    expect(&wanted, &mine, COM_CONTENT_MATCH, "", "");
    expect(&mine, &wanted, COM_CONTENT_MATCH, "", "");
    wanted.header.strict = true;
    expect(&wanted, &mine, COM_CONTENT_CONTENT_MISMATCH, "ragewars", "allows no changes of your own");
    wanted.header.strict = false;
    memcpy(mine.packs[MOST - 2].gameplay, DIGEST_B, sizeof DIGEST_B);
    expect(&wanted, &mine, COM_CONTENT_CONTENT_MISMATCH, "ragewars", "levels, models or rules in overrides/ragewars");
    expect(&mine, &wanted, COM_CONTENT_CONTENT_MISMATCH, "ragewars", "overrides/ragewars");
}

/** The active mod must be the same, with the same gameplay files. */
static void mods(void)
{
    Side wanted, mine;
    fill(&wanted);
    fill(&mine);
    memcpy(wanted.header.fs_game, "arcade", sizeof "arcade");
    add(&wanted, COM_CONTENT_MOD, "arcade", DIGEST_A);
    expect(&wanted, &mine, COM_CONTENT_CONTENT_MISMATCH, "arcade", "Install it in mods/arcade");
    expect(&mine, &wanted, COM_CONTENT_CONTENT_MISMATCH, "arcade", "Choose Vanilla");
    memcpy(mine.header.fs_game, "arcade", sizeof "arcade");
    add(&mine, COM_CONTENT_MOD, "arcade", DIGEST_A);
    expect(&wanted, &mine, COM_CONTENT_MATCH, "", "");
    memcpy(mine.packs[MOST - 2].gameplay, DIGEST_B, sizeof DIGEST_B);
    expect(&wanted, &mine, COM_CONTENT_CONTENT_MISMATCH, "arcade", "Your copy of arcade");
}

/** The text of a header reads back as the same header and writes the same bytes. */
static void round_trip(void)
{
    Side side;
    fill(&side);
    side.header.strict = true;
    memcpy(side.header.fs_game, "arcade", sizeof "arcade");
    add(&side, COM_CONTENT_MOD, "arcade", DIGEST_A);
    add(&side, COM_CONTENT_OVERRIDES, "ragewars", COM_CONTENT_NO_FILES);
    size_t length = 0, again = 0;
    char *text = Com_ContentWrite(&side.header, &length);
    Test_Check(text && length == strlen(text), "a header is written");
    static const char *const members[] = {"\"schema\":\"monkeywars.content/1\"", "\"engine_version\":\"1.1.0\"",
                                          "\"net_protocol\":1", "\"sim_abi\":\"aaaa", "\"fs_game\":\"arcade\"",
                                          "\"strict\":true", "\"kind\":\"rompack\"", "\"gameplay_sha256\":\"aaaa"};
    for (size_t i = 0; i < sizeof members / sizeof members[0]; ++i)
        Test_Check(strstr(text, members[i]) != nullptr, members[i]);
    Com_ContentManifest read;
    char why[160] = "";
    Test_Check(Com_ContentRead(text, length, &read, why, sizeof why), why);
    Test_Check(read.pack_count == side.header.pack_count && read.strict && read.net_protocol == 1, "it reads back");
    for (size_t i = 0; i < read.pack_count; ++i)
        Test_Check(read.packs[i].kind == side.packs[i].kind && !strcmp(read.packs[i].id, side.packs[i].id) &&
                       !strcmp(read.packs[i].title, side.packs[i].title) &&
                       !strcmp(read.packs[i].gameplay, side.packs[i].gameplay) &&
                       !strcmp(read.packs[i].cosmetic, side.packs[i].cosmetic),
                   side.packs[i].id);
    char *second = Com_ContentWrite(&read, &again);
    Test_Check(second && again == length && !memcmp(second, text, length), "equal headers give equal bytes");
    free(second);
    free(text);
    Com_ContentFree(&read);
    Test_Check(!read.packs && !read.pack_count, "a freed header is empty");
    Com_ContentFree(&read);
}

/** Every rule of a header refuses the header that breaks it. */
static void rules(void)
{
    enum { VERSION, PROTOCOL, ABI, MOD_NAME, NO_GAME, LONE_MOD, TWICE, BOTH_KINDS, ID, TITLE, DIGEST, KIND, RULES };
    static const char *const faults[RULES] = {
        [VERSION] = "engine_version", [PROTOCOL] = "net_protocol", [ABI] = "sim_abi",    [MOD_NAME] = "fs_game is",
        [NO_GAME] = "no game",        [LONE_MOD] = "do not agree", [TWICE] = "twice",    [BOTH_KINDS] = "twice",
        [ID] = "valid id",            [TITLE] = "valid title",     [DIGEST] = "digest",  [KIND] = "no kind"};
    for (int rule = 0; rule < RULES; ++rule) {
        Side side;
        fill(&side);
        char why[160] = "";
        size_t length = 0;
        Test_Check(Com_ContentValid(&side.header, why, sizeof why) && !why[0], "a whole header has no fault");
        switch (rule) {
        case VERSION: memcpy(side.header.engine_version, "1.1", sizeof "1.1"); break;
        case PROTOCOL: side.header.net_protocol = 0; break;
        case ABI: side.header.sim_abi[0] = 'A'; break;
        case MOD_NAME: memcpy(side.header.fs_game, "../up", sizeof "../up"); break;
        case NO_GAME: side.packs[GAME].kind = COM_CONTENT_OVERRIDES; break;
        case LONE_MOD: add(&side, COM_CONTENT_MOD, "arcade", DIGEST_A); break;
        case TWICE: add(&side, COM_CONTENT_GAME, "ragewars", DIGEST_A); break;
        case BOTH_KINDS: add(&side, COM_CONTENT_MODPAK, "turok1", DIGEST_A); break;
        case ID: side.packs[TUROK].id[0] = '/'; break;
        case TITLE: side.packs[TUROK].title[0] = '\n'; break;
        case DIGEST: side.packs[ARENAS].cosmetic[63] = '\0'; break;
        default: side.packs[ARENAS].kind = COM_CONTENT_KIND_COUNT; break;
        }
        Test_Check(!Com_ContentValid(&side.header, why, sizeof why) && strstr(why, faults[rule]), faults[rule]);
        Test_Check(!Com_ContentWrite(&side.header, &length), "a broken header is not written");
    }
    static const char *const versions[] = {"", "1", "1..0", "1.1.0-", "1.1.0 ", "v1.1.0", "1.1.0.4"};
    for (size_t i = 0; i < sizeof versions / sizeof versions[0]; ++i) {
        Side side;
        fill(&side);
        memcpy(side.header.engine_version, versions[i], strlen(versions[i]) + 1);
        char why[160] = "";
        Test_Check(!Com_ContentValid(&side.header, why, sizeof why), versions[i]);
    }
    Side side;
    fill(&side);
    memcpy(side.header.engine_version, "1.2.0-beta.1+4.gabc", sizeof "1.2.0-beta.1+4.gabc");
    char why[160] = "";
    Test_Check(Com_ContentValid(&side.header, why, sizeof why), "a version with a tail");
}

/**
 * Changes one piece of a good text and checks that the reader refuses it.
 * @param good The good text.
 * @param from The piece.
 * @param to What stands in its place.
 */
static void refused(const char *good, const char *from, const char *to)
{
    char text[4096], why[160] = "";
    const char *at = strstr(good, from);
    Test_Check(at != nullptr, from);
    const int length = snprintf(text, sizeof text, "%.*s%s%s", (int)(at - good), good, to, at + strlen(from));
    Test_Check(length > 0 && (size_t)length < sizeof text, "the text fits");
    Com_ContentManifest read;
    Test_Check(!Com_ContentRead(text, (size_t)length, &read, why, sizeof why) && strstr(why, "refused"), to);
    Test_Check(!read.packs && !read.pack_count && !read.engine_version[0], "nothing is left of a refused header");
}

/** A text from a stranger is read whole or not at all. */
static void hostile_text(void)
{
    Side side;
    fill(&side);
    size_t length = 0;
    char *good = Com_ContentWrite(&side.header, &length);
    Test_Check(good != nullptr, "a good text");
    static const char *const changes[][2] = {
        {"monkeywars.content/1", "monkeywars.content/2"},
        {"\"net_protocol\":1", "\"net_protocol\":\"1\""},
        {"\"net_protocol\":1", "\"net_protocol\":1.5"},
        {"\"net_protocol\":1", "\"net_protocol\":-1"},
        {"\"net_protocol\":1", "\"net_protocol\":4294967297"},
        {"\"net_protocol\":1", "\"net_protocol\":18446744073709551615"},
        {"\"strict\":false", "\"strict\":0"},
        {"\"strict\":false", "\"strict\":false,\"extra\":1"},
        {"\"fs_game\":\"\"", "\"fs_game\":\"\\u0000\""},
        {"\"fs_game\":\"\"", "\"fs_name\":\"\""},
        {"\"kind\":\"rompack\"", "\"kind\":\"floppy\""},
        {"\"kind\":\"rompack\"", "\"kind\":\"a kind that is longer than its buffer\""},
        {"\"kind\":\"rompack\"", "\"kind\":\"rompack\",\"url\":\"x\""},
        {"\"id\":\"turok1\"", "\"id\":\"../turok1\""},
        {"\"id\":\"turok1\"", "\"id\":7"},
        {"{\"cosmetic_sha256\"", "3,{\"cosmetic_sha256\""},
        {"}", ""}};
    for (size_t i = 0; i < sizeof changes / sizeof changes[0]; ++i) refused(good, changes[i][0], changes[i][1]);
    Com_ContentManifest read;
    char why[160] = "";
    Test_Check(!Com_ContentRead("[]", 2, &read, why, sizeof why) && !Com_ContentRead("", 0, &read, why, sizeof why),
               "no object, no header");
    static char big[1024 * 1024 + 1];
    memset(big, ' ', sizeof big);
    Test_Check(!Com_ContentRead(big, sizeof big, &read, why, sizeof why) && strstr(why, "too long"), "a long text");
    free(good);
}

/**
 * Runs the checks.
 * @return 0 when every check passed.
 */
int main(void)
{
    builds();
    missing_packs();
    changed_packs();
    overrides();
    mods();
    round_trip();
    rules();
    hostile_text();
    Test_Check(!Com_ContentVerdictName((Com_ContentVerdict)9) && !Com_ContentKindName(COM_CONTENT_KIND_COUNT),
               "no name for a number that is none");
    Test_Check(!strcmp(Com_ContentVerdictName(COM_CONTENT_MISSING_MODPAK), "MISSING_MODPAK"), "a verdict has its name");
    return 0;
}
