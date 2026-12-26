/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The award and match commands on a real MoTech console with hostile arguments, and the match spec
 * text form under truncation and mutation. */
#include "qcommon/com_award.h"
#include "qcommon/com_matchspec.h"

#include <limits.h>

#include "../test_text.h"
#include "deep_check.h"

typedef struct {
    bool present[COM_PROFILES];
    uint64_t bits[COM_PROFILES][COM_AWARD_BANKS];
    int starts;
    char last[512];
} World;

static bool present(void *context, int profile) {
    EXPECT(profile >= 0 && profile < COM_PROFILES);
    if (profile < 0 || profile >= COM_PROFILES)
        return false;
    return ((World *)context)->present[profile];
}

static bool get(void *context, int profile, Com_AwardBank bank, int index) {
    EXPECT(index >= 0 && index < Com_AwardBankCount(bank));
    if (profile < 0 || profile >= COM_PROFILES || (unsigned)bank >= COM_AWARD_BANKS || index < 0 ||
        index >= 64)
        return false;
    return (((World *)context)->bits[profile][bank] >> (unsigned)index & 1u) != 0;
}

static void set(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    EXPECT(index >= 0 && index < Com_AwardBankCount(bank));
    if (profile < 0 || profile >= COM_PROFILES || (unsigned)bank >= COM_AWARD_BANKS || index < 0 ||
        index >= 64)
        return;
    uint64_t *bits = &((World *)context)->bits[profile][bank];
    const uint64_t bit = (uint64_t)1 << (unsigned)index;
    *bits = on ? *bits | bit : *bits & ~bit;
}

static void capture(void *user, const char *text) {
    World *world = user;
    Test_Text(world->last, sizeof world->last, "%s", text);
}

static bool start(void *context, const Com_MatchSpec *spec, char *err, size_t err_size) {
    EXPECT(Com_MatchSpecValidate(spec, NULL, 0));
    ++((World *)context)->starts;
    return true;
}

static void run(MoTechConsole *console, const char *text) {
    (void)motech_console_exec(console, text);
}

/* A bank number no enumerator names, as a corrupt caller would hand it over. */
static Com_AwardBank raw_bank(int number) {
    Com_AwardBank bank;
    _Static_assert(sizeof bank == sizeof number, "bank is int sized");
    memcpy(&bank, &number, sizeof bank);
    return bank;
}

static void awards(MoTechConsole *console, World *world) {
    const Com_AwardStore store = {present, get, set};
    const Com_AwardStore partial = {present, get, NULL};
    Com_AwardConsole award;
    EXPECT(!Com_AwardConsoleInit(NULL, console, &store, world));
    EXPECT(!Com_AwardConsoleInit(&award, NULL, &store, world));
    EXPECT(!Com_AwardConsoleInit(&award, console, NULL, world));
    EXPECT(!Com_AwardConsoleInit(&award, console, &partial, world));
    EXPECT(Com_AwardConsoleInit(&award, console, &store, world));
    EXPECT(Com_AwardBankName(raw_bank(-1)) == NULL && Com_AwardBankName(COM_AWARD_BANKS) == NULL);
    EXPECT(Com_AwardBankCount(raw_bank(INT_MAX)) == 0);
    EXPECT(Com_AwardMask(NULL, 0, COM_AWARD_BADGE) == 0);
    EXPECT(Com_AwardMask(&award, -1, COM_AWARD_BADGE) == 0 &&
           Com_AwardMask(&award, INT_MAX, COM_AWARD_BADGE) == 0);
    EXPECT(!Com_AwardSetMask(&award, 0, COM_AWARD_BADGE, 1));
    world->present[0] = world->present[2] = true;
    EXPECT(!Com_AwardSetMask(&award, 0, COM_AWARD_BANKS, 1));

    run(console, "badge mask 0xFFFFFFFFFFFFFFFF");
    EXPECT(world->bits[0][COM_AWARD_BADGE] == UINT64_C(0xFFFFFFFFF) &&
           world->bits[1][COM_AWARD_BADGE] == 0);
    EXPECT(world->bits[2][COM_AWARD_BADGE] == world->bits[0][COM_AWARD_BADGE]);
    run(console, "badge none");
    static const char *const refused[] = {
        "badge mask",        "badge mask 0x",    "badge mask 10000000000000000",
        "badge mask -1",     "badge mask g",     "badge grant",
        "badge grant -1",    "badge grant 36",   "badge grant 4294967296",
        "badge grant 1 4",   "badge grant 1 -1", "badge grant 1 1",
        "badge grant 1 0 0", "badge wipe",       "badge all 0 0",
        "medal grant 14",    "unlock grant 32",  "icon grant +1",
    };
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i)
        run(console, refused[i]);
    for (int p = 0; p < COM_PROFILES; ++p)
        for (int b = 0; b < COM_AWARD_BANKS; ++b)
            EXPECT(world->bits[p][b] == 0);
    run(console, "unlock grant 31 2");
    EXPECT(world->bits[2][COM_AWARD_UNLOCK] == 0x80000000u);
    run(console, "unlock revoke all all");
    EXPECT(world->bits[2][COM_AWARD_UNLOCK] == 0);

    char huge[4096];
    memset(huge, 'z', sizeof huge - 1u);
    huge[sizeof huge - 1u] = '\0';
    memcpy(huge, "badge grant ", 12);
    run(console, huge);
    EXPECT(strlen(world->last) < COM_AWARD_LINE);

    Com_AwardConsoleShutdown(&award);
    Com_AwardConsoleShutdown(&award);
    Com_AwardConsoleShutdown(NULL);
}

