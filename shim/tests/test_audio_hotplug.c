/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Wrapped SDL3 audio hotplug, muted-start recovery, unplug fallback, and concurrency proof. */
#define _POSIX_C_SOURCE 200809L
#include "mixer/audio_game_players.h"
#include "mixer/mixout_sdl.h"
#include "mixer/release_audio_runtime.h"
#include "../../code/audio/snd_dma.h"
#include "../../code/debug/native_debug_switches.h"
#include "n64c_os.h"

#include <SDL3/SDL.h>
#include <assert.h>
#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The audio worker is a native task, which runs on a guest thread that gives up the CPU. This thread does nothing else: a
 * run of the idle loop wakes it, it blocks again at once, and the worker's step runs as it blocks. */
static OSThread pump_thread;
static OSMesgQueue pump_queue;
static OSMesg pump_slot[1];
static int pump_ready;
static void pump_main(void *arg)
{
    (void)arg;
    for (;;) {
        OSMesg message;
        osRecvMesg(&pump_queue, &message, OS_MESG_BLOCK);
    }
}
static void run_idle_with_pump(void)
{
    if (!pump_ready) {
        osCreateMesgQueue(&pump_queue, pump_slot, 1);
        osCreateThread(&pump_thread, 99, pump_main, NULL, NULL, 1);
        osStartThread(&pump_thread);
        pump_ready = 1;
    }
    (void)osSendMesg(&pump_queue, (OSMesg){.data32 = 0}, OS_MESG_NOBLOCK);
    n64c_run_idle();
}
#define n64c_run_idle() run_idle_with_pump()
#define n64c_shutdown() (pump_ready = 0, n64c_shutdown())

enum { RATE = 22050, BLOCK = 512, RAMP = RATE / S_RAMP_CUTOFF_HZ, FAKE_DEVICES_MAX = 16 };

typedef struct {
    SDL_AudioDeviceID id;
    char name[MIXOUT_DEVICE_NAME];
    int channels;
    bool open_fails;
} FakeDevice;

typedef struct FakeStream {
    SDL_AudioDeviceID requested_id;
    SDL_AudioDeviceID logical_id;
    SDL_AudioSpec spec;
    SDL_AudioStreamCallback callback;
    void *userdata;
    bool resumed;
    bool closing;
    int in_callback;
} FakeStream;

static pthread_mutex_t sdl_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t sdl_cond = PTHREAD_COND_INITIALIZER;

static int audio_subsys_refcount;
static int audio_init_calls;
static int audio_quit_calls;
static bool fail_audio_init;

static FakeDevice fake_devices[FAKE_DEVICES_MAX];
static int fake_device_count;
static SDL_AudioDeviceID fake_default_id;
static SDL_AudioDeviceID next_logical_id = 1000;

static FakeStream *active_stream;
static bool overlap_close;
static unsigned streams_opened;
static unsigned streams_destroyed;
static SDL_AudioDeviceID last_opened_id;
static int last_opened_channels;

/* Captured samples from __wrap_SDL_PutAudioStreamData for deterministic waveform assertions. */
static float captured[8192 * MIXOUT_CHANNELS_MAX];
static size_t captured_floats;
static bool record_samples;
static unsigned long long total_samples_checked;
static unsigned long long bad_samples;

static void reset_sdl_state(void)
{
    pthread_mutex_lock(&sdl_lock);
    audio_subsys_refcount = 0;
    audio_init_calls = 0;
    audio_quit_calls = 0;
    fail_audio_init = false;
    fake_device_count = 0;
    memset(fake_devices, 0, sizeof fake_devices);
    fake_default_id = 0;
    next_logical_id = 1000;
    active_stream = NULL;
    streams_opened = 0;
    streams_destroyed = 0;
    last_opened_id = 0;
    last_opened_channels = 0;
    captured_floats = 0;
    record_samples = false;
    total_samples_checked = 0;
    bad_samples = 0;
    pthread_mutex_unlock(&sdl_lock);
}

