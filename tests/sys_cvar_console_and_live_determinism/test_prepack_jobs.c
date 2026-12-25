/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The prepack screen's layout, refusals and input (sys/sys_prepack.c) at awkward sizes, and the
 * worker pool (sys/sys_jobs.c) giving the same results on one thread and on many. */
#include "digest.h"
#include "sys/sys_jobs.h"
#include "sys/sys_prepack.h"

#include <sched.h>
#include <stdio.h>
#include <stdlib.h>

static const SysPrepackScreen screen = {
    .title = "Game data is missing",
    .body = "Choose your own copy of the game.\n\nAVeryLongWordThatCannotFitOnOneNarrowLine"
            "AndMustBreakBetweenItsCharactersSomewhere",
    .detail = "/home/player/.local/share/monkeywars/baseq",
    .notice = "The file you chose was not recognised.",
    .primary = "Choose file",
    .secondary = "Quit",
    .hint = "Enter to choose, Escape to quit",
    .error = true,
};

static bool inside(const SysPrepackRect *r, uint32_t width, uint32_t height) {
    return r->x >= 0 && r->y >= 0 && r->w > 0 && r->h > 0 && (uint32_t)(r->x + r->w) <= width &&
           (uint32_t)(r->y + r->h) <= height;
}

static uint64_t render(uint32_t width, uint32_t height, unsigned char poison) {
    const size_t size = (size_t)width * height * 4u;
    uint8_t *rgba = malloc(size);
    Test_Check(rgba != NULL, "a frame buffer");
    memset(rgba, poison, size);
    SysPrepackFrame frame;
    memset(&frame, poison, sizeof frame);
    char error[128];
    memset(error, poison, sizeof error);
    const SysPrepackInput input = {.focus = 0, .hover = -1};
    Test_Check(Sys_PrepackRender(rgba, width, height, &screen, &input, &frame, error, sizeof error),
               "renders");
    Test_Check(!error[0] && frame.button_count == 2 && frame.glyphs_expected > 0 &&
                   frame.glyphs_drawn == frame.glyphs_expected,
               "every glyph is drawn");
    Test_Check(inside(&frame.button[0], width, height) && inside(&frame.button[1], width, height) &&
                   frame.button[0].x + frame.button[0].w <= frame.button[1].x,
               "both buttons are on screen and apart");
    for (int i = 0; i < 2; ++i) {
        const SysPrepackRect *r = &frame.button[i];
        Test_Check(Sys_PrepackHit(&frame, (float)r->x, (float)r->y) == i &&
                       Sys_PrepackHit(&frame, (float)(r->x + r->w), (float)r->y) != i,
                   "a button holds its left edge and not its right");
    }
    Digest digest = digest_start();
    digest_bytes(&digest, rgba, size);
    for (int i = 0; i < 2; ++i) {
        digest_number(&digest, (uint64_t)frame.button[i].x);
        digest_number(&digest, (uint64_t)frame.button[i].y);
        digest_number(&digest, (uint64_t)frame.button[i].w);
        digest_number(&digest, (uint64_t)frame.button[i].h);
    }
    digest_number(&digest, frame.glyphs_drawn);
    free(rgba);
    return digest.value;
}

static void refused(uint32_t width, uint32_t height, const SysPrepackScreen *offered,
                    const char *cause) {
    uint8_t rgba[16];
    memset(rgba, 0xA5, sizeof rgba);
    SysPrepackFrame frame = {0};
    const SysPrepackInput input = {0};
    char error[160] = "";
    Test_Check(
        !Sys_PrepackRender(rgba, width, height, offered, &input, &frame, error, sizeof error) &&
            strstr(error, cause) != NULL,
        cause);
    for (size_t i = 0; i < sizeof rgba; ++i)
        Test_Check(rgba[i] == 0xA5, "a refusal draws nothing");
    Test_Check(!Sys_PrepackRender(rgba, width, height, offered, &input, &frame, NULL, 0),
               "refused without a place for the cause");
}

