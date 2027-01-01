/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The award commands (com_award.h) over every award of every profile, and the match commands
 * (com_matchcmd.c) with their refusals, on a real MoTech console with a fake profile store and a
 * fake game. */
#include "../test_text.h"
#include "motech/engine.h"
#include "qcommon/com_award.h"
#include "qcommon/com_matchspec.h"
#include "test_check.h"

#include <stdio.h>
#include <string.h>

static char last[256];
static int lines;

static void capture(void *user, const char *text) {
    (void)user;
    Test_Text(last, sizeof last, "%s", text);
    ++lines;
}

static MoTechConsole *console;

/* Runs one command and tells whether the last line it printed holds expected. */
static bool says(const char *command, const char *expected) {
    last[0] = '\0';
    (void)motech_console_exec(console, command);
    if (strstr(last, expected))
        return true;
    (void)fprintf(stderr, "%s printed \"%s\"\n", command, last);
    return false;
}

static uint64_t bank_bits[COM_PROFILES][COM_AWARD_BANKS];
static bool in_use[COM_PROFILES];
static int writes;

static bool fake_present(void *context, int profile) {
    (void)context;
    Test_Check(profile >= 0 && profile < COM_PROFILES, "profile in range");
    return in_use[profile];
}

static bool fake_get(void *context, int profile, Com_AwardBank bank, int index) {
    (void)context;
    Test_Check(index >= 0 && index < Com_AwardBankCount(bank), "award in range");
    return (bank_bits[profile][bank] & (uint64_t)1 << (unsigned)index) != 0;
}

static void fake_set(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    (void)context;
    Test_Check(index >= 0 && index < Com_AwardBankCount(bank) && in_use[profile],
               "a write stays inside the profile");
    const uint64_t bit = (uint64_t)1 << (unsigned)index;
    bank_bits[profile][bank] =
        on ? bank_bits[profile][bank] | bit : bank_bits[profile][bank] & ~bit;
    ++writes;
}

static const Com_AwardStore store = {fake_present, fake_get, fake_set};

static void every_award(void) {
    memset(in_use, true, sizeof in_use);
    static const int counts[COM_AWARD_BANKS] = {36, 14, 36, 32};
    for (int bank = 0; bank < COM_AWARD_BANKS; ++bank) {
        const char *name = Com_AwardBankName((Com_AwardBank)bank);
        const int count = Com_AwardBankCount((Com_AwardBank)bank);
        Test_Check(name && count == counts[bank], "bank shape");
        char command[64], expected[96];
        for (int profile = 0; profile < COM_PROFILES; ++profile)
            for (int award = 0; award < count; ++award) {
                Test_Text(command, sizeof command, "%s grant %d %d", name, award, profile);
                Test_Text(expected, sizeof expected, "%s profile %d: 0x%llx (1 of %d)", name,
                          profile, 1ULL << (unsigned)award, count);
                Test_Check(says(command, expected), "one award granted");
                Test_Check(bank_bits[profile][bank] == 1ULL << (unsigned)award &&
                               bank_bits[(profile + 1) % COM_PROFILES][bank] == 0,
                           "no other profile is touched");
                Test_Text(command, sizeof command, "%s revoke %d %d", name, award, profile);
                Test_Check(says(command, "0x0 (0 of") && bank_bits[profile][bank] == 0,
                           "and revoked");
            }
        const unsigned long long full = (1ULL << (unsigned)count) - 1;
        Test_Text(command, sizeof command, "%s mask ffffffffffffffff", name);
        Test_Text(expected, sizeof expected, "%s profile %d: 0x%llx (%d of %d)", name, COM_PROFILES - 1, full,
                  count, count);
        Test_Check(says(command, expected), "bits past the bank are dropped");
        for (int profile = 0; profile < COM_PROFILES; ++profile)
            Test_Check(bank_bits[profile][bank] == full, "all profiles by default");
        Test_Text(command, sizeof command, "%s none all", name);
        Test_Check(says(command, "0x0 (0 of"), "none clears");
        Test_Text(command, sizeof command, "%s grant all 2", name);
        Test_Check(says(command, "profile 2: 0x") && bank_bits[2][bank] == full, "grant all");
        Test_Text(command, sizeof command, "%s revoke all 2", name);
        Test_Check(says(command, "profile 2: 0x0") && bank_bits[2][bank] == 0, "revoke all");
        Test_Text(command, sizeof command, "%s all 1", name);
        Test_Check(says(command, "profile 1: 0x") && bank_bits[1][bank] == full,
                   "all sets the bank");
        Test_Text(command, sizeof command, "%s none", name);
        Test_Check(says(command, "0x0"), "cleared again");
        Test_Check(says(name, "profile 7: 0x0"), "a bare command lists");

        Test_Text(command, sizeof command, "%s grant %d", name, count);
        Test_Check(says(command, "no such"), "one past the last award");
        Test_Text(command, sizeof command, "%s revoke -1", name);
        Test_Check(says(command, "no such"), "below the first award");
    }
}

