/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The live apply seam: every domain is dirtied by a cvar write, a reconcile applies each dirty domain once and in order,
 * a refused domain is rolled back with its exact refusal and the live state applied again, a refused rollback is fatal,
 * and a backend change dirties the domains a new device resets. */
#include "motech/cvar.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "sys/sys_live.h"
#include "test_check.h"

#include <stdio.h>
#include <string.h>

/** A recording platform: remembers what was applied and refuses what it is told to. */
typedef struct Fake {
    int applied[SYS_LIVE_DOMAIN_COUNT];
    SysLiveDomain order[32];
    int order_count;
    bool refuse[SYS_LIVE_DOMAIN_COUNT];
    int refuse_times[SYS_LIVE_DOMAIN_COUNT]; /* how many applies still refuse, 0 means always while refuse is set */
    char text[SYS_LIVE_DOMAIN_COUNT][SYS_LIVE_ERROR];
    char seen_msaa[16];
    MoTechCvarRegistry *cvars;
} Fake;

static bool fake_apply(void *user, SysLiveDomain domain, const MoTechCvarRegistry *cvars, char *error, size_t capacity) {
    Fake *fake = user;
    fake->applied[domain]++;
    if (fake->order_count < 32)
        fake->order[fake->order_count++] = domain;
    if (domain == SYS_LIVE_GRAPHICS)
        Test_Check(snprintf(fake->seen_msaa, sizeof fake->seen_msaa, "%s", Sys_CvarText(cvars, "r_msaa")) >= 0,
            "the text formats");
    if (fake->refuse[domain]) {
        Test_Check(snprintf(error, capacity, "%s", fake->text[domain]) >= 0, "the text formats");
        if (fake->refuse_times[domain] > 0) {
            fake->refuse_times[domain]--;
            if (fake->refuse_times[domain] == 0)
                fake->refuse[domain] = false;
        }
        return false;
    }
    return true;
}

static void begin(Fake *fake, SysLive *live, MoTechCvarRegistry **registry) {
    *fake = (Fake){0};
    *registry = motech_cvar_registry_create();
    Test_Check(*registry && Sys_CvarsRegister(*registry) == MOTECH_OK, "the cvar table registers");
    fake->cvars = *registry;
    Test_Check(SysLive_Init(live, *registry, fake_apply, fake), "the seam starts on the table");
}

static void reset_counts(Fake *fake) {
    memset(fake->applied, 0, sizeof fake->applied);
    fake->order_count = 0;
}