static void layout(void) {
    Test_Check(render(1337, 777, 0x00) == render(1337, 777, 0xFF), "1337x777 repeats bit for bit");
    Test_Check(render(419, 1999, 0x5A) == render(419, 1999, 0xA5), "419x1999 repeats bit for bit");

    refused(1, 1, &screen, "64x64");
    refused(0, 0, &screen, "64x64");
    refused(63, 777, &screen, "64x64");
    refused(1337, 63, &screen, "64x64");
    refused(32769, 64, &screen, "64x64");
    refused(64, UINT32_MAX, &screen, "64x64");
    SysPrepackScreen bad = screen;
    bad.title = NULL;
    refused(20000, 10984, &bad, "title");
    bad = screen;
    bad.hint = "caf\xc3\xa9";
    refused(20000, 10984, &bad, "hint holds byte 0xc3");
    bad = screen;
    bad.body = "a\tb";
    refused(20000, 10984, &bad, "body holds byte 0x09");

    char out[8];
    memset(out, 'z', sizeof out);
    Sys_PrepackAscii(out, sizeof out, "a\tb\rc\nd\xff tail");
    Test_Check(!strcmp(out, "a b c\nd"), "hostile text is cut to printable");
    Sys_PrepackAscii(out, sizeof out, "\x01\x7f\xc3");
    Test_Check(!strcmp(out, "???"), "bytes without a glyph");
    Sys_PrepackAscii(out, 1, "abc");
    Test_Check(!out[0], "room for the end alone");
    Sys_PrepackAscii(out, sizeof out, NULL);
    Test_Check(!out[0], "no text");
    Sys_PrepackAscii(NULL, 8, "abc");

    Test_Check(
        Sys_PrepackSdfAlpha(128.0f, 4.0f) == 0.5f && Sys_PrepackSdfAlpha(255.0f, 4.0f) == 1.0f &&
            Sys_PrepackSdfAlpha(0.0f, 4.0f) == 0.0f && Sys_PrepackSdfAlpha(127.0f, 0.0f) == 0.0f &&
            Sys_PrepackSdfAlpha(128.0f, -1.0f) == 1.0f,
        "coverage ramps over one pixel");
}

static void input_sequence(void) {
    const SysPrepackFrame frame = {.button = {{10, 10, 100, 40}, {130, 10, 100, 40}},
                                   .button_count = 2};
    SysPrepackInput input = {.focus = 0, .hover = -1};
    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = SDLK_TAB;
    Test_Check(Sys_PrepackEvent(&event, &frame, &input, 1.0f, 1.0f) == SYS_PREPACK_REDRAW &&
                   input.focus == 1,
               "tab moves the focus");
    event.key.key = SDLK_RETURN;
    Test_Check(Sys_PrepackEvent(&event, &frame, &input, 1.0f, 1.0f) == SYS_PREPACK_SECONDARY,
               "return takes the focused button");
    event.key.repeat = true;
    Test_Check(Sys_PrepackEvent(&event, &frame, &input, 1.0f, 1.0f) == SYS_PREPACK_NONE,
               "a held key does nothing");

    memset(&event, 0, sizeof event);
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = 10.0f;
    event.button.y = 10.0f;
    Test_Check(Sys_PrepackEvent(&event, &frame, &input, 2.0f, 2.0f) == SYS_PREPACK_PRIMARY,
               "a click is scaled to pixels");
    event.button.x = -5.0f;
    Test_Check(Sys_PrepackEvent(&event, &frame, &input, 2.0f, 2.0f) == SYS_PREPACK_NONE,
               "a click outside");

    memset(&event, 0, sizeof event);
    event.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    event.gaxis.axis = SDL_GAMEPAD_AXIS_LEFTX;
    event.gaxis.value = INT16_MIN;
    Test_Check(Sys_PrepackEvent(&event, &frame, &input, 1.0f, 1.0f) == SYS_PREPACK_REDRAW &&
                   Sys_PrepackEvent(&event, &frame, &input, 1.0f, 1.0f) == SYS_PREPACK_NONE,
               "one push moves once");
    event.gaxis.value = 0;
    (void)Sys_PrepackEvent(&event, &frame, &input, 1.0f, 1.0f);
    Test_Check(!input.axis_latched, "the stick at rest unlatches");
    Test_Check(Sys_PrepackEvent(NULL, &frame, &input, 1.0f, 1.0f) == SYS_PREPACK_NONE &&
                   Sys_PrepackHit(NULL, 0.0f, 0.0f) == -1,
               "no event, no frame");
}

enum { JOBS = 984 };

typedef struct Item {
    uint64_t input;
    uint64_t output;
} Item;

static void mix(void *context) {
    Item *item = context;
    uint64_t x = item->input + UINT64_C(0x9E3779B97F4A7C15);
    x = (x ^ (x >> 30u)) * UINT64_C(0xBF58476D1CE4E5B9);
    x = (x ^ (x >> 27u)) * UINT64_C(0x94D049BB133111EB);
    item->output = x ^ (x >> 31u);
}

static uint64_t batch(unsigned workers, size_t capacity, unsigned char poison) {
    static Item items[JOBS];
    memset(items, poison, sizeof items);
    Sys_Jobs *jobs = Sys_JobsCreate(workers, capacity);
    Test_Check(jobs != NULL && Sys_JobsWorkers(jobs) == workers, "a pool");
    Sys_JobFence fence = {0};
    for (size_t i = 0; i < JOBS; ++i) {
        items[i].input = i;
        Sys_JobsSubmitOrRun(jobs, mix, &items[i], &fence);
    }
    Sys_JobsWait(jobs, &fence);
    const Sys_JobsStats stats = Sys_JobsGetStats(jobs);
    Test_Check(Sys_JobFenceDone(&fence) && !Sys_JobsQueued(jobs) &&
                   stats.completed == stats.submitted && stats.submitted + stats.refused == JOBS &&
                   stats.assisted <= stats.completed,
               "every job is counted once");
    Sys_JobsDestroy(jobs);
    Digest digest = digest_start();
    for (size_t i = 0; i < JOBS; ++i)
        digest_number(&digest, items[i].output);
    return digest.value;
}

