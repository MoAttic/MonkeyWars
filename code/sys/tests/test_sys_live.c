/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The bounds of the live seam (sys_live.c, sys_live_apply.c): rollback values it cannot keep whole, missing arguments,
 * window sizes and frame caps read from the cvars. The domain behaviour is covered beside the shared units. */
#include "sys/sys_cvars.h"
#include "sys/sys_live.h"
#include "sys/sys_live_apply.h"
#include "test_check.h"

#include "motech/status.h"

#include <string.h>

static int applies;

static bool apply_all(void *user, SysLiveDomain domain, const MoTechCvarRegistry *cvars, char *error, size_t capacity) {
    (void)user;
    (void)domain;
    (void)cvars;
    (void)error;
    (void)capacity;
    ++applies;
    return true;
}

static MoTechCvarRegistry *registry(void) {
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(cvars && Sys_CvarsRegister(cvars) == MOTECH_OK, "the cvar table registers");
    return cvars;
}

static void set(MoTechCvarRegistry *cvars, const char *name, const char *value) {
    Test_Check(motech_cvar_set(cvars, name, value) == MOTECH_OK, value);
}

static void count_graphics(void *user, const MoTechCvar *cvar) {
    size_t *owned = user;
    SysLiveDomain domain;
    if (SysLive_DomainOf(cvar->name, &domain) && domain == SYS_LIVE_GRAPHICS)
        ++*owned;
}

/* A refusal puts back the cvars in the list of its domain, so one left out would keep the refused value. */
static void graphics_list_is_whole(void) {
    MoTechCvarRegistry *cvars = registry();
    const char *names[SYS_LIVE_DOMAIN_CVARS];
    size_t owned = 0;
    motech_cvar_each(cvars, count_graphics, &owned);
    Test_Check(owned > 0 && owned < SYS_LIVE_DOMAIN_CVARS, "the list has room for every graphics cvar");
    Test_Check(SysLive_DomainCvars(cvars, SYS_LIVE_GRAPHICS, names) == owned, "the list holds every graphics cvar");
    motech_cvar_registry_destroy(cvars);
}

static void missing_arguments(void) {
    SysLiveDomain domain;
    Test_Check(!SysLive_DomainOf("r_msaa", NULL) && !SysLive_DomainOf(NULL, &domain), "no name or output");
    SysLive_MarkDirty(NULL, SYS_LIVE_DISPLAY);
    Test_Check(!SysLive_IsDirty(NULL, SYS_LIVE_DISPLAY) && SysLive_Collect(NULL) == 0, "no seam has no work");
    Test_Check(SysLive_Reconcile(NULL) == -1, "no seam is an unknown state");

    MoTechCvarRegistry *cvars = registry();
    Test_Check(SysLive_DomainCvars(cvars, SYS_LIVE_GRAPHICS, NULL) == 0, "no list output");
    SysDisplay display;
    SysPresentation presentation;
    Test_Check(!SysLive_ReadDisplay(NULL, &display) && !SysLive_ReadDisplay(cvars, NULL), "display arguments");
    Test_Check(!SysLive_ReadPresentation(NULL, &presentation) && !SysLive_ReadPresentation(cvars, NULL),
               "presentation arguments");
    char error[SYS_LIVE_ERROR] = "";
    Test_Check(!SysLive_Apply(NULL, SYS_LIVE_DISPLAY, cvars, error, sizeof error) && error[0], "no platform");
    motech_cvar_registry_destroy(cvars);
}

static void sizes_and_rates(void) {
    MoTechCvarRegistry *cvars = registry();
    static const struct {
        const char *width, *height;
        unsigned w, h;
    } sizes[] = {{"1337", "777", 1337, 777}, {"419", "1999", 419, 1999}, {"16384", "10984", 16384, 10984}};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        set(cvars, SYS_CVAR_WINDOW_WIDTH, sizes[i].width);
        set(cvars, SYS_CVAR_WINDOW_HEIGHT, sizes[i].height);
        SysDisplay display;
        Test_Check(SysLive_ReadDisplay(cvars, &display) && display.width == sizes[i].w && display.height == sizes[i].h,
                   "the window size is read");
    }
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_WINDOW_WIDTH, "100001") == MOTECH_ERR_INVALID, "100001 wide is refused");

    static const struct {
        const char *text;
        unsigned hz;
    } rates[] = {{"984", 984}, {"37", 37}};
    for (size_t i = 0; i < sizeof rates / sizeof *rates; ++i) {
        set(cvars, SYS_CVAR_FPS_CAP, rates[i].text);
        SysPresentation presentation;
        Test_Check(SysLive_ReadPresentation(cvars, &presentation) && presentation.cap_policy == SYS_CAP_FIXED &&
                       presentation.cap_hz == rates[i].hz,
                   "a fixed cap is read");
    }
    motech_cvar_registry_destroy(cvars);

    MoTechCvarRegistry *bare = motech_cvar_registry_create();
    Test_Check(bare && motech_cvar_register(bare, SYS_CVAR_WINDOW_WIDTH, "-1", 0) &&
                   motech_cvar_register(bare, SYS_CVAR_WINDOW_HEIGHT, "777", 0) &&
                   motech_cvar_register(bare, SYS_CVAR_FULLSCREEN, "0", 0) &&
                   motech_cvar_register(bare, SYS_CVAR_ASPECT_RATIO, "0", 0),
               "an unchecked registry");
    SysDisplay display;
    Test_Check(!SysLive_ReadDisplay(bare, &display), "a negative width is never a huge one");
    motech_cvar_registry_destroy(bare);
}

/* A frame cap with leading zeros is valid and longer than the rollback snapshot keeps. */
static void long_values_are_never_cut(void) {
    char long_cap[SYS_LIVE_TEXT + 8];
    memset(long_cap, '0', sizeof long_cap);
    memcpy(long_cap + sizeof long_cap - 3, "60", 3);

    MoTechCvarRegistry *cvars = registry();
    SysLive live;
    set(cvars, SYS_CVAR_FPS_CAP, long_cap);
    Test_Check(!SysLive_Init(&live, cvars, apply_all, NULL), "a start value too long to keep is refused");
    set(cvars, SYS_CVAR_FPS_CAP, "984");
    Test_Check(SysLive_Init(&live, cvars, apply_all, NULL), "the seam starts");
    Test_Check(!SysLive_SetGood(&live, SYS_CVAR_FPS_CAP, long_cap), "a long rollback value is refused");

    set(cvars, SYS_CVAR_FPS_CAP, long_cap);
    applies = 0;
    Test_Check(SysLive_Reconcile(&live) == 1 && applies == 1, "the long value is refused and rolled back");
    Test_Check(!strcmp(Sys_CvarText(cvars, SYS_CVAR_FPS_CAP), "984"), "the last working value is whole");
    Test_Check(live.refusal_count == 1 && live.refusals[0].domain == SYS_LIVE_PRESENTATION &&
                   strstr(live.refusals[0].error, SYS_CVAR_FPS_CAP) != NULL && !live.failed,
               "the refusal names the cvar");
    motech_cvar_registry_destroy(cvars);
}

int main(void) {
    graphics_list_is_whole();
    missing_arguments();
    sizes_and_rates();
    long_values_are_never_cut();
    return 0;
}