static void award_refusals(const Com_AwardConsole *award) {
    memset(bank_bits, 0, sizeof bank_bits);
    writes = 0;
    static const char *const refused[][2] = {
        {"badge grant", "usage: badge grant <0-35|all> [profile]"},
        {"medal revoke", "usage: medal revoke <0-13|all> [profile]"},
        {"badge grant x", "no such character badge \"x\""},
        {"badge grant 4294967296", "no such character badge"},
        {"badge mask", "usage: badge mask <hex>"},
        {"badge mask 0x", "usage: badge mask <hex>"},
        {"badge mask g", "usage: badge mask <hex>"},
        {"badge mask -1", "usage: badge mask <hex>"},
        {"badge mask 10000000000000000", "usage: badge mask <hex>"},
        {"badge mask 00000000000000001", "usage: badge mask <hex>"},
        {"badge explode", "usage: badge <list|grant|revoke|mask|all|none>"},
        {"badge GRANT 1", "usage: badge <list"},
        {"badge list 8", "no such profile \"8\""},
        {"badge list -1", "no such profile \"-1\""},
        {"badge list 99999999999999999999", "no such profile"},
        {"badge all ALL", "no such profile \"ALL\""},
        {"badge list 0 1", "badge: too many arguments"},
        {"badge grant 1 0 0", "badge: too many arguments"},
        {"badge mask 1 0 0", "badge: too many arguments"},
        {"badge none 0 0", "badge: too many arguments"},
    };
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i)
        Test_Check(says(refused[i][0], refused[i][1]), refused[i][0]);
    Test_Check(writes == 0, "no refusal writes");

    Test_Check(says("unlock mask 0XaBcDeF01 0", "0xabcdef01"), "either case of hex and prefix");

    memset(in_use, false, sizeof in_use);
    Test_Check(says("icon all", "icon: no profile is in use") &&
                   says("icon list", "icon: no profile is in use") &&
                   says("icon all 2", "icon: profile 2 is not in use"),
               "absent profiles");
    in_use[1] = true;
    lines = 0;
    writes = 0;
    Test_Check(says("icon grant 0", "icon profile 1: 0x1 (1 of 36)") && lines == 1 && writes == 36,
               "all skips the absent profiles");

    Test_Check(!Com_AwardSetMask(award, 0, COM_AWARD_ICON, 1) &&
                   !Com_AwardSetMask(award, -1, COM_AWARD_ICON, 1) &&
                   !Com_AwardSetMask(award, COM_PROFILES, COM_AWARD_ICON, 1) &&
                   !Com_AwardSetMask(award, 1, COM_AWARD_BANKS, 1) &&
                   !Com_AwardSetMask(NULL, 1, COM_AWARD_ICON, 1),
               "a mask outside the store is refused");
    Test_Check(Com_AwardMask(award, -1, COM_AWARD_ICON) == 0 &&
                   Com_AwardMask(award, COM_PROFILES, COM_AWARD_ICON) == 0 &&
                   Com_AwardMask(award, 1, COM_AWARD_BANKS) == 0 &&
                   Com_AwardMask(NULL, 1, COM_AWARD_ICON) == 0 &&
                   Com_AwardMask(award, 1, COM_AWARD_ICON) == 1,
               "a mask outside the store reads empty");
    Test_Check(!Com_AwardBankName(COM_AWARD_BANKS) && Com_AwardBankCount(COM_AWARD_BANKS) == 0,
               "no such bank");
}

