/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The progress of a profile stays with that profile. The Controller Pak, the shelf, the save file and the store are the real ones
 * over an in memory disk: profiles are made, deleted and renamed on the pak, and the test looks at what the next seat gets. The
 * mod that is played is the one stand in. */
#include <string.h>

#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/PLAYER_STORE.H"
#include "in_life.h"
#include "in_pak.h"
#include "in_pak_shelf.h"
#include "in_plugin.h"
#include "in_test_support.h"
#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/pak_card.h"

#define PAK_FILE "saves/friends.mpk"

/* The two gaps of a profile record that the cartridge leaves unused. */
enum { GAP_TIMES = 0x92, GAP_END = 0x18E };

static const char *s_mod;

const char *Pack_GameplayMod(void)
{
    return s_mod;
}

/** Plugs a blank pak into the shared slot, with no mod played. */
static void new_pak(void)
{
    static uint8_t blank[IN_CPAK_BYTES];
    const MoTechFs *fs = motech_engine_fs(InTest_Engine());
    PlayerStore_Close();
    s_mod = nullptr;
    PlayerStore_GameChanged();
    IN_CpakFormat(blank);
    Test_Check(IN_PakShutdown() == MOTECH_OK && fs->write(fs->self, PAK_FILE, blank, sizeof blank) == MOTECH_OK, "a blank pak");
    Test_Check(motech_cvar_set(motech_engine_cvars(InTest_Engine()), "in_pak1", PAK_FILE) == MOTECH_OK &&
                   IN_PakShelfOpen(motech_engine_cvars(InTest_Engine()), fs, "saves") == MOTECH_OK &&
                   IN_PakCheck(PAK_SHARED_SLOT) == IN_PAK_READY,
               "the pak is plugged");
}

static int create(const char *text)
{
    MoTechUtf8 name = {};
    int place = -1;
    Test_Check(motech_utf8_view(text, strlen(text), &name) == MOTECH_OK &&
                   Pak_PlayerCreate(PAK_SHARED_SLOT, name, &place) == MOTECH_OK,
               "a profile is made");
    return place;
}

/** Seats the profile of a place as Player 1. */
static Profile *seat(int place)
{
    g_localPlayerProfiles[0].player = -1;
    Test_Check(PlayerStore_Load(0, PAK_SHARED_SLOT, place) == MOTECH_OK && PlayerStore_Has(0), "the profile is seated");
    return &g_localPlayerProfiles[0];
}

static void play_mod(const char *mod)
{
    s_mod = mod;
    PlayerStore_GameChanged();
}

static const TrialsProvider k_map = {.key = "map"};
static TrialsRun s_run;

/** Gives the seated player a finished unlock step, a beaten boss, a kept run, a score and the record of a mod. */
static void earn(void)
{
    static const uint8_t record[sizeof(Profile)] = {1};
    PlayerSave *save = PlayerStore_Save(0);
    int rank = -1;
    memset(&s_run, 0, sizeof s_run);
    s_run.provider = &k_map;
    Test_Check(save != nullptr && PlayerSave_FinishStep(save, "turok1", "gate") == MOTECH_OK &&
                   PlayerSave_BeatBoss(save, "map", "boss") == MOTECH_OK && PlayerSave_PutRun(save, &s_run) == MOTECH_OK,
               "a step, a boss and a run");
    s_run.phase = TRIALS_PHASE_OVER;
    s_run.score = 900;
    Test_Check(PlayerSave_AddScore(save, &s_run, 1, &rank) == MOTECH_OK && rank == 0 &&
                   PlayerSave_PutRecord(save, "arcade", record, sizeof record) == MOTECH_OK && PlayerSave_Write(save) == MOTECH_OK,
               "a score and a mod record");
}

