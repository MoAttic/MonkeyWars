/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The engine commands over a MoTech console and fake game calls: quit, the view commands, cheat, badge, medal, icon, unlock
 * and the match commands register through motech_console_register, answer on the console and leave nothing behind when
 * removed. */
#include "assets/pack_manifest.h"
#include "motech/engine.h"
#include "qcommon/com_award.h"
#include "qcommon/com_format.h"
#include "sys/sys_commands.h"
#include "sys/sys_public.h"
#include "test_check.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int quits;

/** The quit seam the commands call: the real one is in the frame loop. */
void Sys_FrameRequestQuit(void) {
    ++quits;
}

/** The clock that seeds a hosted match. */
uint64_t Sys_Nanoseconds(void) {
    return 1;
}

static bool mounted;

/**
 * Fake of the header of the mounted packs: one game, or nothing.
 *
 * @param out Receives the header.
 * @param why Receives the reason of a failure.
 * @param capacity Size of why.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND.
 */
int Pack_ContentManifest(Com_ContentManifest *out, char *why, size_t capacity) {
    *out = (Com_ContentManifest){.engine_version = "1.1.0", .net_protocol = 7, .sim_abi = "0123456789abcdef0000"};
    if (!mounted) {
        Test_Check(Com_Format(why, capacity, "no packs are mounted"), "the reason fits");
        return MOTECH_ERR_NOT_FOUND;
    }
    out->packs = calloc(1, sizeof *out->packs);
    Test_Check(out->packs != nullptr, "memory for the pack");
    out->packs[0] = (Com_ContentPack){COM_CONTENT_MODPAK, "yard", "Yard", "aaaaaaaaaaaaaaaa1111", "bbbbbbbbbbbbbbbb2222"};
    out->pack_count = 1;
    return MOTECH_OK;
}

enum { CHEATS = 5 };
static bool cheat_state[CHEATS];
static int unlocks_earned = 1;

/**
 * Fake of Cheat_IsOn.
 *
 * @param i Cheat number.
 * @return Nonzero when the cheat is on.
 */
static int fake_is_on(int i) {
    return cheat_state[i];
}

/**
 * Fake of Cheat_Set.
 *
 * @param i Cheat number.
 * @param on Nonzero to turn the cheat on.
 */
static void fake_set(int i, int on) {
    cheat_state[i] = on != 0;
}

/**
 * Fake of Cheat_Need: cheat i needs 2 i unlocks.
 *
 * @param i Cheat number.
 * @return Unlocks the cheat needs.
 */
static int fake_need(int i) {
    return i * 2;
}

/**
 * Fake of Cheat_Total.
 *
 * @return Unlocks earned.
 */
static int fake_total(void) {
    return unlocks_earned;
}

/**
 * Fake of Cheat_Locked.
 *
 * @param i Cheat number.
 * @return Nonzero while the cheat needs more unlocks than earned.
 */
static int fake_locked(int i) {
    return fake_need(i) > unlocks_earned;
}

/**
 * Fake of Cheat_UnlockAll.
 */
static void fake_unlock_all(void) {
    unlocks_earned = 99;
}

static uint64_t bank_bits[COM_PROFILES][COM_AWARD_BANKS];

/**
 * Fake of Award_Present: profiles 0 and 1 are in use.
 *
 * @param context Unused.
 * @param profile Profile number.
 * @return True when the profile is in use.
 */
static bool fake_present(void *context, int profile) {
    (void)context;
    return profile < 2;
}

/**
 * Fake of Award_Get.
 *
 * @param context Unused.
 * @param profile Profile number.
 * @param bank Award bank.
 * @param index Award number.
 * @return True when the award is held.
 */
static bool fake_get(void *context, int profile, Com_AwardBank bank, int index) {
    (void)context;
    return (bank_bits[profile][bank] >> (unsigned)index & 1U) != 0;
}

/**
 * Fake of Award_Set.
 *
 * @param context Unused.
 * @param profile Profile number.
 * @param bank Award bank.
 * @param index Award number.
 * @param on True to grant.
 */
static void fake_award_set(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    (void)context;
    if (on)
        bank_bits[profile][bank] |= (uint64_t)1 << (unsigned)index;
    else
        bank_bits[profile][bank] &= ~((uint64_t)1 << (unsigned)index);
}

static char last[256];
static int started;
static Com_MatchSpec started_spec;

/**
 * Fake match start: counts the matches handed to it and keeps the last.
 *
 * @param context Unused.
 * @param spec The validated match.
 * @param err Unused.
 * @param err_size Unused.
 * @return Always true.
 */