static void add_fake_device(SDL_AudioDeviceID id, const char *name, int channels, bool make_default)
{
    pthread_mutex_lock(&sdl_lock);
    assert(fake_device_count < FAKE_DEVICES_MAX);
    FakeDevice *d = &fake_devices[fake_device_count++];
    d->id = id;
    snprintf(d->name, sizeof d->name, "%s", name);
    d->channels = channels;
    d->open_fails = false;
    if (make_default) fake_default_id = id;
    pthread_mutex_unlock(&sdl_lock);
}

static void remove_fake_device(SDL_AudioDeviceID id, SDL_AudioDeviceID new_default)
{
    pthread_mutex_lock(&sdl_lock);
    int found = -1;
    for (int i = 0; i < fake_device_count; ++i) {
        if (fake_devices[i].id == id) {
            found = i;
            break;
        }
    }
    if (found >= 0) {
        for (int i = found; i + 1 < fake_device_count; ++i) fake_devices[i] = fake_devices[i + 1];
        fake_device_count--;
    }
    fake_default_id = new_default;
    pthread_mutex_unlock(&sdl_lock);
}

static const FakeDevice *find_fake_device_locked(SDL_AudioDeviceID id)
{
    const SDL_AudioDeviceID lookup = (id == SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK) ? fake_default_id : id;
    if (!lookup) return NULL;
    for (int i = 0; i < fake_device_count; ++i)
        if (fake_devices[i].id == lookup) return &fake_devices[i];
    return NULL;
}

extern bool __real_SDL_InitSubSystem(SDL_InitFlags flags);
extern void __real_SDL_QuitSubSystem(SDL_InitFlags flags);

bool SDLCALL __wrap_SDL_InitSubSystem(SDL_InitFlags flags)
{
    if (!(flags & SDL_INIT_AUDIO)) return __real_SDL_InitSubSystem(flags);
    pthread_mutex_lock(&sdl_lock);
    audio_init_calls++;
    if (fail_audio_init) {
        pthread_mutex_unlock(&sdl_lock);
        return false;
    }
    audio_subsys_refcount++;
    pthread_mutex_unlock(&sdl_lock);
    return true;
}

void SDLCALL __wrap_SDL_QuitSubSystem(SDL_InitFlags flags)
{
    if (!(flags & SDL_INIT_AUDIO)) {
        __real_SDL_QuitSubSystem(flags);
        return;
    }
    pthread_mutex_lock(&sdl_lock);
    audio_quit_calls++;
    assert(audio_subsys_refcount > 0);
    audio_subsys_refcount--;
    pthread_mutex_unlock(&sdl_lock);
}

SDL_AudioDeviceID *SDLCALL __wrap_SDL_GetAudioPlaybackDevices(int *count)
{
    pthread_mutex_lock(&sdl_lock);
    if (audio_subsys_refcount <= 0) {
        if (count) *count = 0;
        pthread_mutex_unlock(&sdl_lock);
        return NULL;
    }
    const int n = fake_device_count;
    SDL_AudioDeviceID *ids = SDL_malloc((size_t)(n + 1) * sizeof *ids);
    assert(ids);
    for (int i = 0; i < n; ++i) ids[i] = fake_devices[i].id;
    ids[n] = 0;
    if (count) *count = n;
    pthread_mutex_unlock(&sdl_lock);
    return ids;
}

const char *SDLCALL __wrap_SDL_GetAudioDeviceName(SDL_AudioDeviceID devid)
{
    static char copy[FAKE_DEVICES_MAX][MIXOUT_DEVICE_NAME];
    static int slot;
    pthread_mutex_lock(&sdl_lock);
    const FakeDevice *dev = find_fake_device_locked(devid);
    if (!dev) {
        pthread_mutex_unlock(&sdl_lock);
        return NULL;
    }
    char *out = copy[slot++ % FAKE_DEVICES_MAX];
    snprintf(out, MIXOUT_DEVICE_NAME, "%s", dev->name);
    pthread_mutex_unlock(&sdl_lock);
    return out;
}