/** Tells whether the seated player has any of what earn gives. */
static int held(void)
{
    const PlayerSave *save = PlayerStore_Save(0);
    uint8_t record[sizeof(Profile)];
    static TrialsRun run;
    TrialsScore board[TRIALS_BOARD_ROWS];
    Test_Check(save != nullptr, "the save opens");
    return (PlayerSave_StepDone(save, "turok1", "gate") ? 1 : 0) + (PlayerSave_BossBeaten(save, "map", "boss") ? 1 : 0) +
           (PlayerSave_GetRun(save, &k_map, &run) != MOTECH_ERR_NOT_FOUND ? 1 : 0) +
           (PlayerSave_Board(save, "map", "", board) != 0 ? 1 : 0) +
           (PlayerSave_GetRecord(save, "arcade", record, sizeof record) != MOTECH_ERR_NOT_FOUND ? 1 : 0);
}

static uint64_t still_clock(void)
{
    return 1;
}

static int s_ticks;

static uint64_t counting_clock(void)
{
    s_ticks++;
    return 1;
}

/** The identity of the profile of a place, as the pak holds it. */
static uint32_t identity_of(int place)
{
    uint8_t record[IN_PAKFMT_PROFILE_BYTES];
    Test_Check(Pak_PlayerRead(PAK_SHARED_SLOT, place, record) == MOTECH_OK, "the profile is on the pak");
    return ((uint32_t)record[GAP_TIMES] << 24u) | ((uint32_t)record[GAP_TIMES + 1] << 16u) | ((uint32_t)record[GAP_END] << 8u) |
           record[GAP_END + 1];
}

/** With no clock given, the time of day is back, and each new profile gets an identity of its own that is not zero. */
static void the_time_of_day_gives_identities(void)
{
    static const char *const names[] = {"ALPHA", "BETA", "GAMMA"};
    uint32_t identity[sizeof names / sizeof names[0]];
    Pak_SetClock(counting_clock);
    Pak_SetClock(nullptr);
    new_pak();
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        identity[i] = identity_of(create(names[i]));
        Test_Check(identity[i] != 0, "an identity is not zero");
        for (size_t other = 0; other < i; other++)
            Test_Check(identity[i] != identity[other], "no two profiles share an identity");
    }
    Test_Check(s_ticks == 0, "the clock that was taken away is not read");
}

/** A new profile in the place of a deleted one starts with nothing, also under the same name and with a clock that stands. */
static void a_new_profile_starts_empty(void)
{
    static const char *const next[] = {"BETA", "ALPHA"};
    Pak_SetClock(still_clock);
    for (size_t i = 0; i < sizeof next / sizeof next[0]; i++) {
        new_pak();
        const int place = create("ALPHA");
        (void)seat(place);
        earn();
        Test_Check(held() == 5, "ALPHA has its progress");
        Profile alpha;
        memcpy(&alpha, &g_localPlayerProfiles[0], sizeof alpha);
        Test_Check(Pak_PlayerDelete(PAK_SHARED_SLOT, place) == MOTECH_OK && create(next[i]) == place, "the place is taken again");
        (void)seat(place);
        Test_Check(held() == 0, "the new profile has none of it");
        play_mod("arcade");
        Test_Check(seat(place)->deaths == 0, "and starts a mod from the pak");
        play_mod(nullptr);
        (void)seat(place);
        Test_Check(Pak_PlayerSave(PAK_SHARED_SLOT, place, (const uint8_t *)&alpha) == MOTECH_ERR_CONTRACT,
                   "a player left over from the deleted profile cannot write over the new one");

        /* The file of the deleted profile is still there. */
        const uint8_t *bytes = (const uint8_t *)&alpha;
        char path[64];
        size_t size = 0;
        const int length = snprintf(path, sizeof path, "%s.%02x%02x%02x%02x.save.json", PAK_FILE, bytes[GAP_TIMES],
                                    bytes[GAP_TIMES + 1], bytes[GAP_END], bytes[GAP_END + 1]);
        Test_Check(length > 0 && (size_t)length < sizeof path, "the path fits");
        Test_Check(InTest_File(path, &size) != nullptr && size > 0, "the deleted profile's file is kept");
    }
}