static bool fake_start(void *context, const Com_MatchSpec *spec, char *err, size_t err_size) {
    (void)context;
    (void)err;
    (void)err_size;
    ++started;
    started_spec = *spec;
    return true;
}

static int trials_started;
static Com_TrialSpec trial_spec;

/**
 * Fake trial launch: counts the launches handed to it and keeps the last.
 *
 * @param context Unused.
 * @param spec The checked launch.
 * @param err Unused.
 * @param err_size Unused.
 * @return Always true.
 */
static bool fake_trial(void *context, const Com_TrialSpec *spec, char *err, size_t err_size) {
    (void)context;
    (void)err;
    (void)err_size;
    ++trials_started;
    trial_spec = *spec;
    return true;
}

static int ended;
static bool in_play;

/**
 * Fake match end: counts the ends it took and refuses outside a match.
 *
 * @param context Unused.
 * @param err Receives the reason of a refusal.
 * @param err_size Size of err.
 * @return True while a match is in play.
 */
static bool fake_end(void *context, char *err, size_t err_size) {
    (void)context;
    if (!in_play) {
        Test_Check(snprintf(err, err_size, "no match is in play") > 0, "the reason is written");
        return false;
    }
    ++ended;
    return true;
}

static int view_steps, view_slots, view_slot = -1;
static int camera_asks, cameras_asked;

/**
 * Fake view pass by steps: adds them up and refuses outside a match.
 *
 * @param context Unused.
 * @param steps Bots to go on.
 * @param err Receives the reason of a refusal.
 * @param err_size Size of err.
 * @return True while a match is in play.
 */
static bool fake_step_view(void *context, int steps, char *err, size_t err_size) {
    (void)context;
    if (!in_play) {
        Test_Check(snprintf(err, err_size, "no match is in play") > 0, "the reason is written");
        return false;
    }
    view_steps += steps;
    return true;
}

/**
 * Fake view pass to a slot: keeps the slot.
 *
 * @param context Unused.
 * @param slot The slot.
 * @param err Unused.
 * @param err_size Unused.
 * @return Always true.
 */
static bool fake_show_slot(void *context, int slot, char *err, size_t err_size) {
    (void)context;
    (void)err;
    (void)err_size;
    ++view_slots;
    view_slot = slot;
    return true;
}

/**
 * Fake camera count: keeps it.
 *
 * @param context Unused.
 * @param count The cameras.
 * @param err Unused.
 * @param err_size Unused.
 * @return Always true.
 */
static bool fake_set_viewports(void *context, int count, char *err, size_t err_size) {
    (void)context;
    (void)err;
    (void)err_size;
    ++camera_asks;
    cameras_asked = count;
    return true;
}

/**
 * The view commands say when no game or match runs, step both ways, name a slot from 1 to the last seat and refuse every other word.
 *
 * @param engine The engine, with no command of its own registered.
 * @param hooks Hooks with no view call.
 */
