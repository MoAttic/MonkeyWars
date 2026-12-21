/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the award, cheat and settings consoles and the match limit commands. Every game call is a fake, and Com_Print
 * is the real one, so each command's words are the ones the player reads. */
#include "qcommon/com_award.h"
#include "qcommon/com_bindcmd.h"
#include "qcommon/com_cheatcmd.h"
#include "qcommon/com_cvarcmd.h"
#include "qcommon/com_matchspec.h"
#include "qcommon/com_settings.h"
#include "sys/sys_public.h"
#include "../test_check.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Only logging and platform I/O are stubbed; Com_Print is the real one. */
void Sys_Log(const char *message) { (void)message; }
void Sys_Free(void *memory) { free(memory); }
void *Sys_LoadFile(const char *path, size_t maximum, size_t *size) {
    (void)path;
    (void)maximum;
    *size = 0;
    return NULL;
}
bool Sys_ReadFile(const char *path, void *buffer, size_t capacity, size_t *size) {
    (void)path;
    (void)buffer;
    (void)capacity;
    *size = 0;
    return false;
}
bool Sys_WriteFile(const char *path, const void *buffer, size_t size) {
    (void)path;
    (void)buffer;
    (void)size;
    return false;
}

static void line(Com_Context *common, const char *text) {
    Test_Check(Com_CommandAppend(&common->commands, text), "queue console line");
    Com_CommandExecute(&common->commands, COM_COMMAND_QUEUE);
}
static const char *last_line(const Com_Context *common) {
    return common->console[(common->console_line - 1) % COM_CONSOLE_LINES];
}
static const char *line_back(const Com_Context *common, size_t back) {
    return common->console[(common->console_line - 1 - back) % COM_CONSOLE_LINES];
}

/* ---- awards */

typedef struct {
    bool present[COM_PROFILES];
    uint64_t bits[COM_PROFILES][COM_AWARD_BANKS];
} Profiles;
static bool fake_present(void *context, int profile) { return ((Profiles *)context)->present[profile]; }
static bool fake_get(void *context, int profile, Com_AwardBank bank, int index) {
    return (((Profiles *)context)->bits[profile][bank] >> index & 1) != 0;
}
static void fake_set(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    uint64_t *word = &((Profiles *)context)->bits[profile][bank];
    *word = on ? *word | (uint64_t)1 << index : *word & ~((uint64_t)1 << index);
}
static const Com_AwardStore fake_store = {fake_present, fake_get, fake_set};

static uint64_t full(Com_AwardBank bank) { return ((uint64_t)1 << Com_AwardBankCount(bank)) - 1; }

static void banks(void) {
    Test_Check(!strcmp(Com_AwardBankName(COM_AWARD_BADGE), "badge") && !strcmp(Com_AwardBankName(COM_AWARD_MEDAL), "medal") &&
                   !strcmp(Com_AwardBankName(COM_AWARD_ICON), "icon") &&
                   !strcmp(Com_AwardBankName(COM_AWARD_UNLOCK), "unlock") && !Com_AwardBankName(COM_AWARD_BANKS),
               "the four banks are named");
    Test_Check(Com_AwardBankCount(COM_AWARD_BADGE) == 36 && Com_AwardBankCount(COM_AWARD_MEDAL) == 14 &&
                   Com_AwardBankCount(COM_AWARD_ICON) == 36 && Com_AwardBankCount(COM_AWARD_UNLOCK) == 32 &&
                   Com_AwardBankCount(COM_AWARD_BANKS) == 0,
               "each bank holds its awards");
}

