/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The apply side of the live seam on a fake platform: each domain reads its cvars and drives the platform calls that put
 * them in force, the render thread switch is driven with r_smp 0 and 1, a refusal carries the exact text of the setting
 * and the platform's cause, and the full seam reverts the cvars and the live state of a refused mode, MSAA level, swap
 * mode or backend. */
#include "motech/cvar.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"
#include "sys/sys_cvars.h"
#include "sys/sys_live.h"
#include "sys/sys_live_apply.h"
#include "test_check.h"

#include <stdio.h>
#include <string.h>

/** The live state the fake platform holds, and the refusals it can be told to give. */
typedef struct Platform {
    /* live state */
    int workers;
    bool smp;
    char renderer[16], adapter[64];
    unsigned monitor;
    SysDisplay display;
    SysPresentation presentation;
    int brightness, filter, oled_care;
    bool crt;
    unsigned msaa;
    bool weapon_lights, prop_lights, bump;
    int light_mode, shadow;
    int fog_level;
    int particles_level;
    int texture_interp; /* -1 until the setting reaches the platform */
    int fov_all, fov_player[COM_SEAT_MAX];
    char fs_game[64];
    int texture_dirty;
    int backend_swaps, drains, remounts;
    /* refusals */
    const char *refuse_display, *refuse_swap, *refuse_backend, *refuse_msaa, *refuse_mods,
        *refuse_threading, *refuse_monitor, *refuse_filter, *refuse_oled_care, *refuse_brightness, *refuse_lights;
    unsigned refuse_display_width; /* refuse only a display of this width, 0 for every display */
    const char *refuse_backend_name; /* refuse only this renderer, nullptr for every swap */
    unsigned supported_msaa; /* the highest sample count the device takes */
    bool vsync_off_supported;
    bool vrr_supported;
} Platform;

static bool refused_with(const char *cause, char *error, size_t capacity) {
    Test_Check(snprintf(error, capacity, "%s", cause) >= 0, "the text formats");
    return false;
}

static bool p_threading(void *user, int workers, bool smp, char *error, size_t capacity) {
    Platform *p = user;
    p->drains++; /* the render thread and the pool drain before the switch */
    if (p->refuse_threading)
        return refused_with(p->refuse_threading, error, capacity);
    p->workers = workers;
    p->smp = smp;
    return true;
}

static bool p_backend(void *user, const char *renderer, const char *adapter, char *error, size_t capacity) {
    Platform *p = user;
    p->drains++;
    if (!strcmp(renderer, p->renderer) && !strcmp(adapter, p->adapter))
        return true;
    if (p->refuse_backend && (!p->refuse_backend_name || !strcmp(renderer, p->refuse_backend_name)))
        return refused_with(p->refuse_backend, error, capacity);
    Test_Check(snprintf(p->renderer, sizeof p->renderer, "%s", renderer) >= 0, "the text formats");
    Test_Check(snprintf(p->adapter, sizeof p->adapter, "%s", adapter) >= 0, "the text formats");
    p->backend_swaps++;
    /* A new device starts without targets, samplers or textures. */
    p->msaa = 1;
    p->filter = -1;
    p->brightness = -1;
    return true;
}

static bool p_monitor(void *user, unsigned monitor, char *error, size_t capacity) {
    Platform *p = user;
    if (p->refuse_monitor)
        return refused_with(p->refuse_monitor, error, capacity);
    p->monitor = monitor;
    return true;
}

static bool p_display(void *user, const SysDisplay *want, SysDisplay *got, char *error, size_t capacity) {
    Platform *p = user;
    p->drains++;
    if (p->refuse_display && (!p->refuse_display_width || want->width == p->refuse_display_width))
        return refused_with(p->refuse_display, error, capacity);
    p->display = *want;
    *got = *want;
    return true;
}

static bool p_presentation(void *user, const SysPresentation *want, SysPresentation *got, char *error, size_t capacity) {
    Platform *p = user;
    if (p->refuse_swap)
        return refused_with(p->refuse_swap, error, capacity);
    if ((!want->vsync && !p->vsync_off_supported) || (want->vrr && !p->vrr_supported))
        return refused_with("Unsupported: that swap mode on this display", error, capacity);
    p->presentation = *want;
    *got = *want;
    return true;
}

