/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cvar table of sys/sys_cvars.c: registration, set and reset sequences, read only and archive
 * flags, observers, the range and text checks, number conversion and repeatability. */
#include "digest.h"
#include "sys/sys_cvars.h"

#include "../test_text.h"
#include "motech/status.h"

#include <limits.h>
#include <stdio.h>

typedef struct Watch {
    Digest digest;
    size_t calls;
} Watch;

typedef struct Offer {
    const char *name;
    const char *value;
    bool accepted;
} Offer;

#define NAME_31 "abcdefghijklmnopqrstuvwxyz01234"
#define NAME_63 "abcdefghijklmnopqrstuvwxyz0123456789abcdefghijklmnopqrstuvwxyz0"
#define NAME_127 NAME_63 NAME_63 "x"

static const Offer offers[] = {
    {SYS_CVAR_WINDOW_WIDTH, "1", true},
    {SYS_CVAR_WINDOW_WIDTH, "1337", true},
    {SYS_CVAR_WINDOW_WIDTH, "16384", true},
    {SYS_CVAR_WINDOW_WIDTH, "20000", true},
    {SYS_CVAR_WINDOW_WIDTH, "100000", true},
    {SYS_CVAR_WINDOW_WIDTH, "100001", false},
    {SYS_CVAR_WINDOW_WIDTH, "0", true},
    {SYS_CVAR_WINDOW_WIDTH, "-1", false},
    {SYS_CVAR_WINDOW_WIDTH, "+1", false},
    {SYS_CVAR_WINDOW_WIDTH, " 640", false},
    {SYS_CVAR_WINDOW_WIDTH, "640 ", false},
    {SYS_CVAR_WINDOW_WIDTH, "0640", false},
    {SYS_CVAR_WINDOW_WIDTH, "1e3", false},
    {SYS_CVAR_WINDOW_WIDTH, "", false},
    {SYS_CVAR_WINDOW_WIDTH, "99999999999999999999", false},
    {SYS_CVAR_WORKER_THREADS, "16", true},
    {SYS_CVAR_WORKER_THREADS, "-1", true},
    {SYS_CVAR_WORKER_THREADS, "-2", false},
    {SYS_CVAR_WORKER_THREADS, "17", false},
    {SYS_CVAR_WORKER_THREADS, "-", false},
    {SYS_CVAR_BADGE_SEED, "2147483647", true},
    {SYS_CVAR_BADGE_SEED, "2147483648", false},
    {SYS_CVAR_BADGE_SEED, "10000000000", false},
    {SYS_CVAR_VSYNC, "0", true},
    {SYS_CVAR_VSYNC, "2", false},
    {SYS_CVAR_VSYNC, "true", false},
    {SYS_CVAR_FPS_CAP, "max", true},
    {SYS_CVAR_FPS_CAP, "0", true},
    {SYS_CVAR_FPS_CAP, "2", true},
    {SYS_CVAR_FPS_CAP, "37", true},
    {SYS_CVAR_FPS_CAP, "60", true},
    {SYS_CVAR_FPS_CAP, "984", true},
    {SYS_CVAR_FPS_CAP, "100000", true},
    {SYS_CVAR_FPS_CAP, "1", false},
    {SYS_CVAR_FPS_CAP, "100001", false},
    {SYS_CVAR_FPS_CAP, "-60", false},
    {SYS_CVAR_FPS_CAP, "60hz", false},
    {SYS_CVAR_FPS_CAP, "AUTO", false},
    {SYS_CVAR_FPS_CAP, "18446744073709551616", false},
    {SYS_CVAR_RENDERER, "vulkan", true},
    {SYS_CVAR_RENDERER, "Vulkan", false},
    {SYS_CVAR_RENDERER, "", false},
    {"r_msaa", "8", true},
    {"r_msaa", "3", false},
    {"g_bloodColor", "2", true},
    {"g_bloodColor", "", false},
    {"g_bloodColor", "3", false},
    {"g_blood", "2", true},
    {"g_blood", "3", false},
    {"g_language", "pt-BR", true},
    {"g_language", "auto", false},
    {"g_language", "AuTo", false},
    {"g_language", "-en", false},
    {"g_language", "en-", false},
    {"g_language", "en--US", false},
    {"g_language", "abcdefghi", false},
    {"g_language", "en_US", false},
    {"g_language", "abcdefgh-abcdefg", false},
    {"g_baseVersion", "abcdefghij-1234", true},
    {"g_baseVersion", "abcdefghij-12345", false},
    {"g_baseVersion", "US", false},
    {SYS_CVAR_FS_GAME, NAME_63, true},
    {SYS_CVAR_FS_GAME, NAME_63 "1", false},
    {SYS_CVAR_FS_GAME, "My_Mod-1.2", true},
    {SYS_CVAR_FS_GAME, "..", false},
    {SYS_CVAR_FS_GAME, ".hidden", false},
    {SYS_CVAR_FS_GAME, "a/b", false},
    {SYS_CVAR_FS_GAME, "a\\b", false},
    {SYS_CVAR_ADAPTER, NAME_127, true},
    {SYS_CVAR_ADAPTER, NAME_127 "y", false},
    {SYS_CVAR_ADAPTER, "", false},
    {SYS_CVAR_ADAPTER, "a\tb", false},
    {SYS_CVAR_ADAPTER, "a\x7f", false},
    {SYS_CVAR_NET_NAME, NAME_31, true},
    {SYS_CVAR_NET_NAME, NAME_31 "5", false},
    {SYS_CVAR_NET_NAME, "say \"hi\"", false},
    {SYS_CVAR_NET_NAME, "a\nb", false},
    {SYS_CVAR_NET_NAME, "", false},
    {SYS_CVAR_NET_PORT, "65535", true},
    {SYS_CVAR_NET_PORT, "65536", false},
    {SYS_CVAR_NET_MAX_PEERS, "16", false},
    {SYS_CVAR_NET_MAX_PLAYERS, "1", false},
};