static void awards(void) {
    Com_Context common = {0};
    Profiles profiles = {.present = {true, true, false, true}};
    Com_AwardConsole console;
    Test_Check(Com_AwardConsoleInit(&console, &common, &fake_store, &profiles), "award console registers");
    Test_Check(common.commands.count == 4 && Com_CommandCompleteCount(&common.commands, "") == 4 &&
                   strstr(Com_CommandHelp(&common.commands, "badge"), "grant") &&
                   strstr(Com_CommandHelp(&common.commands, "unlock"), "mask"),
               "four commands that carry help");
    Com_AwardConsole second;
    Test_Check(!Com_AwardConsoleInit(&second, &common, &fake_store, &profiles) && common.commands.count == 4,
               "a second console is refused");
    Test_Check(!Com_AwardConsoleInit(&second, &common, NULL, NULL), "a missing store is refused");

    /* Every single award of every bank grants alone, reads back in the mask, and revokes to none. */
    for (int bank = 0; bank < COM_AWARD_BANKS; ++bank) {
        const char *name = Com_AwardBankName((Com_AwardBank)bank);
        for (int i = 0; i < Com_AwardBankCount((Com_AwardBank)bank); ++i) {
            char text[64];
            snprintf(text, sizeof text, "%s grant %d 3", name, i);
            line(&common, text);
            Test_Check(profiles.bits[3][bank] == (uint64_t)1 << i && profiles.bits[0][bank] == 0 &&
                           Com_AwardMask(&console, 3, (Com_AwardBank)bank) == (uint64_t)1 << i,
                       "one award grants alone on one profile");
            snprintf(text, sizeof text, "%s revoke %d 3", name, i);
            line(&common, text);
            Test_Check(profiles.bits[3][bank] == 0, "and revokes to none");
        }
    }

    line(&common, "badge grant 0 1");
    line(&common, "badge grant 35 1");
    Test_Check(profiles.bits[1][COM_AWARD_BADGE] == ((uint64_t)1 | (uint64_t)1 << 35) &&
                   !strcmp(last_line(&common), "badge profile 1: 0x800000001 (2 of 36)"),
               "badge grant reports the mask and the count");
    line(&common, "badge list");
    Test_Check(!strcmp(line_back(&common, 0), "badge profile 3: 0x0 (0 of 36)") &&
                   !strcmp(line_back(&common, 1), "badge profile 1: 0x800000001 (2 of 36)") &&
                   !strcmp(line_back(&common, 2), "badge profile 0: 0x0 (0 of 36)"),
               "list names each profile in use and skips the one that is not");
    line(&common, "badge");
    Test_Check(!strcmp(last_line(&common), "badge profile 3: 0x0 (0 of 36)"), "no word is list");

    line(&common, "badge all");
    Test_Check(profiles.bits[0][COM_AWARD_BADGE] == full(COM_AWARD_BADGE) &&
                   profiles.bits[1][COM_AWARD_BADGE] == full(COM_AWARD_BADGE) && profiles.bits[2][COM_AWARD_BADGE] == 0 &&
                   profiles.bits[3][COM_AWARD_BADGE] == full(COM_AWARD_BADGE),
               "all sets every badge on every profile in use");
    line(&common, "badge none 1");
    Test_Check(profiles.bits[1][COM_AWARD_BADGE] == 0 && profiles.bits[0][COM_AWARD_BADGE] == full(COM_AWARD_BADGE),
               "none clears one profile");
    line(&common, "badge none");
    Test_Check(profiles.bits[0][COM_AWARD_BADGE] == 0 && profiles.bits[3][COM_AWARD_BADGE] == 0, "none clears every one");

    line(&common, "medal all 0");
    Test_Check(profiles.bits[0][COM_AWARD_MEDAL] == 0x3fff, "all medals is 14 bits");
    line(&common, "unlock all 3");
    Test_Check(profiles.bits[3][COM_AWARD_UNLOCK] == 0xffffffffu, "all unlocks is 32 bits");
    line(&common, "icon all 3");
    Test_Check(profiles.bits[3][COM_AWARD_ICON] == full(COM_AWARD_ICON) && profiles.bits[3][COM_AWARD_MEDAL] == 0,
               "banks are kept apart");

    /* The mask sets the whole bank: any combination is reached in one line. */
    line(&common, "badge mask 0x5 0");
    Test_Check(profiles.bits[0][COM_AWARD_BADGE] == 5, "mask sets the bank");
    line(&common, "badge mask 0xAAAAAAAAA 0");
    Test_Check(profiles.bits[0][COM_AWARD_BADGE] == 0xAAAAAAAAAull, "mask takes every bit up to the 36th");
    line(&common, "badge mask ffffffffffffffff 0");
    Test_Check(profiles.bits[0][COM_AWARD_BADGE] == full(COM_AWARD_BADGE), "bits past the bank are dropped");
    line(&common, "medal mask 3 0");
    line(&common, "medal revoke 0 0");
    Test_Check(profiles.bits[0][COM_AWARD_MEDAL] == 2, "revoke leaves the other awards");
    line(&common, "medal grant all 0");
    Test_Check(profiles.bits[0][COM_AWARD_MEDAL] == 0x3fff, "grant all fills the bank");
    line(&common, "medal revoke all 0");
    Test_Check(profiles.bits[0][COM_AWARD_MEDAL] == 0, "revoke all empties it");

    /* Refusals change nothing and say why. */
    const uint64_t before = profiles.bits[0][COM_AWARD_BADGE];
    line(&common, "badge grant 36 0");
    Test_Check(strstr(last_line(&common), "no such character badge \"36\"") && profiles.bits[0][COM_AWARD_BADGE] == before,
               "no badge 36");
    line(&common, "medal grant 14 0");
    Test_Check(strstr(last_line(&common), "no such match medal \"14\", use 0-13"), "no medal 14");
    line(&common, "unlock grant 32 0");
    Test_Check(strstr(last_line(&common), "use 0-31"), "no unlock 32");
    line(&common, "badge grant -1 0");
    Test_Check(strstr(last_line(&common), "no such character badge"), "no negative badge");
    line(&common, "badge grant 1 2");
    Test_Check(strstr(last_line(&common), "profile 2 is not in use") && profiles.bits[2][COM_AWARD_BADGE] == 0,
               "a profile not in use is refused by name");
    line(&common, "badge grant 1 4");
    Test_Check(strstr(last_line(&common), "no such profile \"4\", use 0-3 or all"), "no profile 4");
    line(&common, "badge grant");
    Test_Check(strstr(last_line(&common), "usage: badge grant <0-35|all> [profile]"), "grant needs an award");
    line(&common, "badge mask zz");
    Test_Check(strstr(last_line(&common), "usage: badge mask <hex> [profile]"), "mask needs hex");
    line(&common, "badge mask 12345678901234567");
    Test_Check(strstr(last_line(&common), "usage: badge mask"), "a mask of 17 digits is refused");
    line(&common, "badge mask 0x");
    Test_Check(strstr(last_line(&common), "usage: badge mask"), "an empty mask is refused");
    line(&common, "badge frob");
    Test_Check(strstr(last_line(&common), "usage: badge <list|grant|revoke|mask|all|none>"), "an unknown word says usage");
    line(&common, "badge all 0 0");
    Test_Check(strstr(last_line(&common), "too many arguments"), "an extra word is refused");
    Test_Check(profiles.bits[0][COM_AWARD_BADGE] == before, "none of that changed a profile");

    memset(&profiles.present, 0, sizeof profiles.present);
    line(&common, "badge all");
    Test_Check(!strcmp(last_line(&common), "badge: no profile is in use"), "with no profile in use it says so");
    Test_Check(!Com_AwardSetMask(&console, 0, COM_AWARD_BADGE, 1) && Com_AwardMask(&console, 9, COM_AWARD_BADGE) == 0,
               "a profile not in use takes no mask");

    Com_AwardConsoleShutdown(&console);
    Test_Check(common.commands.count == 0, "shutdown removes the commands");
    Test_Check(Com_AwardConsoleInit(&console, &common, &fake_store, &profiles), "and they register again");
    Com_AwardConsoleShutdown(&console);
    Com_CommandBufferFree(&common.commands);
}

