/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the random layers (com_rng.h), SHA-256 (com_sha256.h) and the award console
 * (com_award.h). */
#include "../test_text.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "qcommon/com_award.h"
#include "qcommon/com_rng.h"
#include "qcommon/com_sha256.h"
#include "test_check.h"

#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/* ---- random layers ---- */

/* Runs call in a child process and tells whether it stopped the program. */
static bool stops(void (*call)(void)) {
    const pid_t child = fork();
    Test_Check(child >= 0, "fork");
    if (child == 0) {
        Test_Close(stderr);
        call();
        _exit(0);
    }
    int status = 0;
    Test_Check(waitpid(child, &status, 0) == child, "the child is waited for");
    return WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT;
}

static void call_step(void) {
    (void)Com_RngSharedStep();
}

static void call_event(void) {
    (void)Com_RngSharedEvent();
}

static void call_local(void) {
    (void)Com_RngLocal(COM_RNG_NOISE);
}

static void call_module_past(void) {
    (void)Com_RngLocal(COM_RNG_MODULE_COUNT);
}

static void rng_refusals(void) {
    Test_Check(stops(call_step) && stops(call_event) && stops(call_local),
               "there is no default seed");
    Com_RngReseed(0);
    Test_Check(stops(call_module_past), "a module outside the enum stops the program");
}

/* The event generator is the C runtime generator seeded with 1, past its first three draws. */
static void rng_event(void) {
    static const uint32_t expected[] = {26500, 19169, 15724, 11478};
    static const uint64_t seeds[] = {0, 1, UINT64_MAX};
    for (size_t s = 0; s < sizeof seeds / sizeof *seeds; ++s) {
        Com_RngReseed(seeds[s]);
        for (size_t i = 0; i < sizeof expected / sizeof *expected; ++i)
            Test_Check(Com_RngSharedEvent() == expected[i], "every seed starts the events alike");
    }
}

static void rng_snapshot_edges(void) {
    Com_RngReseed(UINT64_C(0x0102030405060708));
    uint8_t bytes[COM_RNG_SNAPSHOT_BYTES];
    Test_Check(Com_RngSharedWrite(bytes) == MOTECH_OK, "write");
    for (size_t i = 0; i < 8; ++i)
        Test_Check(bytes[i] == 8 - i && bytes[8 + i] == 0, "seed then step, lowest byte first");

    memset(bytes + 8, 0xFF, 8);
    memset(bytes + 24, 0, 4);
    bytes[24] = 1;
    Test_Check(Com_RngSharedRead(bytes, sizeof bytes) == MOTECH_OK &&
                   Com_RngSharedStep() == UINT64_MAX,
               "the last step is read");
    Test_Check(Com_RngSharedEvent() == 41, "the event state is read lowest byte first");
    Com_RngSharedAdvance();
    Test_Check(Com_RngSharedStep() == 0, "the step wraps");

    memset(bytes + 24, 0xFF, 4);
    Test_Check(Com_RngSharedRead(bytes, sizeof bytes) == MOTECH_OK, "a full event state is read");
    Test_Check(Com_RngSharedEvent() <= 0x7FFFU, "and still draws 15 bits");
    Test_Check(Com_RngSharedRead(bytes, sizeof bytes + 1) == MOTECH_ERR_FORMAT,
               "one byte too many is refused");
}

static void rng_keys_and_ranges(void) {
    Com_RngReseed(UINT64_MAX);
    MoTechRng first = Com_RngSharedKeyed(UINT64_MAX, UINT32_MAX, UINT32_MAX);
    const uint32_t drawn = motech_rng_next_u32(&first);
    (void)motech_rng_next_u32(Com_RngSharedAuthority());
    (void)Com_RngSharedEvent();
    MoTechRng again = Com_RngSharedKeyed(UINT64_MAX, UINT32_MAX, UINT32_MAX);
    Test_Check(motech_rng_next_u32(&again) == drawn, "other draws do not move a key");
    MoTechRng swapped_a = Com_RngSharedKeyed(0, 1, 0);
    MoTechRng swapped_b = Com_RngSharedKeyed(0, 0, 1);
    Test_Check(swapped_a.state != swapped_b.state, "entity and tag are not interchangeable");

    MoTechRng *authority = Com_RngSharedAuthority();
    const uint64_t before = authority->state;
    uint32_t out = 7;
    Test_Check(motech_rng_range_u32(authority, 5, 5, &out) == MOTECH_ERR_INVALID &&
                   motech_rng_range_u32(authority, 6, 5, &out) == MOTECH_ERR_INVALID && out == 7 &&
                   authority->state == before,
               "an empty or reversed range draws nothing");
    for (int i = 0; i < 64; ++i) {
        Test_Check(motech_rng_range_u32(authority, 0, 1, &out) == MOTECH_OK && out == 0,
                   "a range of one at zero");
        Test_Check(motech_rng_range_u32(authority, UINT32_MAX - 1, UINT32_MAX, &out) == MOTECH_OK &&
                       out == UINT32_MAX - 1,
                   "a range of one at the top");
    }
}