static void check_view_commands(MoTechEngine *engine, const SysCommandHooks *hooks) {
    MoTechConsole *console = motech_engine_console(engine);
    Test_Check(Sys_CommandsRegister(engine, hooks) == MOTECH_OK, "the commands register without a view");
    static const char *const names[] = {"view_next", "view_prev", "view_slot 1", "viewports 2"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i) {
        Test_Check(motech_console_exec(console, names[i]) == MOTECH_OK && strstr(last, "no game is running"),
                   "a view command with no game says so");
    }
    Sys_CommandsUnregister(engine);
    Test_Check(!motech_console_has_command(console, "view_next") && !motech_console_has_command(console, "view_prev") &&
                   !motech_console_has_command(console, "view_slot") && !motech_console_has_command(console, "viewports"),
               "the view commands leave with the others");

    SysCommandHooks live = *hooks;
    live.step_view = fake_step_view;
    live.show_slot = fake_show_slot;
    live.set_viewports = fake_set_viewports;
    Test_Check(Sys_CommandsRegister(engine, &live) == MOTECH_OK, "the commands register with a view");
    in_play = false;
    Test_Check(motech_console_exec(console, "view_next") == MOTECH_OK && view_steps == 0 &&
                   !strcmp(last, "view_next: no match is in play"),
               "view_next outside a match says why");
    in_play = true;
    Test_Check(motech_console_exec(console, "view_next; view_next") == MOTECH_OK && view_steps == 2, "view_next steps ahead");
    Test_Check(motech_console_exec(console, "view_prev") == MOTECH_OK && view_steps == 1, "view_prev steps back");
    Test_Check(motech_console_exec(console, "VIEW_PREV") == MOTECH_OK && view_steps == 0, "in any case of letters");
    Test_Check(motech_console_exec(console, "view_next 2") == MOTECH_OK && view_steps == 0 &&
                   !strcmp(last, "usage: view_next"),
               "view_next takes no argument");
    Test_Check(motech_console_exec(console, "view_slot 1") == MOTECH_OK && view_slot == 0 &&
                   motech_console_exec(console, "view_slot 64") == MOTECH_OK && view_slot == 63 && view_slots == 2,
               "view_slot counts from one");
    static const char *const bad[] = {"view_slot", "view_slot 0", "view_slot 65", "view_slot two", "view_slot 1 2"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        last[0] = '\0';
        Test_Check(motech_console_exec(console, bad[i]) == MOTECH_OK && view_slots == 2 &&
                       !strcmp(last, "usage: view_slot <1-64>"),
                   "view_slot refuses every other word");
    }
    Test_Check(motech_console_exec(console, "viewports 1") == MOTECH_OK && cameras_asked == 1 &&
                   motech_console_exec(console, "viewports 64") == MOTECH_OK && cameras_asked == 64 && camera_asks == 2,
               "viewports hands its count on");
    static const char *const no_count[] = {"viewports", "viewports 0", "viewports 65", "viewports two", "viewports 1 2"};
    for (size_t i = 0; i < sizeof no_count / sizeof no_count[0]; ++i) {
        last[0] = '\0';
        Test_Check(motech_console_exec(console, no_count[i]) == MOTECH_OK && camera_asks == 2 &&
                       !strcmp(last, "usage: viewports <1-64>"),
                   "viewports refuses every other word");
    }
    Sys_CommandsUnregister(engine);
    in_play = false;
}

/**
 * The light command turns all dynamic light on and off together, whatever each setting held before.
 *
 * @param engine The engine, with no command of its own registered.
 * @param hooks Hooks of the commands.
 */
static void check_light_command(MoTechEngine *engine, const SysCommandHooks *hooks) {
    MoTechConsole *console = motech_engine_console(engine);
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    static const char *const names[] = {"r_levelDynamicLighting", "r_weaponDynamicLighting", "r_propDynamicLighting"};
    Test_Check(Sys_CommandsRegister(engine, hooks) == MOTECH_OK, "the commands register");
    Test_Check(motech_console_exec(console, "dynamic_light") == MOTECH_OK && strstr(last, "refused"), "no settings, no switch");
    for (size_t i = 0; i < 3; ++i)
        Test_Check(motech_cvar_register(cvars, names[i], i ? "1" : "0", 0) != nullptr, names[i]);
    for (int want = 1; want >= 0; --want) {
        Test_Check(motech_console_exec(console, "dynamic_light") == MOTECH_OK, "the light switches");
        for (size_t i = 0; i < 3; ++i)
            Test_Check(motech_cvar_find(cvars, names[i])->integer == want, names[i]);
        Test_Check(!strcmp(last, want ? "dynamic light on" : "dynamic light off"), "and says so");
    }
    Test_Check(motech_console_exec(console, "dynamic_light 1") == MOTECH_OK && !strcmp(last, "usage: dynamic_light") &&
                   motech_cvar_find(cvars, names[0])->integer == 0,
               "it takes no argument");
    Sys_CommandsUnregister(engine);
}

/**
 * Keeps the last printed console line.
 *
 * @param user Unused.
 * @param text The printed line.
 */
static void capture(void *user, const char *text) {
    (void)user;
    Test_Check(snprintf(last, sizeof last, "%s", text) >= 0, "the line is kept");
}

/* The packs of the pack command: a whole one, one that is off and an empty one. */
static const Pack_Character pack_people[] = {{.id = "sam"}, {.id = "gone", .hidden = true}, {.id = "warlord", .boss = true}};
static const Pack_Weapon pack_guns[] = {{.id = "bow"}};
static const Pack_Arena pack_places[] = {{.id = "yard"}};
static const Pack_Additive packs[] = {
    {.id = "full", .title = "Full", .characters = pack_people, .character_count = 3, .weapons = pack_guns, .weapon_count = 1,
     .arenas = pack_places, .arena_count = 1},
    {.id = "dark", .title = "Dark", .off = true, .characters = pack_people, .character_count = 1},
    {.id = "bare", .title = "Bare"},
};
static bool pack_match, pack_menu = true;
static int pack_opens, pack_status;
static char pack_opened[96], pack_lines[1024];