/* ---- cheats */

static struct {
    int on[4], total, coded;
} cheats;
static int cheat_is_on(int i) { return i >= 0 && i < 4 && cheats.on[i]; }
static int cheat_total(void) { return cheats.coded ? 40 : cheats.total; }
static int cheat_need(int i) { return (int[]){6, 10, 12, 14}[i]; }
static int cheat_locked(int i) { return cheat_total() < cheat_need(i); }
static void cheat_set(int i, int on) {
    if (!cheat_locked(i))
        cheats.on[i] = on != 0;
}
static void cheat_unlock_all(void) { cheats.coded = 1; }
static const Com_CheatOps cheat_ops = {4, cheat_is_on, cheat_set, cheat_need, cheat_total, cheat_locked, cheat_unlock_all};

static void cheat_command(void) {
    Com_Context common = {0};
    Com_CheatConsole console;
    memset(&cheats, 0, sizeof cheats);
    Test_Check(Com_CheatConsoleInit(&console, &common, &cheat_ops), "cheat registers");
    Test_Check(!Com_CheatConsoleInit(&console, &common, &cheat_ops) && common.commands.count == 1, "twice is refused");
    Com_CheatOps broken = cheat_ops;
    broken.unlock_all = NULL;
    Com_Context other = {0};
    Test_Check(!Com_CheatConsoleInit(&console, &other, &broken), "a missing op is refused");
    Test_Check(!strncmp(Com_CommandHelp(&common.commands, "cheat"), "cheat <list|on|off|toggle|unlock>", 33), "help names the verbs");

    cheats.total = 10;
    line(&common, "cheat list");
    Test_Check(!strcmp(last_line(&common), "4 cheats, 10 unlocks earned") &&
                   !strcmp(line_back(&common, 1), "cheat 3: off, locked until 14 unlocks (have 10)") &&
                   !strcmp(line_back(&common, 4), "cheat 0: off"),
               "list shows each cheat and what locks it");
    line(&common, "cheat on 1");
    Test_Check(cheats.on[1] && !strcmp(last_line(&common), "cheat 1: on"), "an open cheat turns on");
    line(&common, "cheat on 3");
    Test_Check(!cheats.on[3] && !strcmp(last_line(&common), "cheat 3: locked until 14 unlocks (have 10)"),
               "a locked cheat stays off and says why");
    line(&common, "cheat toggle 1");
    Test_Check(!cheats.on[1], "toggle flips it off");
    line(&common, "cheat toggle 1");
    Test_Check(cheats.on[1], "and on");
    line(&common, "cheat on all");
    Test_Check(cheats.on[0] && cheats.on[1] && !cheats.on[2] && !cheats.on[3], "on all turns on every open cheat");
    line(&common, "cheat off all");
    Test_Check(!cheats.on[0] && !cheats.on[1], "off all turns them off");
    line(&common, "cheat unlock");
    Test_Check(cheats.coded && !strcmp(last_line(&common), "all cheats unlocked"), "unlock opens every cheat");
    line(&common, "cheat on all");
    Test_Check(cheats.on[0] && cheats.on[1] && cheats.on[2] && cheats.on[3], "and now on all turns on all four");
    line(&common, "cheat toggle all");
    Test_Check(!cheats.on[0] && !cheats.on[3], "toggle all flips every open cheat");
    line(&common, "cheat on 4");
    Test_Check(strstr(last_line(&common), "usage: cheat on <0-3|all>"), "no cheat 4");
    line(&common, "cheat on");
    Test_Check(strstr(last_line(&common), "usage: cheat on"), "on needs a cheat");
    line(&common, "cheat frob");
    Test_Check(strstr(last_line(&common), "usage: cheat <list|on|off|toggle|unlock>"), "an unknown word says usage");
    line(&common, "cheat");
    Test_Check(!strcmp(last_line(&common), "4 cheats, 40 unlocks earned"), "no word is list");

    Com_CheatConsoleShutdown(&console);
    Test_Check(common.commands.count == 0, "shutdown removes it");
    Com_CommandBufferFree(&common.commands);
}

