/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cvar table of the engine: every cvar registers with a default its own validator accepts, a refused value leaves the
 * cvar unchanged, and the threading cvars read back as the settings of the worker pool. */
#include "audio/s_mixer.h"
#include "motech/audio_options.h"
#include "motech/config.h"
#include "motech/console.h"
#include "motech/cvar.h"
#include "motech/engine.h"
#include "motech/fs.h"
#include "qcommon/com_seat.h"
#include "qcommon/com_threads.h"
#include "sys/sys_cvars.h"
#include "test_check.h"

#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/**
 * Tells whether a cvar accepts a value and keeps the old one when it refuses.
 *
 * @param registry Registry that holds the cvar.
 * @param name Cvar name.
 * @param value Offered text.
 * @return True when the cvar took the value.
 */
static bool takes(MoTechCvarRegistry *registry, const char *name, const char *value) {
    char before[128];
    const MoTechCvar *cvar = motech_cvar_find(registry, name);
    Test_Check(cvar != nullptr, "the cvar is registered");
    strncpy(before, cvar->string, sizeof before - 1);
    before[sizeof before - 1] = '\0';
    const int status = motech_cvar_set(registry, name, value);
    if (status == MOTECH_OK)
        return !strcmp(cvar->string, value);
    Test_Check(status == MOTECH_ERR_INVALID && !strcmp(cvar->string, before), "a refused value leaves the cvar as it was");
    return false;
}

/** The engine owns the seed of the run, and the table leaves its 64 bit range and its refusals as they are. */
static void check_engine_seed(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "engine");
    MoTechCvarRegistry *registry = motech_engine_cvars(engine);
    const MoTechCvar *seed = motech_cvar_find(registry, MOTECH_CVAR_G_RNGSEED);
    Test_Check(seed != nullptr && Sys_CvarsRegister(registry) == MOTECH_OK, "the table registers beside the engine seed");
    Test_Check(motech_cvar_find(registry, MOTECH_CVAR_G_RNGSEED) == seed && !strcmp(seed->string, "0"),
               "a run has no pinned seed by default");
    Test_Check(takes(registry, MOTECH_CVAR_G_RNGSEED, "18446744073709551615") &&
                   motech_engine_rng_seed(engine) == UINT64_MAX,
               "the seed takes the whole 64 bit range");
    Test_Check(takes(registry, MOTECH_CVAR_G_RNGSEED, "7") &&
                   !takes(registry, MOTECH_CVAR_G_RNGSEED, "18446744073709551616") &&
                   !takes(registry, MOTECH_CVAR_G_RNGSEED, "-1") && !takes(registry, MOTECH_CVAR_G_RNGSEED, "7x") &&
                   !takes(registry, MOTECH_CVAR_G_RNGSEED, ""),
               "a seed outside 0 to 18446744073709551615 is refused");
    motech_engine_destroy(engine);
}

/** A fresh install saves no setting of The Netherscape, so no stored value can hold it back once an update opens it. */
static void check_saved_settings(void) {
    static const char root[] = "sys_cvars_saved"; /* under the build folder the test runs in */
    const MoTechFs *fs = motech_fs_host();
    Test_Check(fs->remove_all(fs->self, root) != MOTECH_ERR_INVALID && motech_fs_mkdirs(fs, root) == MOTECH_OK, "work folder");
    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    MoTechConsole *console = motech_console_create(registry);
    MoTechConfig *config = motech_config_create(console, registry, root);
    Test_Check(config != nullptr && Sys_CvarsRegister(registry) == MOTECH_OK, "the settings stand");

    char *text = nullptr;
    Test_Check(motech_config_save(config, "config.cfg") == MOTECH_OK &&
                   motech_config_read_file(config, "config.cfg", &text) == MOTECH_OK && text != nullptr,
               "the settings are saved and read back");
    Test_Check(strstr(text, MOTECH_CVAR_S_VOLUME) != nullptr, "the file holds the settings of the table");
    for (char *at = text; *at; ++at) {
        *at = (char)tolower((unsigned char)*at);
    }
    Test_Check(strstr(text, "nether") == nullptr, "no line of it names The Netherscape");

    free(text);
    Test_Check(fs->remove_all(fs->self, root) == MOTECH_OK, "clean");
    motech_config_destroy(config);
    motech_console_destroy(console);
    motech_cvar_registry_destroy(registry);
}