static void observed(void *user, const MoTechCvar *cvar, const char *old_value) {
    Watch *watch = user;
    ++watch->calls;
    digest_text(&watch->digest, cvar->name);
    digest_text(&watch->digest, old_value);
    digest_text(&watch->digest, cvar->string);
}

static void digest_cvar(void *user, const MoTechCvar *cvar) {
    Digest *digest = user;
    uint32_t bits;
    static_assert(sizeof bits == sizeof cvar->value, "a float has 32 bits");
    memcpy(&bits, &cvar->value, sizeof bits);
    digest_text(digest, cvar->name);
    digest_text(digest, cvar->string);
    digest_text(digest, cvar->reset);
    digest_number(digest, (uint64_t)(int64_t)cvar->integer);
    digest_number(digest, bits);
    digest_number(digest, cvar->flags);
}

static uint64_t table_digest(const MoTechCvarRegistry *cvars) {
    Digest digest = digest_start();
    motech_cvar_each(cvars, digest_cvar, &digest);
    return digest.value;
}

static MoTechCvarRegistry *registry(void) {
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(cvars && Sys_CvarsRegister(cvars) == MOTECH_OK, "the cvar table registers");
    return cvars;
}

static uint64_t offer_sequence(unsigned char poison) {
    MoTechCvarRegistry *cvars = registry();
    const uint64_t defaults = table_digest(cvars);
    const size_t count = motech_cvar_count(cvars);
    Watch watch;
    memset(&watch, poison, sizeof watch);
    watch.digest = digest_start();
    watch.calls = 0;
    Test_Check(motech_cvar_observe(cvars, NULL, observed, &watch) == MOTECH_OK, "observe all");
    Test_Check(motech_cvar_observe(cvars, NULL, observed, &watch) == MOTECH_ERR_EXISTS,
               "an observer is added once");

    for (size_t i = 0; i < sizeof offers / sizeof *offers; ++i) {
        const Offer *offer = &offers[i];
        const MoTechCvar *cvar = motech_cvar_find(cvars, offer->name);
        Test_Check(cvar != NULL, offer->name);
        char before[256];
        memset(before, poison, sizeof before);
        Test_Text(before, sizeof before, "%s", cvar->string);
        motech_cvar_clear_modified(cvars, offer->name);
        const size_t calls = watch.calls;
        const int status = motech_cvar_set(cvars, offer->name, offer->value);
        if (offer->accepted) {
            const bool changed = strcmp(before, offer->value) != 0;
            Test_Check(status == MOTECH_OK && !strcmp(cvar->string, offer->value), offer->value);
            Test_Check(cvar->modified == changed && watch.calls == calls + changed,
                       "only a change is marked and told");
        } else {
            Test_Check(status == MOTECH_ERR_INVALID && !strcmp(cvar->string, before), offer->value);
            Test_Check(!cvar->modified && watch.calls == calls, "a refusal changes nothing");
        }
        Test_Check(motech_cvar_set_force(cvars, offer->name, offer->value) == status,
                   "a forced set passes the same check");
        digest_number(&watch.digest, (uint64_t)(int64_t)status);
    }
    digest_number(&watch.digest, table_digest(cvars));

    Test_Check(motech_cvar_unobserve(cvars, NULL, observed, &watch) == MOTECH_OK, "unobserve");
    const size_t calls = watch.calls;
    for (size_t i = 0; i < sizeof offers / sizeof *offers; ++i)
        Test_Check(motech_cvar_reset(cvars, offers[i].name) == MOTECH_OK, "reset");
    Test_Check(watch.calls == calls, "a removed observer is silent");
    Test_Check(table_digest(cvars) == defaults && motech_cvar_count(cvars) == count,
               "reset restores every default");

    /* A second registration keeps the values the player chose and adds nothing. */
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_FPS_CAP, "984") == MOTECH_OK &&
                   Sys_CvarsRegister(cvars) == MOTECH_OK && motech_cvar_count(cvars) == count &&
                   !strcmp(Sys_CvarText(cvars, SYS_CVAR_FPS_CAP), "984"),
               "registration keeps values");
    digest_number(&watch.digest, table_digest(cvars));
    motech_cvar_registry_destroy(cvars);
    return watch.digest.value;
}

