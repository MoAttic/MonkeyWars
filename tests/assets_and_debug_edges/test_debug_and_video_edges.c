/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edges of the debug switches and the ammo probe (overlong and odd values, names that only look right, repeated boots)
 * and of the video report window (empty and short buffers, odd clocks, odd totals, slow and fast frame rates). */
#include "debug/dbg_probe.h"
#include "debug/dbg_public.h"
#include "debug/dbg_switches.h"
#include "sys/sys_video_window.h"
#include "test_check.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define SECOND_NS 1000000000ull

/* ---- debug switches ---- */

static void set(const char *name, const char *value)
{
    Test_Check(setenv(name, value, 1) == 0, "the environment is set");
}

static void clear(const char *name)
{
    Test_Check(unsetenv(name) == 0, "the environment is cleared");
}

static void check_overlong(void)
{
    enum { LONG = 65536 };
    char *text = malloc(LONG + 1);
    Test_Check(text != nullptr, "the long value is allocated");
    memset(text, 'x', LONG);
    text[LONG] = '\0';
    set("RAGE_DEBUG_SWITCHES", text);
    Test_Check(Dbg_SwitchesOn(), "an overlong gate value is on");
    set("IN_KEY_SCRIPT", text);
    const char *value = dbg_env(IN_DebugKeyScript);
    Test_Check(value && strlen(value) == LONG && !strcmp(value, text), "an overlong value is read whole");
    free(text);

    set("IN_KEY_SCRIPT", " ");
    value = dbg_env(IN_DebugKeyScript);
    Test_Check(value && !strcmp(value, " "), "a blank is a value");
    set("IN_KEY_SCRIPT", "0");
    value = dbg_env(IN_DebugKeyScript);
    Test_Check(value && !strcmp(value, "0"), "only the gate treats 0 as off");
    clear("IN_KEY_SCRIPT");
}

static void check_lookalike_names(void)
{
    set("RAGE_DEBUG_SWITCHES", "1");
    clear("DBG_AMMO_LOG");
    set("dbg_ammo_log", "1");
    set("DBG_AMMO_LOG_", "1");
    set("DBG_AMMO", "1");
    Test_Check(!dbg_env(Dbg_DebugAmmoLog), "a name that only looks right is not the switch");
    static const unsigned unknown[] = {IN_DebugVpadScript + 1u, 1337u, UINT_MAX};
    for (size_t i = 0; i < sizeof unknown / sizeof *unknown; ++i) {
        DbgSwitch option;
        _Static_assert(sizeof option == sizeof unknown[i], "a switch is the size of its raw value");
        memcpy(&option, &unknown[i], sizeof option); /* the bytes a corrupt caller would pass */
        Test_Check(!dbg_env(option), "an unknown switch is refused");
    }
}

static void other_probe(int slot, int count)
{
    (void)slot;
    (void)count;
}

/* Boot installs a probe and never removes one, so a second boot with the switch gone leaves the first in place. */
static void check_reboot(void)
{
    set("RAGE_DEBUG_SWITCHES", "1");
    set("DBG_AMMO_LOG", "0");
    Dbg_AmmoProbe = nullptr;
    Dbg_Boot();
    const DbgAmmoProbe installed = Dbg_AmmoProbe;
    Test_Check(installed != nullptr, "any non empty ammo value installs the probe");
    Dbg_Boot();
    Test_Check(Dbg_AmmoProbe == installed, "a second boot installs the same probe");
    clear("DBG_AMMO_LOG");
    Dbg_Boot();
    Test_Check(Dbg_AmmoProbe == installed, "a boot without the switch removes nothing");
    Dbg_AmmoProbe = other_probe;
    set("RAGE_DEBUG_SWITCHES", "0");
    set("DBG_AMMO_LOG", "1");
    Dbg_Boot();
    Test_Check(Dbg_AmmoProbe == other_probe, "a shut gate leaves the probe alone");
    Dbg_AmmoProbe = nullptr;
}

/* ---- video report window ---- */

static size_t report(SysVideoWindow *window, uint64_t now_ns, char text[static 1024])
{
    return sys_video_window_report(window, now_ns, text, 1024);
}

static void check_due(void)
{
    SysVideoWindow window = {0};
    Test_Check(!sys_video_window_due(&window, UINT64_MAX), "an unstarted window is never due");
    sys_video_window_begin(&window, 0);
    Test_Check(window.start_ns == 1, "a zero clock still starts the window");
    sys_video_window_begin(&window, 500);
    Test_Check(window.start_ns == 1, "a started window keeps its start");
    Test_Check(!sys_video_window_due(&window, UINT64_MAX), "an empty window is never due");

    sys_video_window_swap(&window, 500, 0);
    Test_Check(!sys_video_window_due(&window, SYS_VIDEO_WINDOW_NS), "one nanosecond short is not due");
    Test_Check(sys_video_window_due(&window, SYS_VIDEO_WINDOW_NS + 1u), "a swap alone is due after the stretch");
    window.start_ns = 100;
    Test_Check(!sys_video_window_due(&window, 99), "a clock that went back is not due");
}