/** One write per cvar of the table names its owning domain, and nothing outside the seam table is owned. */
static void test_every_cvar_owner(void) {
    static const struct {
        const char *name;
        SysLiveDomain domain;
    } expected[] = {
        {"r_fullscreen", SYS_LIVE_DISPLAY},       {"r_windowWidth", SYS_LIVE_DISPLAY},
        {"r_windowHeight", SYS_LIVE_DISPLAY},
        {"r_aspectRatio", SYS_LIVE_DISPLAY},      {"r_display", SYS_LIVE_DISPLAY},
        {"r_vsync", SYS_LIVE_PRESENTATION},       {"r_vrr", SYS_LIVE_PRESENTATION},
        {"r_orientation", SYS_LIVE_PRESENTATION},
        {"r_fpsUnlock", SYS_LIVE_PRESENTATION},   {"r_fpsCap", SYS_LIVE_PRESENTATION},
        {"r_brightness", SYS_LIVE_GRAPHICS},      {"r_textureFilter", SYS_LIVE_GRAPHICS},
        {"r_aaMethod", SYS_LIVE_GRAPHICS},        {"r_oledCare", SYS_LIVE_GRAPHICS},
        {"r_crt", SYS_LIVE_GRAPHICS},
        {"r_msaa", SYS_LIVE_GRAPHICS},            {"r_levelDynamicLighting", SYS_LIVE_GRAPHICS},
        {"r_weaponDynamicLighting", SYS_LIVE_GRAPHICS}, {"r_propDynamicLighting", SYS_LIVE_GRAPHICS},
        {"r_shadowQuality", SYS_LIVE_GRAPHICS},   {"r_bumpMaps", SYS_LIVE_GRAPHICS},
        {"r_fog", SYS_LIVE_GRAPHICS},             {"r_particles", SYS_LIVE_GRAPHICS},
        {"r_texAnimInterp", SYS_LIVE_GRAPHICS},
        {"r_fov", SYS_LIVE_GRAPHICS},             {"r_renderer", SYS_LIVE_BACKEND},
        {"r_adapter", SYS_LIVE_BACKEND},          {"r_smp", SYS_LIVE_THREADING},
        {"com_workerThreads", SYS_LIVE_THREADING}, {"fs_game", SYS_LIVE_VFS_MODS},
    };
    for (size_t i = 0; i < sizeof expected / sizeof *expected; ++i) {
        SysLiveDomain owner;
        Test_Check(SysLive_DomainOf(expected[i].name, &owner) && owner == expected[i].domain, expected[i].name);
    }
    SysLiveDomain none;
    Test_Check(!SysLive_DomainOf("g_language", &none), "a cvar outside the seam has no domain");
    Test_Check(!SysLive_DomainOf("r_renderScaleSmooth", &none),
               "the renderer reads the blur at every frame, so no refusal turns it off");
    Test_Check(!SysLive_DomainOf("s_device", &none) && !SysLive_DomainOf("s_spatial", &none),
               "the audio settings belong to the audio options table");
    Test_Check(!SysLive_DomainOf(nullptr, &none), "no name has no domain");
}

/** A write of each domain cvar marks exactly its domain, and a reconcile applies it once. */
static void test_write_marks_domain_and_applies(void) {
    static const struct {
        const char *name;
        const char *value;
        SysLiveDomain domain;
    } writes[] = {
        {"r_fullscreen", "0", SYS_LIVE_DISPLAY},     {"r_windowWidth", "800", SYS_LIVE_DISPLAY},
        {"r_windowHeight", "600", SYS_LIVE_DISPLAY},
        {"r_aspectRatio", "2", SYS_LIVE_DISPLAY},    {"r_display", "1", SYS_LIVE_DISPLAY},
        {"r_vsync", "0", SYS_LIVE_PRESENTATION},     {"r_vrr", "1", SYS_LIVE_PRESENTATION},
        {"r_fpsUnlock", "0", SYS_LIVE_PRESENTATION}, {"r_fpsCap", "120", SYS_LIVE_PRESENTATION},
        {"r_brightness", "60", SYS_LIVE_GRAPHICS},   {"r_textureFilter", "1", SYS_LIVE_GRAPHICS},
        {"r_aaMethod", "msaa", SYS_LIVE_GRAPHICS},   {"r_oledCare", "1", SYS_LIVE_GRAPHICS},
        {"r_crt", "1", SYS_LIVE_GRAPHICS},
        {"r_msaa", "4", SYS_LIVE_GRAPHICS},          {"r_levelDynamicLighting", "0", SYS_LIVE_GRAPHICS},
        {"r_weaponDynamicLighting", "0", SYS_LIVE_GRAPHICS}, {"r_propDynamicLighting", "0", SYS_LIVE_GRAPHICS},
        {"r_shadowQuality", "1", SYS_LIVE_GRAPHICS}, {"r_bumpMaps", "0", SYS_LIVE_GRAPHICS},
        {"r_fog", "0", SYS_LIVE_GRAPHICS},           {"r_particles", "0", SYS_LIVE_GRAPHICS},
        {"r_texAnimInterp", "0", SYS_LIVE_GRAPHICS},
        {"r_fov", "90", SYS_LIVE_GRAPHICS},          {"r_renderer", "vulkan", SYS_LIVE_BACKEND},
        {"r_adapter", "Test GPU", SYS_LIVE_BACKEND}, {"r_smp", "1", SYS_LIVE_THREADING},
        {"com_workerThreads", "4", SYS_LIVE_THREADING}, {"fs_game", "testmod", SYS_LIVE_VFS_MODS},
    };
    for (size_t i = 0; i < sizeof writes / sizeof *writes; ++i) {
        Fake fake;
        SysLive live;
        MoTechCvarRegistry *registry;
        begin(&fake, &live, &registry);
        Test_Check(SysLive_Collect(&live) == 0, "a fresh seam has no dirty domain");
        Test_Check(motech_cvar_set(registry, writes[i].name, writes[i].value) == MOTECH_OK, writes[i].name);
        Test_Check(SysLive_Collect(&live) == 1, "one write dirties one domain");
        for (int d = 0; d < SYS_LIVE_DOMAIN_COUNT; ++d)
            Test_Check(SysLive_IsDirty(&live, (SysLiveDomain)d) == ((SysLiveDomain)d == writes[i].domain),
                       "only the owning domain is dirty");
        const bool chains = writes[i].domain == SYS_LIVE_BACKEND;
        Test_Check(SysLive_Reconcile(&live) == 0, "the reconcile applies without refusal");
        Test_Check(fake.applied[writes[i].domain] == 1, "the owning domain applied once");
        Test_Check(chains || fake.order_count == 1, "no other domain applied");
        Test_Check(SysLive_Collect(&live) == 0, "the domain is clean after the reconcile");
        Test_Check(SysLive_Reconcile(&live) == 0 && fake.order_count == (chains ? 4 : 1), "a clean seam applies nothing");
        motech_cvar_registry_destroy(registry);
    }
}