static size_t fake_pack_count(void) {
    return sizeof packs / sizeof packs[0];
}

static const Pack_Additive *fake_pack_at(size_t index) {
    return &packs[index];
}

static bool fake_match_in_play(void) {
    return pack_match;
}

static bool fake_at_menu(void) {
    return pack_menu;
}

static int fake_pack_open(const char *id) {
    ++pack_opens;
    Test_Check(Com_Format(pack_opened, sizeof pack_opened, "%s", id), "the id fits");
    return pack_status;
}

/**
 * Keeps every printed console line.
 *
 * @param user Unused.
 * @param text The printed line.
 */
static void capture_all(void *user, const char *text) {
    (void)user;
    const size_t used = strlen(pack_lines);
    Test_Check(Com_Format(pack_lines + used, sizeof pack_lines - used, "%s|", text), "the list fits");
}

/**
 * The pack command: every refusal has its words, and the id of Rage Wars and of any pack, on or off, opens its page.
 *
 * @param engine The engine, with no command of its own registered.
 * @param hooks Hooks with no pack calls.
 */
static void check_pack_command(MoTechEngine *engine, const SysCommandHooks *hooks) {
    MoTechConsole *console = motech_engine_console(engine);
    Test_Check(Sys_CommandsRegister(engine, hooks) == MOTECH_OK, "the commands register with no packs");
    (void)motech_console_exec(console, "pack");
    Test_Check(!strcmp(last, "pack: no game is running"), "no game says so");
    Sys_CommandsUnregister(engine);

    static const SysPackOps ops = {fake_pack_count, fake_pack_at, fake_match_in_play, fake_at_menu, fake_pack_open};
    SysCommandHooks live = *hooks;
    live.packs = &ops;
    Test_Check(Sys_CommandsRegister(engine, &live) == MOTECH_OK, "the commands register with packs");
    (void)motech_console_exec(console, "pack full weapons");
    Test_Check(!strcmp(last, "usage: pack [<id>]") && pack_opens == 0, "a page has no entries to name");
    motech_console_set_output(console, capture_all, nullptr);
    (void)motech_console_exec(console, "pack");
    motech_console_set_output(console, capture, nullptr);
    Test_Check(!strcmp(pack_lines, "ragewars  Turok Rage Wars  17 characters, 22 weapons, 36 levels|"
                                   "full  Full  1 characters, 1 weapons, 1 levels|"
                                   "dark  Dark  1 characters, 0 weapons, 0 levels  (off)|"
                                   "bare  Bare  0 characters, 0 weapons, 0 levels|"),
               "the list begins with Rage Wars and has every pack");

    pack_match = true;
    static const char *const in_match[] = {"pack", "pack full", "pack ragewars"};
    for (size_t i = 0; i < sizeof in_match / sizeof in_match[0]; ++i) {
        (void)motech_console_exec(console, in_match[i]);
        Test_Check(!strcmp(last, "pack: leave the match first") && pack_opens == 0, "a match refuses every form");
    }
    pack_match = false;
    pack_menu = false;
    (void)motech_console_exec(console, "pack full");
    Test_Check(!strcmp(last, "pack: go to the main menu first") && pack_opens == 0, "another page refuses");
    pack_menu = true;

    static const char *const ids[] = {"ragewars", "full", "dark", "bare"};
    for (size_t i = 0; i < sizeof ids / sizeof ids[0]; ++i) {
        char line[32];
        Test_Check(Com_Format(line, sizeof line, "pack %s", ids[i]), "the line fits");
        (void)motech_console_exec(console, line);
        Test_Check(pack_opens == (int)i + 1 && !strcmp(pack_opened, ids[i]), "Rage Wars and any pack open, on or off");
    }
    pack_status = MOTECH_ERR_NOT_FOUND;
    (void)motech_console_exec(console, "pack FULL");
    Test_Check(!strcmp(last, "pack: no pack \"FULL\". Type pack for the list"), "only an exact id names a pack");
    pack_status = MOTECH_ERR_NOMEM;
    (void)motech_console_exec(console, "pack full");
    Test_Check(strstr(last, "pack: the screen did not open") != nullptr, "a refusal of the screen is told");
    pack_status = MOTECH_OK;
    Sys_CommandsUnregister(engine);
}

/**
 * Runs the engine command checks.
 *
 * @return Zero when every check held.
 */
