/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The frame rate unlock over the MoTech cvar registry and console: initialisation, the commit and rollback of fps_apply
 * through the native and save hooks, the display cvars, and the thread setting r_smp, which is 0 unless the player turns
 * it on and which no platform overrides. The real MoTech engine and cvar table run, and only the two hooks are fakes. */
#include "../../code/client/cl_framerate.h"
#include "motech/engine.h"
#include "qcommon/com_format.h"
#include "qcommon/com_threads.h"
#include "sys/sys_cvars.h"
#include "../test_check.h"
#include <stdio.h>
#include <string.h>

/** The fake display: what the unlock really is and what each call should do. */
typedef struct {
    int native;
    unsigned calls, fail_at, invalid_at;
    int forced_effective;
    unsigned saves;
    bool fail_save;
} Native;

static char last[CL_FRAMERATE_MESSAGE];

/**
 * Keeps the last console line.
 *
 * @param user Unused.
 * @param text The printed line.
 */
static void capture(void *user, const char *text) {
    (void)user;
    Com_Text(last, sizeof last, "%s", text);
}

/**
 * The native apply hook: counts the call, fails or lies when told to, else sets the unlock.
 *
 * @param context The Native.
 * @param requested The unlock asked for.
 * @param effective Receives the unlock the display has.
 * @param error Receives the reason on failure.
 * @param capacity Size of error.
 * @return True when applied.
 */
static bool apply(void *context, int requested, int *effective, char *error, size_t capacity) {
    Native *native = context;
    ++native->calls;
    if (native->calls == native->fail_at) {
        Com_Text(error, capacity, "display refused");
        return false;
    }
    native->native = native->forced_effective >= 0 ? native->forced_effective : requested;
    *effective = native->calls == native->invalid_at ? 7 : native->native;
    return true;
}

/**
 * The save hook: counts the write, or fails it when told to.
 *
 * @param context The Native.
 * @param config The engine's config.
 * @param error Receives the reason on failure.
 * @param capacity Size of error.
 * @return True when saved.
 */
static bool save(void *context, MoTechConfig *config, char *error, size_t capacity) {
    Native *native = context;
    Test_Check(config != nullptr, "the save hook gets the engine config");
    if (native->fail_save) {
        Com_Text(error, capacity, "disk full");
        return false;
    }
    ++native->saves;
    return true;
}

/**
 * Makes an engine with its console printing to last.
 *
 * @return The engine.
 */
static MoTechEngine *open_engine(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "engine");
    motech_console_set_output(motech_engine_console(engine), capture, nullptr);
    last[0] = '\0';
    return engine;
}

/**
 * Gives the unlock cvar's text.
 *
 * @param engine The engine.
 * @return The value.
 */
static const char *value(MoTechEngine *engine) {
    const MoTechCvar *var = motech_cvar_find(motech_engine_cvars(engine), CL_FPS_UNLOCK);
    Test_Check(var != nullptr, "unlock cvar registered");
    return var->string;
}

/**
 * Runs one console line.
 *
 * @param engine The engine.
 * @param text The line.
 */
static void command(MoTechEngine *engine, const char *text) {
    (void)motech_console_exec(motech_engine_console(engine), text);
}

/**
 * Starts the unlock on an engine over a fresh Native.
 *
 * @param engine The engine.
 * @param settings Receives the settings.
 * @param native The fake display, reset to unlock 0.
 */
static void init(MoTechEngine *engine, CL_FramerateSettings *settings, Native *native) {
    *native = (Native){.forced_effective = -1};
    Test_Check(CL_FramerateInit(settings, engine, 0, nullptr, apply, save, native), "initialisation");
}

/**
 * Checks that bad initialisations refuse and leave the engine untouched.
 */