static void rng_local(void) {
    Com_RngReseed(42);
    uint64_t start[COM_RNG_MODULE_COUNT];
    for (int i = 0; i < COM_RNG_MODULE_COUNT; ++i) {
        start[i] = Com_RngLocal((Com_RngModule)i)->state;
        for (int j = 0; j < i; ++j)
            Test_Check(start[i] != start[j], "each module owns a sequence");
    }
    uint8_t saved[COM_RNG_SNAPSHOT_BYTES];
    Test_Check(Com_RngSharedWrite(saved) == MOTECH_OK, "write");
    (void)motech_rng_next_u32(Com_RngLocal(COM_RNG_SPRITE));
    const uint64_t moved = Com_RngLocal(COM_RNG_SPRITE)->state;
    uint8_t after[COM_RNG_SNAPSHOT_BYTES];
    Test_Check(Com_RngSharedWrite(after) == MOTECH_OK && memcmp(saved, after, sizeof saved) == 0,
               "a local draw leaves the shared record");
    Test_Check(Com_RngSharedRead(saved, sizeof saved) == MOTECH_OK &&
                   Com_RngLocal(COM_RNG_SPRITE)->state == moved,
               "a shared read leaves the local generators");
    Com_RngReseed(42);
    for (int i = 0; i < COM_RNG_MODULE_COUNT; ++i)
        Test_Check(Com_RngLocal((Com_RngModule)i)->state == start[i], "a reseed restarts them");
}

/* ---- SHA-256 ---- */

static void digest_is(const void *data, size_t size, const char *expected) {
    char out[66];
    memset(out, 'x', sizeof out);
    Com_SHA256(data, size, out);
    Test_Check(out[64] == '\0' && out[65] == 'x', "65 bytes are written");
    Test_Check(strcmp(out, expected) == 0, expected);
}

static void sha_vectors(void) {
    static const char two_blocks[] =
        "abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmno"
        "ijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu";
    digest_is(two_blocks, sizeof two_blocks - 1,
              "cf5b16a778af8380036ce59e7b0492370b249b11e8f07a51afac45037afee9d1");
    static const uint8_t high = 0xBD;
    digest_is(&high, 1, "68325720aabd7c82f30f554b313d0570c95accbb7dc4b5aae11204c08ffe732b");

    /* The padding edges: the length still fits at 55 bytes and needs a second block from 56. */
    static const struct {
        size_t size;
        const char *digest;
    } edges[] = {
        {55, "9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318"},
        {56, "b35439a4ac6f0948b6d6f9e3c6af0f5f590ce20f1bde7090ef7970686ec6738a"},
        {63, "7d3e74a05d7db15bce4ad9ec0658ea98e3f06eeecf16b4c6fff2da457ddc2f34"},
        {64, "ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb"},
        {65, "635361c48bb9eab14198e76ea8ab7f1a41685d6ad62aa9146d301d4f17eb0ae0"},
    };
    uint8_t text[65 + 16];
    for (size_t e = 0; e < sizeof edges / sizeof *edges; ++e)
        for (size_t offset = 0; offset < 16; ++offset) {
            memset(text, 'b', sizeof text);
            memset(text + offset, 'a', edges[e].size);
            digest_is(text + offset, edges[e].size, edges[e].digest);
        }
}