static bool p_brightness(void *user, int percent, char *error, size_t capacity) {
    Platform *p = user;
    if (p->refuse_brightness)
        return refused_with(p->refuse_brightness, error, capacity);
    p->brightness = percent;
    return true;
}

static bool p_filter(void *user, int mode, char *error, size_t capacity) {
    Platform *p = user;
    if (p->refuse_filter)
        return refused_with(p->refuse_filter, error, capacity);
    p->filter = mode;
    return true;
}

static bool p_oled_care(void *user, int mode, char *error, size_t capacity) {
    Platform *p = user;
    if (mode != 0 && p->refuse_oled_care)
        return refused_with(p->refuse_oled_care, error, capacity);
    p->oled_care = mode;
    return true;
}

static bool p_crt(void *user, bool on, char *error, size_t capacity) {
    Platform *p = user;
    if (on && p->refuse_oled_care)
        return refused_with(p->refuse_oled_care, error, capacity);
    p->crt = on;
    return true;
}

static bool p_msaa(void *user, unsigned samples, char *error, size_t capacity) {
    Platform *p = user;
    if (p->refuse_msaa)
        return refused_with(p->refuse_msaa, error, capacity);
    if (samples > p->supported_msaa) {
        Test_Check(snprintf(error, capacity, "MSAA %ux is not supported by this device", samples) >= 0,
            "the text formats");
        return false;
    }
    p->msaa = samples;
    return true;
}

static bool p_lighting(void *user, int mode, bool weapon, bool prop, int shadow, bool bump, char *error, size_t capacity) {
    Platform *p = user;
    if (mode != 0 && p->refuse_lights)
        return refused_with(p->refuse_lights, error, capacity);
    p->bump = bump;
    p->weapon_lights = weapon;
    p->prop_lights = prop;
    p->light_mode = mode;
    p->shadow = shadow;
    return true;
}

static void p_fog(void *user, int level) {
    ((Platform *)user)->fog_level = level;
}

static void p_particles(void *user, int level) {
    ((Platform *)user)->particles_level = level;
}

static void p_texture_interp(void *user, bool on) {
    ((Platform *)user)->texture_interp = on;
}

static void p_fov(void *user, int player, int degrees) {
    Platform *p = user;
    if (player < 0) {
        p->fov_all = degrees;
        for (int i = 0; i < COM_SEAT_MAX; ++i)
            p->fov_player[i] = degrees;
    } else {
        p->fov_player[player] = degrees;
    }
}

static bool p_mods(void *user, const char *fs_game, char *error, size_t capacity) {
    Platform *p = user;
    if (p->refuse_mods)
        return refused_with(p->refuse_mods, error, capacity);
    Test_Check(snprintf(p->fs_game, sizeof p->fs_game, "%s", fs_game) >= 0, "the text formats");
    p->remounts++;
    return true;
}

static void p_textures_dirty(void *user) {
    ((Platform *)user)->texture_dirty++;
}

static SysLivePlatform table(Platform *p) {
    return (SysLivePlatform){.user = p,
                             .threading = p_threading,
                             .backend = p_backend,
                             .monitor = p_monitor,
                             .display = p_display,
                             .presentation = p_presentation,
                             .brightness = p_brightness,
                             .texture_filter = p_filter,
                             .oled_care = p_oled_care,
                             .crt = p_crt,
                             .msaa = p_msaa,
                             .lighting = p_lighting,
                             .fog = p_fog,
                             .particles = p_particles,
                             .texture_interp = p_texture_interp,
                             .fov = p_fov,
                             .mods = p_mods,
                             .textures_dirty = p_textures_dirty};
}

typedef struct Rig {
    Platform platform;
    SysLivePlatform table;
    MoTechCvarRegistry *cvars;
    SysLive live;
} Rig;

static void rig_open(Rig *rig) {
    *rig = (Rig){0};
    rig->platform = (Platform){.workers = -1, .fog_level = -1, .particles_level = -1, .texture_interp = -1, .msaa = 1, .supported_msaa = 4,
                               .vsync_off_supported = true,
                               .vrr_supported = false, .renderer = "auto", .adapter = "auto"};
    rig->table = table(&rig->platform);
    rig->cvars = motech_cvar_registry_create();
    Test_Check(rig->cvars && Sys_CvarsRegister(rig->cvars) == MOTECH_OK, "cvars register");
    Test_Check(SysLive_Init(&rig->live, rig->cvars, SysLive_Apply, &rig->table), "the seam starts");
}