/* ---- settings */

static void table(void) {
    Test_Check(Com_SettingCount() > 60, "the table covers the options");
    size_t seen[COM_SETTING_GROUPS] = {0};
    for (size_t i = 0; i < Com_SettingCount(); ++i) {
        const Com_Setting *setting = Com_SettingAt(i);
        int group = -1;
        for (int g = 0; g < COM_SETTING_GROUPS; ++g)
            if (!strcmp(setting->group, Com_SettingGroupName(g)))
                group = g;
        Test_Check(group >= 0, "every setting is in a named group");
        ++seen[group];
        Test_Check(Com_SettingFind(setting->name) == setting, "every name is found, and only once");
        Test_Check(strlen(setting->name) < COM_NAME, "a name fits a variable");
        Test_Check(setting->kind != COM_SETTING_SWITCH || (setting->min == 0 && setting->max == 1), "a switch is 0 or 1");
        Test_Check(setting->kind == COM_SETTING_TEXT || setting->min <= setting->max, "a range is ordered");
        if (setting->fallback && setting->kind == COM_SETTING_RANGE) {
            const int value = atoi(setting->fallback);
            Test_Check(value >= setting->min && value <= setting->max, "a default lies inside its range");
        }
    }
    for (int g = 0; g < COM_SETTING_GROUPS; ++g)
        Test_Check(seen[g] && seen[g] == Com_SettingGroupCount(Com_SettingGroupName(g)), "every group holds settings");
    Test_Check(!Com_SettingGroupName(COM_SETTING_GROUPS) && !Com_SettingGroupCount("nope") && !Com_SettingFind("nope") &&
                   !Com_SettingAt(Com_SettingCount()),
               "nothing past the table");
    const char *const needed[] = {"r_fullscreen", "r_msaa", "r_shadowQuality", "s_musicVolume", "s_spatial", "in_controlScheme",
                                  "r_fov4", "g_skipIntro", "g_enableAllCheats", "g_enableAllUnlocks", "g_quickSkill"};
    for (size_t i = 0; i < sizeof needed / sizeof *needed; ++i)
        Test_Check(Com_SettingFind(needed[i]), "the option is in the table");
}