static void sha_million(void) {
    uint8_t chunk[1000];
    memset(chunk, 'a', sizeof chunk);
    ComSHA256 state;
    Com_SHA256Begin(&state);
    for (int i = 0; i < 1000; ++i)
        Com_SHA256Update(&state, chunk, sizeof chunk);
    char out[65];
    Com_SHA256End(&state, out);
    Test_Check(strcmp(out, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0") == 0,
               "one million bytes");

    Com_SHA256Begin(&state);
    Com_SHA256End(&state, out);
    Test_Check(strcmp(out, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") == 0,
               "a state is reused with no parts");
}

/* ---- award console ---- */

enum { PRESENT = 2 };

typedef struct {
    uint64_t bits[COM_PROFILES][COM_AWARD_BANKS];
    int present;
    int writes;
} Profiles;

static char last_line[COM_AWARD_LINE];

static bool store_present(void *context, int profile) {
    return profile < ((const Profiles *)context)->present;
}

static bool store_get(void *context, int profile, Com_AwardBank bank, int index) {
    return (((const Profiles *)context)->bits[profile][bank] >> (unsigned)index & 1U) != 0;
}

static void store_set(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    Profiles *profiles = context;
    ++profiles->writes;
    if (on)
        profiles->bits[profile][bank] |= UINT64_C(1) << (unsigned)index;
    else
        profiles->bits[profile][bank] &= ~(UINT64_C(1) << (unsigned)index);
}

static const Com_AwardStore store = {store_present, store_get, store_set};

static void keep_line(void *user, const char *text) {
    (void)user;
    Test_Text(last_line, sizeof last_line, "%s", text);
}

/* Runs a line that the console must refuse with a message and no write. */
static void refused(MoTechConsole *console, const Profiles *profiles, const char *line,
                    const char *message) {
    const int writes = profiles->writes;
    last_line[0] = '\0';
    (void)motech_console_exec(console, line);
    Test_Check(profiles->writes == writes && strstr(last_line, message) != nullptr, line);
}

static void award_banks(void) {
    static const int counts[COM_AWARD_BANKS] = {36, 14, 36, 32};
    Profiles profiles = {.present = PRESENT};
    const Com_AwardConsole award = {.store = store, .context = &profiles};
    for (int b = 0; b < COM_AWARD_BANKS; ++b) {
        const Com_AwardBank bank = (Com_AwardBank)b;
        Test_Check(Com_AwardBankCount(bank) == counts[b], "bank size");
        Test_Check(Com_AwardSetMask(&award, 1, bank, UINT64_MAX), "set every bit");
        const uint64_t full = (UINT64_C(1) << (unsigned)counts[b]) - 1;
        Test_Check(Com_AwardMask(&award, 1, bank) == full, "bits past the count are dropped");
        Test_Check(profiles.bits[1][b] == full && profiles.bits[0][b] == 0,
                   "only that profile is written");
        Test_Check(Com_AwardSetMask(&award, 1, bank, 0) && Com_AwardMask(&award, 1, bank) == 0,
                   "clear");
    }
    Test_Check(!Com_AwardBankName(COM_AWARD_BANKS) && Com_AwardBankCount(COM_AWARD_BANKS) == 0,
               "no bank past the last");

    profiles.writes = 0;
    static const int outside[] = {-1, PRESENT, COM_PROFILES};
    for (size_t i = 0; i < sizeof outside / sizeof *outside; ++i)
        Test_Check(!Com_AwardSetMask(&award, outside[i], COM_AWARD_BADGE, 1),
                   "no write to an absent or impossible profile");
    Test_Check(!Com_AwardSetMask(&award, 0, COM_AWARD_BANKS, 1) &&
                   !Com_AwardSetMask(nullptr, 0, COM_AWARD_BADGE, 1) && profiles.writes == 0,
               "no write to a bad bank or console");
    Test_Check(Com_AwardMask(&award, -1, COM_AWARD_BADGE) == 0 &&
                   Com_AwardMask(&award, COM_PROFILES, COM_AWARD_BADGE) == 0 &&
                   Com_AwardMask(&award, 0, COM_AWARD_BANKS) == 0 &&
                   Com_AwardMask(nullptr, 0, COM_AWARD_BADGE) == 0,
               "an impossible read is empty");
    const Com_AwardConsole bare = {0};
    Test_Check(Com_AwardMask(&bare, 0, COM_AWARD_BADGE) == 0 &&
                   !Com_AwardSetMask(&bare, 0, COM_AWARD_BADGE, 1),
               "a console without a store");
}

static void award_commands(MoTechConsole *console) {
    Profiles profiles = {.present = PRESENT};
    Com_AwardConsole award;
    Test_Check(Com_AwardConsoleInit(&award, console, &store, &profiles), "register");

    (void)motech_console_exec(console, "badge grant 0 0");
    (void)motech_console_exec(console, "badge grant 35 0");
    Test_Check(profiles.bits[0][COM_AWARD_BADGE] == UINT64_C(0x800000001),
               "the first and last badge");
    Test_Check(strcmp(last_line, "badge profile 0: 0x800000001 (2 of 36)") == 0, "the report");
    (void)motech_console_exec(console, "badge revoke 35 0");
    Test_Check(profiles.bits[0][COM_AWARD_BADGE] == 1, "revoke the last");
    (void)motech_console_exec(console, "medal mask 0XfFfFfFfFfFfFfFfF");
    Test_Check(profiles.bits[0][COM_AWARD_MEDAL] == 0x3FFF &&
                   profiles.bits[1][COM_AWARD_MEDAL] == 0x3FFF &&
                   profiles.bits[2][COM_AWARD_MEDAL] == 0,
               "every present profile and no absent one");
    (void)motech_console_exec(console, "medal none all");
    Test_Check(profiles.bits[0][COM_AWARD_MEDAL] == 0 && profiles.bits[1][COM_AWARD_MEDAL] == 0,
               "none");
    (void)motech_console_exec(console, "unlock all 1");
    Test_Check(profiles.bits[1][COM_AWARD_UNLOCK] == UINT32_MAX &&
                   profiles.bits[0][COM_AWARD_UNLOCK] == 0,
               "all of one profile");

    refused(console, &profiles, "badge grant 36", "no such character badge");
    refused(console, &profiles, "badge grant -1", "no such character badge");
    refused(console, &profiles, "badge grant 99999999999999999999", "no such character badge");
    refused(console, &profiles, "medal revoke 14", "no such match medal");
    refused(console, &profiles, "unlock grant 1x", "no such profile unlock");
    refused(console, &profiles, "icon grant", "usage: icon grant <0-35|all>");
    refused(console, &profiles, "icon mask", "usage: icon mask");
    refused(console, &profiles, "icon mask 0x", "usage: icon mask");
    refused(console, &profiles, "icon mask -1", "usage: icon mask");
    refused(console, &profiles, "icon mask 12g", "usage: icon mask");
    refused(console, &profiles, "icon mask 00000000000000001", "usage: icon mask");
    refused(console, &profiles, "icon wipe", "usage: icon <list");
    refused(console, &profiles, "badge all 4", "no such profile");
    refused(console, &profiles, "badge all -1", "no such profile");
    refused(console, &profiles, "badge all 2", "profile 2 is not in use");
    refused(console, &profiles, "badge all 0 0", "too many arguments");
    refused(console, &profiles, "badge grant 1 0 extra", "too many arguments");
    profiles.present = 0;
    refused(console, &profiles, "badge all", "no profile is in use");

    Com_AwardConsoleShutdown(&award);
    Com_AwardConsoleShutdown(&award);
    Com_AwardConsoleShutdown(nullptr);
    for (int b = 0; b < COM_AWARD_BANKS; ++b)
        Test_Check(!motech_console_has_command(console, Com_AwardBankName((Com_AwardBank)b)),
                   "shutdown removes every command");
}

static void foreign_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    (void)user;
    (void)argc;
    (void)argv;
}

static void award_refused_init(MoTechConsole *console) {
    Profiles profiles = {.present = PRESENT};
    Com_AwardConsole award;
    const Com_AwardStore partial = {store_present, store_get, nullptr};
    Test_Check(!Com_AwardConsoleInit(&award, console, &partial, &profiles) &&
                   !Com_AwardConsoleInit(&award, nullptr, &store, &profiles) &&
                   !Com_AwardConsoleInit(&award, console, nullptr, &profiles) &&
                   !Com_AwardConsoleInit(nullptr, console, &store, &profiles),
               "a missing part is refused");
    Test_Check(motech_console_register(console, "unlock", foreign_command, nullptr, "taken") ==
                   MOTECH_OK,
               "take the last name");
    const size_t count = motech_console_command_count(console);
    Test_Check(!Com_AwardConsoleInit(&award, console, &store, &profiles) &&
                   motech_console_command_count(console) == count &&
                   motech_console_has_command(console, "unlock"),
               "a taken name registers nothing");
    Test_Check(motech_console_unregister(console, "unlock") == MOTECH_OK, "free the name");
}

int main(void) {
    rng_refusals();
    rng_event();
    rng_snapshot_edges();
    rng_keys_and_ranges();
    rng_local();
    sha_vectors();
    sha_million();
    award_banks();
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "engine");
    MoTechConsole *console = motech_engine_console(engine);
    motech_console_set_output(console, keep_line, nullptr);
    award_commands(console);
    award_refused_init(console);
    motech_engine_destroy(engine);
    return 0;
}