static void rig_close(Rig *rig) {
    motech_cvar_registry_destroy(rig->cvars);
}

static void set(Rig *rig, const char *name, const char *value) {
    Test_Check(motech_cvar_set(rig->cvars, name, value) == MOTECH_OK, name);
}

static void test_display_live(void) {
    Rig rig;
    rig_open(&rig);
    set(&rig, "r_fullscreen", "0");
    set(&rig, "r_windowWidth", "1280");
    set(&rig, "r_windowHeight", "720");
    set(&rig, "r_aspectRatio", "2");
    set(&rig, "r_display", "1");
    Test_Check(SysLive_Reconcile(&rig.live) == 0, "applies");
    Test_Check(rig.platform.display.mode == 0 && rig.platform.display.width == 1280 &&
                   rig.platform.display.height == 720 && rig.platform.display.aspect_ratio == 2,
               "the window mode, size and aspect reached the platform");
    Test_Check(rig.platform.monitor == 1, "the monitor reached the platform");
    Test_Check(rig.platform.backend_swaps == 0 && rig.platform.drains == 1, "only the display work ran, in place");
    rig_close(&rig);
}

static void test_presentation_live(void) {
    Rig rig;
    rig_open(&rig);
    set(&rig, "r_vsync", "0");
    set(&rig, "r_fpsUnlock", "1");
    set(&rig, "r_fpsCap", "144");
    Test_Check(SysLive_Reconcile(&rig.live) == 0, "applies");
    Test_Check(!rig.platform.presentation.vsync && rig.platform.presentation.unlock &&
                   rig.platform.presentation.cap_policy == SYS_CAP_FIXED && rig.platform.presentation.cap_hz == 144,
               "the swap mode and the cap reached the platform");
    set(&rig, "r_fpsCap", "max");
    Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.presentation.cap_policy == SYS_CAP_MAX, "max cap");
    set(&rig, "r_fpsCap", "0");
    Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.presentation.cap_policy == SYS_CAP_MAX &&
                   rig.platform.presentation.cap_hz == 0,
               "a cap of 0 reaches the platform as no cap");
    set(&rig, "r_fpsCap", "auto");
    Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.presentation.cap_policy == SYS_CAP_AUTO, "auto cap");
    /* Rates of no common display reach the platform as they are. */
    static const struct {
        const char *text;
        unsigned hz;
    } rates[] = {{"37", 37}, {"984", 984}, {"100000", 100000}};
    for (size_t i = 0; i < sizeof rates / sizeof *rates; ++i) {
        set(&rig, "r_fpsCap", rates[i].text);
        Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.presentation.cap_policy == SYS_CAP_FIXED &&
                       rig.platform.presentation.cap_hz == rates[i].hz,
                   "an odd rate reaches the platform");
    }
    rig_close(&rig);
}

/** Odd window sizes reach the platform unrounded, and a size past the cvar range is never applied. */
static void test_odd_window_sizes_live(void) {
    static const struct {
        const char *width_text, *height_text;
        unsigned width, height;
    } sizes[] = {{"1337", "777", 1337, 777}, {"419", "1999", 419, 1999}, {"20000", "10984", 20000, 10984}};
    Rig rig;
    rig_open(&rig);
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        set(&rig, "r_windowWidth", sizes[i].width_text);
        set(&rig, "r_windowHeight", sizes[i].height_text);
        Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.display.width == sizes[i].width &&
                       rig.platform.display.height == sizes[i].height,
                   "an odd window size reaches the platform");
    }
    Test_Check(motech_cvar_set(rig.cvars, "r_windowWidth", "100001") != MOTECH_OK, "a width past the range is refused");
    Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.display.width == 20000, "the last good width stays");
    rig_close(&rig);
}

