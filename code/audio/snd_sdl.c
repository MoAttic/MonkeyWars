/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "snd_sdl.h"

#ifdef NATIVE_AUDIO_SDL3
#include "audio_sink.h"
#include "snd_dma.h"
#include "../../shim/boot/pacing.h"

#include <SDL3/SDL.h>
#include <pthread.h>
#include <string.h>

enum { S_CLOSED, S_OPENING, S_ACTIVE, S_CLOSING, S_FAILED };
enum { PULL_FRAMES = 256 };
/* The silent pull and the next two device requests fence shutdown. */
enum { CLOSE_PULLS = 3 };

static pthread_mutex_t sound_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t sound_changed = PTHREAD_COND_INITIALIZER;
static S_PcmRing dma;
static int device_state;
static bool wanted;
static bool paused;
static unsigned silent_pulls;
static unsigned stream_rate; /* used only by the SDL callback */

static void SDLCALL pull_audio(void *unused, SDL_AudioStream *stream, int additional, int total)
{
    (void)unused;
    (void)total;
    if (additional <= 0) return;

    pthread_mutex_lock(&sound_lock);
    const bool is_paused = paused;
    const bool active = device_state == S_ACTIVE && !is_paused;
    const unsigned rate = active ? S_PcmRate(&dma, stream_rate) : stream_rate;
    const bool silent = device_state == S_ACTIVE && !wanted && (is_paused || dma.state == S_BUFFERING);
    pthread_mutex_unlock(&sound_lock);

    size_t frames = ((size_t)additional + 3) / 4;
    if (rate != stream_rate) {
        /* The ring has finished the old-rate decay. SDL retains and
         * converts already queued samples at the rate they were added. */
        const SDL_AudioSpec spec = { .format = SDL_AUDIO_S16, .channels = 2, .freq = (int)rate };
        if (!SDL_SetAudioStreamFormat(stream, &spec, NULL)) return;
        frames = (size_t)(((uint64_t)frames * rate + stream_rate - 1) / stream_rate);
        stream_rate = rate;
    }
    frames += S_SDL_LOOKAHEAD_FRAMES;

    int16_t pcm[PULL_FRAMES * 2];
    while (frames) {
        const size_t count = frames < PULL_FRAMES ? frames : PULL_FRAMES;
        const size_t bytes = count * 2 * sizeof *pcm;
        if (active) {
            pthread_mutex_lock(&sound_lock);
            if (!paused) S_PaintPcm(&dma, pcm, count, stream_rate);
            else memset(pcm, 0, bytes);
            pthread_mutex_unlock(&sound_lock);
        } else {
            memset(pcm, 0, bytes);
        }
        if (!SDL_PutAudioStreamData(stream, pcm, (int)bytes)) break;
        frames -= count;
    }

    if (silent) {
        pthread_mutex_lock(&sound_lock);
        if (!wanted && ++silent_pulls == CLOSE_PULLS) pthread_cond_broadcast(&sound_changed);
        pthread_mutex_unlock(&sound_lock);
    }
}

static int SDLCALL device_worker(void *unused);

static void start_device(void)
{
    SDL_Thread *thread = SDL_CreateThread(device_worker, "snd-device", NULL);
    device_state = thread ? S_OPENING : S_FAILED;
    if (thread) SDL_DetachThread(thread);
}

static int SDLCALL device_worker(void *unused)
{
    (void)unused;
    pthread_mutex_lock(&sound_lock);
    stream_rate = dma.rate;
    pthread_mutex_unlock(&sound_lock);
    const SDL_AudioSpec spec = { .format = SDL_AUDIO_S16, .channels = 2, .freq = (int)stream_rate };
    mw_audio_name_hints();
    const bool initialized = SDL_InitSubSystem(SDL_INIT_AUDIO);
    if (!initialized) mw_audio_init_failed();
    SDL_AudioStream *stream = initialized
        ? SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, pull_audio, NULL) : NULL;
    const bool ready = stream && SDL_ResumeAudioStreamDevice(stream);

    pthread_mutex_lock(&sound_lock);
    if (ready && wanted) {
        bool stream_paused = false;
        device_state = S_ACTIVE;
        pthread_cond_broadcast(&sound_changed);
        while (wanted || (!stream_paused && silent_pulls < CLOSE_PULLS)) {
            if (paused != stream_paused) {
                const bool target = paused;
                pthread_mutex_unlock(&sound_lock);
                if (target) {
                    (void)SDL_PauseAudioStreamDevice(stream);
                    (void)SDL_ClearAudioStream(stream);
                } else {
                    (void)SDL_ClearAudioStream(stream);
                    (void)SDL_ResumeAudioStreamDevice(stream);
                }
                pthread_mutex_lock(&sound_lock);
                stream_paused = target;
                pthread_cond_broadcast(&sound_changed);
                if (!wanted && stream_paused) break;
                continue;
            }
            if (!wanted && stream_paused) break;
            pthread_cond_wait(&sound_changed, &sound_lock);
        }
    }
    device_state = S_CLOSING;
    pthread_mutex_unlock(&sound_lock);
    if (stream) SDL_DestroyAudioStream(stream);
    if (initialized) SDL_QuitSubSystem(SDL_INIT_AUDIO);

    pthread_mutex_lock(&sound_lock);
    device_state = S_CLOSED;
    if (wanted) {
        /* A reset followed by submission during teardown needs a fresh
         * device. The same failed open is never retried for each packet. */
        if (ready) start_device();
        else device_state = S_FAILED;
    }
    pthread_cond_broadcast(&sound_changed);
    pthread_mutex_unlock(&sound_lock);
    return 0;
}

void S_SubmitPcm(void *user, const int16_t *pcm, size_t frames, uint32_t rate)
{
    (void)user;
    if (!frames || rate < S_MIN_RATE || rate > S_MAX_RATE) return;
    pthread_mutex_lock(&sound_lock);
    if (device_state != S_FAILED && !paused) {
        if (!dma.clock_sync) S_EnableClockSync(&dma, n64c_audio_nominal_ratio());
        wanted = true;
        silent_pulls = 0;
        S_QueuePcm(&dma, pcm, frames, rate);
        if (device_state == S_CLOSED) start_device();
    }
    pthread_mutex_unlock(&sound_lock);
}

void S_SetPaused(int pause)
{
    const bool target = pause != 0;
    pthread_mutex_lock(&sound_lock);
    if (paused != target) {
        paused = target;
        S_ResetSoundBuffer(&dma);
        pthread_cond_broadcast(&sound_changed);
    }
    pthread_mutex_unlock(&sound_lock);
}

void S_Shutdown(void)
{
    pthread_mutex_lock(&sound_lock);
    wanted = false;
    S_ClearSoundBuffer(&dma);
    if (device_state == S_FAILED) device_state = S_CLOSED;
    pthread_cond_broadcast(&sound_changed);
    /* A driver may block during open. Its worker owns the eventual close. */
    while (device_state == S_ACTIVE || device_state == S_CLOSING)
        pthread_cond_wait(&sound_changed, &sound_lock);
    paused = false;
    pthread_mutex_unlock(&sound_lock);
}

#else

void S_SubmitPcm(void *user, const int16_t *pcm, size_t frames, uint32_t rate)
{
    (void)user;
    (void)pcm;
    (void)frames;
    (void)rate;
}

void S_SetPaused(int paused) { (void)paused; }

void S_Shutdown(void) {}

#endif
