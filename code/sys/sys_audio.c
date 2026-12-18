/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio_dsp.h"
#include "client/snd_public.h"
#include "sys_local.h"

/* The device opens on a helper thread: probing the audio drivers (dlopen of each backend, a connect to a sound
 * server) can be slow or hang where there is no sound server and no sound card. Sys_AudioOpen waits
 * OPEN_WAIT_MS; if no device is up by then, or none can be had, a silent pump thread runs the mixer at the same
 * rate in real time, so the mixer, its tap and the game's audio timing do not depend on a device. A device that
 * opens after the deadline is dropped. */
enum { OPEN_PENDING, OPEN_READY, OPEN_FAILED, OPEN_ABANDONED };
enum { OPEN_WAIT_MS = 1500, PUMP_FRAMES = 512 };

static SDL_AudioStream *audio;
static Sys_Mixer mix;
static void *mix_context;
static Sys_AudioTap tap;
static void *tap_context;
static SDL_Mutex *pump_lock; /* the silent pump's stand-in for the stream lock */
static SDL_Thread *pump;
static SDL_AtomicInt pump_run;

void Sys_AudioSetTap(Sys_AudioTap function, void *context) {
    tap = function;
    tap_context = context;
}
/* One block from the mixer to the device (or the silent pump): returns the bytes made. */
static int render(float *samples, size_t frames) {
    mix(mix_context, samples, frames);
    if (Sys_IfaceFault("audio"))
        for (size_t i = 0; i < frames * 2; ++i)
            samples[i] *= 0.5f;
    /* Soft knee near full scale, unity below it: the tap and the device get the same limited block. */
    Audio_SoftLimitBlock(samples, frames * 2);
    if (tap)
        tap(tap_context, samples, frames);
    return (int)(frames * 2 * sizeof(float));
}
static void audio_callback(void *userdata, SDL_AudioStream *stream, int additional, int total) {
    (void)userdata;
    (void)total;
    float samples[1024];
    while (additional > 0) {
        size_t frames = ((size_t)additional + 2 * sizeof(float) - 1) / (2 * sizeof(float));
        if (frames > PUMP_FRAMES)
            frames = PUMP_FRAMES;
        int bytes = render(samples, frames);
        if (!SDL_PutAudioStreamData(stream, samples, bytes))
            break;
        additional -= bytes;
    }
}

typedef struct {
    SDL_AtomicInt state;
    SDL_Semaphore *done;
    SDL_AudioStream *stream;
    AudioOpenInfo info; /* what the helper saw once the device was up, read by the caller before the job is freed */
    char error[160];
} OpenJob;

/* The playback device the launch asked for (MONKEYWARS_AUDIO_DEVICE), else the system default. */
static SDL_AudioDeviceID pick_device(AudioOpenInfo *info) {
    const char *wanted = Audio_EnvDevice();
    if (!wanted)
        return SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
    enum { LISTED_MAX = 64 };
    int count = 0;
    SDL_AudioDeviceID *ids = SDL_GetAudioPlaybackDevices(&count);
    const char *names[LISTED_MAX];
    int listed = 0;
    for (; ids && listed < count && listed < LISTED_MAX; ++listed)
        names[listed] = SDL_GetAudioDeviceName(ids[listed]);
    const int index = Audio_MatchDevice(names, listed, wanted);
    const SDL_AudioDeviceID chosen = index >= 0 ? ids[index] : SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
    SDL_free(ids);
    snprintf(info->requested, sizeof info->requested, "%.100s%s", wanted,
             index >= 0 ? "" : " (not found, default used)");
    return chosen;
}

/* What the stream opened as: the driver, the bound device and both formats (the stream's, and the hardware's behind it). */
static void describe_stream(SDL_AudioStream *s, const SDL_AudioSpec *wanted, AudioOpenInfo *info) {
    Audio_Copy(info->driver, sizeof info->driver, SDL_GetCurrentAudioDriver());
    const SDL_AudioDeviceID id = SDL_GetAudioStreamDevice(s);
    Audio_Copy(info->device, sizeof info->device, id ? SDL_GetAudioDeviceName(id) : NULL);
    info->stream_rate = wanted->freq;
    info->stream_channels = wanted->channels;
    Audio_Copy(info->stream_format, sizeof info->stream_format, SDL_GetAudioFormatName(wanted->format));
    SDL_AudioSpec hardware;
    if (id && SDL_GetAudioDeviceFormat(id, &hardware, NULL)) {
        info->device_rate = hardware.freq;
        info->device_channels = hardware.channels;
        Audio_Copy(info->device_format, sizeof info->device_format, SDL_GetAudioFormatName(hardware.format));
    }
}