static void test_graphics_live(void) {
    Rig rig;
    rig_open(&rig);
    set(&rig, "r_brightness", "70");
    set(&rig, "r_textureFilter", "2");
    set(&rig, "r_oledCare", "1");
    set(&rig, "r_crt", "1");
    set(&rig, "r_aaMethod", "msaa");
    set(&rig, "r_msaa", "4");
    set(&rig, "r_levelDynamicLighting", "1");
    set(&rig, "r_weaponDynamicLighting", "0");
    set(&rig, "r_propDynamicLighting", "0");
    set(&rig, "r_shadowQuality", "3");
    set(&rig, "r_bumpMaps", "0");
    set(&rig, "r_fov", "95");
    set(&rig, "r_fov2", "80");
    Test_Check(SysLive_Reconcile(&rig.live) == 0, "applies");
    Test_Check(rig.platform.brightness == 70 && rig.platform.filter == 2 && rig.platform.msaa == 4,
               "the brightness, the sampler filter and the render target samples reached the platform");
    Test_Check(!rig.platform.weapon_lights && !rig.platform.prop_lights && rig.platform.light_mode == 1 &&
                   rig.platform.shadow == 3 && !rig.platform.bump,
               "the light uniforms reached the platform");
    Test_Check(rig.platform.oled_care == 1 && rig.platform.crt, "both filters reached the platform");
    /* A device that shows without filters refuses the filter with its cause, and the setting goes back. */
    set(&rig, "r_oledCare", "0");
    Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.oled_care == 0 && rig.platform.crt,
               "one filter turns off and leaves the other on");
    set(&rig, "r_crt", "0");
    Test_Check(SysLive_Reconcile(&rig.live) == 0 && !rig.platform.crt, "and so does the other");
    rig.platform.refuse_oled_care = "no filters here";
    set(&rig, "r_oledCare", "2");
    int care = -1;
    Test_Check(SysLive_Reconcile(&rig.live) != 0 && rig.platform.oled_care == 0 &&
                   Sys_CvarInt(rig.cvars, "r_oledCare", &care) == MOTECH_OK && care == 0,
               "the refused filter goes back to off");
    set(&rig, "r_crt", "1");
    int lines = -1;
    Test_Check(SysLive_Reconcile(&rig.live) != 0 && !rig.platform.crt && Sys_CvarInt(rig.cvars, "r_crt", &lines) == MOTECH_OK &&
                   lines == 0,
               "the refused lines go back to off");
    rig.platform.refuse_oled_care = nullptr;
    /* A device without dynamic lights refuses them with its cause, and the setting goes back. */
    set(&rig, "r_levelDynamicLighting", "0");
    Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.light_mode == 0, "the baked light is taken");
    rig.platform.refuse_lights = "no lights here";
    set(&rig, "r_levelDynamicLighting", "1");
    Test_Check(SysLive_Reconcile(&rig.live) != 0 && rig.platform.light_mode == 0, "the dynamic lights are refused");
    int level = -1;
    Test_Check(Sys_CvarInt(rig.cvars, "r_levelDynamicLighting", &level) == MOTECH_OK && level == 0, "the setting goes back");
    rig.platform.refuse_lights = nullptr;
    /* Each lighting layer switches with no restart, and each shadow tier reaches the platform. With the light of the level off
     * the others are off with it, whatever they hold. */
    static const char *const layers[] = {"r_levelDynamicLighting", "r_weaponDynamicLighting",
                                         "r_propDynamicLighting"};
    for (size_t on = 0; on < sizeof layers / sizeof *layers; ++on) {
        for (size_t i = 0; i < sizeof layers / sizeof *layers; ++i)
            set(&rig, layers[i], i == on ? "1" : "0");
        Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.light_mode == (on == 0) &&
                       !rig.platform.weapon_lights &&
                       !rig.platform.prop_lights && rig.platform.shadow == (on == 0 ? 3 : 0),
                   layers[on]);
    }
    set(&rig, "r_levelDynamicLighting", "1");
    for (int both = 1; both >= 0; --both) {
        set(&rig, "r_weaponDynamicLighting", both ? "1" : "0");
        set(&rig, "r_propDynamicLighting", both ? "0" : "1");
        Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.weapon_lights == (both == 1) &&
                       rig.platform.prop_lights == (both == 0),
                   "the weapon and prop lights switch apart while the light is on");
    }
    for (int tier = 0; tier <= 3; ++tier) {
        char value[4];
        Test_Check(snprintf(value, sizeof value, "%d", tier) >= 0, "the text formats");
        set(&rig, "r_shadowQuality", value);
        Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.shadow == tier, "each shadow tier applies live");
    }
    Test_Check(rig.platform.fov_all == 95 && rig.platform.fov_player[0] == 95 && rig.platform.fov_player[1] == 80 &&
                   rig.platform.fov_player[2] == 95,
               "the field of view and the player override reached the platform");
    static const char *const unsampled[] = {"0", "fxaa", "ssaa"};
    for (size_t i = 0; i < sizeof unsampled / sizeof *unsampled; ++i) {
        set(&rig, "r_aaMethod", "msaa");
        Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.msaa == 4, "msaa draws its samples");
        set(&rig, "r_aaMethod", unsampled[i]);
        Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.msaa == 1, "any other method asks for one sample");
    }
    set(&rig, "r_aaMethod", "msaa");
    set(&rig, "r_msaa", "0");
    Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.msaa == 1, "msaa 0 is one sample, off");
    /* Every seat of the contract has its own field of view, up to the last. */
    for (int seat = 0; seat < COM_SEAT_MAX; ++seat) {
        char name[20], value[16];
        Test_Check(snprintf(name, sizeof name, "r_fov%d", seat + 1) < (int)sizeof name, "the name fits");
        Test_Check(snprintf(value, sizeof value, "%d", 60 + seat % 50) >= 0, "the text formats");
        set(&rig, name, value);
    }
    Test_Check(SysLive_Reconcile(&rig.live) == 0, "the seat fields of view apply");
    for (int seat = 0; seat < COM_SEAT_MAX; ++seat)
        Test_Check(rig.platform.fov_player[seat] == 60 + seat % 50, "each seat field of view reached the platform");
    rig_close(&rig);
}