static void settings_commands(void) {
    Com_Context common = {0};
    Test_Check(Com_SettingsConsoleInit(&common), "settings console registers");
    Test_Check(common.commands.count == 3 && !Com_SettingsConsoleInit(&common) && common.commands.count == 3,
               "three commands, and a second set is refused");
    Test_Check(Com_CvarRegister(&common.cvars, "r_msaa", "4", COM_CVAR_ARCHIVE) &&
                   Com_CvarRegister(&common.cvars, "r_vsync", "1", COM_CVAR_ARCHIVE) &&
                   Com_CvarRegister(&common.cvars, "g_skipIntro", "1", COM_CVAR_ARCHIVE) &&
                   Com_CvarRegister(&common.cvars, "s_musicVolume", "200", COM_CVAR_ARCHIVE) &&
                   Com_CvarRegister(&common.cvars, "r_hudCorners2", "0", COM_CVAR_ARCHIVE),
               "variables register");

    line(&common, "settings");
    Test_Check(!strcmp(last_line(&common), "settings <group> lists one group") && strstr(line_back(&common, 1), "system: 7 settings") &&
                   strstr(line_back(&common, 2), "match: 1 settings") && strstr(line_back(&common, 6), "video: "),
               "settings lists the groups");
    line(&common, "settings game");
    Test_Check(strstr(line_back(&common, 0), "ui_enhancedMenus") && strstr(line_back(&common, 2), "g_bloodColor"),
               "a group lists its settings");
    line(&common, "settings video");
    bool found = false;
    for (size_t back = 0; back < 20; ++back)
        found |= !strcmp(line_back(&common, back), "r_msaa \"4\" (0 to 8, default \"0\")");
    Test_Check(found, "each setting shows its value, range and default");
    line(&common, "settings match");
    Test_Check(strstr(line_back(&common, 0), "timelimit fraglimit taglimit characters") &&
                   strstr(line_back(&common, 1), "g_quickSkill \"unset\" (0 to 4, default \"set at start\")"),
               "match lists its variable and names its commands");
    line(&common, "settings system");
    Test_Check(strstr(line_back(&common, 0), "s_threaded") && strstr(line_back(&common, 6), "fs_game") &&
                   strstr(line_back(&common, 2), "com_workerThreads \"unset\" (-1 to 16"),
               "system lists");
    line(&common, "settings sound");
    Test_Check(strstr(line_back(&common, 0), "s_spatial") || strstr(line_back(&common, 0), "s_channels"), "sound lists");
    line(&common, "settings nope");
    Test_Check(strstr(last_line(&common), "no such group \"nope\""), "no such group");
    line(&common, "settings video game");
    Test_Check(strstr(last_line(&common), "usage: settings"), "one group at a time");

    line(&common, "settingreset r_msaa");
    Test_Check(!strcmp(Com_CvarFind(&common.cvars, "r_msaa")->value, "0") &&
                   !strcmp(last_line(&common), "settingreset r_msaa: 1 reset, 0 refused, 0 not registered"),
               "one setting resets");
    line(&common, "settingreset player");
    Test_Check(!strcmp(last_line(&common), "settingreset player: 1 reset, 0 refused, 14 not registered"),
               "a group resets what is registered and counts the rest");
    Test_Check(!strcmp(Com_CvarFind(&common.cvars, "r_hudCorners2")->value, "1"), "a switch goes back to its default");
    line(&common, "settingreset sound");
    Test_Check(!strcmp(Com_CvarFind(&common.cvars, "s_musicVolume")->value, ""), "a chosen setting goes back to unchosen");
    line(&common, "settingreset all");
    Test_Check(!strcmp(Com_CvarFind(&common.cvars, "g_skipIntro")->value, "0") &&
                   !strcmp(Com_CvarFind(&common.cvars, "r_vsync")->value, "1") && strstr(last_line(&common), "refused"),
               "all resets everything registered");
    Test_Check(Com_CvarSet(&common.cvars, "r_vsync", "0"), "vsync is turned off");
    line(&common, "settingreset r_vsync");
    Test_Check(!strcmp(Com_CvarFind(&common.cvars, "r_vsync")->value, "1") &&
                   strstr(last_line(&common), "1 reset, 0 refused"),
               "a setting with no default of its own goes back to the value it registered with");
    line(&common, "settingreset bogus");
    Test_Check(strstr(last_line(&common), "no such group or setting \"bogus\""), "no such setting");
    line(&common, "settingreset");
    Test_Check(strstr(last_line(&common), "usage: settingreset"), "reset needs a target");

    line(&common, "toggle r_vsync");
    Test_Check(!strcmp(Com_CvarFind(&common.cvars, "r_vsync")->value, "0") && !strcmp(last_line(&common), "\"r_vsync\" is \"0\""),
               "toggle flips a switch");
    line(&common, "toggle r_vsync");
    Test_Check(!strcmp(Com_CvarFind(&common.cvars, "r_vsync")->value, "1"), "and back");
    Test_Check(Com_CvarSet(&common.cvars, "r_msaa", "4"), "a variable is set to 4");
    line(&common, "toggle r_msaa");
    Test_Check(strstr(last_line(&common), "give the values to step through"), "a plain toggle needs a 0 or 1");
    line(&common, "toggle r_msaa 0 2 4 8");
    Test_Check(!strcmp(Com_CvarFind(&common.cvars, "r_msaa")->value, "8"), "toggle steps to the next value");
    line(&common, "toggle r_msaa 0 2 4 8");
    Test_Check(!strcmp(Com_CvarFind(&common.cvars, "r_msaa")->value, "0"), "and wraps to the first");
    line(&common, "toggle r_msaa 1 3");
    Test_Check(!strcmp(Com_CvarFind(&common.cvars, "r_msaa")->value, "1"), "a value not in the list starts it");
    line(&common, "toggle nothing");
    Test_Check(strstr(last_line(&common), "no such variable \"nothing\""), "no such variable");
    Test_Check(Com_CvarRegister(&common.cvars, "r_fixed", "1", COM_CVAR_READONLY), "a read only variable registers");
    line(&common, "toggle r_fixed");
    Test_Check(strstr(last_line(&common), "refuses \"0\""), "a variable that refuses is said");
    line(&common, "toggle");
    Test_Check(strstr(last_line(&common), "usage: toggle"), "toggle needs a variable");

    Com_SettingsConsoleShutdown(&common);
    Test_Check(common.commands.count == 0, "shutdown removes them");
    Com_CommandBufferFree(&common.commands);
}