bool SDLCALL __wrap_SDL_GetAudioDeviceFormat(SDL_AudioDeviceID devid, SDL_AudioSpec *spec, int *sample_frames)
{
    pthread_mutex_lock(&sdl_lock);
    const FakeDevice *dev = find_fake_device_locked(devid);
    if (!dev) {
        pthread_mutex_unlock(&sdl_lock);
        return false;
    }
    if (spec) {
        spec->format = SDL_AUDIO_F32;
        spec->channels = dev->channels;
        spec->freq = 48000;
    }
    if (sample_frames) *sample_frames = 512;
    pthread_mutex_unlock(&sdl_lock);
    return true;
}

SDL_AudioStream *SDLCALL __wrap_SDL_OpenAudioDeviceStream(SDL_AudioDeviceID devid, const SDL_AudioSpec *spec,
                                                          SDL_AudioStreamCallback callback, void *userdata)
{
    pthread_mutex_lock(&sdl_lock);
    if (audio_subsys_refcount <= 0 || !spec) {
        pthread_mutex_unlock(&sdl_lock);
        return NULL;
    }
    const FakeDevice *dev = find_fake_device_locked(devid);
    if (!dev || dev->open_fails) {
        pthread_mutex_unlock(&sdl_lock);
        return NULL;
    }
    FakeStream *s = calloc(1, sizeof *s);
    assert(s);
    s->requested_id = devid;
    s->logical_id = next_logical_id += 2; /* even logical id, mimicking SDL3 */
    s->spec = *spec;
    s->callback = callback;
    s->userdata = userdata;
    active_stream = s;
    streams_opened++;
    last_opened_id = devid;
    last_opened_channels = spec->channels;
    pthread_mutex_unlock(&sdl_lock);
    return (SDL_AudioStream *)s;
}

bool SDLCALL __wrap_SDL_ResumeAudioStreamDevice(SDL_AudioStream *stream)
{
    pthread_mutex_lock(&sdl_lock);
    FakeStream *s = (FakeStream *)stream;
    const bool ok = s && s == active_stream;
    if (ok) {
        s->resumed = true;
        pthread_cond_broadcast(&sdl_cond);
    }
    pthread_mutex_unlock(&sdl_lock);
    return ok;
}

SDL_AudioDeviceID SDLCALL __wrap_SDL_GetAudioStreamDevice(SDL_AudioStream *stream)
{
    pthread_mutex_lock(&sdl_lock);
    FakeStream *s = (FakeStream *)stream;
    const SDL_AudioDeviceID id = s ? s->logical_id : 0;
    pthread_mutex_unlock(&sdl_lock);
    return id;
}

bool SDLCALL __wrap_SDL_PutAudioStreamData(SDL_AudioStream *stream, const void *buf, int len)
{
    (void)stream;
    assert(buf && len >= 0 && (len % (int)sizeof(float)) == 0);
    const float *samples = buf;
    const size_t count = (size_t)len / sizeof(float);
    pthread_mutex_lock(&sdl_lock);
    for (size_t i = 0; i < count; ++i) {
        total_samples_checked++;
        if (!isfinite(samples[i]) || samples[i] < -1.0f || samples[i] > 1.0f) bad_samples++;
        if (record_samples && captured_floats < sizeof captured / sizeof captured[0])
            captured[captured_floats++] = samples[i];
    }
    pthread_mutex_unlock(&sdl_lock);
    return true;
}

void SDLCALL __wrap_SDL_DestroyAudioStream(SDL_AudioStream *stream)
{
    if (!stream) return;
    FakeStream *s = (FakeStream *)stream;
    pthread_mutex_lock(&sdl_lock);
    s->closing = true;
    pthread_cond_broadcast(&sdl_cond);
    /* Mimic SDL3 ClosePhysicalAudioDevice waiting for the audio callback thread to finish. */
    while (s->in_callback > 0) pthread_cond_wait(&sdl_cond, &sdl_lock);
    if (active_stream == s) active_stream = NULL;
    streams_destroyed++;
    pthread_mutex_unlock(&sdl_lock);
    free(s);
}