/** r_fog starts Enhanced and r_particles starts Enhanced; each level reaches the platform at once with no restart. */
static void test_fog_live(void) {
    Rig rig;
    rig_open(&rig);
    const MoTechCvar *fog = motech_cvar_find(rig.cvars, "r_fog");
    Test_Check(fog && !strcmp(fog->string, "2"), "r_fog defaults to 2, Enhanced");
    Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.fog_level == -1, "an unchanged r_fog applies nothing");
    set(&rig, "r_fog", "1");
    Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.fog_level == 1, "r_fog 1 turns Original fog on live");
    set(&rig, "r_fog", "2");
    Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.fog_level == 2, "r_fog 2 turns Enhanced fog on live");
    set(&rig, "r_fog", "0");
    Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.fog_level == 0, "r_fog 0 turns fog Off live");
    Test_Check(rig.platform.backend_swaps == 0 && rig.platform.drains == 0, "a fog change restarts nothing");
    Test_Check(motech_cvar_set(rig.cvars, "r_fog", "3") != MOTECH_OK && motech_cvar_set(rig.cvars, "r_fog", "-1") != MOTECH_OK &&
                   !strcmp(motech_cvar_find(rig.cvars, "r_fog")->string, "0"),
               "a fog level outside Off, Original and Enhanced is refused");

    const MoTechCvar *particles = motech_cvar_find(rig.cvars, "r_particles");
    Test_Check(particles && !strcmp(particles->string, "1"), "r_particles defaults to 1, Enhanced");
    set(&rig, "r_particles", "0");
    Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.particles_level == 0, "r_particles 0 turns Original particles live");
    set(&rig, "r_particles", "1");
    Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.particles_level == 1, "r_particles 1 turns Enhanced particles live");
    Test_Check(rig.platform.backend_swaps == 0 && rig.platform.drains == 0, "a particles change restarts nothing");
    Test_Check(motech_cvar_set(rig.cvars, "r_particles", "2") != MOTECH_OK &&
                   motech_cvar_set(rig.cvars, "r_particles", "-1") != MOTECH_OK &&
                   !strcmp(motech_cvar_find(rig.cvars, "r_particles")->string, "1"),
               "a particles level outside Original and Enhanced is refused");
    rig_close(&rig);
}

/** r_texAnimInterp starts on, and each turn reaches the platform at once, with no restart. */
static void test_texture_interp_live(void) {
    Rig rig;
    rig_open(&rig);
    const MoTechCvar *interp = motech_cvar_find(rig.cvars, "r_texAnimInterp");
    Test_Check(interp && !strcmp(interp->string, "1"), "r_texAnimInterp defaults to 1");
    Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.texture_interp == -1, "an unchanged setting applies nothing");
    for (int turn = 0; turn < 4; ++turn) {
        set(&rig, "r_texAnimInterp", turn % 2 ? "1" : "0");
        Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.texture_interp == turn % 2, "a turn applies live");
    }
    Test_Check(rig.platform.backend_swaps == 0 && rig.platform.drains == 0, "a turn restarts nothing");
    Test_Check(motech_cvar_set(rig.cvars, "r_texAnimInterp", "2") != MOTECH_OK, "a value that is no switch is refused");
    rig_close(&rig);
}