/* ---- variable commands */

static void cvar_commands(void) {
    Com_Context common = {0};
    Test_Check(Com_CvarCommandsInit(&common) && common.commands.count == 4 && !Com_CvarCommandsInit(&common),
               "four variable commands register once");
    Test_Check(Com_CvarRegister(&common.cvars, "r_msaa", "4", COM_CVAR_ARCHIVE) &&
                   Com_CvarRegister(&common.cvars, "r_vsync", "1", COM_CVAR_NONE) &&
                   Com_CvarRegister(&common.cvars, "fixed", "7", COM_CVAR_READONLY) &&
                   Com_CvarRegister(&common.cvars, "alias_a", "echo from a", COM_CVAR_NONE) &&
                   Com_CvarRegister(&common.cvars, "loop", "vstr loop", COM_CVAR_NONE),
               "variables register");

    line(&common, "cvarlist r_");
    Test_Check(!strcmp(last_line(&common), "2 variables") && !strcmp(line_back(&common, 2), "A  r_msaa \"4\""),
               "cvarlist lists a prefix, archive marked");
    line(&common, "cvarlist fixed");
    Test_Check(!strcmp(line_back(&common, 1), " R fixed \"7\""), "and read only marked");
    line(&common, "cvarlist");
    Test_Check(!strcmp(last_line(&common), "5 variables"), "no prefix lists them all");
    line(&common, "cvarlist a b");
    Test_Check(strstr(last_line(&common), "usage: cvarlist"), "one prefix only");

    line(&common, "find MSAA");
    Test_Check(!strcmp(last_line(&common), "1 matches") && !strcmp(line_back(&common, 1), "variable r_msaa \"4\""),
               "find matches a variable in any case");
    line(&common, "find cvar");
    Test_Check(strstr(line_back(&common, 1), "command cvarlist"), "find matches a command and shows its help");
    line(&common, "find zzz");
    Test_Check(!strcmp(last_line(&common), "0 matches"), "and none");
    line(&common, "find");
    Test_Check(strstr(last_line(&common), "usage: find"), "find needs text");

    Test_Check(Com_CvarSet(&common.cvars, "r_msaa", "8"), "msaa is set to 8");
    line(&common, "reset r_msaa");
    Test_Check(!strcmp(Com_CvarFind(&common.cvars, "r_msaa")->value, "4") && !strcmp(last_line(&common), "\"r_msaa\" is \"4\""),
               "reset puts back the registered value");
    line(&common, "reset fixed");
    Test_Check(strstr(last_line(&common), "refuses \"7\""), "a read only variable refuses");
    line(&common, "reset nothing");
    Test_Check(strstr(last_line(&common), "no such variable"), "no such variable");
    line(&common, "reset");
    Test_Check(strstr(last_line(&common), "usage: reset"), "reset needs a variable");

    /* vstr runs the text a variable holds, before the commands still waiting. */
    line(&common, "vstr loop");
    Test_Check(strstr(last_line(&common), "runs itself"), "vstr refuses a variable that runs itself");
    line(&common, "vstr nothing");
    Test_Check(strstr(last_line(&common), "no such variable"), "no such variable");
    Test_Check(Com_CvarSet(&common.cvars, "alias_a", "reset r_msaa"), "alias holds a command");
    Test_Check(Com_CvarSet(&common.cvars, "r_msaa", "2"), "msaa is 2");
    line(&common, "vstr alias_a");
    Test_Check(!strcmp(Com_CvarFind(&common.cvars, "r_msaa")->value, "4"), "vstr ran the held command");
    Com_CvarCommandsShutdown(&common);
    Test_Check(common.commands.count == 0, "shutdown removes them");
    Com_CommandBufferFree(&common.commands);
}

