/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The frame cap at any rate: parsing, formatting and reading the display cvars, their bounds, and the unlock transaction
 * repeating with the same outcome. The commands and the rollback paths are covered by tests/framerate. */
#include "client/cl_framerate.h"
#include "qcommon/com_format.h"
#include "test_check.h"
#include <string.h>

static bool apply(void *context, int requested, int *effective, char *error, size_t capacity) {
    (void)error;
    (void)capacity;
    ++*(unsigned *)context;
    *effective = requested;
    return true;
}

static bool save(void *context, MoTechConfig *config, char *error, size_t capacity) {
    (void)context;
    (void)config;
    (void)error;
    (void)capacity;
    return true;
}

static MoTechCvarRegistry *open_registry(void) {
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(cvars != nullptr && CL_FramerateInitDisplay(cvars), "the display cvars register");
    Test_Check(motech_cvar_register(cvars, CL_FPS_UNLOCK, "1", MOTECH_CVAR_ARCHIVE) != nullptr, "the unlock cvar");
    return cvars;
}

static void any_rate(void) {
    static const struct {
        const char *text;
        uint32_t hz;
    } rates[] = {{"2", CL_CAP_HZ_MIN}, {"37", 37}, {"037", 37}, {"984", 984}, {"100000", CL_CAP_HZ_MAX}};
    MoTechCvarRegistry *cvars = open_registry();
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; ++i) {
        CL_Presentation first, again;
        char text[CL_FRAMERATE_VALUE], expected[CL_FRAMERATE_VALUE];
        Test_Check(motech_cvar_set(cvars, CL_FPS_CAP, rates[i].text) == MOTECH_OK, "a rate is accepted");
        Test_Check(CL_FramerateReadDisplay(cvars, &first) && first.cap_policy == CL_CAP_FIXED &&
                       first.cap_hz == rates[i].hz && first.unlock == 1 && first.vsync == 1 && first.vrr == 0,
                   "the rate reads back");
        Test_Check(CL_FramerateFormatCap(&first, text, sizeof text), "the rate formats");
        Com_Text(expected, sizeof expected, "%u", (unsigned)rates[i].hz);
        Test_Check(strcmp(text, expected) == 0, "in decimal");
        Test_Check(motech_cvar_set(cvars, CL_FPS_CAP, text) == MOTECH_OK && CL_FramerateReadDisplay(cvars, &again) &&
                       again.cap_hz == first.cap_hz && again.cap_policy == first.cap_policy,
                   "the formatted rate is the same rate");
    }
    motech_cvar_registry_destroy(cvars);
}

static void invalid_rate(void) {
    static const char *const bad[] = {"",    "1",     "100001", "-37", "+37", " 37",  "37 ",
                                      "37.5", "984hz", "AUTO",   "00",  "4294967333", "18446744073709551653"};
    MoTechCvarRegistry *cvars = open_registry();
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(motech_cvar_set(cvars, CL_FPS_CAP, bad[i]) != MOTECH_OK, "a bad cap is refused");
    CL_Presentation presentation = {.cap_hz = 7};
    Test_Check(!CL_FramerateReadDisplay(cvars, nullptr), "no destination refuses");
    Test_Check(motech_cvar_set_validator(cvars, CL_FPS_CAP, nullptr, nullptr) == MOTECH_OK &&
                   motech_cvar_set(cvars, CL_FPS_CAP, "fast") == MOTECH_OK,
               "a bad cap past the validator");
    Test_Check(!CL_FramerateReadDisplay(cvars, &presentation) && presentation.cap_hz == 7, "reads nothing");
    motech_cvar_registry_destroy(cvars);
}

static void formats(void) {
    char text[CL_FRAMERATE_VALUE];
    CL_Presentation p = {.cap_policy = CL_CAP_AUTO};
    Test_Check(CL_FramerateFormatCap(&p, text, sizeof text) && strcmp(text, "auto") == 0, "auto");
    p.cap_policy = CL_CAP_MAX;
    Test_Check(CL_FramerateFormatCap(&p, text, 4) && strcmp(text, "max") == 0, "max in an exact buffer");
    Test_Check(!CL_FramerateFormatCap(&p, text, 3) && text[0] == '\0', "a short buffer refuses, not cuts");
    p = (CL_Presentation){.cap_policy = CL_CAP_FIXED, .cap_hz = 984};
    Test_Check(!CL_FramerateFormatCap(&p, text, 3) && text[0] == '\0', "a cut rate is another rate");
    p.cap_hz = CL_CAP_HZ_MIN - 1;
    Test_Check(!CL_FramerateFormatCap(&p, text, sizeof text), "a rate below the range");
    p.cap_hz = CL_CAP_HZ_MAX + 1;
    Test_Check(!CL_FramerateFormatCap(&p, text, sizeof text), "a rate above the range");
    p.cap_policy = CL_CAP_FIXED + 1;
    Test_Check(!CL_FramerateFormatCap(&p, text, sizeof text), "an unknown policy");
    Test_Check(!CL_FramerateFormatCap(nullptr, text, sizeof text) && !CL_FramerateFormatCap(&p, nullptr, 1) &&
                   !CL_FramerateFormatCap(&p, text, 0),
               "missing arguments");
}

static void repeated_apply(void) {
    CL_FramerateSettings settings;
    unsigned applies = 0;
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr && CL_FramerateInit(&settings, engine, 0, nullptr, apply, save, &applies), "init");
    for (unsigned i = 0; i < 37; ++i) {
        const int unlock = (int)(i & 1u);
        Test_Check(CL_FramerateApply(&settings, &unlock) == CL_FPS_OK && settings.effective == unlock &&
                       applies == i + 1,
                   "each apply lands once");
    }
    const int bad = 2;
    Test_Check(CL_FramerateApply(&settings, &bad) == CL_FPS_INVALID && applies == 37 && settings.effective == 0,
               "a third state applies nothing");
    motech_engine_destroy(engine);
}

int main(void) {
    any_rate();
    invalid_rate();
    formats();
    repeated_apply();
    return 0;
}