static void refused_init(void) {
    CL_FramerateSettings settings;
    Native native = {.forced_effective = -1};
    MoTechEngine *engine = open_engine();
    Test_Check(!CL_FramerateInit(nullptr, engine, 0, nullptr, apply, save, &native), "no settings refuses");
    Test_Check(!CL_FramerateInit(&settings, nullptr, 0, nullptr, apply, save, &native), "no engine refuses");
    Test_Check(!CL_FramerateInit(&settings, engine, 2, nullptr, apply, save, &native), "an observed unlock of 2 refuses");
    const int bad = 3;
    Test_Check(!CL_FramerateInit(&settings, engine, 0, &bad, apply, save, &native), "an override of 3 refuses");
    Test_Check(motech_cvar_find(motech_engine_cvars(engine), CL_FPS_UNLOCK) == nullptr, "refusals register nothing");
    motech_engine_destroy(engine);

    engine = open_engine();
    Test_Check(motech_cvar_register(motech_engine_cvars(engine), CL_FPS_UNLOCK, "2", MOTECH_CVAR_ARCHIVE) != nullptr,
               "an invalid archive fixture");
    Test_Check(!CL_FramerateInit(&settings, engine, 0, nullptr, apply, save, &native), "an invalid archive refuses");
    motech_engine_destroy(engine);

    engine = open_engine();
    Test_Check(motech_cvar_register(motech_engine_cvars(engine), CL_FPS_UNLOCK, "1", MOTECH_CVAR_READONLY) != nullptr,
               "a read only fixture");
    Test_Check(!CL_FramerateInit(&settings, engine, 0, nullptr, apply, save, &native), "a read only cvar refuses");
    motech_engine_destroy(engine);

    engine = open_engine();
    init(engine, &settings, &native);
    CL_FramerateSettings again;
    Test_Check(!CL_FramerateInit(&again, engine, 0, nullptr, apply, save, &native), "a second owner of the commands refuses");
    motech_engine_destroy(engine);
}

/**
 * Checks where the first request comes from: the archive, the display, or an explicit override including 0.
 */
static void initial_request(void) {
    CL_FramerateSettings settings;
    Native native = {.forced_effective = -1};
    MoTechEngine *engine = open_engine();
    Test_Check(CL_FramerateInit(&settings, engine, 1, nullptr, apply, save, &native) && !strcmp(value(engine), "1"),
               "the display's state seeds the request");
    motech_engine_destroy(engine);

    engine = open_engine();
    const int zero = 0;
    Test_Check(CL_FramerateInit(&settings, engine, 1, &zero, apply, save, &native) && !strcmp(value(engine), "0"),
               "an explicit 0 beats the display");
    motech_engine_destroy(engine);

    engine = open_engine();
    Test_Check(motech_cvar_register(motech_engine_cvars(engine), CL_FPS_UNLOCK, "1", 0) != nullptr, "an archive fixture");
    Test_Check(CL_FramerateInit(&settings, engine, 0, nullptr, apply, save, &native) && !strcmp(value(engine), "1") &&
                   (motech_cvar_find(motech_engine_cvars(engine), CL_FPS_UNLOCK)->flags & MOTECH_CVAR_ARCHIVE),
               "an existing value stays and is archived");
    int unlock = -1;
    Test_Check(CL_FramerateRead(motech_engine_cvars(engine), &unlock) && unlock == 1, "the strict read");
    motech_engine_destroy(engine);
}

/**
 * Checks fps_apply: the commit, and every failure that must put the display and the archive back.
 */
