/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The malformed calls and console lines sys/sys_commands.h refuses. */
#include "motech/status.h"
#include "qcommon/com_identity.h"
#include "sys/sys_commands.h"
#include "sys/sys_options.h"
#include "test_check.h"
#include "qcommon/com_format.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int unlocked;
static char last[256];

static int zero(void) {
    return 0;
}
static int zero_of(int index) {
    (void)index;
    return 0;
}
static void set_cheat(int index, int on) {
    (void)index, (void)on;
}
static void unlock_all(void) {
    ++unlocked;
}
static bool absent(void *context, int profile) {
    (void)context, (void)profile;
    return false;
}
static bool get_award(void *context, int profile, Com_AwardBank bank, int index) {
    (void)context, (void)profile, (void)bank, (void)index;
    return false;
}
static void set_award(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    (void)context, (void)profile, (void)bank, (void)index, (void)on;
}
static void capture(void *user, const char *text) {
    (void)user;
    Com_Text(last, sizeof last, "%s", text);
}

int main(void) {
    const SysCheatOps cheats = {3, zero_of, set_cheat, zero_of, zero, zero_of, unlock_all};
    const Com_AwardStore awards = {absent, get_award, set_award};
    const SysCommandHooks hooks = {.awards = &awards, .cheats = &cheats};
    Test_Check(Sys_CommandsRegister(nullptr, &hooks) == MOTECH_ERR_CONTRACT, "no engine");

    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "engine");
    MoTechConsole *console = motech_engine_console(engine);
    motech_console_set_output(console, capture, nullptr);
    Test_Check(Sys_CommandCvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the launch cvars register");
    Test_Check(Sys_CommandsRegister(engine, &hooks) == MOTECH_OK, "the commands register");

    (void)motech_console_exec(console, "cheat unlock now");
    Test_Check(!unlocked && !strcmp(last, "usage: cheat unlock"), "unlock takes no argument");
    (void)motech_console_exec(console, "cheat list 2");
    Test_Check(!strcmp(last, "usage: cheat list"), "list takes no argument");

    (void)motech_console_exec(console, "content");
    Test_Check(!strcmp(last, "content: no packs are mounted"), "content asks the mount");
    Test_Check(strlen(com_sim_abi) == 64 && strspn(com_sim_abi, "0123456789abcdef") == 64, "the build has a sim_abi");
    int numbers = 0;
    for (const char *at = com_engine_version; *at >= '0' && *at <= '9'; ++numbers) {
        char *end = nullptr;
        Test_Check(strtoul(at, &end, 10) < 1000, "each number of the version is small");
        at = *end == '.' ? end + 1 : end;
    }
    Test_Check(numbers == 3, "and a version of three numbers");

    char error[128] = "";
    const char *words[] = {"1", "1", "1", "1", "1"};
    Test_Check(!Sys_CommandsDemo(1, words, nullptr, 8) && !Sys_CommandsDemo(1, words, error, 0) && !error[0],
               "no room for a reason");
    Test_Check(!Sys_CommandsDemo(-1, words, error, sizeof error) && strstr(error, "+demo takes"), "a negative count");
    Test_Check(!Sys_CommandsDemo(SYS_DEMO_ARGS + 1, words, error, sizeof error), "too many words");
    Test_Check(!Sys_CommandsDemo(2, nullptr, error, sizeof error), "words missing");

    Sys_CommandsUnregister(nullptr);
    Test_Check(motech_console_has_command(console, "cheat"), "no engine removes nothing");
    Sys_CommandsUnregister(engine);
    Test_Check(!motech_console_has_command(console, "cheat"), "removed");
    motech_engine_destroy(engine);
    return 0;
}