/* Drive one pull callback on the active stream synchronously, just like SDL's playback thread. */
static size_t pull_from_active_stream(size_t frames)
{
    pthread_mutex_lock(&sdl_lock);
    FakeStream *s = active_stream;
    if (!s || !s->resumed || s->closing) {
        pthread_mutex_unlock(&sdl_lock);
        return 0;
    }
    s->in_callback++;
    /* Keep this pull in flight until the switch starts closing its stream. */
    if (overlap_close) {
        pthread_cond_broadcast(&sdl_cond);
        while (!s->closing) pthread_cond_wait(&sdl_cond, &sdl_lock);
    }
    const int bytes = (int)(frames * (size_t)s->spec.channels * sizeof(float));
    SDL_AudioStreamCallback cb = s->callback;
    void *ud = s->userdata;
    const unsigned long long before = total_samples_checked;
    pthread_mutex_unlock(&sdl_lock);

    cb(ud, (SDL_AudioStream *)s, bytes, bytes);

    pthread_mutex_lock(&sdl_lock);
    const size_t produced = (size_t)(total_samples_checked - before);
    s->in_callback--;
    if (s->in_callback == 0) pthread_cond_broadcast(&sdl_cond);
    pthread_mutex_unlock(&sdl_lock);
    return produced;
}

/* ---- Minimal release-audio bank / player stand-ins ---- */
static struct MixerBank { int unused; } fake_bank;
static const int fake_control;
static float tone_l = 0.6f, tone_r = -0.4f;
static size_t last_step_frames;

const char *n64c_debug_env(NativeDebugSwitch option)
{
    (void)option;
    return NULL;
}

MixerBank *release_audio_load_cart(const char *path, uint32_t section_table, size_t *extent)
{
    (void)path;
    (void)section_table;
    *extent = sizeof fake_control;
    return &fake_bank;
}

MixerBank *release_audio_load_reader(ReleaseAudioRead read, void *context, size_t length, uint32_t section_table,
                                     size_t *extent)
{
    (void)read;
    (void)context;
    (void)length;
    return release_audio_load_cart("fixture", section_table, extent);
}

void mixer_bank_free(MixerBank *loaded)
{
    assert(loaded == &fake_bank);
}

void audio_game_players_init(MixerSynth *synth, MixerHandles *handles, unsigned rate)
{
    assert(synth && handles && rate == RATE);
}

bool audio_game_players_control(const MixerBank *loaded, const void *base, size_t size)
{
    assert(loaded == &fake_bank && base == &fake_control && size == sizeof fake_control);
    return true;
}

void audio_game_players_step(float *pcm, size_t frames)
{
    last_step_frames = frames;
    for (size_t i = 0; i < frames; ++i) {
        pcm[2 * i] = tone_l;
        pcm[2 * i + 1] = tone_r;
    }
}

void audio_game_players_close(void) {}
void audio_game_players_resume(void) {}
bool audio_game_players_blocked(void) { return false; }
void audio_game_heap_close(void) {}

static void boot_runtime(void)
{
    const N64cConfig config = {0};
    n64c_init(&config);
    release_audio_prepare("fixture", 0x28BB00);
    release_audio_start_worker(1, 0, NULL, 10);
    release_audio_register_control(&fake_control, sizeof fake_control);
    n64c_run_idle();
}

static void shutdown_runtime(void)
{
    n64c_shutdown();
    assert(release_audio_close());
    assert(streams_opened == streams_destroyed);
    assert(audio_subsys_refcount == 0);
}

static void tick_audio(void)
{
    assert(release_audio_service());
    n64c_run_idle();
}

static void prime_audio(void)
{
    for (unsigned i = 0; i < S_TARGET_VIS; ++i) {
        tick_audio();
        assert(last_step_frames == 367 || last_step_frames == 368);
    }
}

/* (a1) Launch with zero devices stays safely muted, keeps SDL_INIT_AUDIO alive, and auto-recovers on hotplug add
 * (even when WASAPI emits ADDED before default_playback_device_id has been updated). */