int main(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "engine");
    MoTechConsole *console = motech_engine_console(engine);
    motech_console_set_output(console, capture, nullptr);
    const size_t builtin = motech_console_command_count(console);
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);

    const SysCheatOps cheats = {CHEATS, fake_is_on, fake_set, fake_need, fake_total, fake_locked, fake_unlock_all};
    const Com_AwardStore awards = {fake_present, fake_get, fake_award_set};
    SysCommandHooks hooks = {.awards = &awards, .cheats = &cheats};

    SysCommandHooks missing = hooks;
    missing.cheats = nullptr;
    Test_Check(Sys_CommandsRegister(engine, &missing) == MOTECH_ERR_CONTRACT &&
                   motech_console_command_count(console) == builtin,
               "a missing hook is refused and registers nothing");

    Test_Check(Sys_CommandsRegister(engine, &hooks) == MOTECH_ERR_NOT_FOUND &&
                   motech_console_command_count(console) == builtin,
               "without the launch cvars the commands are refused and leave nothing");
    Test_Check(Sys_CommandCvarsRegister(cvars) == MOTECH_OK, "the launch cvars register");
    Test_Check(!(motech_cvar_find(cvars, SYS_CVAR_TRIAL)->flags & MOTECH_CVAR_ARCHIVE) &&
                   !(motech_cvar_find(cvars, SYS_CVAR_BOSS)->flags & MOTECH_CVAR_ARCHIVE),
               "they are never archived");
    Test_Check(Sys_CommandsRegister(engine, &hooks) == MOTECH_OK, "the commands register");
    Test_Check(motech_console_command_count(console) == builtin + 1 + 4 + 1 + 1 + 1 + 8 + 16 + 4 + 1,
               "quit, 4 view, light, content, cheat, 8 net, 16 match, 4 award and pack commands");
    Test_Check(Sys_CommandsRegister(engine, &hooks) == MOTECH_ERR_CONTRACT, "a second registration is refused");

    (void)motech_console_exec(console, "quit");
    Test_Check(quits == 1, "quit asks the frame loop to end");
    (void)motech_console_exec(console, "quit now");
    Test_Check(quits == 1 && strstr(last, "usage"), "quit takes no argument");

    (void)motech_console_exec(console, "content");
    Test_Check(!strcmp(last, "content: no packs are mounted"), "content without packs says so");
    mounted = true;
    (void)motech_console_exec(console, "content");
    Test_Check(!strcmp(last, "modpak yard: gameplay aaaaaaaaaaaaaaaa, cosmetic bbbbbbbbbbbbbbbb"), "content names each pack");
    (void)motech_console_exec(console, "content all");
    Test_Check(!strcmp(last, "usage: content"), "content takes no argument");

    (void)motech_console_exec(console, "cheat on 0");
    Test_Check(cheat_state[0] && !strcmp(last, "cheat 0: on"), "an open cheat turns on");
    (void)motech_console_exec(console, "cheat on 4");
    Test_Check(!cheat_state[4] && strstr(last, "locked until 8 unlocks (have 1)"), "a locked cheat stays off and says why");
    (void)motech_console_exec(console, "cheat toggle 0");
    Test_Check(!cheat_state[0], "toggle flips an open cheat");
    (void)motech_console_exec(console, "cheat on 9");
    Test_Check(strstr(last, "usage: cheat on <0-4|all>"), "a cheat number out of range prints the usage");
    (void)motech_console_exec(console, "cheat unlock");
    (void)motech_console_exec(console, "cheat on all");
    Test_Check(cheat_state[4] && cheat_state[0], "unlock opens every cheat and all turns them on");
    (void)motech_console_exec(console, "cheat list");
    Test_Check(strstr(last, "5 cheats, 99 unlocks earned"), "list ends with the totals");

    (void)motech_console_exec(console, "badge grant 3 0");
    Test_Check(bank_bits[0][COM_AWARD_BADGE] == 8 && strstr(last, "badge profile 0: 0x8 (1 of 36)"), "badge grant sets one bit");
    (void)motech_console_exec(console, "medal all");
    Test_Check(bank_bits[0][COM_AWARD_MEDAL] == 0x3fff && bank_bits[1][COM_AWARD_MEDAL] == 0x3fff &&
                   bank_bits[2][COM_AWARD_MEDAL] == 0,
               "all sets every medal of every profile in use");
    (void)motech_console_exec(console, "icon revoke 0 9");
    Test_Check(strstr(last, "no such profile"), "a profile out of range is refused");
    (void)motech_console_exec(console, "icon revoke 0 3");
    Test_Check(strstr(last, "profile 3 is not in use"), "a named profile that is not in use is refused");
    (void)motech_console_exec(console, "unlock mask ff 1");
    Test_Check(bank_bits[1][COM_AWARD_UNLOCK] == 0xff, "mask sets the whole bank");

    (void)motech_console_exec(console, "map 0");
    Test_Check(strstr(last, "no game is running"), "a match command with no start hook says so");
    (void)motech_console_exec(console, "endmatch");
    Test_Check(strstr(last, "endmatch: no game is running"), "endmatch with no end hook says so");

    Sys_CommandsUnregister(engine);
    Test_Check(motech_console_command_count(console) == builtin && !motech_console_has_command(console, "cheat"),
               "unregister removes every command");
    char error[128] = "";
    const char *words[] = {"3", "2", "hopeless"};
    Test_Check(!Sys_CommandsDemo(3, words, error, sizeof error) && strstr(error, "not registered"),
               "+demo before the commands register is refused");
    Test_Check(Sys_CommandsRegister(engine, &hooks) == MOTECH_OK, "and they register again");
    Test_Check(!Sys_CommandsDemo(3, words, error, sizeof error) && strstr(error, "no game is running"),
               "+demo with no start hook says so");
    Sys_CommandsUnregister(engine);

    check_view_commands(engine, &hooks);
    check_light_command(engine, &hooks);

    /* The +demo words run the same parser as the demo command and hand the match to the start hook. */
    SysCommandHooks live = hooks;
    live.start_match = fake_start;
    live.end_match = fake_end;
    Test_Check(Sys_CommandsRegister(engine, &live) == MOTECH_OK, "the commands register with a start hook");
    (void)motech_console_exec(console, "endmatch");
    Test_Check(ended == 0 && strstr(last, "endmatch: no match is in play"), "endmatch outside a match says why");
    in_play = true;
    (void)motech_console_exec(console, "endmatch now");
    Test_Check(ended == 0 && strstr(last, "usage: endmatch"), "endmatch takes no argument");
    (void)motech_console_exec(console, "endmatch");
    Test_Check(ended == 1, "endmatch ends the match in play");
    Test_Check(Sys_CommandsDemo(3, words, error, sizeof error) && started == 1 && started_spec.players == 0 &&
                   started_spec.bots == 3 && started_spec.viewports == 2 && started_spec.map == 27,
               "+demo 3 2 hopeless queues a 3 bot demo with 2 cameras");
    Test_Check(Sys_CommandsDemo(0, nullptr, error, sizeof error) && started == 2 && started_spec.bots == 3 &&
                   started_spec.viewports == 3,
               "a bare +demo queues a demo with one camera per bot");
    const char *bad[] = {"3", "4"};
    Test_Check(!Sys_CommandsDemo(2, bad, error, sizeof error) && strstr(error, "cameras take 1 to 3") && started == 2,
               "+demo with more cameras than bots is refused and starts nothing");
    (void)motech_console_exec(console, "demo 4 4");
    Test_Check(started == 3 && started_spec.bots == 4 && started_spec.viewports == 4, "the demo command starts 4 cameras");
    Sys_CommandsUnregister(engine);

    /* The launch cvars: set before the commands register, as +set does, and set while they run. */
    live.start_trial = fake_trial;
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_BOSS, "talset") == MOTECH_OK && trials_started == 0,
               "a boss named before the commands waits for them");
    Test_Check(Sys_CommandsRegister(engine, &live) == MOTECH_OK && trials_started == 1 && trial_spec.trial == 35 &&
                   trial_spec.boss && !motech_cvar_find(cvars, SYS_CVAR_BOSS)->string[0],
               "registration launches it once and empties the cvar");
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_BOSS, "talset") == MOTECH_OK && trials_started == 2,
               "the same boss launches again");
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_TRIAL, "0") == MOTECH_OK && trials_started == 3 && trial_spec.trial == 0 &&
                   !trial_spec.boss,
               "g_trial launches a trial");
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_TRIAL, "36") == MOTECH_ERR_INVALID &&
                   motech_cvar_set(cvars, SYS_CVAR_BOSS, "4") == MOTECH_ERR_INVALID && trials_started == 3,
               "a value that names nothing is refused");
    Sys_CommandsUnregister(engine);
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_TRIAL, "1") == MOTECH_OK && trials_started == 3,
               "unregistered commands launch nothing");

    check_pack_command(engine, &hooks);

    motech_engine_destroy(engine);
    return 0;
}