static const char k_line[] =
    "map=27 mode=2 players=0 bots=4 skill=2 min=120 frags=999 tags=0 views=4 chars=0,3,8,18 "
    "weapons=-,21,-,0";

static void parse_text(const char *text) {
    Com_MatchSpec spec;
    Com_MatchSpecDefault(&spec);
    const Com_MatchSpec before = spec;
    char err[64] = "";
    if (!Com_MatchSpecParse(&spec, text, err, sizeof err)) {
        EXPECT(memcmp(&spec, &before, sizeof spec) == 0 && err[0] != '\0');
        return;
    }
    char line[256];
    EXPECT(Com_MatchSpecValidate(&spec, err, sizeof err));
    EXPECT(Com_MatchSpecFormat(&spec, line, sizeof line) > 0);
    Com_MatchSpec again;
    EXPECT(Com_MatchSpecParse(&again, line, err, sizeof err) &&
           memcmp(&spec, &again, sizeof spec) == 0);
}

static void specs(void) {
    char work[sizeof k_line];
    for (size_t n = 0; n < sizeof k_line; ++n) {
        char *cut = deep_copy(k_line, n + 1u);
        cut[n] = '\0';
        parse_text(cut);
        free(cut);
    }
    static const char bytes[] = {'\0', ' ', '=', ',', '-', '9', 'a', '%', '"', '\x80', '\xff'};
    for (size_t at = 0; at + 1u < sizeof k_line; ++at) {
        for (size_t b = 0; b < sizeof bytes; ++b) {
            memcpy(work, k_line, sizeof k_line);
            work[at] = bytes[b];
            parse_text(work);
        }
    }
    parse_text("map=1 map=1");
    parse_text("=");
    parse_text("map=");
    parse_text("%s%n=%s");
    parse_text("map=99999999999999999999");

    Com_MatchSpec spec;
    Com_MatchSpecDefault(&spec);
    char err[8];
    char huge[1024];
    memset(huge, 'x', sizeof huge - 1u);
    huge[sizeof huge - 1u] = '\0';
    EXPECT(!Com_MatchSpecParse(&spec, huge, err, sizeof err) && strlen(err) == sizeof err - 1u);
    EXPECT(!Com_MatchSpecParse(NULL, k_line, NULL, 0) && !Com_MatchSpecParse(&spec, NULL, NULL, 0));
    for (int field = 0; field <= COM_MATCH_FIELDS; ++field) {
        EXPECT(!Com_MatchSpecSet(&spec, (Com_MatchField)field, huge, err, sizeof err));
        EXPECT(!Com_MatchSpecSet(&spec, (Com_MatchField)field, "", NULL, 0));
        EXPECT(!Com_MatchSpecSet(&spec, (Com_MatchField)field, NULL, err, sizeof err));
        EXPECT(!Com_MatchSpecSet(NULL, (Com_MatchField)field, "1", err, sizeof err));
    }

    int seats[COM_MATCH_SEATS];
    for (int i = 0; i < COM_MATCH_SEATS; ++i)
        seats[i] = 7;
    static const char *const bad_seats[] = {
        "", ",", "0,", ",0", "0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16", "19", "-2", "0,,1"};
    for (size_t i = 0; i < sizeof bad_seats / sizeof *bad_seats; ++i)
        EXPECT(!Com_MatchParseSeats(bad_seats[i], Com_MatchCharacterFind, seats, NULL, err,
                                    sizeof err));
    EXPECT(!Com_MatchParseSeats(huge, Com_MatchCharacterFind, seats, "w", err, sizeof err));
    EXPECT(seats[0] == 7 && seats[COM_MATCH_SEATS - 1] == 7);
    EXPECT(Com_MatchParseSeats("random,-", Com_MatchCharacterFind, seats, "w", NULL, 0));
    EXPECT(seats[0] == -1 && seats[1] == -1 && seats[2] == 7);

    int n = 5;
    EXPECT(!Com_MatchParseInt("2147483648", INT_MIN, INT_MAX, &n) && n == 5);
    EXPECT(Com_MatchParseInt("-2147483648", INT_MIN, INT_MAX, &n) && n == INT_MIN);
    EXPECT(!Com_MatchParseInt(NULL, 0, 1, &n) && !Com_MatchParseInt("1", 0, 1, NULL));
    EXPECT(Com_MatchLevelFind(NULL) == -1 && Com_MatchLevelFind(huge) == -1 &&
           Com_MatchLevelFind("36") == -1);
    EXPECT(Com_MatchLevelFind("The___Pit") == 18 && Com_MatchWeaponFind("CEREBRAL   BORE") == 18);
    EXPECT(Com_MatchWeaponFind(NULL) == -1 && Com_MatchWeaponFind(huge) == -1 &&
           Com_MatchModeFind(huge) == 0);
    EXPECT(Com_MatchLevelName(INT_MIN) == NULL && Com_MatchWeaponName(COM_MATCH_WEAPONS) == NULL);
    EXPECT(Com_MatchDemoCharacter(-1) == -1 && Com_MatchCameras(NULL) == 0);
    EXPECT(!Com_MatchSpecDemo(SIZE_MAX, &spec) && !Com_MatchSpecDemo(0, NULL));
    for (size_t i = 0; i < COM_MATCH_DEMOS; ++i)
        EXPECT(Com_MatchSpecDemo(i, &spec) && Com_MatchSpecValidate(&spec, NULL, 0));

    char line[256];
    const size_t length = Com_MatchSpecFormat(&spec, line, sizeof line);
    EXPECT(length > 0);
    for (size_t capacity = 1; capacity <= length + 1u; ++capacity) {
        char *out = malloc(capacity);
        if (!out)
            exit(2);
        EXPECT(Com_MatchSpecFormat(&spec, out, capacity) == (capacity > length ? length : 0));
        free(out);
    }
    spec.characters[0] = INT_MAX;
    spec.weapons[0] = INT_MAX;
    EXPECT(!Com_MatchSpecValidate(&spec, err, sizeof err));
    EXPECT(!Com_MatchSpecValidate(NULL, NULL, 0));
    const char *args[] = {"4", NULL};
    EXPECT(!Com_MatchSpecDemoArgs(&spec, 2, args, err, sizeof err));
    EXPECT(!Com_MatchSpecDemoArgs(&spec, -1, args, err, sizeof err));
    EXPECT(!Com_MatchSpecDemoArgs(&spec, INT_MAX, args, err, sizeof err));
    EXPECT(!Com_MatchSpecDemoArgs(&spec, 1, NULL, err, sizeof err));
}