static void test_backend_live(void) {
    Rig rig;
    rig_open(&rig);
    set(&rig, "r_brightness", "70");
    set(&rig, "r_aaMethod", "msaa");
    set(&rig, "r_msaa", "2");
    Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.msaa == 2, "graphics first");
    const int dirty_before = rig.platform.texture_dirty;
    set(&rig, "r_renderer", "vulkan");
    set(&rig, "r_adapter", "Test GPU");
    Test_Check(SysLive_Reconcile(&rig.live) == 0, "the backend applies");
    Test_Check(!strcmp(rig.platform.renderer, "vulkan") && !strcmp(rig.platform.adapter, "Test GPU") &&
                   rig.platform.backend_swaps == 1,
               "the platform swapped once on the same window");
    Test_Check(rig.platform.texture_dirty > dirty_before, "the texture table was marked dirty");
    Test_Check(rig.platform.msaa == 2 && rig.platform.brightness == 70,
               "the new device got the samples and the brightness again");
    rig_close(&rig);
}

/** Both settings of the threading domain reach the platform, with r_smp 0 and with r_smp 1. */
static void test_threading_live_smp_both(void) {
    for (int smp = 0; smp <= 1; ++smp) {
        Rig rig;
        rig_open(&rig);
        set(&rig, "r_smp", smp ? "0" : "1"); /* leave the default first, then come back */
        Test_Check(SysLive_Reconcile(&rig.live) == 0, "the first switch applies");
        Test_Check(rig.platform.smp == !smp, "the first switch reached the platform");
        char value[8];
        Test_Check(snprintf(value, sizeof value, "%d", smp) >= 0, "the text formats");
        set(&rig, "r_smp", value);
        set(&rig, "com_workerThreads", smp ? "6" : "0");
        Test_Check(SysLive_Reconcile(&rig.live) == 0, "applies");
        Test_Check(rig.platform.smp == (smp != 0), "r_smp reached the platform");
        Test_Check(rig.platform.workers == (smp ? 6 : 0), "the pool size reached the platform");
        Test_Check(rig.platform.drains >= 1, "the platform drained before the switch");
        rig_close(&rig);
    }
}

static void test_mods_live(void) {
    Rig rig;
    rig_open(&rig);
    set(&rig, "fs_game", "mymod");
    const int dirty_before = rig.platform.texture_dirty;
    Test_Check(SysLive_Reconcile(&rig.live) == 0 && !strcmp(rig.platform.fs_game, "mymod") && rig.platform.remounts == 1,
               "the mod mounted");
    Test_Check(rig.platform.texture_dirty > dirty_before, "the textures upload again after a remount");
    SysLive_MarkDirty(&rig.live, SYS_LIVE_VFS_MODS); /* an expansion pack was added */
    Test_Check(SysLive_Reconcile(&rig.live) == 0 && rig.platform.remounts == 2, "an added pack remounts");
    set(&rig, "fs_game", "");
    Test_Check(SysLive_Reconcile(&rig.live) == 0 && !rig.platform.fs_game[0], "the base game again");
    rig_close(&rig);
}

