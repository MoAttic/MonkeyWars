/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One whole video life in two processes, their memory poisoned 0xA5 and 0x5A, at the tick rate
 * given: the device sees the same bytes in both. Each process exits normally, so LeakSanitizer
 * checks it. */
#include "../test_fresh.h"
#include "../test_text.h"
#include "harness.h"
#include <string.h>

typedef struct {
    uint64_t digest;
    uint64_t states;
    unsigned draws, targets, uploads, presents;
} Outcome;

static Sys_StartupResult loading(void *context) {
    const SysBootPlan plan = sys_boot_plan(false);
    Sys_VideoSetBootSteps(&plan, "");
    return harness_loading(0.1f) && context == NULL ? SYS_STARTUP_READY : SYS_STARTUP_FAILED;
}

static Outcome life(unsigned hz) {
    static SysBootFont font;
    harness_begin();
    harness_fail.frame_ns = 1000000000u / hz;
    harness_font(&font, 3);
    Sys_VideoSetBootFont(&font);
    Sys_VideoSetStartupTask(loading, NULL);
    CHECK(Sys_VideoInit("determinism", 1337, 777, SYS_WINDOW_WINDOWED));
    CHECK(harness_seen.state_count == SYS_PIPELINE_STATES);
    Outcome outcome = {.states = UINT64_C(14695981039346656037)};
    for (unsigned i = 0; i < harness_seen.state_count; ++i) {
        const SysPipelineState *s = &harness_seen.states[i];
        const uint32_t fields[4] = {s->depth_test, s->depth_write, s->cull, s->blend};
        outcome.states = harness_hash(outcome.states, fields, sizeof fields);
    }
    HarnessQuad quad;
    const R_Mesh mesh = harness_quad(&quad, 2);
    CHECK(Sys_SetRenderResources(&mesh));
    R_CommandList commands;
    CHECK(harness_scene(&commands, &mesh));
    for (int frame = 0; frame < 3; ++frame)
        CHECK(Sys_Render(&commands));
    CHECK(Sys_SetRenderSize(669, 389) && Sys_Render(&commands));
    R_Free(&commands);
    unsigned char *rgb = NULL;
    uint32_t width = 0, height = 0;
    CHECK(Sys_CaptureFrameToMemory(&rgb, &width, &height));
    harness_seen.digest = harness_hash(harness_seen.digest, rgb, (size_t)width * height * 3u);
    Sys_FreeCapture(rgb);
    Sys_VideoSetBootFont(NULL);
    harness_end();
    outcome.digest = harness_seen.digest;
    outcome.draws = harness_seen.draws;
    outcome.targets = harness_seen.targets;
    outcome.uploads = harness_seen.uploads;
    outcome.presents = harness_seen.presents;
    return outcome;
}

/* What the process of one poison byte saw. */
static Outcome recorded(const char *folder, unsigned hz, unsigned poison) {
    char path[1024];
    Test_Text(path, sizeof path, "%s/%u.%u", folder, hz, poison);
    Outcome outcome = {0};
    Test_FreshRead(path, &outcome, sizeof outcome);
    return outcome;
}

/* "run <hz> <byte> <folder>" lives one video life and writes what the device saw. "check <hz>
 * <folder>" compares the lives under both bytes. */
int main(int argc, char **argv) {
    CHECK(argc == 5 || argc == 4);
    const unsigned hz = (unsigned)strtoul(argv[2], NULL, 10);
    CHECK(hz > 0);
    if (strcmp(argv[1], "run") == 0) {
        CHECK(argc == 5);
        const unsigned poison = (unsigned)strtoul(argv[3], NULL, 10);
        harness_poison((unsigned char)poison);
        const Outcome outcome = life(hz);
        char path[1024];
        Test_Text(path, sizeof path, "%s/%u.%u", argv[4], hz, poison);
        Test_FreshWrite(path, &outcome, sizeof outcome);
        return EXIT_SUCCESS;
    }
    CHECK(argc == 4 && strcmp(argv[1], "check") == 0);
    const Outcome a = recorded(argv[3], hz, 0xA5), b = recorded(argv[3], hz, 0x5A);
    CHECK(a.digest == b.digest && a.states == b.states);
    CHECK(a.draws == b.draws && a.targets == b.targets && a.uploads == b.uploads &&
          a.presents == b.presents);
    /* The states and their order do not depend on the pace, only how many frames carry them. */
    uint64_t expected = UINT64_C(14695981039346656037);
    for (unsigned i = 0; i < SYS_PIPELINE_STATES; ++i) {
        SysPipelineState s;
        CHECK(sys_pipeline_state(i, &s));
        const uint32_t fields[4] = {s.depth_test, s.depth_write, s.cull, s.blend};
        expected = harness_hash(expected, fields, sizeof fields);
    }
    CHECK(a.states == expected);
    (void)printf("%u Hz: digest %016llx, %u draws\n", hz, (unsigned long long)a.digest, a.draws);
    return EXIT_SUCCESS;
}