static void count_archive(void *user, const MoTechCvar *cvar) {
    size_t *count = user;
    Test_Check(!(cvar->flags & MOTECH_CVAR_READONLY), "no table cvar is read only");
    if (cvar->flags & MOTECH_CVAR_ARCHIVE)
        ++*count;
}

static void flags_and_read_only(void) {
    MoTechCvarRegistry *cvars = registry();
    size_t archived = 0;
    motech_cvar_each(cvars, count_archive, &archived);
    Test_Check(motech_cvar_count(cvars) - archived == 13, "thirteen cvars stay out of config.cfg");
    static const char *const passing[] = {
        SYS_CVAR_HANG_SECONDS, SYS_CVAR_NO_DIALOG, SYS_CVAR_PERF_LOG,   SYS_CVAR_FLYOVER_SHOTS,
        SYS_CVAR_MATCH_SHOTS,  SYS_CVAR_SHOT_DIR,  SYS_CVAR_BADGE_SEED, "g_introLoop",
        "g_lightingCycle",     "g_viewCycle",      "g_demoSeconds",    "g_deathStage",
        "g_chickens"};
    for (size_t i = 0; i < sizeof passing / sizeof *passing; ++i)
        Test_Check(!(motech_cvar_find(cvars, passing[i])->flags & MOTECH_CVAR_ARCHIVE), passing[i]);

    Watch watch = {digest_start(), 0};
    Test_Check(motech_cvar_register(cvars, "test_locked", "1", MOTECH_CVAR_READONLY) != NULL,
               "a read only cvar");
    Test_Check(motech_cvar_observe(cvars, "TEST_LOCKED", observed, &watch) == MOTECH_OK, "observe");
    Test_Check(motech_cvar_set(cvars, "test_locked", "2") == MOTECH_ERR_READONLY &&
                   motech_cvar_reset(cvars, "test_locked") == MOTECH_ERR_READONLY && !watch.calls,
               "read only refuses set and reset");
    Test_Check(motech_cvar_set_force(cvars, "Test_Locked", "2") == MOTECH_OK && watch.calls == 1,
               "a forced set writes and tells");
    Test_Check(motech_cvar_observe(cvars, "test_absent", observed, &watch) ==
                       MOTECH_ERR_NOT_FOUND &&
                   motech_cvar_set(cvars, "test_absent", "1") == MOTECH_ERR_NOT_FOUND &&
                   motech_cvar_reset(cvars, "test_absent") == MOTECH_ERR_NOT_FOUND,
               "an absent cvar");
    motech_cvar_registry_destroy(cvars);
}