/** A same value write is no change, and a console or Options write is the same write. */
static void test_same_value_is_clean(void) {
    Fake fake;
    SysLive live;
    MoTechCvarRegistry *registry;
    begin(&fake, &live, &registry);
    Test_Check(motech_cvar_set(registry, "r_fov", "75") == MOTECH_OK, "the default again");
    Test_Check(SysLive_Collect(&live) == 0, "a same value write dirties nothing");
    Test_Check(motech_cvar_set(registry, "r_fov", "999") == MOTECH_ERR_INVALID, "a refused write is not stored");
    Test_Check(SysLive_Collect(&live) == 0, "a refused write dirties nothing");
    motech_cvar_registry_destroy(registry);
}

/** Dirty domains apply in the fixed order whatever the write order, each once, with several writes folded together. */
static void test_order_and_folding(void) {
    Fake fake;
    SysLive live;
    MoTechCvarRegistry *registry;
    begin(&fake, &live, &registry);
    (void)motech_cvar_set(registry, "fs_game", "m");
    (void)motech_cvar_set(registry, "r_msaa", "2");
    (void)motech_cvar_set(registry, "r_msaa", "4");
    (void)motech_cvar_set(registry, "r_vsync", "0");
    (void)motech_cvar_set(registry, "r_windowWidth", "1024");
    (void)motech_cvar_set(registry, "r_smp", "1");
    Test_Check(SysLive_Reconcile(&live) == 0, "everything applies");
    static const SysLiveDomain want[] = {SYS_LIVE_THREADING, SYS_LIVE_DISPLAY, SYS_LIVE_PRESENTATION, SYS_LIVE_GRAPHICS,
                                         SYS_LIVE_VFS_MODS};
    Test_Check(fake.order_count == 5, "five domains applied once each");
    for (int i = 0; i < 5; ++i)
        Test_Check(fake.order[i] == want[i], "the domains apply in the fixed order");
    Test_Check(!strcmp(fake.seen_msaa, "4"), "the apply saw the last of the folded writes");
    motech_cvar_registry_destroy(registry);
}

