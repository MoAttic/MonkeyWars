/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real plugin with its worker thread judges the memory of the game: a set of 26 unlocks one by one from the variables of the port,
 * a start with no network goes on with the last set, and a cheat is all that pauses it.
 *
 * The 26 conditions are those of this test, on the addresses of the public notes. The set of the service is only sent to a player who
 * signed in, so what it asks for is checked by its count of achievements that are not covered (PORT/OBSERVER.H logs it). */
#include <stdint.h>
#include <string.h>

#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VECTOR4F.H"
#include "PORT/OBSERVER.H"
#include "PORT/PAUSE_STATE.H"
#include "fake.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "ui/ui_message.h"
#include "ui/ui_screen.h"

enum { SET_SIZE = 26, WAIT_TICKS = 5000 };

static const char ACCOUNT[] = "user/service/retroachievements.json";
static const char UNLOCKS[] = "user/service/retroachievements-unlocks.json";

/* ---- the game --------------------------------------------------------------------------------------------------------------- */

static SharedPlayer s_player;
static bool s_stands;
static int s_shown;
static char s_title[128];

bool G_PauseStands(void) {
    return s_stands;
}
int UI_ScreenTop(int layer) {
    (void)layer;
    return -1;
}
bool UI_MessageBusy(void) {
    return false;
}
void UI_MessageShow(const char *title, const char *text) {
    (void)text;
    motech_text_message(s_title, sizeof s_title, "%s", title);
    s_shown++;
}

/* An achievement of the set: its condition, and the value that makes it true. */
typedef struct Feat {
    const char *condition; /* 0xM to 0xT name bit 0 to 7 of a byte, 0xH a byte, "0x " 16 bits and 0xX 32 bits */
    void *variable;
    uint32_t wide, value;
} Feat;

#define PROFILE g_localPlayerProfiles[0]
#define COUNTERS g_gameSettings.counters
#define SEAT g_gameSettings.playerSettings[0]
#define FEAT(condition, variable, value) {(condition), &(variable), sizeof(variable), (value)}

static const Feat k_feats[] = {
    FEAT("0xR102b4c=1", PROFILE.achievementFlags[5], 1u << 5u),   /* the medal for Bastille */
    FEAT("0xS102b4c=1", PROFILE.achievementFlags[5], 1u << 6u),   /* for Syra */
    FEAT("0xT102b4c=1", PROFILE.achievementFlags[5], 1u << 7u),   /* for the Symbiont */
    FEAT("0xM102b53=1", PROFILE.achievementFlags[6], 1u << 0u),   /* for Tal Set */
    FEAT("0xN102b53=1", PROFILE.achievementFlags[6], 1u << 1u),   /* for the trials of two */
    FEAT("0xQ102b4d=1", PROFILE.achievementFlags[4], 1u << 4u),   /* 15 frags in 5 minutes */
    FEAT("0xM102b48=1", PROFILE.achievementFlags[1], 1u << 0u),   /* a medal of an arena */
    FEAT("0xM102b52=1", PROFILE.achievementFlags[7], 1u << 0u),   /* a character */
    FEAT("0xH102b14=36", PROFILE.count, 36u),                     /* every minigame icon */
    FEAT("0xM102b57=1", PROFILE.kindFlags[0], 1u << 0u),          /* the campaign of Turok */
    FEAT("0xN102b55=1", PROFILE.kindFlags[2], 1u << 1u),          /* of the Raptor */
    FEAT("0xX102b6c>=1000", PROFILE.wins, 1000u),
    FEAT("0xM102b7c=1", PROFILE.levelFlags[0][1], 1u << 0u),      /* a level of the Trials */
    FEAT("0xM102b89=1", PROFILE.levelFlags[2][2], 1u << 0u),      /* of the Time Trials */
    FEAT("0xM102b8d=1", PROFILE.levelFlags[3][1], 1u << 0u),      /* of the Frag Fests */
    FEAT("0xQ102c78=1", PROFILE.slotLevels[17][1], 1u << 4u),     /* an icon of the Raptor */
    FEAT("0xH102b7a=255", PROFILE.unlockFlags[0], 255u),
    FEAT("0xH1462d6=4", g_gameSettings.controllerMode, 4u),
    FEAT("0xH14639c=7", SEAT.resultScore, 7u),                    /* tags */
    FEAT("0x 14639e>=300", SEAT.score, 300u),                     /* frags */
    FEAT("0xH14641b=13", SEAT.character, 13u),
    FEAT("0xH1468cc=50", COUNTERS.scores[0], 50u),                /* the frags of a team */
    FEAT("0xH1468e0=3", COUNTERS.counts[0], 3u),                  /* the flags of a team */
    FEAT("0xH146940=90", COUNTERS.m_nBastilleShield, 90u),
    FEAT("0xH13b844=66", g_gameSession.hud.bars[1].target, 66u),
    FEAT("0x 6929dc=5", s_player.laps, 5u),                       /* the lives of Player 1 */
};
static_assert(sizeof k_feats / sizeof k_feats[0] == SET_SIZE, "the set of the game has 26");

