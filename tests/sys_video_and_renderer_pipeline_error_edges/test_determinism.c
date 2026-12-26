/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One whole video life in two fresh processes, their memory poisoned 0xA5 and 0x5A, at the tick
 * rate given: the device sees the same bytes in both. Each process exits normally, so LeakSanitizer
 * checks it. */
#include "../test_text.h"
#include "harness.h"
#include <sys/wait.h>
#include <unistd.h>

typedef struct {
    uint64_t digest;
    uint64_t states;
    unsigned draws, targets, uploads, presents;
} Outcome;

static bool loading(void *context) {
    Sys_VideoSetPrewarmRange(0.2f, 1.0f);
    return Sys_VideoDrawLoadingBar(0.1f, "VERIFYING ROM PACKS") && context == NULL;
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

static Outcome fresh(unsigned hz, unsigned char poison) {
    int ends[2];
    CHECK(pipe(ends) == 0);
    Test_Flush(NULL);
    const pid_t child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        (void)close(ends[0]);
        harness_poison(poison);
        const Outcome outcome = life(hz);
        CHECK(write(ends[1], &outcome, sizeof outcome) == (ssize_t)sizeof outcome);
        (void)close(ends[1]);
        exit(EXIT_SUCCESS);
    }
    (void)close(ends[1]);
    Outcome outcome = {0};
    const ssize_t got = read(ends[0], &outcome, sizeof outcome);
    (void)close(ends[0]);
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == EXIT_SUCCESS);
    CHECK(got == (ssize_t)sizeof outcome);
    return outcome;
}

int main(int argc, char **argv) {
    CHECK(argc == 2);
    const unsigned hz = (unsigned)strtoul(argv[1], NULL, 10);
    CHECK(hz > 0);
    const Outcome a = fresh(hz, 0xA5), b = fresh(hz, 0x5A);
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
