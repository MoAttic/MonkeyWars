/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Drive the SDL boundary with explicit open and device-pull signals. */
#include "../../code/audio/snd_dma.h"
#include "../../code/audio/snd_sdl.h"

#include <SDL3/SDL.h>
#include <assert.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { RATE = 32000, PREFILL = RATE * S_TARGET_VIS / S_GUEST_VI_HZ, PULL = 256 };

struct SDL_Thread { pthread_t id; };
struct SDL_AudioStream {
    SDL_AudioStreamCallback pull;
    void *context;
    int rate;
};

static SDL_Thread worker;
static SDL_ThreadFunction run_worker;
static void *worker_data;
static _Thread_local bool on_worker;
static _Thread_local bool announced_wait;
static SDL_AudioStream device;
static sem_t opening, allow_open, worker_waiting, shutdown_waiting, state_changed;
static int inits, opens, closes, quits, pauses, clears;
static int __attribute__((unused)) resumes;
static bool fail_open, stream_paused, pause_pending_clear;
static int16_t input[PREFILL * 2], output[PULL * 4];
static size_t produced;

int __real_pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex);
int __wrap_pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex)
{
    if (!announced_wait) {
        assert(sem_post(on_worker ? &worker_waiting : &shutdown_waiting) == 0);
        announced_wait = true;
    }
    return __real_pthread_cond_wait(cond, mutex);
}

static void *worker_entry(void *unused)
{
    (void)unused;
    on_worker = true;
    assert(run_worker(worker_data) == 0);
    return NULL;
}

SDL_Thread *SDLCALL SDL_CreateThreadRuntime(SDL_ThreadFunction fn, const char *name, void *data,
                                           SDL_FunctionPointer begin, SDL_FunctionPointer end)
{
    (void)name;
    (void)begin;
    (void)end;
    run_worker = fn;
    worker_data = data;
    assert(pthread_create(&worker.id, NULL, worker_entry, NULL) == 0);
    return &worker;
}

void SDLCALL SDL_DetachThread(SDL_Thread *thread) { assert(thread == &worker); }

/* Faked hint seams. */
static char hint_app[64], hint_stream[64], hint_frames[64];
static bool hints_before_init = true;
static SDL_AudioDeviceID opened_id;

bool SDLCALL SDL_SetHint(const char *name, const char *value)
{
    if (!strcmp(name, SDL_HINT_APP_NAME)) snprintf(hint_app, sizeof hint_app, "%s", value);
    if (!strcmp(name, SDL_HINT_AUDIO_DEVICE_STREAM_NAME)) snprintf(hint_stream, sizeof hint_stream, "%s", value);
    if (!strcmp(name, SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES)) snprintf(hint_frames, sizeof hint_frames, "%s", value);
    return true;
}

bool SDLCALL SDL_SetHintWithPriority(const char *name, const char *value, SDL_HintPriority priority)
{
    (void)priority;
    return SDL_SetHint(name, value);
}

const char *SDLCALL SDL_GetError(void) { return "fake"; }

bool SDLCALL SDL_InitSubSystem(SDL_InitFlags flags)
{
    assert(flags == SDL_INIT_AUDIO);
    if (strcmp(hint_app, "MonkeyWars") || strcmp(hint_stream, "MonkeyWars") || strcmp(hint_frames, "512"))
        hints_before_init = false;
    ++inits;
    return true;
}

void SDLCALL SDL_QuitSubSystem(SDL_InitFlags flags)
{
    assert(flags == SDL_INIT_AUDIO);
    ++quits;
}

SDL_AudioStream *SDLCALL SDL_OpenAudioDeviceStream(SDL_AudioDeviceID id, const SDL_AudioSpec *spec,
                                                SDL_AudioStreamCallback pull, void *context)
{
    opened_id = id;
    assert(spec->format == SDL_AUDIO_S16 && spec->channels == 2);
    assert(sem_post(&opening) == 0);
    assert(sem_wait(&allow_open) == 0);
    if (fail_open) return NULL;
    ++opens;
    device = (SDL_AudioStream){pull, context, spec->freq};
    return &device;
}

bool SDLCALL SDL_ResumeAudioStreamDevice(SDL_AudioStream *stream)
{
    if (stream != &device) return false;
    ++resumes;
    if (stream_paused) {
        stream_paused = false;
        assert(sem_post(&state_changed) == 0);
    }
    return true;
}

bool SDLCALL SDL_PauseAudioStreamDevice(SDL_AudioStream *stream)
{
    if (stream != &device) return false;
    ++pauses;
    stream_paused = true;
    pause_pending_clear = true;
    return true;
}

bool SDLCALL SDL_ClearAudioStream(SDL_AudioStream *stream)
{
    if (stream != &device) return false;
    ++clears;
    if (pause_pending_clear) {
        pause_pending_clear = false;
        assert(sem_post(&state_changed) == 0);
    }
    return true;
}

void SDLCALL SDL_DestroyAudioStream(SDL_AudioStream *stream)
{
    assert(stream == &device);
    ++closes;
}

bool SDLCALL SDL_SetAudioStreamFormat(SDL_AudioStream *stream, const SDL_AudioSpec *src, const SDL_AudioSpec *dst)
{
    assert(stream == &device && src && !dst);
    assert(src->format == SDL_AUDIO_S16 && src->channels == 2);
    device.rate = src->freq;
    return true;
}