static void other_command(MoTechConsole *used, void *user, int argc, const char *const *argv) {
    (void)used;
    (void)user;
    (void)argc;
    (void)argv;
}

static void awards(void) {
    const size_t builtin = motech_console_command_count(console);
    Com_AwardConsole award, second;
    Com_AwardStore partial = store;
    partial.set = NULL;
    Test_Check(!Com_AwardConsoleInit(&award, console, &partial, NULL) &&
                   !Com_AwardConsoleInit(&award, console, NULL, NULL) &&
                   !Com_AwardConsoleInit(NULL, console, &store, NULL) &&
                   !Com_AwardConsoleInit(&award, NULL, &store, NULL) &&
                   motech_console_command_count(console) == builtin,
               "a missing part registers nothing");

    Test_Check(motech_console_register(console, "unlock", other_command, NULL, "taken") ==
                   MOTECH_OK,
               "taken");
    Test_Check(!Com_AwardConsoleInit(&award, console, &store, NULL) &&
                   motech_console_command_count(console) == builtin + 1,
               "a taken name registers none of the four");
    Test_Check(motech_console_unregister(console, "unlock") == MOTECH_OK, "free again");

    Test_Check(Com_AwardConsoleInit(&award, console, &store, NULL) &&
                   motech_console_command_count(console) == builtin + COM_AWARD_BANKS,
               "four commands");
    Test_Check(!Com_AwardConsoleInit(&second, console, &store, NULL), "not twice");
    every_award();
    award_refusals(&award);
    Com_AwardConsoleShutdown(&award);
    Com_AwardConsoleShutdown(&award);
    Com_AwardConsoleShutdown(NULL);
    Test_Check(motech_console_command_count(console) == builtin, "all removed");
}

static int started, ended;
static Com_MatchSpec started_spec;
static const char *start_reason;
static bool end_refused;

static bool fake_start(void *context, const Com_MatchSpec *spec, char *err, size_t err_size) {
    (void)context;
    if (start_reason) {
        Test_Text(err, err_size, "%s", start_reason);
        return false;
    }
    ++started;
    started_spec = *spec;
    return true;
}

static bool fake_end(void *context, char *err, size_t err_size) {
    (void)context;
    (void)err;
    (void)err_size;
    if (end_refused)
        return false;
    ++ended;
    return true;
}