static void clear_game(void) {
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    memset(&s_player, 0, sizeof s_player);
    g_gameSession.menu[0].m_ActiveList.head = &s_player;
    s_stands = false;
    s_shown = 0;
}

/** Adds the bits of a feat to its variable, or takes them away. */
static void set_feat(int which, bool on) {
    const Feat *feat = &k_feats[which];
    uint32_t word = 0;
    memcpy(&word, feat->variable, feat->wide);
    word = on ? word | feat->value : word & ~feat->value;
    memcpy(feat->variable, &word, feat->wide);
}

static void ticks(int count) {
    for (int i = 0; i < count; i++) {
        Observer_Tick(true);
    }
}

/* ---- the service, the disk and the program ------------------------------------------------------------------------------------- */

static FakeDisk s_disk;
static FakeSite s_site;
static MoTechRaMonitor *s_nap;
static MoTechAchievementObserver s_table; /* what the plugin gave the game */
static MoTechCvarRegistry *s_cvars;

/** Writes the set of this test as the service would. */
static int send_set(MoTechRetroAchievementsResponse *response) {
    char *text = calloc(FAKE_TEXT, 1);
    if (text == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    motech_text_message(text, FAKE_TEXT,
                        "{\"Success\":true,\"GameId\":10519,\"Title\":\"Test\",\"ConsoleId\":2,\"ImageIconUrl\":\"http://server/i.png\","
                        "\"RichPresenceGameId\":10519,\"RichPresencePatch\":\"\",\"Sets\":[{\"AchievementSetId\":1,\"GameId\":10519,"
                        "\"Title\":null,\"Type\":\"core\",\"ImageIconUrl\":\"http://server/i.png\",\"Leaderboards\":[],"
                        "\"Achievements\":[");
    for (int i = 0; i < SET_SIZE; i++) {
        const size_t used = strlen(text);
        motech_text_message(text + used, FAKE_TEXT - used,
                            "%s{\"ID\":%d,\"Title\":\"Feat %d\",\"Description\":\"Goal %d\",\"Flags\":3,\"Points\":5,\"MemAddr\":\"%s\","
                            "\"Author\":\"A\",\"BadgeName\":\"00234\",\"Created\":1,\"Modified\":1}",
                            i > 0 ? "," : "", (int)FAKE_FIRST_ID + i, i, i, k_feats[i].condition);
    }
    const size_t used = strlen(text);
    motech_text_message(text + used, FAKE_TEXT - used, "]}]}");
    *response = (MoTechRetroAchievementsResponse){200, text, strlen(text)};
    return MOTECH_OK;
}

/** Answers for the set here and leaves every other request to the service of the plugin. */
static int answer(void *self, const MoTechRetroAchievementsRequest *request, MoTechRetroAchievementsResponse *response) {
    if (request->body == nullptr) {
        return MOTECH_ERR_INVALID; /* every request of the plugin to this service has one */
    }
    motech_ra_enter(s_site.monitor);
    const bool set = s_site.mood == FAKE_ONLINE && strncmp(request->body, "r=achievementsets&", 18) == 0;
    s_site.sets += set ? 1 : 0;
    motech_ra_leave(s_site.monitor);
    return set ? send_set(response) : fake_send(self, request, response);
}

/** Opens the plugin as the program does, over the fake HTTPS client. */
static int open_plugin(const MoTechObserverSetup *setup, MoTechAchievementObserver *out) {
    const MoTechRetroAchievementsHttp http = {MOTECH_TABLE_HEADER(MoTechRetroAchievementsHttp), &s_site, answer, fake_cancel};
    const int status = motech_retroachievements_open_with(setup, &http, out);
    s_table = *out;
    return status;
}

static MoTechObserverSetup program_setup(void) {
    return (MoTechObserverSetup){.table = MOTECH_TABLE_HEADER(MoTechObserverSetup),
                                 .client = "MonkeyWars",
                                 .version = "1.1.0",
                                 .content_hash = "9b2ffe72080b03a5f92eb87ea849cac4",
                                 .folder = "user/service",
                                 .fs = &s_disk.fs};
}

static MoTechObserverStatus status_now(void) {
    MoTechObserverStatus status;
    s_table.status(s_table.self, &status);
    return status;
}

static bool watching(void) {
    return status_now().state == MOTECH_OBSERVER_WATCHING;
}
static bool all_sent(void) {
    return fake_count(&s_site, &s_site.awards) == SET_SIZE && status_now().unsent == 0;
}
static bool one_waits(void) {
    return status_now().unsent == 1;
}

/** Runs ticks until something holds, with a millisecond between two for the worker. */
static void run_until(bool (*holds)(void)) {
    bool held = holds();
    for (int i = 0; i < WAIT_TICKS && !held; i++) {
        Observer_Tick(true);
        motech_ra_enter(s_nap);
        motech_ra_wait(s_nap, 1);
        motech_ra_leave(s_nap);
        held = holds();
    }
    CHECK(held);
}

/** Starts the program with a sign in that was made outside of the game. */
static void start(void) {
    const MoTechObserverSetup setup = program_setup();
    s_site.cancelled = false;
    CHECK(Observer_Open(open_plugin, &setup) == MOTECH_OK);
    run_until(watching);
    ticks(2); /* a condition has to be false once before it can come true */
    s_shown = 0;
}

static void bench_open(void) {
    static const char account[] =
        "{\"schema\":\"motech.retroachievements.account/1\",\"player\":\"Ann\",\"token\":\"TOKEN1\"}\n";
    clear_game();
    fake_disk_init(&s_disk);
    fake_site_init(&s_site);
    CHECK(fake_write_private(&s_disk, ACCOUNT, account, sizeof account - 1) == MOTECH_OK);
}

static void bench_close(void) {
    Observer_Close();
    CHECK(s_site.hardcore == 0 && s_site.malformed == 0 && s_site.inside == 0);
    CHECK(s_disk.open_writes == 0); /* every file is one that only its user reads */
    fake_disk_free(&s_disk);
    motech_ra_monitor_destroy(s_site.monitor);
}

/* ---- the cases ------------------------------------------------------------------------------------------------------------------- */

/** All 26 are covered, each comes with its own variable, and the next start has them without a network. */
static void check_whole_set(void) {
    uint32_t address = 0;
    char title[32];
    bench_open();
    start();
    CHECK(status_now().total == SET_SIZE && status_now().unsupported == 0 && status_now().unlocked == 0);
    CHECK(!s_table.missing_at(s_table.self, 0, &address));
    for (int i = 0; i < SET_SIZE; i++) {
        set_feat(i, true);
        ticks(1);
        motech_text_message(title, sizeof title, "Feat %d", i);
        CHECK(status_now().unlocked == (uint32_t)i + 1 && s_shown == i + 1);
        CHECK(strcmp(s_title, title) == 0);
    }
    run_until(all_sent);
    Observer_Close();
    CHECK(!fake_holds(&s_disk, UNLOCKS, "\"sent\":false"));

    clear_game();
    fake_mood(&s_site, FAKE_OFFLINE);
    start();
    CHECK(status_now().total == SET_SIZE && status_now().unlocked == SET_SIZE && !status_now().online);
    CHECK(s_site.sets == 1); /* the set of the last start, no other */
    bench_close();
}

/** An unlock of a start without a network waits on the disk and arrives with a later one. */
static void check_offline_unlock(void) {
    bench_open();
    start();
    Observer_Close();
    clear_game();
    fake_mood(&s_site, FAKE_OFFLINE);
    start();
    set_feat(0, true);
    ticks(1);
    CHECK(s_shown == 1 && status_now().unlocked == 1);
    run_until(one_waits);
    Observer_Close();
    CHECK(fake_holds(&s_disk, UNLOCKS, "\"sent\":false"));
    clear_game();
    fake_mood(&s_site, FAKE_ONLINE);
    start();
    Observer_Close();
    CHECK(s_site.awards == 1 && strstr(s_site.last_award, "&a=5000&h=0&m=9b2ffe72080b03a5f92eb87ea849cac4") != nullptr);
    bench_close();
}

/** Turns a cheat: one of the four of the cartridge by its bit, or a switch of the Cheats page by its name. */
static void turn_cheat(int which, bool on) {
    static const uint32_t bits[] = {0x08000000u, 0x10000000u, 0x8u, 0x20000000u};
    static const char *const switches[] = {"g_unlockAllCharacters", "g_unlockAllWeapons", "g_unlockAllTrials"};
    if (which < 4) {
        g_gameSettings.flags = on ? bits[which] : 0u;
    } else {
        CHECK(motech_cvar_set(s_cvars, switches[which - 4], on ? "1" : "0") == MOTECH_OK);
    }
}

/** Every cheat pauses the service while it is on. What it left behind unlocks nothing, and the same feat done clean does. */
static void check_cheats(void) {
    enum { CHEATS = 7 };
    bench_open();
    start();
    for (int i = 0; i < CHEATS; i++) {
        turn_cheat(i, true);
        ticks(1);
        CHECK(status_now().cheats);
        set_feat(i, true);
        ticks(5);
        turn_cheat(i, false);
        ticks(5);
        CHECK(!status_now().cheats && status_now().unlocked == (uint32_t)i);
        set_feat(i, false);
        ticks(2);
        set_feat(i, true);
        ticks(1);
        CHECK(status_now().unlocked == (uint32_t)i + 1);
    }
    bench_close();
}

/** A mod, the switches of a pack, the open list of cheats and a mode of the port pause nothing. */
static void check_no_cheats(void) {
    bench_open();
    start();
    CHECK(motech_cvar_set(s_cvars, "fs_game", "some_mod") == MOTECH_OK);
    CHECK(motech_cvar_set(s_cvars, "g_enableAllCheats", "1") == MOTECH_OK);
    CHECK(motech_cvar_set(s_cvars, "g_chickens", "8") == MOTECH_OK);
    g_gameSettings.controllerMode = 200;
    ticks(2);
    CHECK(!status_now().cheats);
    set_feat(0, true);
    ticks(1);
    CHECK(status_now().unlocked == 1);
    CHECK(motech_cvar_set(s_cvars, "g_enableAllCheats", "0") == MOTECH_OK);
    bench_close();
}

/** Nothing is judged while the player holds the game or a tick did not run it. It goes on where it was. */
static void check_pause(void) {
    bench_open();
    start();
    s_stands = true;
    set_feat(0, true);
    ticks(5);
    CHECK(status_now().unlocked == 0);
    s_stands = false;
    for (int i = 0; i < 5; i++) {
        Observer_Tick(false);
    }
    CHECK(status_now().unlocked == 0 && !status_now().cheats);
    ticks(1);
    CHECK(status_now().unlocked == 1);
    bench_close();
}

/** One service at a time, a refused one leaves nothing, and a disk that cannot write a private file is refused. */
static void check_open(void) {
    bench_open();
    MoTechObserverSetup setup = program_setup();
    setup.fs = nullptr;
    CHECK(Observer_Open(open_plugin, &setup) == MOTECH_ERR_INVALID);
    Observer_Tick(true);
    Observer_Close();
    MoTechFs open_disk = s_disk.fs;
    open_disk.write_private = nullptr;
    setup.fs = &open_disk;
    CHECK(Observer_Open(open_plugin, &setup) == MOTECH_ERR_CONTRACT);
    start();
    setup.fs = &s_disk.fs;
    CHECK(Observer_Open(open_plugin, &setup) == MOTECH_ERR_EXISTS);
    bench_close();
}

int main(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    s_cvars = engine != nullptr ? motech_engine_cvars(engine) : nullptr;
    s_nap = motech_ra_monitor_create();
    CHECK(s_cvars != nullptr && s_nap != nullptr && Sys_CvarsRegister(s_cvars) == MOTECH_OK);
    if (g_failures == 0) {
        Sys_EngineBind(engine);
        check_whole_set();
        check_offline_unlock();
        check_cheats();
        check_no_cheats();
        check_pause();
        check_open();
        Sys_EngineBind(nullptr);
    }
    motech_ra_monitor_destroy(s_nap);
    motech_engine_destroy(engine);
    return finish("observer_service");
}