static void serial_and_parallel(void) {
    Digest digest = digest_start();
    for (size_t i = 0; i < JOBS; ++i) {
        Item item = {.input = i};
        mix(&item);
        digest_number(&digest, item.output);
    }
    static const unsigned workers[] = {0, 1, 3, SYS_JOBS_MAX_WORKERS};
    static const size_t capacities[] = {1, 37, 0};
    for (size_t i = 0; i < sizeof workers / sizeof *workers; ++i)
        for (size_t k = 0; k < sizeof capacities / sizeof *capacities; ++k)
            Test_Check(batch(workers[i], capacities[k], (unsigned char)(i * 0x41 + k)) ==
                           digest.value,
                       "parallel results equal the serial ones");
}

typedef struct Gate {
    atomic_bool started, release;
    atomic_uint ran;
} Gate;

static void hold(void *context) {
    Gate *gate = context;
    atomic_store(&gate->started, true);
    while (!atomic_load(&gate->release))
        (void)sched_yield();
}

static void tally(void *context) {
    Gate *gate = context;
    atomic_fetch_add(&gate->ran, 1u);
}

typedef struct Parent {
    Sys_Jobs *jobs;
    Gate *gate;
} Parent;

static void spawn(void *context) {
    const Parent *parent = context;
    Sys_JobFence fence = {0};
    for (int i = 0; i < 37; ++i)
        Sys_JobsSubmitOrRun(parent->jobs, tally, parent->gate, &fence);
    Sys_JobsWait(parent->jobs, &fence);
}

static void bounds(void) {
    Gate gate = {0};
    Sys_Jobs *jobs = Sys_JobsCreate(1, 2);
    Test_Check(jobs != NULL && Sys_JobsCapacity(jobs) == 2, "a small pool");
    Sys_JobFence fence = {0};
    Test_Check(Sys_JobsSubmit(jobs, hold, &gate, &fence), "the worker is held");
    while (!atomic_load(&gate.started))
        (void)sched_yield();
    Test_Check(Sys_JobsSubmit(jobs, tally, &gate, &fence) &&
                   Sys_JobsSubmit(jobs, tally, &gate, &fence) &&
                   !Sys_JobsSubmit(jobs, tally, &gate, &fence) && Sys_JobsQueued(jobs) == 2 &&
                   atomic_load(&fence.pending) == 3,
               "a full queue refuses and leaves the fence");
    Sys_JobsSubmitOrRun(jobs, tally, &gate, &fence);
    Test_Check(atomic_load(&gate.ran) == 1, "a refused job runs on the caller");
    Test_Check(!Sys_JobsSubmit(jobs, NULL, &gate, &fence) &&
                   !Sys_JobsSubmit(NULL, tally, &gate, &fence),
               "no function, no pool");
    atomic_store(&gate.release, true);
    Sys_JobsWait(jobs, &fence);
    Test_Check(atomic_load(&gate.ran) == 3, "the queued jobs ran");

    Parent parent = {jobs, &gate};
    Test_Check(Sys_JobsSubmit(jobs, spawn, &parent, &fence), "a job that waits");
    Sys_JobsWait(jobs, &fence);
    Test_Check(atomic_load(&gate.ran) == 40, "a nested wait makes progress");
    for (int i = 0; i < 2; ++i)
        Sys_JobsSubmitOrRun(jobs, tally, &gate, NULL);
    Sys_JobsDestroy(jobs);
    Test_Check(atomic_load(&gate.ran) == 42, "destroy runs what was queued");
    Sys_JobsDestroy(NULL);

    Test_Check(!Sys_JobsCreate(1, SIZE_MAX), "a queue past the address space");
    static const struct {
        const char *text;
        int workers;
    } texts[] = {{"0", 0}, {"16", 16}, {"984", 984}, {"-1", -1},  {"-2", -1},
                 {"", -1}, {"3x", -1}, {"1.5", -1},  {"abc", -1}, {"99999999999999999999", -1}};
    for (size_t i = 0; i < sizeof texts / sizeof *texts; ++i)
        Test_Check(Sys_JobsParseWorkers(texts[i].text) == texts[i].workers, "worker text");
    Test_Check(Sys_JobsParseWorkers(NULL) == SYS_JOBS_AUTO &&
                   Sys_JobsResolveWorkers(984, 1) == SYS_JOBS_MAX_WORKERS &&
                   Sys_JobsResolveWorkers(SYS_JOBS_AUTO, 0) == 1 &&
                   Sys_JobsResolveWorkers(SYS_JOBS_AUTO, 8) == 5 &&
                   Sys_JobsResolveWorkers(0, 8) == 0,
               "worker counts");
}

int main(void) {
    layout();
    input_sequence();
    serial_and_parallel();
    bounds();
    return 0;
}