/** A refused domain reverts its cvars, applies the old values again and reports the exact refusal. */
static void test_rollback(void) {
    Fake fake;
    SysLive live;
    MoTechCvarRegistry *registry;
    begin(&fake, &live, &registry);
    (void)motech_cvar_set(registry, "r_msaa", "8");
    (void)motech_cvar_set(registry, "r_brightness", "70");
    fake.refuse[SYS_LIVE_GRAPHICS] = true;
    fake.refuse_times[SYS_LIVE_GRAPHICS] = 1;
    Test_Check(snprintf(fake.text[SYS_LIVE_GRAPHICS], SYS_LIVE_ERROR, "r_msaa 8: MSAA 8x is not supported by this device") >= 0,
        "the text formats");
    Test_Check(SysLive_Reconcile(&live) == 1, "one refusal");
    Test_Check(live.refusal_count == 1 && live.refusals[0].domain == SYS_LIVE_GRAPHICS, "the refusal names its domain");
    Test_Check(!strcmp(live.refusals[0].error, "r_msaa 8: MSAA 8x is not supported by this device"),
               "the exact refusal is kept");
    Test_Check(!strcmp(Sys_CvarText(registry, "r_msaa"), "0"), "the msaa cvar went back");
    Test_Check(!strcmp(Sys_CvarText(registry, "r_brightness"), "50"), "the brightness of the same domain went back too");
    Test_Check(fake.applied[SYS_LIVE_GRAPHICS] == 2, "the old values were applied again");
    Test_Check(!strcmp(fake.seen_msaa, "0"), "the second apply saw the restored value");
    Test_Check(SysLive_Collect(&live) == 0, "the rollback leaves no dirty mark");
    Test_Check(!live.failed, "the live state is known");
    /* The next change starts from the restored good values. */
    (void)motech_cvar_set(registry, "r_msaa", "4");
    Test_Check(SysLive_Reconcile(&live) == 0 && !strcmp(Sys_CvarText(registry, "r_msaa"), "4"), "a later good change sticks");
    (void)motech_cvar_set(registry, "r_msaa", "2");
    fake.refuse[SYS_LIVE_GRAPHICS] = true;
    fake.refuse_times[SYS_LIVE_GRAPHICS] = 1;
    Test_Check(SysLive_Reconcile(&live) == 1 && !strcmp(Sys_CvarText(registry, "r_msaa"), "4"),
               "the next refusal goes back to the last good value, not the first");
    motech_cvar_registry_destroy(registry);
}

/** Every domain can be refused and rolled back on its own, with its exact text. */
static void test_rollback_every_domain(void) {
    static const struct {
        const char *name;
        const char *value;
        const char *good;
        SysLiveDomain domain;
        const char *text;
    } cases[] = {
        {"r_fullscreen", "2", "1", SYS_LIVE_DISPLAY, "display fullscreen: the mode is refused"},
        {"r_vsync", "0", "1", SYS_LIVE_PRESENTATION, "Unsupported: r_vsync 0 and r_vrr 0 on this display"},
        {"r_msaa", "8", "0", SYS_LIVE_GRAPHICS, "MSAA 8x is not supported by this device"},
        {"r_renderer", "vulkan", "auto", SYS_LIVE_BACKEND, "the vulkan device did not open: no driver"},
        {"r_smp", "1", "0", SYS_LIVE_THREADING, "the render thread did not start"},
        {"fs_game", "broken", "", SYS_LIVE_VFS_MODS, "the packs did not remount: invalid"},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        Fake fake;
        SysLive live;
        MoTechCvarRegistry *registry;
        begin(&fake, &live, &registry);
        (void)motech_cvar_set(registry, cases[i].name, cases[i].value);
        fake.refuse[cases[i].domain] = true;
        fake.refuse_times[cases[i].domain] = 1;
        Test_Check(snprintf(fake.text[cases[i].domain], SYS_LIVE_ERROR, "%s", cases[i].text) >= 0,
            "the text formats");
        Test_Check(SysLive_Reconcile(&live) == 1, cases[i].name);
        Test_Check(live.refusals[0].domain == cases[i].domain && !strcmp(live.refusals[0].error, cases[i].text),
                   "the refusal is reported exactly");
        Test_Check(!strcmp(Sys_CvarText(registry, cases[i].name), cases[i].good), "the cvar is reverted");
        Test_Check(fake.applied[cases[i].domain] == 2, "the prior state was applied again");
        motech_cvar_registry_destroy(registry);
    }
}