static void conversion(void) {
    MoTechCvarRegistry *cvars = registry();
    static const struct {
        const char *text;
        int integer;
    } numbers[] = {{"984", 984},
                   {"-37", -37},
                   {"12abc", 12},
                   {"abc", 0},
                   {"", 0},
                   {"0.5", 0},
                   {" 60", 60},
                   {"0x10", 0},
                   {"99999999999999999999", INT32_MAX},
                   {"-99999999999999999999", INT32_MIN}};
    /* A cvar without a range takes any text. */
    for (size_t i = 0; i < sizeof numbers / sizeof *numbers; ++i) {
        int value = 0x5A5A;
        Test_Check(motech_cvar_set(cvars, "in_pak1", numbers[i].text) == MOTECH_OK &&
                       Sys_CvarInt(cvars, "in_pak1", &value) == MOTECH_OK &&
                       value == numbers[i].integer &&
                       !strcmp(Sys_CvarText(cvars, "in_pak1"), numbers[i].text),
                   "text converts to a whole number");
    }
    int value = 37;
    Test_Check(Sys_CvarInt(cvars, "test_absent", &value) == MOTECH_ERR_NOT_FOUND && value == 37 &&
                   !Sys_CvarText(cvars, "test_absent"),
               "an absent cvar gives no value");

    unsigned hz = 1;
    Test_Check(!Sys_FpsCapParse(NULL, &hz) && hz == 0, "no cap text");
    Test_Check(Sys_FpsCapParse("auto", &hz) && hz == 0, "auto has no rate");
    Test_Check(Sys_FpsCapParse("00060", &hz) && hz == 60, "leading zeros");
    Test_Check(!Sys_FpsCapParse("00", &hz) && hz == 0, "a zero spelled twice is no rate");
    motech_cvar_registry_destroy(cvars);
}

static void early_values(void) {
    Test_Check(Sys_CvarsRegister(NULL) == MOTECH_ERR_INVALID, "no registry");
    MoTechCvarRegistry *good = motech_cvar_registry_create();
    Test_Check(good && motech_cvar_register(good, "r_fov", "90", 0) &&
                   Sys_CvarsRegister(good) == MOTECH_OK &&
                   !strcmp(Sys_CvarText(good, "r_fov"), "90"),
               "an early valid value is kept");
    motech_cvar_registry_destroy(good);
    MoTechCvarRegistry *bad = motech_cvar_registry_create();
    Test_Check(bad && motech_cvar_register(bad, "r_fov", "999", 0) &&
                   Sys_CvarsRegister(bad) == MOTECH_ERR_INVALID,
               "an early value out of range is refused");
    motech_cvar_registry_destroy(bad);
}

int main(void) {
    digest_repeats(offer_sequence, "the cvar sequence repeats bit for bit");
    flags_and_read_only();
    conversion();
    early_values();
    return 0;
}