static void check_buffers(void)
{
    char full[1024];
    SysVideoWindow window = {.start_ns = 1};
    const size_t length = report(&window, 1u + SYS_VIDEO_WINDOW_NS, full);
    Test_Check(length > 0 && length == strlen(full), "the report returns its length");

    window = (SysVideoWindow){.start_ns = 1, .frames = 3};
    Test_Check(sys_video_window_report(&window, 7, nullptr, 0) == 0, "no buffer writes nothing");
    Test_Check(window.start_ns == 7 && window.frames == 0, "no buffer still starts the next stretch");

    static const size_t sizes[] = {1, 2, 37, 419};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        char *text = malloc(sizes[i]);
        Test_Check(text != nullptr, "the short buffer is allocated");
        window = (SysVideoWindow){.start_ns = 1};
        const size_t written = sys_video_window_report(&window, 1u + SYS_VIDEO_WINDOW_NS, text, sizes[i]);
        Test_Check(written < sizes[i] && written == strlen(text), "a short buffer is cut and terminated");
        Test_Check(!strncmp(text, full, written), "the cut report is a prefix of the whole one");
        free(text);
    }
}

static void check_odd_clocks(void)
{
    char text[1024];
    SysVideoWindow window = {0};
    Test_Check(report(&window, 0, text) > 0, "an unstarted window reports");
    Test_Check(strstr(text, "gpu 0.0 s, 0 draws (0.0/s), 0 swapchain frames (0.0/s), present wait 0.00 ms"),
               "no time and no frames give zeros, never a division by zero");
    Test_Check(window.start_ns == 1, "a zero clock starts the next stretch");

    window = (SysVideoWindow){.start_ns = 10 * SECOND_NS, .frames = 1};
    Test_Check(report(&window, SECOND_NS, text) > 0, "a clock that went back reports");
    Test_Check(strstr(text, "gpu 0.0 s, 1 draws (0.0/s)"), "a clock that went back gives no time and no rate");
}

/* Totals that are odd sizes, or past 32 bits once summed. */
static void check_totals(void)
{
    char text[1024];
    SysVideoWindow window = {0};
    const SysVideoFrame frame = {.passes = UINT32_MAX,
                                 .triangles = 20000u * 10984u,
                                 .upload_bytes = 1337ull * 777ull * 1024ull,
                                 .submit_ns = 419ull * 1999ull};
    sys_video_window_frame(&window, 1, &frame);
    sys_video_window_frame(&window, 2, &frame);
    Test_Check(window.frames == 2 && window.sum.upload_bytes == 2u * frame.upload_bytes, "the totals add up");
    Test_Check(window.sum.passes == UINT32_MAX - 1u, "a 32 bit count wraps");
    window.sum.passes = 0;
    Test_Check(report(&window, 1u + SECOND_NS, text) > 0, "the report is written");
    Test_Check(strstr(text, "219680000 triangles") && strstr(text, "1038849 KiB uploaded") &&
                   strstr(text, "submit 0.84"),
               "the averages of odd totals are exact");
}

static void check_rates(void)
{
    static const struct {
        unsigned hz;
        const char *line;
    } rates[] = {
        {37, "gpu 5.0 s, 185 draws (37.0/s), 185 swapchain frames (37.0/s), present wait 1.00 ms"},
        {984, "gpu 5.0 s, 4920 draws (984.0/s), 4920 swapchain frames (984.0/s), present wait 1.00 ms"},
    };
    const uint64_t start = SECOND_NS;
    for (size_t i = 0; i < sizeof rates / sizeof *rates; ++i) {
        SysVideoWindow window = {0};
        sys_video_window_begin(&window, start);
        const unsigned ticks = 5u * rates[i].hz;
        for (unsigned tick = 1; tick <= ticks; ++tick) {
            const uint64_t now = start + tick * SECOND_NS / rates[i].hz;
            const SysVideoFrame frame = {.batches = 3};
            sys_video_window_frame(&window, now, &frame);
            sys_video_window_swap(&window, now, 1000000u);
            Test_Check(sys_video_window_due(&window, now) == (tick == ticks), "the report is due on the last tick");
        }
        char text[1024];
        Test_Check(report(&window, start + SYS_VIDEO_WINDOW_NS, text) > 0, "the report is written");
        Test_Check(strstr(text, rates[i].line) && strstr(text, "3.0 batches"), "the rates and averages match");
        Test_Check(window.frames == 0 && window.swaps == 0 && window.swap_wait_ns == 0 && window.sum.batches == 0,
                   "the next stretch starts empty");
    }
}

int main(void)
{
    check_overlong();
    check_lookalike_names();
    check_reboot();
    check_due();
    check_buffers();
    check_odd_clocks();
    check_totals();
    check_rates();
    return 0;
}