/** A refused mode, MSAA level, swap mode or backend reverts the cvar and the live state with the exact refusal. */
static void test_refusals_roll_back(void) {
    Rig rig;
    rig_open(&rig);
    set(&rig, "r_aaMethod", "msaa");
    set(&rig, "r_msaa", "2");
    set(&rig, "r_fullscreen", "0");
    Test_Check(SysLive_Reconcile(&rig.live) == 0, "a working configuration");

    /* MSAA level the device refuses. */
    set(&rig, "r_msaa", "8");
    Test_Check(SysLive_Reconcile(&rig.live) == 1, "the MSAA level is refused");
    Test_Check(!strcmp(rig.live.refusals[0].error, "r_msaa 8: MSAA 8x is not supported by this device"),
               "the exact MSAA refusal");
    Test_Check(!strcmp(Sys_CvarText(rig.cvars, "r_msaa"), "2") && rig.platform.msaa == 2, "cvar and live state reverted");

    /* Display mode the window refuses: only the new size is refused, so the old window is put back. */
    rig.platform.refuse_display = "the device cannot make a 3840x2160 render target with 2 samples";
    rig.platform.refuse_display_width = 3840;
    set(&rig, "r_windowWidth", "3840");
    set(&rig, "r_windowHeight", "2160");
    set(&rig, "r_renderScaleSmooth", "1");
    Test_Check(SysLive_Reconcile(&rig.live) == 1, "the display mode is refused");
    Test_Check(!strcmp(Sys_CvarText(rig.cvars, "r_renderScaleSmooth"), "1"), "the blur stays on through a refused window");
    Test_Check(!strcmp(rig.live.refusals[0].error, "display windowed 3840x2160: the device cannot make a "
                                                   "3840x2160 render target with 2 samples"),
               "the exact display refusal");
    Test_Check(!strcmp(Sys_CvarText(rig.cvars, "r_windowWidth"), "0") &&
                   !strcmp(Sys_CvarText(rig.cvars, "r_windowHeight"), "0"),
               "the size cvars reverted");
    Test_Check(rig.platform.display.width == 0 && rig.platform.display.height == 0, "the live window reverted");
    rig_close(&rig);

    /* A platform that refuses the old mode too keeps its window, and the seam goes on with the old settings. */
    rig_open(&rig);
    rig.platform.refuse_display = "the window is gone";
    set(&rig, "r_windowWidth", "800");
    set(&rig, "r_windowHeight", "600");
    Test_Check(SysLive_Reconcile(&rig.live) == 1 && !rig.live.failed, "a refused display rollback is not fatal");
    Test_Check(!strcmp(Sys_CvarText(rig.cvars, "r_windowWidth"), "0"), "the saved size is kept");
    rig_close(&rig);

    /* Swap mode the display cannot present. */
    rig_open(&rig);
    set(&rig, "r_vsync", "0");
    set(&rig, "r_vrr", "1");
    Test_Check(SysLive_Reconcile(&rig.live) == 1, "the swap mode is refused");
    Test_Check(!strcmp(rig.live.refusals[0].error,
                       "r_vsync 0, r_vrr 1, r_fpsCap max: Unsupported: that swap mode on this display"),
               "the exact swap mode refusal");
    Test_Check(!strcmp(Sys_CvarText(rig.cvars, "r_vsync"), "1") && !strcmp(Sys_CvarText(rig.cvars, "r_vrr"), "0"),
               "the swap cvars reverted");
    Test_Check(rig.platform.presentation.vsync && !rig.platform.presentation.vrr, "the live swap mode reverted");
    rig_close(&rig);

    /* Backend the device cannot open. */
    rig_open(&rig);
    set(&rig, "r_renderer", "opengl");
    rig.platform.refuse_backend = "the opengl renderer does not exist in the SDL_GPU backend of this build";
    rig.platform.refuse_backend_name = "opengl";
    Test_Check(SysLive_Reconcile(&rig.live) == 1, "the backend is refused");
    Test_Check(!strcmp(rig.live.refusals[0].error,
                       "r_renderer opengl and r_adapter auto: the opengl renderer does not exist in the SDL_GPU backend "
                       "of this build"),
               "the exact backend refusal");
    Test_Check(!strcmp(Sys_CvarText(rig.cvars, "r_renderer"), "auto") && !strcmp(rig.platform.renderer, "auto"),
               "the renderer cvar and the live backend reverted");
    rig_close(&rig);
}

/** The backend refusal, with the platform keeping the old device, is a clean rollback. */
static void test_backend_refusal_exact(void) {
    Rig rig;
    rig_open(&rig);
    set(&rig, "r_renderer", "vulkan");
    Test_Check(SysLive_Reconcile(&rig.live) == 0, "vulkan opens");
    set(&rig, "r_renderer", "software");
    rig.platform.refuse_backend = "the opened vulkan device does not report a software rasterizer";
    /* The refusal stands only for the swap, the old backend asks for no swap, so it is taken at once. */
    Test_Check(snprintf(rig.platform.renderer, sizeof rig.platform.renderer, "vulkan") >= 0, "the text formats");
    Test_Check(SysLive_Reconcile(&rig.live) == 1, "the backend is refused once and rolled back");
    Test_Check(!strcmp(rig.live.refusals[0].error,
                       "r_renderer software and r_adapter auto: the opened vulkan device does not report a software "
                       "rasterizer"),
               "the exact backend refusal names the settings and the cause");
    Test_Check(!strcmp(Sys_CvarText(rig.cvars, "r_renderer"), "vulkan"), "the renderer cvar reverted");
    rig_close(&rig);
}