static void match_commands(MoTechConsole *console, World *world) {
    Com_MatchConsole match;
    EXPECT(!Com_MatchConsoleInit(NULL, console, start, NULL, NULL, world));
    EXPECT(!Com_MatchConsoleInit(&match, NULL, start, NULL, NULL, world));
    EXPECT(Com_MatchConsoleInit(&match, console, start, NULL, NULL, world));
    static const char *const names[] = {"map",        "mode",  "players",   "bots",      "weapons",
                                        "views",      "skill", "timelimit", "fraglimit", "taglimit",
                                        "characters", "demo",  "matchspec", "endmatch"};
    static const char *const values[] = {
        "", "-1", "999999999999999999999", "%s%n%s", "a b c d e f", "0,0,0,0,0", "nan"};
    for (size_t c = 0; c < sizeof names / sizeof *names; ++c) {
        for (size_t v = 0; v < sizeof values / sizeof *values; ++v) {
            char text[128];
            Test_Text(text, sizeof text, "%s %s", names[c], values[v]);
            run(console, text);
            EXPECT(Com_MatchSpecValidate(&match.spec, NULL, 0));
        }
    }
    const int starts = world->starts;
    run(console, "demo 4 4 the-pit bloodlust");
    EXPECT(world->starts == starts + 1);
    run(console, "demo 4 5");
    EXPECT(world->starts == starts + 1);
    Com_MatchConsoleShutdown(&match);
    Com_MatchConsoleShutdown(&match);
    Com_MatchConsoleShutdown(NULL);
}

int main(void) {
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    MoTechConsole *console = motech_console_create(cvars);
    if (!cvars || !console)
        return 2;
    World world = {0};
    motech_console_set_output(console, capture, &world);
    awards(console, &world);
    specs();
    match_commands(console, &world);
    motech_console_destroy(console);
    motech_cvar_registry_destroy(cvars);
    return deep_failures ? 1 : 0;
}