static void match_fields(const Com_MatchConsole *match) {
    char command[64], expected[64];
    for (int map = 0; map < COM_MATCH_LEVELS; ++map) {
        Test_Text(command, sizeof command, "map %d", map);
        (void)motech_console_exec(console, command);
        Test_Check(started == map + 1 && started_spec.map == map && match->spec.map == map,
                   "each arena starts");
        Test_Text(expected, sizeof expected, "\"map\" is \"%d %s\"", map, Com_MatchLevelName(map));
        Test_Check(says("map", expected), "and is reported");
    }
    static const struct {
        const char *name;
        int top;
        const char *reason;
    } numbers[] = {
        {"skill", COM_MATCH_SKILL_MAX, "difficulty takes 0 to 4"},
        {"timelimit", COM_MATCH_MINUTES_MAX, "minutes take 0 to 120"},
        {"fraglimit", COM_MATCH_LIMIT_MAX, "limits take 0 to 999"},
        {"taglimit", COM_MATCH_LIMIT_MAX, "limits take 0 to 999"},
        {"views", COM_MATCH_VIEWS, "viewports take 0 to 64"},
    };
    (void)motech_console_exec(console, "bots 63"); /* a view for every seat needs every seat filled */
    for (size_t i = 0; i < sizeof numbers / sizeof *numbers; ++i) {
        Test_Text(command, sizeof command, "%s %d", numbers[i].name, numbers[i].top);
        (void)motech_console_exec(console, command);
        Test_Text(expected, sizeof expected, "\"%s\" is \"%d\"", numbers[i].name, numbers[i].top);
        Test_Check(says(numbers[i].name, expected), "the top value holds");
        const Com_MatchSpec before = match->spec;
        Test_Text(command, sizeof command, "%s %d", numbers[i].name, numbers[i].top + 1);
        Test_Check(says(command, numbers[i].reason), "one past the top");
        Test_Text(command, sizeof command, "%s -1", numbers[i].name);
        Test_Check(says(command, numbers[i].reason), "below zero");
        Test_Text(command, sizeof command, "%s 1 2", numbers[i].name);
        Test_Text(expected, sizeof expected, "usage: %s", numbers[i].name);
        Test_Check(says(command, expected) && !memcmp(&before, &match->spec, sizeof before),
                   "usage changes nothing");
    }
    (void)motech_console_exec(console, "views 4; bots 3");
}

static void match_seats(const Com_MatchConsole *match) {
    Test_Check(says("players", "\"players\" is \"1\" (bots \"3\")"), "default seats");
    Test_Check(says("bots 64", "1 players seat 0 to 63 bots, not 64") && match->spec.bots == 3,
               "the seats must hold everyone");
    (void)motech_console_exec(console, "players 0");
    Test_Check(match->spec.players == 0 && match->spec.bots == 3,
               "a demo keeps a demo count of bots");
    Test_Check(says("bots 1", "a demo seats 2 to 64 bots, not 1"), "too few demo bots");
    (void)motech_console_exec(console, "views 0");
    (void)motech_console_exec(console, "bots 2");
    Test_Check(match->spec.bots == 2, "two demo bots");
    Test_Check(says("views 3", "3 cameras need 3 bots"), "a camera per bot at most");
    for (int players = 1; players <= COM_MATCH_HUMANS; ++players) {
        char command[32];
        Test_Text(command, sizeof command, "players %d", players);
        (void)motech_console_exec(console, command);
        Test_Check(match->spec.players == players && match->spec.bots == (players < COM_MATCH_FILL ? COM_MATCH_FILL - players : 0),
                   "bots fill");
    }
    (void)motech_console_exec(console, "players 0");
    Test_Check(match->spec.bots == COM_MATCH_FILL, "no bots becomes a full demo");
    Test_Check(says("players 9", "players take 0 to 8") && says("bots 65", "bots take 0 to 64") &&
                   says("bots", "\"bots\" is \"4\"") && says("views", "\"views\" is \"0\""),
               "ranges and queries");

    (void)motech_console_exec(console, "weapons warhammer,-,random,boomerang");
    Test_Check(says("weapons", "\"weapons\" is \"0,-,-,1\""), "names, gaps and an alias");
    (void)motech_console_exec(console, "characters 18,0");
    Test_Check(says("characters", "\"characters\" is \"18,0\""),
               "a list is as long as its last chosen seat");
    Test_Check(says("characters 19", "no such character list") &&
                   says("weapons 22", "no such weapon list") &&
                   says("characters 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1",
                        "no such character list") &&
                   match->spec.characters[0] == 18,
               "a refused list changes nothing");
    (void)motech_console_exec(console, "mode bloodlust");
    Test_Check(says("mode", "\"mode\" is \"2 bloodlust\""), "mode by name");
    (void)motech_console_exec(console, "mode 1");
    Test_Check(says("mode", "\"mode\" is \"1 fragtag\"") && says("mode capture", "no such mode") &&
                   says("mode 1 2", "usage: mode <fragtag|bloodlust>") &&
                   says("map 36", "no such arena") && says("map 1 2", "usage: map <arena>") &&
                   says("players 1 2", "usage: players <0-8>"),
               "refusals");

    char expected[256];
    Test_Check(Com_MatchSpecFormat(&match->spec, expected, sizeof expected) > 0 &&
                   says("matchspec", expected),
               "matchspec prints the text form");
}