static void test_refusal_text_for_each_domain(void) {
    Rig rig;
    rig_open(&rig);
    rig.platform.refuse_monitor = "monitor 3 does not exist, 1 present";
    set(&rig, "r_display", "3");
    char error[SYS_LIVE_ERROR];
    Test_Check(!SysLive_Apply(&rig.table, SYS_LIVE_DISPLAY, rig.cvars, error, sizeof error), "display refused");
    Test_Check(!strcmp(error, "r_display 3: monitor 3 does not exist, 1 present"), "the exact monitor refusal");
    rig.platform.refuse_monitor = nullptr;
    rig.platform.refuse_display = "the window did not take fullscreen";
    set(&rig, "r_display", "0");
    Test_Check(!SysLive_Apply(&rig.table, SYS_LIVE_DISPLAY, rig.cvars, error, sizeof error), "display refused");
    Test_Check(!strcmp(error, "display borderless 0x0: the window did not take fullscreen"),
               "the exact display refusal");
    rig.platform.refuse_threading = "the render thread did not start";
    Test_Check(!SysLive_Apply(&rig.table, SYS_LIVE_THREADING, rig.cvars, error, sizeof error), "threading refused");
    Test_Check(!strcmp(error, "r_smp 0 and com_workerThreads -1: the render thread did not start"), "threading text");
    rig.platform.refuse_mods = "the packs did not remount: invalid";
    Test_Check(!SysLive_Apply(&rig.table, SYS_LIVE_VFS_MODS, rig.cvars, error, sizeof error), "mods refused");
    Test_Check(!strcmp(error, "fs_game (base game): the packs did not remount: invalid"), "mods text");
    rig.platform.refuse_filter = "no";
    Test_Check(!SysLive_Apply(&rig.table, SYS_LIVE_GRAPHICS, rig.cvars, error, sizeof error), "filter refused");
    Test_Check(!strcmp(error, "r_textureFilter 0: no"), "filter text");
    rig.platform.refuse_filter = nullptr;
    rig.platform.refuse_brightness = "out of range";
    Test_Check(!SysLive_Apply(&rig.table, SYS_LIVE_GRAPHICS, rig.cvars, error, sizeof error), "brightness refused");
    Test_Check(!strcmp(error, "r_brightness 50: out of range"), "brightness text");
    Test_Check(!SysLive_Apply(&rig.table, SYS_LIVE_DOMAIN_COUNT, rig.cvars, error, sizeof error), "an unknown domain");
    rig_close(&rig);
}

static void test_readers(void) {
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(Sys_CvarsRegister(cvars) == MOTECH_OK, "registers");
    SysDisplay display;
    SysPresentation presentation;
    Test_Check(SysLive_ReadDisplay(cvars, &display) && display.width == 0 && display.height == 0 &&
                   display.mode == SYS_FRAME_BORDERLESS,
               "display defaults");
    (void)motech_cvar_set(cvars, "r_windowWidth", "800");
    Test_Check(!SysLive_ReadDisplay(cvars, &display), "a width with an automatic height is refused");
    (void)motech_cvar_set(cvars, "r_windowHeight", "600");
    Test_Check(SysLive_ReadDisplay(cvars, &display) && display.width == 800 && display.height == 600, "a fixed size reads");
    Test_Check(SysLive_ReadPresentation(cvars, &presentation) && presentation.vsync && !presentation.vrr &&
                   presentation.unlock && presentation.cap_policy == SYS_CAP_MAX && presentation.cap_hz == 0,
               "the presentation is unlocked with no cap by default, and the display paces it");
    motech_cvar_registry_destroy(cvars);
}

int main(void) {
    test_readers();
    test_display_live();
    test_presentation_live();
    test_odd_window_sizes_live();
    test_graphics_live();
    test_fog_live();
    test_texture_interp_live();
    test_backend_live();
    test_threading_live_smp_both();
    test_mods_live();
    test_refusals_roll_back();
    test_backend_refusal_exact();
    test_refusal_text_for_each_domain();
    return 0;
}