/**
 * Runs the cvar table checks.
 *
 * @return Zero when every check held.
 */
int main(void) {
    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    Test_Check(registry != nullptr, "registry");
    Test_Check(Sys_CvarsRegister(registry) == MOTECH_OK, "the table registers");
    Test_Check(Sys_CvarsRegister(registry) == MOTECH_OK, "a second registration is the same table");
    Test_Check(Sys_CvarsRegister(nullptr) == MOTECH_ERR_INVALID, "no registry is refused");
    const MoTechCvar *volume = motech_cvar_find(registry, MOTECH_CVAR_S_VOLUME);
    const MoTechCvar *music = motech_cvar_find(registry, MOTECH_CVAR_S_MUSICVOLUME);
    Test_Check(volume && music && !strcmp(volume->string, S_MIXER_DEFAULT_VOLUME) &&
                   !strcmp(music->string, S_MIXER_DEFAULT_MUSIC_VOLUME),
               "both volumes stand at the mixer's defaults before any audio opens");
    Test_Check(takes(registry, MOTECH_CVAR_S_VOLUME, "0.3") &&
                   motech_cvar_register(registry, MOTECH_CVAR_S_VOLUME, S_MIXER_DEFAULT_VOLUME, MOTECH_CVAR_ARCHIVE) == volume &&
                   !strcmp(volume->string, "0.3"),
               "the audio plugin finds the volume the player saved");
    int default_mode = -1;
    Test_Check(Sys_CvarInt(registry, SYS_CVAR_FULLSCREEN, &default_mode) == MOTECH_OK && default_mode == 1,
               "the window mode defaults to borderless desktop fullscreen, never an exclusive mode switch");

    Test_Check(takes(registry, SYS_CVAR_WINDOW_WIDTH, "1280") && takes(registry, SYS_CVAR_WINDOW_WIDTH, "0") &&
                   !takes(registry, SYS_CVAR_WINDOW_WIDTH, "0640") && !takes(registry, SYS_CVAR_WINDOW_WIDTH, "wide") &&
                   !takes(registry, SYS_CVAR_WINDOW_WIDTH, ""),
               "the window width is a plain number, 0 for the automatic size");
    Test_Check(takes(registry, SYS_CVAR_FULLSCREEN, "1") && !takes(registry, SYS_CVAR_FULLSCREEN, "3"), "window mode 0 to 2");
    Test_Check(takes(registry, SYS_CVAR_VSYNC, "0") && !takes(registry, SYS_CVAR_VSYNC, "2"), "vsync is a toggle");
    Test_Check(takes(registry, SYS_CVAR_RENDERER, "vulkan") && !takes(registry, SYS_CVAR_RENDERER, "directx"),
               "the renderer is one of the listed words");
    Test_Check(takes(registry, MOTECH_CVAR_S_SPEAKERS, "surround51") && !takes(registry, MOTECH_CVAR_S_SPEAKERS, "5.1"),
               "the speaker layout is one of the keys of the audio options table");
    Test_Check(takes(registry, MOTECH_CVAR_S_SPATIAL, "1") && !takes(registry, MOTECH_CVAR_S_SPATIAL, "hrtf"),
               "spatial audio is a toggle");
    Test_Check(takes(registry, MOTECH_CVAR_S_LATENCY, "safe") && !takes(registry, MOTECH_CVAR_S_LATENCY, "slow"),
               "the audio buffer is one of the listed words");
    Test_Check(motech_cvar_find(registry, MOTECH_CVAR_S_SFXVOLUME) && motech_cvar_find(registry, MOTECH_CVAR_S_VOICEVOLUME) &&
                   !motech_cvar_find(registry, "s_channels"),
               "the class volumes are registered and the old layout setting is gone");
    Test_Check(takes(registry, SYS_CVAR_ADAPTER, "NVIDIA RTX") && !takes(registry, SYS_CVAR_ADAPTER, ""),
               "an adapter is a printable name");
    int unlock = -1;
    Test_Check(Sys_CvarInt(registry, SYS_CVAR_FPS_UNLOCK, &unlock) == MOTECH_OK && unlock == 1 &&
                   !strcmp(Sys_CvarText(registry, SYS_CVAR_FPS_CAP), "max"),
               "the frame rate is unlocked with no cap by default");
    Test_Check(takes(registry, SYS_CVAR_FPS_CAP, "auto") && takes(registry, SYS_CVAR_FPS_CAP, "144") && takes(registry, SYS_CVAR_FPS_CAP, "max") &&
                   !takes(registry, SYS_CVAR_FPS_CAP, "1") && !takes(registry, SYS_CVAR_FPS_CAP, "fast"),
               "the cap is auto, max or a rate from 2 Hz");
    Test_Check(takes(registry, "g_language", "pt-BR") && !takes(registry, "g_language", "auto") &&
                   !takes(registry, "g_language", "7z"),
               "a language is a tag and auto is no tag");
    int weapon_models = -1;
    Test_Check(Sys_CvarInt(registry, "g_weaponModels", &weapon_models) == MOTECH_OK && weapon_models == 0,
               "weapon models default to high (0)");
    Test_Check(takes(registry, "g_weaponModels", "0") && takes(registry, "g_weaponModels", "1") &&
                   takes(registry, "g_weaponModels", "2") && !takes(registry, "g_weaponModels", "3"),
               "weapon models accept high (0), original (1) and low (2)");
    static const char *const gone[] = {"r_renderScale", "com_expansionPak", "ui_smoothFilter", "g_selectBayWidth",
                                       "ui_enhancedMenus"};
    for (size_t i = 0; i < sizeof gone / sizeof gone[0]; ++i)
        Test_Check(motech_cvar_find(registry, gone[i]) == nullptr, gone[i]);
    Test_Check(!strcmp(Sys_CvarText(registry, "g_bloodColor"), "0") && takes(registry, "g_bloodColor", "2") &&
                   !takes(registry, "g_bloodColor", "") && !takes(registry, "g_bloodColor", "3"),
               "the blood is red (0), green (1) or none (2) and starts red");
    Test_Check(!strcmp(Sys_CvarText(registry, "g_blood"), "1") && takes(registry, "g_blood", "0") &&
                   takes(registry, "g_blood", "2") && !takes(registry, "g_blood", "3") && !takes(registry, "g_blood", "-1") &&
                   !takes(registry, "g_blood", ""),
               "the amount of blood is off (0), original (1) or high (2) and starts original");
    int layout = -1;
    Test_Check(Sys_CvarInt(registry, "g_twoPlayerLayout", &layout) == MOTECH_OK && layout == 0 &&
                   takes(registry, "g_twoPlayerLayout", "1") && !takes(registry, "g_twoPlayerLayout", "2") &&
                   !takes(registry, "g_twoPlayerLayout", ""),
               "the two player layout always holds side by side (0) or stacked (1)");
    int allies = -1;
    Test_Check(Sys_CvarInt(registry, "g_allyBotSplit", &allies) == MOTECH_OK && allies == 1,
               "one ally bot is shown in a split screen at first");
    Test_Check(takes(registry, "g_allyBotSplit", "0") && takes(registry, "g_allyBotSplit", "1") &&
                   takes(registry, "g_allyBotSplit", "10") && takes(registry, "g_allyBotSplit", COM_SEAT_MAX_TEXT),
               "from no ally bot to one in every seat may be shown");
    Test_Check(!takes(registry, "g_allyBotSplit", "-1") && !takes(registry, "g_allyBotSplit", "65") &&
                   !takes(registry, "g_allyBotSplit", "") && !takes(registry, "g_allyBotSplit", "one"),
               "a count of ally bots below none or past the seats is refused");
    int warriors = -1;
    Test_Check(Sys_CvarInt(registry, "g_maxWarriors", &warriors) == MOTECH_OK && warriors == 4 &&
                   takes(registry, "g_maxWarriors", "2") && takes(registry, "g_maxWarriors", COM_SEAT_MAX_TEXT) &&
                   !takes(registry, "g_maxWarriors", "1") && !takes(registry, "g_maxWarriors", "65") &&
                   !takes(registry, "g_maxWarriors", ""),
               "a match holds four warriors at first and as many as there are seats at most");
    int gibs = -1;
    Test_Check(Sys_CvarInt(registry, "g_gibs", &gibs) == MOTECH_OK && gibs == 3 && takes(registry, "g_gibs", "0") &&
                   takes(registry, "g_gibs", "1") && takes(registry, "g_gibs", "2") && takes(registry, "g_gibs", "3") &&
                   !takes(registry, "g_gibs", "4") && !takes(registry, "g_gibs", "-1") && !takes(registry, "g_gibs", ""),
               "gibs run from off (0) to extreme (3) and start extreme");
    Test_Check(takes(registry, "g_meleeBattleCries", "1") && takes(registry, "g_meleeBattleCries", "2") &&
                   !takes(registry, "g_meleeBattleCries", "3") && !takes(registry, "g_meleeBattleCries", "-1") &&
                   takes(registry, "g_meleeBattleCries", "0"),
               "battle cries are impact only (0), original (1) or off (2)");
    static const struct {
        const char *name, *value;
    } starts[] = {{"r_fog", "2"}, {"r_particles", "1"}, {"r_texAnimInterp", "1"}, {"r_textureFilter", "0"},
                  {"r_levelDynamicLighting", "1"}, {"r_weaponDynamicLighting", "1"},
                  {"r_propDynamicLighting", "1"}, {"r_bumpMaps", "1"}, {"r_shadowQuality", "3"}, {"r_msaa", "0"},
                  {"r_aaMethod", "0"}, {"r_oledCare", "0"}, {"r_crt", "0"},
                  {"r_renderScaleSmooth", "0"}, {"r_fov", "75"}, {"g_threePlayerLayout", "1"},
                  {"g_corpsefade", "10"}, {"g_flyoverRun", "0"}, {"g_fragTagBug", "0"}, {"g_botRapidSwap", "0"},
                  {"g_censoredModels", "0"}, {"g_meleeBattleCries", "0"}, {MOTECH_CVAR_S_SPATIAL, "1"}, {MOTECH_CVAR_S_MUTEUNFOCUSED, "1"}};
    MoTechCvarRegistry *fresh = motech_cvar_registry_create();
    Test_Check(Sys_CvarsRegister(fresh) == MOTECH_OK, "a fresh table registers");
    for (size_t i = 0; i < sizeof starts / sizeof starts[0]; ++i)
        Test_Check(!strcmp(Sys_CvarText(fresh, starts[i].name), starts[i].value), starts[i].name);
    motech_cvar_registry_destroy(fresh);
    /* An old config.cfg asks for 0, the scene's own lens. It is refused, so the lens of the cartridge stays. */
    Test_Check(!takes(registry, "r_fov", "0") && !strcmp(Sys_CvarText(registry, "r_fov"), "75") &&
                   takes(registry, "r_fov", "60") && takes(registry, "r_fov", "110") && !takes(registry, "r_fov", "59") &&
                   !takes(registry, "r_fov", "111"),
               "the field of view runs from 60 to 110 degrees");
    Test_Check(takes(registry, "r_aaMethod", "fxaa") && takes(registry, "r_aaMethod", "msaa") &&
                   takes(registry, "r_aaMethod", "ssaa") && takes(registry, "r_aaMethod", "0") &&
                   !takes(registry, "r_aaMethod", "1"),
               "the antialiasing is off or one of three methods");
    for (int seat = 1; seat <= COM_SEAT_MAX; ++seat) {
        char fov[24], corners[24];
        Test_Check(snprintf(fov, sizeof fov, "r_fov%d", seat) < (int)sizeof fov &&
                       snprintf(corners, sizeof corners, "r_hudCorners%d", seat) < (int)sizeof corners,
                   "the names fit");
        int degrees = -1, on = -1;
        Test_Check(Sys_CvarInt(registry, fov, &degrees) == MOTECH_OK && degrees == 0 && takes(registry, fov, "110") &&
                       !takes(registry, fov, "111") && Sys_CvarInt(registry, corners, &on) == MOTECH_OK && on == 1,
                   "every seat of the contract has its cvars");
    }
    int players = -1;
    Test_Check(Sys_CvarInt(registry, SYS_CVAR_NET_MAX_PLAYERS, &players) == MOTECH_OK && players == 8 &&
                   takes(registry, SYS_CVAR_NET_MAX_PLAYERS, COM_SEAT_MAX_TEXT) && !takes(registry, SYS_CVAR_NET_MAX_PLAYERS, "1"),
               "a hosted match holds as many fighters as there are seats at most");
    static const char *const counts[] = {"16", "17", "32", "33", "48", "64"};
    for (size_t i = 0; i < sizeof counts / sizeof *counts; ++i)
        Test_Check(takes(registry, "g_maxWarriors", counts[i]) && takes(registry, SYS_CVAR_NET_MAX_PLAYERS, counts[i]),
                   "a match of 32 warriors and of more is taken, here and on the network");
    Test_Check(!takes(registry, SYS_CVAR_NET_MAX_PLAYERS, "65"), "and one past the participants of MoTech is not");
    Test_Check(takes(registry, SYS_CVAR_FS_GAME, "my-mod_1.2") && !takes(registry, SYS_CVAR_FS_GAME, "../escape") &&
                   takes(registry, SYS_CVAR_FS_GAME, ""),
               "a mod name is one folder name");
    Test_Check(takes(registry, SYS_CVAR_HANG_SECONDS, "0") && !takes(registry, SYS_CVAR_HANG_SECONDS, "-1"), "hang seconds");

    Test_Check(motech_cvar_find(registry, MOTECH_CVAR_G_RNGSEED) == nullptr, "the table does not own the seed of the run");
    check_engine_seed();

    int value = -1;
    Test_Check(Sys_CvarInt(registry, SYS_CVAR_FULLSCREEN, &value) == MOTECH_OK && value == 1, "an integer reads back");
    Test_Check(Sys_CvarInt(registry, "no_such_cvar", &value) == MOTECH_ERR_NOT_FOUND, "a missing cvar is named and refused");
    Test_Check(Sys_CvarText(registry, "no_such_cvar") == nullptr, "a missing cvar has no text");

    unsigned hz = 7;
    Test_Check(Sys_FpsCapParse("auto", &hz) && hz == 0 && Sys_FpsCapParse("60", &hz) && hz == 60 &&
                   !Sys_FpsCapParse("100001", &hz) && !Sys_FpsCapParse(nullptr, &hz),
               "cap text parses");
    hz = 7;
    Test_Check(Sys_FpsCapParse("0", &hz) && hz == 0 && Sys_FpsCapParse("max", &hz) && hz == 0 &&
                   !Sys_FpsCapParse("00", &hz) && !Sys_FpsCapParse("-0", &hz) && !Sys_FpsCapParse("1", &hz),
               "a cap of 0 is no cap, the same as max, and nothing between 0 and 2 is a cap");
    Test_Check(takes(registry, SYS_CVAR_FPS_CAP, "0") && takes(registry, SYS_CVAR_FPS_CAP, "2") &&
                   takes(registry, SYS_CVAR_FPS_CAP, "100000") && !takes(registry, SYS_CVAR_FPS_CAP, "100001"),
               "the cap cvar takes 0 and the whole range of rates");
    Test_Check(Sys_FpsCapParse("37", &hz) && hz == 37 && Sys_FpsCapParse("984", &hz) && hz == 984, "odd rates parse");
    static const char *const hostile_caps[] = {"",     " 60",  "60 ",  "+60",     "-984",
                                               "0x3c", "37.5", "nan",  "inf",     "99999999999999999999"};
    for (size_t i = 0; i < sizeof hostile_caps / sizeof *hostile_caps; ++i)
        Test_Check(!Sys_FpsCapParse(hostile_caps[i], &hz) && hz == 0 &&
                       !takes(registry, SYS_CVAR_FPS_CAP, hostile_caps[i]),
                   "a hostile cap is refused by the parser and the cvar");
    Test_Check(takes(registry, SYS_CVAR_WINDOW_WIDTH, "20000") && takes(registry, SYS_CVAR_WINDOW_WIDTH, "100000") &&
                   !takes(registry, SYS_CVAR_WINDOW_WIDTH, "100001") && takes(registry, SYS_CVAR_WINDOW_HEIGHT, "10984") &&
                   !takes(registry, SYS_CVAR_WINDOW_HEIGHT, "99999999999999999999"),
               "the window size stops at 100000");
    for (int player = 0; player < COM_SEAT_LOCAL_MAX; ++player) {
        char card[SYS_SEAT_CVAR_BYTES];
        Test_Check(Com_PakCvarName(player, card, sizeof card) == COM_SEAT_OK && motech_cvar_find(registry, card) &&
                       takes(registry, card, "off") && takes(registry, card, "/tmp/card.mpk"),
                   "every Controller Pak cvar is registered with the table and takes a path");
    }
    Test_Check(takes(registry, SYS_CVAR_NO_DIALOG, "1") && takes(registry, SYS_CVAR_NO_DIALOG, "0") &&
                   !takes(registry, SYS_CVAR_NO_DIALOG, "2"),
               "the dialog switch is a toggle");
    int no_dialog = -1;
    Test_Check(Sys_CvarInt(registry, SYS_CVAR_NO_DIALOG, &no_dialog) == MOTECH_OK && no_dialog == 0,
               "dialogs are allowed by default");
    static const char *const capture_cvars[] = {SYS_CVAR_FLYOVER_SHOTS, SYS_CVAR_MATCH_SHOTS, SYS_CVAR_SHOT_DIR};
    for (size_t i = 0; i < sizeof capture_cvars / sizeof *capture_cvars; ++i) {
        const MoTechCvar *cvar = motech_cvar_find(registry, capture_cvars[i]);
        Test_Check(cvar && !cvar->string[0] && !(cvar->flags & MOTECH_CVAR_ARCHIVE),
                   "a capture setting is empty by default and never saved");
    }
    Test_Check(!motech_cvar_find(registry, "ui_awardsExpanded"), "no setting opens PLAYER AWARDS with more than the classic medals");
    static const char *const showcase_cvars[] = {"g_introLoop",   "g_lightingCycle", "g_viewCycle",
                                                 "g_demoSeconds", "g_deathStage",    "g_chickens"};
    for (size_t i = 0; i < sizeof showcase_cvars / sizeof *showcase_cvars; ++i) {
        const MoTechCvar *cvar = motech_cvar_find(registry, showcase_cvars[i]);
        Test_Check(cvar && !strcmp(cvar->string, "0") && !(cvar->flags & MOTECH_CVAR_ARCHIVE),
                   "a showcase control is off by default and never saved");
    }
    Test_Check(takes(registry, "g_introLoop", "1") && !takes(registry, "g_introLoop", "2") &&
                   takes(registry, "g_lightingCycle", "60") && !takes(registry, "g_viewCycle", "61") &&
                   takes(registry, "g_demoSeconds", "3600") && !takes(registry, "g_demoSeconds", "3601") &&
                   takes(registry, "g_chickens", "16") && !takes(registry, "g_chickens", "17"),
               "the showcase controls keep their spans");
    Test_Check(takes(registry, SYS_CVAR_BADGE_SEED, "2147483647") && takes(registry, SYS_CVAR_BADGE_SEED, "0") &&
                   !takes(registry, SYS_CVAR_BADGE_SEED, "-1") && !takes(registry, SYS_CVAR_BADGE_SEED, "x"),
               "a badge seed is a whole number from 0");

    Com_ThreadingSettings settings;
    Test_Check(Com_ThreadingSettingsRead(registry, &settings) && settings.worker_threads == -1 && !settings.smp,
               "the defaults are automatic workers and no present thread");
    Test_Check(takes(registry, SYS_CVAR_SMP, "1") && takes(registry, SYS_CVAR_WORKER_THREADS, "4") &&
                   Com_ThreadingSettingsRead(registry, &settings) && settings.worker_threads == 4 && settings.smp,
               "the threading settings follow the cvars");
    Test_Check(!takes(registry, SYS_CVAR_WORKER_THREADS, "17"), "workers stop at 16");

    MoTechCvarRegistry *bare = motech_cvar_registry_create();
    Test_Check(!Com_ThreadingSettingsRead(bare, &settings), "unregistered threading cvars are refused");
    motech_cvar_registry_destroy(bare);
    motech_cvar_registry_destroy(registry);
    check_saved_settings();
    return 0;
}