static void test_muted_launch_auto_recover(void)
{
    reset_sdl_state();
    assert(release_audio_output("auto", "stereo", "off"));
    boot_runtime();

    assert(active_stream == NULL);
    assert(audio_subsys_refcount == 1 && audio_init_calls == 1 && audio_quit_calls == 0); /* SDL_INIT_AUDIO stays alive while muted */
    assert(release_audio_warning() != NULL);
    assert(release_audio_warning_recoverable());

    /* Listing devices while muted must not tear down SDL_INIT_AUDIO. */
    char names[4][MIXOUT_DEVICE_NAME];
    assert(release_audio_devices(names, 4) == 0);
    assert(audio_subsys_refcount == 1);

    /* Simulation ticks silently at 60 Hz without errors. */
    tick_audio();
    assert(last_step_frames == 367);
    tick_audio();
    assert(last_step_frames == 368);

    /* Plug in a playback device BEFORE default_playback_device_id is set (WASAPI race). */
    add_fake_device(101, "USB Headset", 2, false);
    assert(release_audio_hotplug_added(101));
    assert(active_stream != NULL);
    assert(last_opened_id == 101 && last_opened_channels == 2);
    assert(release_audio_warning() == NULL);
    assert(!release_audio_warning_recoverable());

    /* Fresh audio ramps cleanly from 0.0f with no stale samples. */
    record_samples = true;
    captured_floats = 0;
    assert(pull_from_active_stream(16) > 0);
    for (size_t i = 0; i < 32; ++i) assert(captured[i] == 0.0f);

    prime_audio();
    captured_floats = 0;
    assert(pull_from_active_stream(256) >= 512);
    assert(fabsf(captured[0]) < 0.02f); /* ramps smoothly from silence */
    assert(fabsf(captured[RAMP * 2] - tone_l) < 0.001f);
    assert(fabsf(captured[RAMP * 2 + 1] - tone_r) < 0.001f);
    assert(bad_samples == 0);

    shutdown_runtime();
    assert(audio_init_calls == 1 && audio_quit_calls == 1);
}

/* (a2) Launch with zero devices, then recover via Sound Options selection (release_audio_output). */
static void test_muted_launch_menu_recover(void)
{
    reset_sdl_state();
    assert(release_audio_output("auto", "stereo", "off"));
    boot_runtime();

    assert(active_stream == NULL);
    assert(release_audio_warning() != NULL);
    assert(audio_subsys_refcount == 1);

    /* Choosing a device when still zero devices exist refuses cleanly without breaking state. */
    assert(!release_audio_output("Studio Speakers", "stereo", "off"));
    assert(active_stream == NULL);
    assert(release_audio_warning() != NULL);

    /* Device appears; player selects it in Sound Options before any hotplug handler runs. */
    add_fake_device(101, "Studio Speakers", 2, true);
    assert(release_audio_output("Studio Speakers", "stereo", "off"));
    assert(active_stream != NULL);
    assert(last_opened_id == 101 && last_opened_channels == 2);
    assert(release_audio_warning() == NULL);
    assert(!release_audio_warning_recoverable());

    prime_audio();
    record_samples = true;
    captured_floats = 0;
    assert(pull_from_active_stream(256) >= 512);
    assert(fabsf(captured[RAMP * 2] - tone_l) < 0.001f);
    assert(bad_samples == 0);

    shutdown_runtime();
}

/* (b1) Unplugging an explicitly chosen device falls back smoothly to system default, clears stale PCM,
 * ignores unrelated removals, and switches back when the chosen device is reconnected. */