/* ---- bindings */

enum { FAKE_PLAYERS = 4, FAKE_DEVICES = 3, FAKE_SLOTS = 2, FAKE_ACTIONS = 3 };
static Com_BindControl bound[FAKE_PLAYERS][FAKE_DEVICES][FAKE_SLOTS][FAKE_ACTIONS];
static const char *fake_device(int device) { return (const char *[]){"keyboard", "gamepad", "mouse"}[device]; }
static const char *fake_action(int action) { return (const char *[]){"jump", "fire", "walk"}[action]; }
static bool fake_parse(int device, const char *text, Com_BindControl *out) {
    *out = (Com_BindControl){0};
    if (device == 0 && !strcmp(text, "w"))
        *out = (Com_BindControl){1, 0, 26};
    else if (device == 0 && !strcmp(text, "space"))
        *out = (Com_BindControl){1, 0, 44};
    else if (device == 2 && !strcmp(text, "mouse1"))
        *out = (Com_BindControl){4, 0, 1};
    else
        return false;
    return true;
}
static void fake_format(int device, const Com_BindControl *control, char *out, size_t capacity) {
    (void)device;
    snprintf(out, capacity, "c%d", control->code);
}
static bool fake_bind_get(void *context, int player, int device, int slot, int action, Com_BindControl *out) {
    (void)context;
    *out = bound[player][device][slot][action];
    return true;
}
static bool fake_bind_set(void *context, int player, int device, int slot, int action, const Com_BindControl *control,
                          char *err, size_t err_size) {
    (void)context;
    if (control->kind && control->code == 44 && action == 2) {
        snprintf(err, err_size, "space is taken");
        return false;
    }
    bound[player][device][slot][action] = *control;
    return true;
}
static bool fake_clear(void *context, int player, int device, char *err, size_t err_size) {
    (void)context;
    (void)err;
    (void)err_size;
    memset(bound[player][device], 0, sizeof bound[player][device]);
    return true;
}
static const Com_BindOps bind_ops = {FAKE_PLAYERS, FAKE_DEVICES, FAKE_SLOTS, FAKE_ACTIONS, fake_device, fake_action,
                                     fake_parse, fake_format, fake_bind_get, fake_bind_set, fake_clear};

static void bind_commands(void) {
    Com_Context common = {0};
    Com_BindConsole console;
    memset(bound, 0, sizeof bound);
    Test_Check(Com_BindConsoleInit(&console, &common, &bind_ops, NULL) && common.commands.count == 4, "bind registers four commands");
    Test_Check(!Com_BindConsoleInit(&console, &common, &bind_ops, NULL), "twice is refused");
    Com_BindOps broken = bind_ops;
    broken.set = NULL;
    Com_Context other = {0};
    Test_Check(!Com_BindConsoleInit(&console, &other, &broken, NULL), "a missing op is refused");

    line(&common, "bind 1 keyboard jump w");
    Test_Check(bound[0][0][0][0].code == 26 && !strcmp(last_line(&common), "player 1 keyboard jump: c26, -"), "bind sets slot 1");
    line(&common, "bind 1 keyboard jump space 2");
    Test_Check(bound[0][0][1][0].code == 44 && !strcmp(last_line(&common), "player 1 keyboard jump: c26, c44"), "and slot 2");
    line(&common, "bind 1 keyboard 0");
    Test_Check(!strcmp(last_line(&common), "player 1 keyboard jump: c26, c44"), "an action by number shows its slots");
    line(&common, "bind 2 mouse FIRE mouse1");
    Test_Check(bound[1][2][0][1].code == 1, "names and devices are read in any case");
    line(&common, "bind 1 keyboard walk space");
    Test_Check(!strcmp(last_line(&common), "bind: space is taken") && !bound[0][0][0][2].kind, "a refusal says why and changes nothing");
    line(&common, "bind 1 keyboard jump zz");
    Test_Check(strstr(last_line(&common), "no keyboard control \"zz\""), "no such control");
    line(&common, "bind 5 keyboard jump w");
    Test_Check(strstr(last_line(&common), "no such player \"5\", use 1-4"), "no player 5");
    line(&common, "bind 1 joystick jump w");
    Test_Check(strstr(last_line(&common), "no such device \"joystick\""), "no such device");
    line(&common, "bind 1 keyboard crouch w");
    Test_Check(strstr(last_line(&common), "no such action \"crouch\""), "no such action");
    line(&common, "bind 1 keyboard jump w 3");
    Test_Check(strstr(last_line(&common), "no such slot \"3\", use 1-2"), "no slot 3");
    line(&common, "bind 1");
    Test_Check(strstr(last_line(&common), "usage: bind"), "bind needs more");

    line(&common, "bindlist");
    Test_Check(!strcmp(last_line(&common), "2 bound") && !strcmp(line_back(&common, 1), "player 2 mouse fire: c1, -"),
               "bindlist lists what is bound");
    line(&common, "bindlist 1 keyboard");
    Test_Check(!strcmp(last_line(&common), "1 bound"), "for one player and device");
    line(&common, "bindlist 9");
    Test_Check(strstr(last_line(&common), "no such player"), "no such player");

    line(&common, "unbind 1 keyboard jump 1");
    Test_Check(!bound[0][0][0][0].kind && bound[0][0][1][0].kind, "unbind clears one slot");
    line(&common, "unbind 1 keyboard jump");
    Test_Check(!bound[0][0][1][0].kind && !strcmp(last_line(&common), "player 1 keyboard jump: -, -"), "or both");
    line(&common, "unbind 1 keyboard");
    Test_Check(strstr(last_line(&common), "usage: unbind"), "unbind needs an action");

    line(&common, "bind 3 keyboard jump w");
    line(&common, "bind 3 mouse fire mouse1");
    line(&common, "unbindall 3 keyboard");
    Test_Check(!bound[2][0][0][0].kind && bound[2][2][0][1].kind && !strcmp(last_line(&common), "player 3 keyboard unbound"),
               "unbindall clears one device");
    line(&common, "unbindall 3");
    Test_Check(!bound[2][2][0][1].kind && !strcmp(last_line(&common), "player 3 controls unbound"), "or every device");
    line(&common, "unbindall");
    Test_Check(strstr(last_line(&common), "usage: unbindall"), "unbindall needs a player");

    Com_BindConsoleShutdown(&console);
    Test_Check(common.commands.count == 0, "shutdown removes them");
    Com_CommandBufferFree(&common.commands);
}