static void commands(void) {
    CL_FramerateSettings settings;
    Native native;
    MoTechEngine *engine = open_engine();
    init(engine, &settings, &native);
    Test_Check(motech_cvar_set(motech_engine_cvars(engine), CL_FPS_UNLOCK, "2") != MOTECH_OK &&
                   !strcmp(value(engine), "0"),
               "only 0 and 1 are written");
    Test_Check(motech_cvar_set(motech_engine_cvars(engine), CL_FPS_UNLOCK, "1") == MOTECH_OK, "stage 1");
    command(engine, "fps_apply");
    Test_Check(settings.result == CL_FPS_OK && native.native == 1 && native.calls == 1 && native.saves == 1 &&
                   !strcmp(value(engine), "1") && !strcmp(last, "fps: applied and archived"),
               "apply commits once and saves once");
    command(engine, "fps_settings");
    Test_Check(strstr(last, "requested unlock=1 effective unlock=1"), "settings print the effective state");
    command(engine, "fps_apply cap");
    Test_Check(settings.result == CL_FPS_UNSUPPORTED && native.calls == 1, "a cap apply is unsupported and applies nothing");
    command(engine, "fps_apply now");
    Test_Check(settings.result == CL_FPS_INVALID && native.calls == 1, "an argument is refused");
    command(engine, "fps_settings now");
    Test_Check(settings.result == CL_FPS_INVALID && strstr(last, "no arguments"), "settings take no argument");
    motech_engine_destroy(engine);

    engine = open_engine();
    init(engine, &settings, &native);
    native.fail_at = 1;
    (void)motech_cvar_set(motech_engine_cvars(engine), CL_FPS_UNLOCK, "1");
    command(engine, "fps_apply");
    Test_Check(settings.result == CL_FPS_APPLY_FAILED && native.native == 0 && !native.saves && !strcmp(value(engine), "0") &&
                   !strcmp(last, "display refused"),
               "a native failure keeps the display and the archive");
    motech_engine_destroy(engine);

    engine = open_engine();
    init(engine, &settings, &native);
    native.forced_effective = 0;
    (void)motech_cvar_set(motech_engine_cvars(engine), CL_FPS_UNLOCK, "1");
    command(engine, "fps_apply");
    Test_Check(settings.result == CL_FPS_OK && !strcmp(value(engine), "0") && native.saves == 1,
               "the effective readback is archived and not the request");
    motech_engine_destroy(engine);

    engine = open_engine();
    init(engine, &settings, &native);
    native.invalid_at = 1;
    (void)motech_cvar_set(motech_engine_cvars(engine), CL_FPS_UNLOCK, "1");
    command(engine, "fps_apply");
    Test_Check(settings.result == CL_FPS_APPLY_FAILED && native.calls == 2 && native.native == 0 && !native.saves &&
                   settings.effective_known,
               "an invalid readback restores the display");
    motech_engine_destroy(engine);

    engine = open_engine();
    init(engine, &settings, &native);
    native.fail_save = true;
    (void)motech_cvar_set(motech_engine_cvars(engine), CL_FPS_UNLOCK, "1");
    command(engine, "fps_apply");
    Test_Check(settings.result == CL_FPS_SAVE_FAILED && native.calls == 2 && native.native == 0 &&
                   !strcmp(value(engine), "0") && !strcmp(last, "disk full"),
               "a save failure restores the display and the archive");
    native.fail_at = native.calls + 2;
    (void)motech_cvar_set(motech_engine_cvars(engine), CL_FPS_UNLOCK, "1");
    command(engine, "fps_apply");
    Test_Check(settings.result == CL_FPS_ROLLBACK_FAILED && !settings.effective_known,
               "a failed rollback is unrecoverable and says so");
    const unsigned calls = native.calls;
    command(engine, "fps_apply");
    Test_Check(settings.result == CL_FPS_ROLLBACK_FAILED && native.calls == calls, "an unknown state blocks every commit");
    command(engine, "fps_settings");
    Test_Check(strstr(last, "effective unlock=unknown"), "the unknown state stays observable");
    motech_engine_destroy(engine);

    engine = open_engine();
    init(engine, &settings, &native);
    settings.apply = nullptr;
    command(engine, "fps_apply");
    Test_Check(settings.result == CL_FPS_UNSUPPORTED && !native.calls, "a missing native hook refuses");
    settings.apply = apply;
    settings.save = nullptr;
    command(engine, "fps_apply");
    Test_Check(settings.result == CL_FPS_UNSUPPORTED && !native.calls, "a missing save hook refuses before the display");
    motech_engine_destroy(engine);
}

/**
 * Checks the display cvars: their defaults and the values they take.
 */