/** A rename while nobody is seated keeps the record of every mod. */
static void a_renamed_profile_keeps_its_records(void)
{
    static const struct {
        const char *mod;
        int deaths;
    } mods[] = {{"arcade", 77}, {"other", 88}};
    new_pak();
    const int place = create("ALPHA");
    (void)seat(place);
    earn();
    for (size_t i = 0; i < sizeof mods / sizeof mods[0]; i++) {
        play_mod(mods[i].mod);
        seat(place)->deaths = mods[i].deaths;
        Test_Check(PlayerStore_Write(0) == MOTECH_OK, "the mod keeps its record");
    }
    play_mod(nullptr);
    MoTechUtf8 name = {};
    Test_Check(motech_utf8_view("GAMMA", 5, &name) == MOTECH_OK && Pak_PlayerRename(PAK_SHARED_SLOT, place, name) == MOTECH_OK,
               "ALPHA is renamed");
    uint8_t renamed[IN_PAKFMT_PROFILE_BYTES];
    Test_Check(Pak_PlayerRead(PAK_SHARED_SLOT, place, renamed) == MOTECH_OK, "GAMMA is on the pak");
    (void)seat(place);
    Test_Check(held() == 5, "GAMMA has the progress");
    for (size_t i = 0; i < sizeof mods / sizeof mods[0]; i++) {
        play_mod(mods[i].mod);
        const Profile *profile = seat(place);
        Test_Check(profile->deaths == mods[i].deaths && memcmp(profile->name, renamed, sizeof profile->name) == 0,
                   "and the record of each mod under the new name");
        Test_Check(PlayerStore_Write(0) == MOTECH_OK && seat(place)->deaths == mods[i].deaths, "which the next write keeps");
    }
}

/** A profile with no identity, as the cartridge makes it, gets one on the pak when it is first seated and keeps it. */
static void a_cartridge_profile_is_identified_once(void)
{
    static uint8_t image[IN_CPAK_BYTES];
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES], record[IN_PAKFMT_PROFILE_BYTES];
    new_pak();
    const int place = create("OLD");
    Test_Check(Pak_CardRead(PAK_SHARED_SLOT, image) == MOTECH_OK, "the pak reads");
    const int note = Pak_PlayersFind(image, 0);
    Test_Check(note >= 0 && Pak_PlayersRead(image, note, packet) == MOTECH_OK, "its players read");
    memset(packet + GAP_TIMES, 0, 2);
    memset(packet + GAP_END, 0, 2);
    Test_Check(Pak_PlayersWrite(image, note, packet) == MOTECH_OK && Pak_CardWrite(PAK_SHARED_SLOT, image) == MOTECH_OK,
               "the identity is taken away");
    (void)seat(place);
    earn();
    Test_Check(Pak_PlayerRead(PAK_SHARED_SLOT, place, record) == MOTECH_OK &&
                   (record[GAP_TIMES] | record[GAP_TIMES + 1] | record[GAP_END] | record[GAP_END + 1]) != 0,
               "the pak holds the new one");
    PlayerStore_Close();
    (void)seat(place);
    Test_Check(held() == 5, "the next visit finds the same file");
}

int main(int argc, char **argv)
{
    static const struct {
        const char *name;
        void (*run)(void);
    } cases[] = {{"delete", a_new_profile_starts_empty},
                 {"rename", a_renamed_profile_keeps_its_records},
                 {"cartridge", a_cartridge_profile_is_identified_once},
                 {"clock", the_time_of_day_gives_identities}};
    size_t at = 0;
    while (at < sizeof cases / sizeof cases[0] && (argc != 2 || strcmp(argv[1], cases[at].name) != 0)) {
        at++;
    }
    Test_Check(at < sizeof cases / sizeof cases[0], "a case is named");
    Test_Check(InTest_Engine() != nullptr && IN_Plugin().kind == MOTECH_PLUGIN_INPUT, "the Input plugin runs");
    PlayerStore_Open("saves", motech_engine_fs(InTest_Engine()));
    cases[at].run();
    PlayerStore_Close();
    IN_Shutdown();
    InTest_Destroy();
    puts("profile identity: ok");
    return 0;
}