/** A refused backend dirties the domains a device made again resets, and a taken backend does too. */
static void test_backend_chain(void) {
    Fake fake;
    SysLive live;
    MoTechCvarRegistry *registry;
    begin(&fake, &live, &registry);
    (void)motech_cvar_set(registry, "r_renderer", "vulkan");
    Test_Check(SysLive_Reconcile(&live) == 0, "the backend applies");
    Test_Check(fake.order_count == 4 && fake.order[0] == SYS_LIVE_BACKEND && fake.order[1] == SYS_LIVE_DISPLAY &&
                   fake.order[2] == SYS_LIVE_PRESENTATION && fake.order[3] == SYS_LIVE_GRAPHICS,
               "display, presentation and graphics apply again after the backend");
    reset_counts(&fake);
    (void)motech_cvar_set(registry, "r_renderer", "software");
    fake.refuse[SYS_LIVE_BACKEND] = true;
    fake.refuse_times[SYS_LIVE_BACKEND] = 1;
    Test_Check(snprintf(fake.text[SYS_LIVE_BACKEND], SYS_LIVE_ERROR, "the opened vulkan device does not report a software rasterizer") >= 0,
        "the text formats");
    Test_Check(SysLive_Reconcile(&live) == 1, "the refused backend is reported");
    Test_Check(!strcmp(Sys_CvarText(registry, "r_renderer"), "vulkan"), "the renderer cvar is the prior backend");
    Test_Check(fake.applied[SYS_LIVE_BACKEND] == 2 && fake.applied[SYS_LIVE_DISPLAY] == 1 &&
                   fake.applied[SYS_LIVE_PRESENTATION] == 1 && fake.applied[SYS_LIVE_GRAPHICS] == 1,
               "the device made again gets its settings again");
    motech_cvar_registry_destroy(registry);
}

/** A refusal that cannot be rolled back stops the seam, never a silent fallback. */
static void test_rollback_refused(void) {
    Fake fake;
    SysLive live;
    MoTechCvarRegistry *registry;
    begin(&fake, &live, &registry);
    (void)motech_cvar_set(registry, "r_renderer", "vulkan");
    (void)motech_cvar_set(registry, "fs_game", "m");
    fake.refuse[SYS_LIVE_BACKEND] = true; /* always: the old backend does not open again either */
    Test_Check(snprintf(fake.text[SYS_LIVE_BACKEND], SYS_LIVE_ERROR, "the device did not open") >= 0,
        "the text formats");
    Test_Check(SysLive_Reconcile(&live) == -1, "the seam reports an unknown state");
    Test_Check(live.failed, "the failed mark is set");
    Test_Check(fake.applied[SYS_LIVE_VFS_MODS] == 0, "no later domain applies on an unknown state");
    motech_cvar_registry_destroy(registry);
}

/** Marking a domain by hand, as the Mods page does, applies it without a cvar write. */
static void test_mark_dirty(void) {
    Fake fake;
    SysLive live;
    MoTechCvarRegistry *registry;
    begin(&fake, &live, &registry);
    SysLive_MarkDirty(&live, SYS_LIVE_VFS_MODS);
    Test_Check(SysLive_IsDirty(&live, SYS_LIVE_VFS_MODS), "marked");
    Test_Check(SysLive_Reconcile(&live) == 0 && fake.applied[SYS_LIVE_VFS_MODS] == 1 && fake.order_count == 1,
               "the marked domain applies alone");
    Test_Check(!SysLive_Init(&live, registry, nullptr, nullptr), "a seam without an apply call is refused");
    Test_Check(!strcmp(SysLive_DomainName(SYS_LIVE_BACKEND), "RendererBackend"), "domain name");
    Test_Check(!strcmp(SysLive_DomainName(SYS_LIVE_DOMAIN_COUNT), "Unknown"), "unknown domain name");
    motech_cvar_registry_destroy(registry);
}