static void display_cvars(void) {
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(cvars != nullptr && CL_FramerateInitDisplay(cvars), "the display cvars register");
    Test_Check(!strcmp(motech_cvar_find(cvars, CL_FPS_CAP)->string, "max") &&
                   !strcmp(motech_cvar_find(cvars, CL_VSYNC)->string, "1") &&
                   !strcmp(motech_cvar_find(cvars, CL_VRR)->string, "0"),
               "the defaults are no cap, vsync on and vrr off");
    Test_Check(motech_cvar_set(cvars, CL_FPS_CAP, "max") == MOTECH_OK && motech_cvar_set(cvars, CL_FPS_CAP, "144") == MOTECH_OK &&
                   motech_cvar_set(cvars, CL_FPS_CAP, "fast") != MOTECH_OK && motech_cvar_set(cvars, CL_FPS_CAP, "1") != MOTECH_OK &&
                   motech_cvar_set(cvars, CL_FPS_CAP, "0") == MOTECH_OK,
               "the cap is auto, max, 0 (no cap) or a rate");
    Test_Check(motech_cvar_set(cvars, CL_VSYNC, "0") == MOTECH_OK && motech_cvar_set(cvars, CL_VSYNC, "2") != MOTECH_OK &&
                   motech_cvar_set(cvars, CL_VRR, "1") == MOTECH_OK && motech_cvar_set(cvars, CL_VRR, "yes") != MOTECH_OK,
               "vsync and vrr are toggles");
    motech_cvar_registry_destroy(cvars);
}

/**
 * Checks r_smp: off by default on every platform, read as a plain setting, turned on only by the player.
 */
static void render_thread_setting(void) {
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(cvars != nullptr && Sys_CvarsRegister(cvars) == MOTECH_OK, "the engine cvar table registers");
    const MoTechCvar *smp = motech_cvar_find(cvars, SYS_CVAR_SMP);
    Test_Check(smp != nullptr && !strcmp(smp->string, "0") && (smp->flags & MOTECH_CVAR_ARCHIVE), "r_smp defaults to 0 and is archived");
    Com_ThreadingSettings settings;
    Test_Check(Com_ThreadingSettingsRead(cvars, &settings) && !settings.smp, "a start reads r_smp 0 as the frame thread draws");
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_SMP, "1") == MOTECH_OK && Com_ThreadingSettingsRead(cvars, &settings) &&
                   settings.smp,
               "the player turns the render thread on");
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_SMP, "2") != MOTECH_OK && !strcmp(motech_cvar_find(cvars, SYS_CVAR_SMP)->string, "1"),
               "r_smp is a toggle");
    motech_cvar_registry_destroy(cvars);
}

/** The simulation rate starts at 60, takes a whole rate in its range and refuses anything else. */
static void check_sim_hz(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    Test_Check(Sys_CvarsRegister(cvars) == MOTECH_OK, "the settings register");
    int hz = 0;
    Test_Check(Sys_CvarInt(cvars, SYS_CVAR_SIM_HZ, &hz) == MOTECH_OK && hz == 60, "sixty steps a second by default");
    static const char *const taken[] = {"30", "60", "120", "144", "240"};
    static const char *const refused[] = {"", "0", "-60", "29", "241", "60.5", "auto", "max"};
    for (size_t i = 0; i < sizeof taken / sizeof *taken; ++i)
        Test_Check(motech_cvar_set(cvars, SYS_CVAR_SIM_HZ, taken[i]) == MOTECH_OK, taken[i]);
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i)
        Test_Check(motech_cvar_set(cvars, SYS_CVAR_SIM_HZ, refused[i]) == MOTECH_ERR_INVALID, refused[i]);
    Test_Check(Sys_CvarInt(cvars, SYS_CVAR_SIM_HZ, &hz) == MOTECH_OK && hz == 240, "a refused rate leaves the last");
    motech_engine_destroy(engine);
}

/**
 * Runs the frame rate checks.
 *
 * @return Zero when every check held.
 */
int main(void) {
    refused_init();
    initial_request();
    commands();
    display_cvars();
    render_thread_setting();
    check_sim_hz();
    puts("framerate: unlock, display and r_smp units passed; native and platform acceptance not claimed");
    return 0;
}