/* ---- match limits */

static bool no_start(void *context, const Com_MatchSpec *spec, char *err, size_t err_size) {
    (void)context;
    (void)spec;
    (void)err;
    (void)err_size;
    return true;
}
static void match_limits(void) {
    Com_Context common = {0};
    Com_MatchConsole console;
    Test_Check(Com_MatchConsoleInit(&console, &common, no_start, NULL), "match console registers");
    line(&common, "timelimit 15");
    Test_Check(console.spec.minutes == 15, "timelimit sets the minutes");
    line(&common, "timelimit");
    Test_Check(!strcmp(last_line(&common), "\"timelimit\" is \"15\""), "and answers");
    line(&common, "timelimit 121");
    Test_Check(strstr(last_line(&common), "timelimit:") && console.spec.minutes == 15, "past 120 is refused");
    line(&common, "taglimit 30");
    Test_Check(console.spec.tag_limit == 30, "taglimit sets the tags");
    line(&common, "taglimit");
    Test_Check(!strcmp(last_line(&common), "\"taglimit\" is \"30\""), "and answers");
    line(&common, "fraglimit 25");
    Test_Check(console.spec.frag_limit == 25 && console.spec.tag_limit == 30, "fraglimit sets the frags alone");
    line(&common, "fraglimit 1000");
    Test_Check(strstr(last_line(&common), "fraglimit:") && console.spec.frag_limit == 25, "past 999 is refused");
    line(&common, "characters 0,3,8,5");
    Test_Check(console.spec.characters[0] == 0 && console.spec.characters[1] == 3 && console.spec.characters[2] == 8 &&
                   console.spec.characters[3] == 5,
               "characters seat by seat");
    line(&common, "characters");
    Test_Check(!strcmp(last_line(&common), "\"characters\" is \"0,3,8,5\""), "and answers");
    line(&common, "characters 19");
    Test_Check(strstr(last_line(&common), "characters:") && console.spec.characters[0] == 0, "character 19 is refused");
    line(&common, "characters -,1");
    Test_Check(console.spec.characters[0] == -1 && console.spec.characters[1] == 1, "a dash is the random pick");
    line(&common, "matchspec");
    Test_Check(strstr(last_line(&common), "chars=-,1,8,5"), "matchspec shows them");
    Com_MatchConsoleShutdown(&console);
    Com_CommandBufferFree(&common.commands);
}

int main(void) {
    banks();
    awards();
    cheat_command();
    table();
    settings_commands();
    cvar_commands();
    bind_commands();
    match_limits();
    puts("console commands ok");
    return 0;
}