static void test_explicit_unplug_fallback_and_reconnect(void)
{
    reset_sdl_state();
    add_fake_device(101, "Studio Speakers", 2, true);
    add_fake_device(102, "USB Headset", 2, false);
    add_fake_device(103, "HDMI Display", 2, false);
    assert(release_audio_output("USB Headset", "stereo", "off"));
    boot_runtime();

    assert(active_stream != NULL);
    assert(last_opened_id == 102);
    const SDL_AudioDeviceID headset_logical = active_stream->logical_id;

    /* Fill ring buffer with loud signal A so we can verify zero stale audio crosses the switch. */
    tone_l = 0.8f;
    tone_r = -0.8f;
    prime_audio();

    /* Unplugging an unrelated device does not disturb USB Headset. */
    remove_fake_device(103, 101);
    assert(!release_audio_hotplug_removed(103));
    assert(active_stream != NULL && active_stream->logical_id == headset_logical);

    /* Now unplug USB Headset: SDL3 sends REMOVED for logical stream ID and physical ID. */
    remove_fake_device(102, 101);
    assert(release_audio_hotplug_removed(headset_logical));
    assert(active_stream != NULL);
    assert(last_opened_id == SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK); /* smooth fallback to system default */
    assert(!release_audio_hotplug_removed(102)); /* second event for physical id is a clean no-op */

    /* Stale 0.8/-0.8 audio was flushed: immediate pull is pure silence, then fresh signal B ramps cleanly. */
    record_samples = true;
    captured_floats = 0;
    assert(pull_from_active_stream(16) > 0);
    for (size_t i = 0; i < 32; ++i) assert(captured[i] == 0.0f);

    tone_l = 0.25f;
    tone_r = -0.25f;
    prime_audio();
    captured_floats = 0;
    assert(pull_from_active_stream(256) >= 512);
    assert(fabsf(captured[0]) < 0.02f);
    assert(fabsf(captured[RAMP * 2] - 0.25f) < 0.001f);
    assert(fabsf(captured[RAMP * 2 + 1] + 0.25f) < 0.001f);

    /* Reconnect USB Headset (new physical id 104): runtime switches back to preferred device automatically. */
    add_fake_device(104, "USB Headset", 2, false);
    assert(release_audio_hotplug_added(104));
    assert(active_stream != NULL);
    assert(last_opened_id == 104);
    assert(bad_samples == 0);

    shutdown_runtime();
}

/* (b2) Unplugging the last remaining device enters clean silent mode and recovers smoothly when any device returns. */
static void test_unplug_all_silent_and_replug(void)
{
    reset_sdl_state();
    add_fake_device(101, "USB Headset", 2, true);
    assert(release_audio_output("USB Headset", "stereo", "off"));
    boot_runtime();

    assert(active_stream != NULL);
    const SDL_AudioDeviceID logical = active_stream->logical_id;
    tick_audio();

    /* Unplug the only playback device -> 0 devices remain -> silent mode, SDL_INIT_AUDIO stays alive. */
    remove_fake_device(101, 0);
    assert(release_audio_hotplug_removed(logical));
    assert(active_stream == NULL);
    assert(audio_subsys_refcount == 1);

    /* Worker keeps ticking cleanly at 60 Hz while silent. */
    tick_audio();
    assert(last_step_frames == 367 || last_step_frames == 368);

    /* Plug a different device in -> auto-recovers onto system default! */
    add_fake_device(105, "Desktop Speakers", 2, true);
    assert(release_audio_hotplug_added(105));
    assert(active_stream != NULL);
    assert(last_opened_id == SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK);
    assert(release_audio_warning() == NULL);

    shutdown_runtime();
}

/* (b3) AUTO mode preserves SDL3 WASAPI default device migration when only a physical device ID is removed,
 * while still recovering cleanly if the stream's own logical device ID is ever removed. */
static void test_auto_default_migration_semantics(void)
{
    reset_sdl_state();
    add_fake_device(101, "Speakers", 2, true);
    add_fake_device(102, "Headphones", 2, false);
    assert(release_audio_output("auto", "auto", "off"));
    boot_runtime();

    assert(active_stream != NULL);
    assert(last_opened_id == SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK);
    const SDL_AudioDeviceID logical = active_stream->logical_id;
    const unsigned opens_before = streams_opened;

    /* On Windows WASAPI, removing the physical default device while opened_as_default emits REMOVED(101) only
     * so SDL3 migrates logical stream to Headphones without reopening. */
    remove_fake_device(101, 102);
    assert(!release_audio_hotplug_removed(101));
    assert(streams_opened == opens_before);
    assert(active_stream != NULL && active_stream->logical_id == logical);

    /* If a backend ever disconnects the logical stream itself, runtime cleanly reopens onto the new default. */
    assert(release_audio_hotplug_removed(logical));
    assert(streams_opened == opens_before + 1);
    assert(active_stream != NULL && active_stream->logical_id != logical);
    assert(last_opened_id == SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK);

    shutdown_runtime();
}

