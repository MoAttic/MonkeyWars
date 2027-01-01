/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Lines typed at the console of the game, with every command and option it has. The game behind the commands is a stand in that
 * takes any match, and no file is read or written. */
#include <stdlib.h>
#include <string.h>

#include "fuzz.h"
#include "motech/console.h"
#include "motech/status.h"
#include "quiet_engine.h"
#include "readers.h"

static bool s_match_is_sound;
static uint64_t s_awards[COM_AWARD_BANKS];

static bool start_match(void *context, const Com_MatchSpec *spec, char *error, size_t capacity) {
    (void)context;
    s_match_is_sound = s_match_is_sound && Com_MatchSpecValidate(spec, error, capacity);
    return true;
}

static bool end_match(void *context, char *error, size_t capacity) {
    (void)context;
    (void)error;
    (void)capacity;
    return true;
}

static bool start_trial(void *context, const Com_TrialSpec *spec, char *error, size_t capacity) {
    (void)context;
    (void)error;
    (void)capacity;
    s_match_is_sound = s_match_is_sound && Com_MatchLevelName(spec->trial) != nullptr;
    return true;
}

static bool pass_view(void *context, int value, char *error, size_t capacity) {
    (void)context;
    (void)value;
    (void)error;
    (void)capacity;
    return true;
}

static bool profile_present(void *context, int profile) {
    (void)context;
    return profile == 0;
}

static bool award_get(void *context, int profile, Com_AwardBank bank, int index) {
    (void)context;
    (void)profile;
    return (s_awards[bank] >> (unsigned)index & 1U) != 0;
}

static void award_set(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    (void)context;
    (void)profile;
    s_awards[bank] &= ~(UINT64_C(1) << (unsigned)index);
    s_awards[bank] |= (uint64_t)on << (unsigned)index;
}

static int cheat_none(int index) {
    (void)index;
    return 0;
}

static void cheat_set(int index, int on) {
    (void)index;
    (void)on;
}

static int cheat_total(void) {
    return 0;
}

static void cheat_unlock(void) {}

static const char *parse(const uint8_t *bytes, size_t size) {
    static const Com_AwardStore awards = {profile_present, award_get, award_set};
    static const SysCheatOps cheats = {3, cheat_none, cheat_set, cheat_none, cheat_total, cheat_none, cheat_unlock};
    static const SysCommandHooks hooks = {.start_match = start_match, .end_match = end_match,
                                          .start_trial = start_trial, .step_view = pass_view,
                                          .show_slot = pass_view, .set_viewports = pass_view, .awards = &awards, .cheats = &cheats};
    MoTechEngine *engine = Fuzz_EngineCreate();
    char *line = malloc(size + 1);
    if (line == nullptr || Sys_CommandsRegister(engine, &hooks) != MOTECH_OK) {
        abort();
    }
    memcpy(line, bytes, size);
    line[size] = '\0';
    memset(s_awards, 0, sizeof s_awards);
    s_match_is_sound = true;
    (void)motech_console_exec(motech_engine_console(engine), line);
    Sys_CommandsUnregister(engine);
    motech_engine_destroy(engine);
    free(line);
    return Fuzz_Promise(s_match_is_sound, "a command starts sound matches alone");
}

static const MoTechFuzzParser PARSER = {.parse = parse};
const MoTechFuzzTarget motech_fuzz_target = {.parser = &PARSER};