bool SDLCALL SDL_PutAudioStreamData(SDL_AudioStream *stream, const void *data, int bytes)
{
    assert(stream == &device && bytes >= 0 && (size_t)bytes <= sizeof output - produced);
    memcpy((unsigned char *)output + produced, data, (size_t)bytes);
    produced += (size_t)bytes;
    return true;
}

static void pull(void)
{
    produced = 0;
    device.pull(device.context, &device, PULL * 4, PULL * 4);
    assert(produced > 0);
}

static void submit(int16_t value, unsigned rate)
{
    for (size_t i = 0; i < PREFILL; ++i) {
        input[2 * i] = value;
        input[2 * i + 1] = -value;
    }
    S_SubmitPcm(NULL, input, PREFILL, rate);
}

static void *shutdown_entry(void *unused)
{
    (void)unused;
    S_Shutdown();
    return NULL;
}

static void drain_device(int16_t expected)
{
    pthread_t shutdown;
    assert(pthread_create(&shutdown, NULL, shutdown_entry, NULL) == 0);
    assert(sem_wait(&shutdown_waiting) == 0);
    pull();
    assert(output[0] < expected && output[0] > 0 && output[1] == -output[0]);
    assert(output[PULL * 2 - 1] == 0);
    for (size_t i = 0; i < 3; ++i) {
        pull();
        for (size_t sample = 0; sample < produced / sizeof *output; ++sample) assert(output[sample] == 0);
    }
    assert(pthread_join(shutdown, NULL) == 0);
    assert(pthread_join(worker.id, NULL) == 0);
}

int main(void)
{
    assert(sem_init(&opening, 0, 0) == 0 && sem_init(&allow_open, 0, 0) == 0);
    assert(sem_init(&worker_waiting, 0, 0) == 0 && sem_init(&shutdown_waiting, 0, 0) == 0);
    assert(sem_init(&state_changed, 0, 0) == 0);

    submit(30000, RATE);
    assert(sem_wait(&opening) == 0);
    S_Shutdown(); /* The pending open cannot return until this call returns. */
    assert(sem_post(&allow_open) == 0);
    assert(pthread_join(worker.id, NULL) == 0);
    assert(inits == 1 && opens == 1 && closes == 1 && quits == 1);
    assert(hints_before_init && !strcmp(hint_app, "MonkeyWars") && !strcmp(hint_stream, "MonkeyWars"));
    assert(opened_id == SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK); /* the default device, as before */

    submit(-30000, RATE);
    assert(sem_wait(&opening) == 0);
    S_Shutdown();
    submit(18000, RATE / 2);
    assert(sem_post(&allow_open) == 0);
    assert(sem_wait(&worker_waiting) == 0);
    pull();
    assert(device.rate == RATE / 2 && produced == (PULL / 2 + 8) * 4);
    assert(output[0] > 0 && output[0] < 18000 && output[1] == -output[0]);
    assert(output[produced / sizeof *output - 2] == 18000);
    drain_device(18000);
    assert(inits == 2 && opens == 2 && closes == 2 && quits == 2);

    fail_open = true;
    submit(9000, RATE);
    assert(sem_wait(&opening) == 0);
    assert(sem_post(&allow_open) == 0);
    assert(pthread_join(worker.id, NULL) == 0);
    submit(9000, RATE); /* A failed open stays silent until reset. */
    assert(inits == 3 && opens == 2 && closes == 2 && quits == 3);
    S_Shutdown();
    fail_open = false;
    submit(9000, RATE);
    assert(sem_wait(&opening) == 0);
    assert(sem_post(&allow_open) == 0);
    assert(sem_wait(&worker_waiting) == 0);
    pull();
    assert(output[PULL * 2 - 2] == 9000);
    drain_device(9000);
    assert(inits == 4 && opens == 3 && closes == 3 && quits == 4);

    /* Lifecycle pause and resume: flush ring, pause stream, resume cleanly, and shutdown while paused without deadlock. */
    submit(12000, RATE);
    assert(sem_wait(&opening) == 0);
    assert(sem_post(&allow_open) == 0);
    assert(sem_wait(&worker_waiting) == 0);
    pull();
    assert(output[PULL * 2 - 2] == 12000);
    for (int cycle = 1; cycle <= 3; ++cycle) {
        S_SetPaused(1);
        assert(sem_wait(&state_changed) == 0);
        assert(stream_paused && pauses == cycle && clears >= cycle);
        submit(12000, RATE); /* ignored while paused */
        pull();
        for (size_t sample = 0; sample < produced / sizeof *output; ++sample) assert(output[sample] == 0);
        S_SetPaused(0);
        assert(sem_wait(&state_changed) == 0);
        assert(!stream_paused);
        submit(12000, RATE);
        pull();
        assert(output[PULL * 2 - 2] == 12000);
    }
    S_SetPaused(1);
    assert(sem_wait(&state_changed) == 0);
    assert(stream_paused);
    S_Shutdown(); /* must complete immediately even with zero pull callbacks while paused */
    assert(pthread_join(worker.id, NULL) == 0);
    assert(inits == 5 && opens == 4 && closes == 4 && quits == 5);

    assert(sem_destroy(&opening) == 0 && sem_destroy(&allow_open) == 0);
    assert(sem_destroy(&worker_waiting) == 0 && sem_destroy(&shutdown_waiting) == 0);
    assert(sem_destroy(&state_changed) == 0);
    puts("n64c_audio_device: cancellation, reopen, drain, pause/resume and failed-open recovery passed");
    return 0;
}