/* Each switch must drain a pull before destroying its stream. */
enum { STRESS_SWITCHES = 60 };

static void *stress_audio_thread(void *arg)
{
    (void)arg;
    for (int i = 0; i < STRESS_SWITCHES; ++i) {
        pthread_mutex_lock(&sdl_lock);
        while (!active_stream || !active_stream->resumed || active_stream->closing)
            pthread_cond_wait(&sdl_cond, &sdl_lock);
        pthread_mutex_unlock(&sdl_lock);
        assert(pull_from_active_stream(256) > 0);
    }
    return NULL;
}

static void test_concurrent_hotplug_and_switch(void)
{
    reset_sdl_state();
    add_fake_device(201, "Speakers", 6, true);
    add_fake_device(202, "Headset", 2, false);
    assert(release_audio_output("auto", "auto", "off"));
    boot_runtime();

    tone_l = 0.5f;
    tone_r = -0.35f;
    record_samples = false;
    overlap_close = true;

    pthread_t thread;
    assert(pthread_create(&thread, NULL, stress_audio_thread, NULL) == 0);

    for (int i = 0; i < STRESS_SWITCHES; ++i) {
        pthread_mutex_lock(&sdl_lock);
        assert(active_stream && active_stream->resumed);
        while (!active_stream->in_callback) pthread_cond_wait(&sdl_cond, &sdl_lock);
        const SDL_AudioDeviceID lid = active_stream->logical_id;
        pthread_mutex_unlock(&sdl_lock);
        tick_audio();
        switch (i % 6) {
        case 0:
            assert(release_audio_output("Headset", "stereo", "hrtf"));
            break;
        case 1: {
            remove_fake_device(202, 201);
            assert(release_audio_hotplug_removed(lid));
            break;
        }
        case 2:
            add_fake_device(202, "Headset", 2, false);
            assert(release_audio_hotplug_added(202));
            break;
        case 3:
            assert(release_audio_output("Speakers", "5.1", "surround"));
            break;
        case 4: {
            remove_fake_device(201, 0);
            remove_fake_device(202, 0);
            assert(release_audio_hotplug_removed(lid));
            tick_audio(); /* tick while 0 devices */
            add_fake_device(201, "Speakers", 6, true);
            add_fake_device(202, "Headset", 2, false);
            assert(release_audio_hotplug_added(201));
            break;
        }
        case 5:
            assert(release_audio_output("auto", "auto", "off"));
            break;
        }
    }

    assert(pthread_join(thread, NULL) == 0);
    overlap_close = false;
    assert(total_samples_checked > 0);
    assert(bad_samples == 0);
    shutdown_runtime();
}

/* The output is closed before the platform ends, as the game's exit does: the stream is destroyed while SDL still owns the
 * device, no device opens again from a hotplug, and the final close destroys nothing a second time. */
static void test_stop_output_before_platform(void)
{
    reset_sdl_state();
    add_fake_device(201, "Speakers", 2, true);
    assert(release_audio_output("auto", "stereo", "off"));
    boot_runtime();
    assert(active_stream != NULL && streams_opened == 1 && streams_destroyed == 0);

    release_audio_stop_output();
    assert(active_stream == NULL && streams_destroyed == 1);
    assert(audio_subsys_refcount == 0);

    add_fake_device(202, "USB Headset", 2, false);
    assert(!release_audio_hotplug_added(202));
    assert(streams_opened == 1 && active_stream == NULL);

    release_audio_stop_output(); /* a second stop frees nothing again */
    assert(streams_destroyed == 1 && audio_subsys_refcount == 0);
    shutdown_runtime();
    assert(streams_destroyed == 1);
}

int main(void)
{
    test_stop_output_before_platform();
    test_muted_launch_auto_recover();
    test_muted_launch_menu_recover();
    test_explicit_unplug_fallback_and_reconnect();
    test_unplug_all_silent_and_replug();
    test_auto_default_migration_semantics();
    test_concurrent_hotplug_and_switch();
    puts("audio_hotplug ok");
    return 0;
}