static void match_start_and_end(Com_MatchConsole *match) {
    const Com_MatchSpec before = match->spec;
    started = 0;
    (void)motech_console_exec(console, "demo 2 1 35 bloodlust");
    Test_Check(started == 1 && started_spec.bots == 2 && started_spec.viewports == 1 &&
                   started_spec.map == 35 && started_spec.players == 0 &&
                   !memcmp(&before, &match->spec, sizeof before),
               "a demo starts and leaves the pending spec");
    Test_Check(says("demo 1", "players take 2 to 64") && says("demo 2 3", "cameras take 1 to 2") &&
                   says("demo 2 0", "cameras take 1 to 2") &&
                   says("demo 2 1 nowhere", "no such arena") &&
                   says("demo 2 1 0 no", "no such mode") && says("demo 2 1 0 1 x", "usage: demo") &&
                   started == 1,
               "refused demos start nothing");

    start_reason = "arena is locked";
    Test_Check(says("map 0", "map: arena is locked") && says("demo", "demo: arena is locked"),
               "the reason is passed on");
    start_reason = "";
    Test_Check(says("map 0", "map: couldn't start the match") &&
                   says("demo", "demo: couldn't start the demo"),
               "a refusal with no reason still speaks");
    start_reason = NULL;

    (void)motech_console_exec(console, "endmatch");
    Test_Check(ended == 1, "ends");
    end_refused = true;
    Test_Check(says("endmatch", "endmatch: couldn't end the match") &&
                   says("endmatch now", "usage: endmatch"),
               "end refusals");
    end_refused = false;

    match->start = NULL;
    match->end = NULL;
    Test_Check(says("map 0", "map: no game is running") &&
                   says("demo", "demo: no game is running") &&
                   says("endmatch", "endmatch: no game is running"),
               "no game");
}

static void matches(void) {
    const size_t builtin = motech_console_command_count(console);
    Com_MatchConsole match, second;
    Test_Check(!Com_MatchConsoleInit(NULL, console, fake_start, fake_end, NULL, NULL) &&
                   !Com_MatchConsoleInit(&match, NULL, fake_start, fake_end, NULL, NULL),
               "a missing part");
    Test_Check(motech_console_register(console, "endmatch", other_command, NULL, "taken") ==
                   MOTECH_OK,
               "taken");
    Test_Check(!Com_MatchConsoleInit(&match, console, fake_start, fake_end, NULL, NULL) &&
                   motech_console_command_count(console) == builtin + 1,
               "a taken last name registers none");
    Test_Check(motech_console_unregister(console, "endmatch") == MOTECH_OK, "free again");

    Test_Check(Com_MatchConsoleInit(&match, console, fake_start, fake_end, NULL, NULL) &&
                   motech_console_command_count(console) == builtin + 16,
               "sixteen commands");
    Test_Check(!Com_MatchConsoleInit(&second, console, fake_start, fake_end, NULL, NULL),
               "not twice");
    match_fields(&match);
    Com_MatchSpecDefault(&match.spec);
    match_seats(&match);
    match_start_and_end(&match);
    Com_MatchConsoleShutdown(&match);
    Com_MatchConsoleShutdown(&match);
    Com_MatchConsoleShutdown(NULL);
    Test_Check(motech_console_command_count(console) == builtin, "all removed");
}

int main(void) {
    MoTechEngine *engine = motech_engine_create(NULL);
    Test_Check(engine != NULL, "engine");
    console = motech_engine_console(engine);
    motech_console_set_output(console, capture, NULL);
    awards();
    matches();
    motech_engine_destroy(engine);
    return 0;
}