/** Every cvar a domain lists is registered, and the lists cover the owners table. */
static void test_domain_lists(void) {
    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    Test_Check(Sys_CvarsRegister(registry) == MOTECH_OK, "registers");
    size_t total = 0;
    for (int d = 0; d < SYS_LIVE_DOMAIN_COUNT; ++d) {
        const char *names[SYS_LIVE_DOMAIN_CVARS];
        const size_t count = SysLive_DomainCvars(registry, (SysLiveDomain)d, names);
        Test_Check(count > 0, "every domain owns a cvar");
        for (size_t i = 0; i < count; ++i) {
            SysLiveDomain owner;
            Test_Check(motech_cvar_find(registry, names[i]) != nullptr, "the owned cvar is registered");
            Test_Check(SysLive_DomainOf(names[i], &owner) && owner == (SysLiveDomain)d, "the list agrees with the owner");
        }
        total += count;
    }
    SysLiveDomain owner;
    Test_Check(SysLive_DomainOf("r_fov1", &owner) && owner == SYS_LIVE_GRAPHICS &&
                   SysLive_DomainOf("r_fov" COM_SEAT_MAX_TEXT, &owner) && owner == SYS_LIVE_GRAPHICS,
               "the first and the last seat have their cvar in the graphics");
    static const char *const strange[] = {"r_fov0", "r_fov01", "r_fov-1", "r_fov1x", "r_fov99999999999", "r_hudCorners1"};
    for (size_t i = 0; i < sizeof strange / sizeof *strange; ++i)
        Test_Check(!SysLive_DomainOf(strange[i], &owner), strange[i]);
    Test_Check(total == 30 + COM_SEAT_MAX, "thirty cvars are owned, and a field of view for every seat");
    motech_cvar_registry_destroy(registry);
}

/** A startup cvar that is refused on the first frame rolls back to the live boot baseline instead of halting. */
static void test_startup_baseline_rollback(void) {
    Fake fake;
    SysLive live;
    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    Test_Check(Sys_CvarsRegister(registry) == MOTECH_OK, "registers");
    (void)motech_cvar_set(registry, "r_renderer", "opengl");
    fake = (Fake){0};
    Test_Check(SysLive_Init(&live, registry, fake_apply, &fake), "initializes");
    Test_Check(SysLive_SetGood(&live, "r_renderer", "auto"), "seeds live backend baseline");
    Test_Check(!SysLive_SetGood(&live, "not_a_live_cvar", "x"), "refuses unknown cvar");
    SysLive_MarkDirty(&live, SYS_LIVE_BACKEND);
    fake.refuse[SYS_LIVE_BACKEND] = true;
    fake.refuse_times[SYS_LIVE_BACKEND] = 1;
    Test_Check(snprintf(fake.text[SYS_LIVE_BACKEND], SYS_LIVE_ERROR, "opengl unavailable") >= 0, "the text formats");
    Test_Check(SysLive_Reconcile(&live) == 1, "refused once and rolled back cleanly");
    Test_Check(!live.failed, "seam stays healthy");
    Test_Check(!strcmp(motech_cvar_find(registry, "r_renderer")->string, "auto"), "restored live baseline");
    motech_cvar_registry_destroy(registry);
}

int main(void) {
    test_every_cvar_owner();
    test_domain_lists();
    test_write_marks_domain_and_applies();
    test_same_value_is_clean();
    test_order_and_folding();
    test_rollback();
    test_rollback_every_domain();
    test_backend_chain();
    test_rollback_refused();
    test_mark_dirty();
    test_startup_baseline_rollback();
    return 0;
}