static int open_worker(void *data) {
    OpenJob *job = data;
    const SDL_AudioSpec spec = {.format = SDL_AUDIO_F32, .channels = 2, .freq = S_SAMPLE_RATE};
    SDL_AudioStream *s = SDL_OpenAudioDeviceStream(pick_device(&job->info), &spec, audio_callback, NULL);
    if (s && !SDL_ResumeAudioStreamDevice(s)) {
        SDL_DestroyAudioStream(s);
        s = NULL;
    }
    if (s)
        describe_stream(s, &spec, &job->info);
    else
        snprintf(job->error, sizeof job->error, "%s", SDL_GetError());
    job->stream = s;
    int expected = OPEN_PENDING;
    if (!SDL_CompareAndSwapAtomicInt(&job->state, expected, s ? OPEN_READY : OPEN_FAILED)) {
        if (s)
            SDL_DestroyAudioStream(s); /* the caller gave up and runs the silent pump */
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        SDL_DestroySemaphore(job->done);
        SDL_free(job);
        return 0;
    }
    SDL_SignalSemaphore(job->done);
    return 0;
}
/* The device, or NULL after the deadline or a failed open. log is the line to write either way. */
static SDL_AudioStream *open_device(char *log, size_t capacity) {
    OpenJob *job = SDL_calloc(1, sizeof *job);
    if (!job) {
        (void)Audio_FormatFallback(log, capacity, false, OPEN_WAIT_MS, "out of memory");
        return NULL;
    }
    job->done = SDL_CreateSemaphore(0);
    SDL_Thread *thread = job->done ? SDL_CreateThread(open_worker, "audio-open", job) : NULL;
    if (!thread) {
        if (job->done)
            SDL_DestroySemaphore(job->done);
        SDL_free(job);
        (void)Audio_FormatFallback(log, capacity, false, OPEN_WAIT_MS, "the open thread did not start");
        return NULL;
    }
    SDL_DetachThread(thread);
    (void)SDL_WaitSemaphoreTimeout(job->done, OPEN_WAIT_MS);
    int expected = OPEN_PENDING;
    if (SDL_CompareAndSwapAtomicInt(&job->state, expected, OPEN_ABANDONED)) {
        (void)Audio_FormatFallback(log, capacity, true, OPEN_WAIT_MS, NULL);
        return NULL; /* the helper frees the job when it ends */
    }
    SDL_AudioStream *s = job->stream;
    if (s)
        (void)Audio_FormatOpen(log, capacity, &job->info);
    else
        (void)Audio_FormatFallback(log, capacity, false, OPEN_WAIT_MS, job->error);
    SDL_DestroySemaphore(job->done);
    SDL_free(job);
    return s;
}

static int pump_main(void *unused) {
    (void)unused;
    float samples[2 * PUMP_FRAMES];
    const Uint64 step = SDL_NS_PER_SECOND * PUMP_FRAMES / S_SAMPLE_RATE;
    Uint64 due = SDL_GetTicksNS();
    while (SDL_GetAtomicInt(&pump_run)) {
        due += step;
        SDL_LockMutex(pump_lock);
        if (mix)
            (void)render(samples, PUMP_FRAMES);
        SDL_UnlockMutex(pump_lock);
        const Uint64 now = SDL_GetTicksNS();
        if (due > now)
            SDL_DelayNS(due - now);
        else if (now - due > 250 * SDL_NS_PER_MS)
            due = now; /* stalled for a quarter second: do not burst to catch up */
    }
    return 0;
}
static bool pump_start(void) {
    pump_lock = SDL_CreateMutex();
    if (!pump_lock)
        return false;
    SDL_SetAtomicInt(&pump_run, 1);
    pump = SDL_CreateThread(pump_main, "audio-silent", NULL);
    if (!pump) {
        SDL_DestroyMutex(pump_lock);
        pump_lock = NULL;
        return false;
    }
    return true;
}

bool Sys_AudioOpen(Sys_Mixer mixer, void *context) {
    if (audio || pump || !mixer)
        return false;
    mix = mixer;
    mix_context = context;
    if (sys_headless)
        return true;
    char line[512];
    audio = open_device(line, sizeof line);
    fprintf(stderr, "%s\n", line);
    if (audio)
        return true;
    if (!pump_start()) {
        Sys_AudioClose();
        return false;
    }
    return true;
}
void Sys_AudioClose(void) {
    if (audio)
        SDL_DestroyAudioStream(audio);
    audio = NULL;
    if (pump) {
        SDL_SetAtomicInt(&pump_run, 0);
        SDL_WaitThread(pump, NULL);
        pump = NULL;
        SDL_DestroyMutex(pump_lock);
        pump_lock = NULL;
    }
    mix = NULL;
    mix_context = NULL;
}
void Sys_AudioLock(void) {
    if (audio)
        (void)SDL_LockAudioStream(audio);
    else if (pump_lock)
        SDL_LockMutex(pump_lock);
}
void Sys_AudioUnlock(void) {
    if (audio)
        (void)SDL_UnlockAudioStream(audio);
    else if (pump_lock)
        SDL_UnlockMutex(pump_lock);
}
