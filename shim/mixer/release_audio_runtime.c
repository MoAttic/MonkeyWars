/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "release_audio_runtime.h"

#include <math.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "n64c_os.h"
#include "../boot/pacing.h"
#include "../core/n64c_host_fpu.h"
#include "mixer_handles.h"
#include "mixout_sdl.h"
#include "release_audio_bank.h"
#include "release_audio_bridge.h"
#include "../../code/audio/sample_clock.h"
#include "../../code/audio/tick_debt.h"
#include "audio/s_thread.h"
#include "qcommon/com_threads.h"
#include "../../code/audio/snd_dma.h"
#include "../../code/sys/audio_dsp.h"
#include <stdatomic.h>


#include "audio_game_players.h"
#include "audio_game_heap.h"

/* Guest clock audio step: one guest VI (1/60 guest second) per service call. The shared PCM ring derives
 * its latency budget from the VI rate and resamples from the guest clock (1000/1001) to the audio device. */
enum {
    RATE = 22050,
    /* The tick rate the audio follows, a ratio. The cartridge loop still ticks once a guest VI (60/1). A loop on the
     * native simulation tick passes its own ratio here and nothing else in the audio changes. */
    TICK_NUM = N64C_GUEST_VI_HZ,
    TICK_DEN = 1
};
/* Strict lock order: device_lock before pcm_lock. pull_pcm only takes pcm_lock and mixout_sdl_* never runs while
 * pcm_lock is held, preventing any deadlock with SDL's audio thread teardown. */
static pthread_mutex_t device_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t pcm_lock = PTHREAD_MUTEX_INITIALIZER;
static struct {
    MixerBank *bank;
    size_t extent;
    uintptr_t control;
    MixerSynth *mixer;
    MixerHandles *handles;
    bool started;
    bool synth_failed;
    bool device_unavailable;
    const char *warning;
    bool prepared;
    bool output_stopped;    /* the output went before the platform did: no device is opened again until the close */
    bool sdl_audio_inited;
    MixoutSdl *device;
    bool paused;            /* lifecycle background pause: audio stream paused and ring flushed */
    OSThread worker;
    OSMesgQueue queue;
    OSMesg message;
    S_TickDebt debt;        /* frames owed per simulation tick, exact for any tick ratio, and for dropped ticks */
    float *mix;             /* one tick's stereo frames, grown to what a tick owes and never cut short */
    size_t mix_frames;
    unsigned dropped;       /* voices the engine could not start, each named in the log */
    char stopped[192];      /* why the engine cannot go on, empty while it can */
    S_PcmRing pcm;
} audio;

/* The engine cannot go on: the reason is kept and logged once, the next service ends the run by it. */
static void stop(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void stop(const char *fmt, ...)
{
    if (audio.stopped[0]) return;
    va_list args;
    va_start(args, fmt);
    vsnprintf(audio.stopped, sizeof audio.stopped, fmt, args);
    va_end(args);
    fprintf(stderr, "release-audio: stopped: %s\n", audio.stopped);
}



static void pull_pcm(void *context, float *out, size_t frames)
{
    pthread_mutex_lock(&pcm_lock);
    if (audio.paused) memset(out, 0, frames * 2 * sizeof *out);
    else S_PaintPcm(context, out, frames, RATE);
    pthread_mutex_unlock(&pcm_lock);
}

/* s_device, s_channels and s_spatial as the host last said them. Before the first call the game plays on the system
 * default in stereo, as it always has. */
static struct {
    char device[MIXOUT_DEVICE_NAME];
    MixoutLayout layout;
    MixoutSpatial spatial;
} output = {.device = "auto", .layout = MIXOUT_STEREO, .spatial = MIXOUT_SPATIAL_OFF};

/* The mixer blocks published so far, to a device or the silent sink: what the boot log's audio= counts, for the
 * native mixer makes no audio tasks of its own. */
static atomic_uint blocks_mixed;

unsigned release_audio_blocks_mixed(void)
{
    return atomic_load(&blocks_mixed);
}

unsigned long long release_audio_underruns(void)
{
    pthread_mutex_lock(&pcm_lock);
    const unsigned long long count = audio.pcm.underruns;
    pthread_mutex_unlock(&pcm_lock);
    return count;
}

static void reset_pcm_locked(void)
{
    audio.pcm.format = S_PCM_F32;
    audio.pcm.rate = 0;
    S_EnableClockSync(&audio.pcm, n64c_audio_nominal_ratio());
    S_ResetSoundBuffer(&audio.pcm);
}

static void reset_pcm(void)
{
    pthread_mutex_lock(&pcm_lock);
    reset_pcm_locked();
    pthread_mutex_unlock(&pcm_lock);
}

static bool can_open_output_locked(void)
{
    return audio.prepared && audio.bank && !audio.synth_failed && !audio.output_stopped;
}

static void output_opened_locked(void)
{
    /* A replacement stream must inherit the current lifecycle state. */
    if (audio.paused) (void)mixout_sdl_pause(audio.device, true);
    audio.warning = NULL;
    audio.device_unavailable = false;
}

static bool wants_explicit_device(const char *name)
{
    return name && name[0] && mixout_pick_device(&name, 1, name) == 0;
}

static MixoutConfig output_config(void)
{
    return (MixoutConfig){.layout = MIXOUT_STEREO, .rate = RATE, .pull = pull_pcm, .context = &audio.pcm,
                          .device = output.device, .output = output.layout, .spatial = output.spatial};
}

bool release_audio_output(const char *device, const char *layout, const char *spatial)
{
    char next_device[MIXOUT_DEVICE_NAME];
    snprintf(next_device, sizeof next_device, "%s", device && device[0] ? device : "auto");
    const MixoutLayout next_layout = mixout_layout_parse(layout);
    const MixoutSpatial next_spatial = mixout_spatial_parse(spatial);
    pthread_mutex_lock(&device_lock);
    if (!can_open_output_locked()) {
        snprintf(output.device, sizeof output.device, "%s", next_device);
        output.layout = next_layout;
        output.spatial = next_spatial;
        pthread_mutex_unlock(&device_lock);
        return true;
    }
    reset_pcm();
    const MixoutConfig config = {.layout = MIXOUT_STEREO, .rate = RATE, .pull = pull_pcm, .context = &audio.pcm,
                                 .device = next_device, .output = next_layout, .spatial = next_spatial};
    if (!audio.device) {
        if (!audio.sdl_audio_inited) audio.sdl_audio_inited = mixout_sdl_init();
        if (!audio.sdl_audio_inited || mixout_sdl_open(&config, &audio.device) != MIXOUT_OK) {
            fprintf(stderr, "release-audio: the audio output could not be opened, staying muted\n");
            pthread_mutex_unlock(&device_lock);
            return false;
        }
        snprintf(output.device, sizeof output.device, "%s", next_device);
        output.layout = next_layout;
        output.spatial = next_spatial;
        output_opened_locked();
        fprintf(stderr, "release-audio: audio output activated (%s)\n", output.device);
        pthread_mutex_unlock(&device_lock);
        return true;
    }
    if (mixout_sdl_reopen(&audio.device, &config) != MIXOUT_OK) {
        fprintf(stderr, "release-audio: the audio output change was refused, the previous output goes on\n");
        pthread_mutex_unlock(&device_lock);
        return false;
    }
    snprintf(output.device, sizeof output.device, "%s", next_device);
    output.layout = next_layout;
    output.spatial = next_spatial;
    output_opened_locked();
    pthread_mutex_unlock(&device_lock);
    return true;
}

bool release_audio_hotplug_added(uint32_t device_id)
{
    (void)device_id;
    pthread_mutex_lock(&device_lock);
    if (!can_open_output_locked()) {
        pthread_mutex_unlock(&device_lock);
        return false;
    }
    if (!audio.device) {
        reset_pcm();
        if (!audio.sdl_audio_inited) audio.sdl_audio_inited = mixout_sdl_init();
        const MixoutConfig config = output_config();
        if (audio.sdl_audio_inited && mixout_sdl_open(&config, &audio.device) == MIXOUT_OK) {
            output_opened_locked();
            fprintf(stderr, "release-audio: playback device connected, audio resumed (%s)\n", output.device);
            pthread_mutex_unlock(&device_lock);
            return true;
        }
        pthread_mutex_unlock(&device_lock);
        return false;
    }
    if (!mixout_sdl_is_explicit(audio.device) && wants_explicit_device(output.device) &&
        mixout_sdl_has_device(output.device)) {
        reset_pcm();
        const MixoutConfig config = output_config();
        if (mixout_sdl_reopen(&audio.device, &config) == MIXOUT_OK) {
            output_opened_locked();
            fprintf(stderr, "release-audio: preferred playback device reconnected (%s)\n", output.device);
            pthread_mutex_unlock(&device_lock);
            return true;
        }
    }
    pthread_mutex_unlock(&device_lock);
    return false;
}

bool release_audio_hotplug_removed(uint32_t device_id)
{
    pthread_mutex_lock(&device_lock);
    if (!can_open_output_locked() || !audio.device || !mixout_sdl_owns_device(audio.device, device_id)) {
        pthread_mutex_unlock(&device_lock);
        return false;
    }
    mixout_sdl_close(audio.device);
    audio.device = NULL;
    reset_pcm();
    const MixoutConfig config = output_config();
    if (audio.sdl_audio_inited && mixout_sdl_open(&config, &audio.device) == MIXOUT_OK) {
        output_opened_locked();
        fprintf(stderr, "release-audio: playback device removed, switched to fallback output\n");
    } else {
        fprintf(stderr, "release-audio: playback device removed, continuing silently until a device connects\n");
    }
    pthread_mutex_unlock(&device_lock);
    return true;
}

size_t release_audio_devices(char (*names)[MIXOUT_DEVICE_NAME], size_t capacity)
{
    MixoutDeviceList list;
    pthread_mutex_lock(&device_lock);
    if (!audio.sdl_audio_inited) audio.sdl_audio_inited = mixout_sdl_init();
    const MixoutResult result = audio.sdl_audio_inited ? mixout_sdl_devices(&list) : MIXOUT_DEVICE_ERROR;
    pthread_mutex_unlock(&device_lock);
    if (result != MIXOUT_OK) return 0;
    size_t count = 0;
    for (; count < (size_t)list.count && count < capacity; ++count)
        snprintf(names[count], MIXOUT_DEVICE_NAME, "%s", list.name[count]);
    return count;
}

static const char *audio_layout_label(MixoutLayout layout)
{
    switch (layout) {
    case MIXOUT_MONO: return "mono";
    case MIXOUT_STEREO: return "stereo";
    case MIXOUT_5_1: return "5.1";
    case MIXOUT_7_1: return "7.1";
    default: return "auto";
    }
}

size_t release_audio_format_status(char *out, size_t cap)
{
    if (!out || cap == 0) return 0;
    out[0] = '\0';
    pthread_mutex_lock(&device_lock);
    int n = 0;
    if (audio.device) {
        MixoutSdlInfo info;
        if (mixout_sdl_info(audio.device, &info)) {
            const char *routing = info.binaural ? "hrtf (binaural)"
                                : info.spatial == MIXOUT_SPATIAL_SURROUND ? "surround"
                                : "direct";
            const char *status = info.paused ? "muted/paused"
                               : info.fallback ? "fallback (default stereo)"
                               : "active";
            char rates[96];
            (void)Audio_FormatRates(rates, sizeof rates, info.sample_rate, info.device_rate);
            n = snprintf(out, cap, "  Device: %s (%s) | %s | %s (%dch) | routing=%s | status=%s\n",
                         info.device_name, info.driver[0] ? info.driver : "no driver", rates,
                         audio_layout_label(info.layout), info.channels, routing, status);
        }
    } else {
        const char *status =
            audio.warning ? "muted/unavailable (fallback silent)" :
            "not opened";
        n = snprintf(out, cap, "  Device: %s | %d Hz | %s | status=%s\n",
                     output.device[0] ? output.device : "auto", RATE,
                     audio_layout_label(output.layout), status);
    }
    pthread_mutex_unlock(&device_lock);
    return n > 0 ? ((size_t)n < cap ? (size_t)n : cap - 1) : 0;
}

/* "mixer 22050 Hz, device 44100 Hz (resampled)": the rates of the stream that is live now, for the log. */
static void rates_text(char *out, size_t cap)
{
    int device_rate = 0;
    pthread_mutex_lock(&device_lock);
    MixoutSdlInfo info;
    if (audio.device && mixout_sdl_info(audio.device, &info)) device_rate = info.device_rate;
    pthread_mutex_unlock(&device_lock);
    (void)Audio_FormatRates(out, cap, RATE, device_rate);
}

static void prepare_output(void)
{
    pthread_mutex_lock(&device_lock);
    if (audio.bank) {
        audio.prepared = true;
        reset_pcm();
        if (!audio.sdl_audio_inited) audio.sdl_audio_inited = mixout_sdl_init();
        const MixoutConfig config = output_config();
        if (audio.sdl_audio_inited && mixout_sdl_open(&config, &audio.device) == MIXOUT_OK) {
            output_opened_locked();
            pthread_mutex_unlock(&device_lock);
            return;
        }
        audio.warning = "No audio playback device was found. The game will start muted and enable sound "
                        "automatically when a device is connected or chosen in Sound Options.";
        audio.device_unavailable = true;
        pthread_mutex_unlock(&device_lock);
        return;
    }
    audio.warning = "The sound bank could not be loaded. The game will continue silently.";
    audio.device_unavailable = false;
    pthread_mutex_unlock(&device_lock);
}

void release_audio_prepare(const char *cart, uint32_t section_table)
{
    audio.bank = release_audio_load_cart(cart, section_table, &audio.extent);
    prepare_output();
}

void release_audio_prepare_reader(ReleaseAudioRead read, void *context, size_t length, uint32_t section_table)
{
    audio.bank = release_audio_load_reader(read, context, length, section_table, &audio.extent);
    prepare_output();
}

const char *release_audio_warning(void)
{
    pthread_mutex_lock(&device_lock);
    const char *warning = audio.warning;
    pthread_mutex_unlock(&device_lock);
    return warning;
}

bool release_audio_warning_recoverable(void)
{
    pthread_mutex_lock(&device_lock);
    const bool recoverable = audio.warning != NULL && audio.device_unavailable;
    pthread_mutex_unlock(&device_lock);
    return recoverable;
}

void release_audio_register_control(const void *base, int size)
{
    if (!audio.started) return;
    if (!base || size <= 0 || (size_t)size != audio.extent) {
        stop("the control mapping is %d bytes, the bank's is %zu", size, audio.extent);
        return;
    }
    audio.control = (uintptr_t)base;
    if (!audio_game_players_control(audio.bank, base, audio.extent)) stop("the sound bank has no decoded tree");
}


/* The effect types of libultra's alFxNew (drvrnew.c): 0 is none, 6 reads the block the game gives, and 1 to 5 are the
 * library's own tables, which the game's data holds and the native synth is not given. */
enum { FX_NONE = 0, FX_CUSTOM = 6 };

/* A voice taken over by another keeps sounding for the hand-off and fades out over the fade, counted in output frames
 * (alSynAllocVoice, synaddplayer.c: pvoice->offset = 512, its fade offset - 64). The synth runs at the output rate, so
 * the numbers are the library's own. */
enum { STEAL_HANDOFF_FRAMES = 512, STEAL_FADE_FRAMES = STEAL_HANDOFF_FRAMES - 64 };

/* NULL when the synth is made, else why not (the buffer holds the reason until the next call). */
static const char *setup(int physical_voices, unsigned effect_type, const int32_t *p)
{
    static char why[192];
    if (physical_voices <= 0) {
        snprintf(why, sizeof why, "%d physical voices", physical_voices);
        return why;
    }
    MixerReverb *effect = NULL;
    switch (effect_type) {
    case FX_NONE:
        break;
    case FX_CUSTOM:
        effect = mixer_reverb_from_block(p, why, sizeof why);
        if (!effect) return why;
        break;
    default:
        snprintf(why, sizeof why, "effect type %u is a library preset the native synth is not given the table of", effect_type);
        return why;
    }
    const size_t voices = (size_t)physical_voices;
    audio.mixer = mixer_synth_create(voices, 0, 0);
    if (!audio.mixer) {
        mixer_reverb_destroy(effect);
        return "no memory for the mixer";
    }
    if (effect) mixer_synth_use_sections(audio.mixer, effect);
    audio.handles = mixer_handles_create(audio.mixer, voices, STEAL_HANDOFF_FRAMES, STEAL_FADE_FRAMES);
    if (!audio.handles) return "no memory for the voice table";
    /* Enhanced: a sound that just took a voice (a menu whoosh over music) is not the next one taken. */
    mixer_handles_age_stolen_slots(audio.handles, true);
    return NULL;
}

/* Hands mixed frames to the PCM ring the device reads, under the device and ring locks. */
static void queue_pcm(const float *pcm, size_t frames)
{
    pthread_mutex_lock(&device_lock);
    if (audio.device) {
        pthread_mutex_lock(&pcm_lock);
        if (!audio.paused) S_QueuePcm(&audio.pcm, pcm, frames, RATE);
        pthread_mutex_unlock(&pcm_lock);
    }
    pthread_mutex_unlock(&device_lock);
}

/* The OS audio thread (s_threaded 1, audio/s_thread.h). The audio worker posts each mixed block as lock-free records
 * and goes back to the guest at once. The thread gathers the records and, once a period, takes the device and ring
 * locks and queues what it gathered, so the guest's audio task never waits on the device callback's lock. The records
 * arrive in post order, so the stream is the same frames in the same order as the inline path. */
enum {
    PUBLISH_PCM = 1,
    PUBLISH_FRAMES = S_COMMAND_PAYLOAD / (2 * sizeof(float)), /* stereo frames one record carries */
    PUBLISH_RECORDS = 8192,                                    /* about two seconds at the mixer rate */
    PUBLISH_PERIOD_NS = 4000000,                               /* a quarter of a tick: the added latency is at most this */
    PUBLISH_STAGE_FRAMES = RATE / 10
};
static S_Thread *publisher;
static float publish_stage[PUBLISH_STAGE_FRAMES * 2]; /* audio thread only */
static size_t publish_staged;
static atomic_ulong publish_dropped;

static void publisher_flush(void *context, uint64_t period)
{
    (void)context;
    (void)period;
    if (!publish_staged) return;
    queue_pcm(publish_stage, publish_staged);
    publish_staged = 0;
}

static void publisher_apply(void *context, const S_Command *command)
{
    if (command->kind != PUBLISH_PCM) return;
    const size_t frames = command->size / (2 * sizeof(float));
    if (publish_staged + frames > PUBLISH_STAGE_FRAMES) publisher_flush(context, 0);
    memcpy(publish_stage + publish_staged * 2, command->payload, frames * 2 * sizeof(float));
    publish_staged += frames;
}

static void publisher_start(void)
{
    if (publisher || !Com_ThreadsSettings().audio_threaded) return;
    const S_ThreadConfig config = {publisher_apply, publisher_flush, NULL, PUBLISH_PERIOD_NS, PUBLISH_RECORDS, true};
    publisher = S_ThreadStart(&config);
    fprintf(stderr, "release-audio: %s\n", publisher ? "publishing on the OS audio thread" :
            "the OS audio thread did not start, publishing on the audio task");
}

/* Stops the thread after it took every posted record. Nothing is posted meanwhile: the audio task runs no more. */
static void publisher_stop(void)
{
    S_ThreadStop(publisher);
    publisher = NULL;
    publish_staged = 0;
    const unsigned long dropped = atomic_exchange(&publish_dropped, 0);
    if (dropped) fprintf(stderr, "release-audio: %lu frames found the OS audio thread's ring full\n", dropped);
}

static void publish(const float *pcm, size_t frames)
{
    atomic_fetch_add(&blocks_mixed, 1u);
    if (!publisher) {
        queue_pcm(pcm, frames);
        return;
    }
    for (size_t at = 0; at < frames; at += PUBLISH_FRAMES) {
        const size_t count = frames - at < PUBLISH_FRAMES ? frames - at : PUBLISH_FRAMES;
        if (!S_ThreadPostData(publisher, PUBLISH_PCM, 0, pcm + at * 2, count * 2 * sizeof(float)))
            atomic_fetch_add(&publish_dropped, count);
    }
}

/* One block request of the audio worker, run as a native task step: the worker's whole body was to wait for a frame count,
 * mix that many frames and publish them, so it needs no thread and no stack of its own. */
static void audio_worker_step(void *message, unsigned guest_word, void *context)
{
    (void)guest_word;
    (void)context;
    size_t frames = (uint32_t)(uintptr_t)message;
    if (audio.stopped[0]) return;
    if (frames == AUDIO_PLAYERS_RESUME) { /* the pager mapped a page this worker asked for */
        audio_game_players_step(NULL, frames);
        return;
    }
    if (audio_game_players_blocked()) { /* the game's audio update waits for a page: the frames are owed to a later tick */
        S_TickDebtUnsent(&audio.debt, frames);
        return;
    }
    if (frames > audio.mix_frames) {
        float *grown = realloc(audio.mix, frames * 2 * sizeof *grown);
        if (!grown) {
            stop("no memory for %zu audio frames", frames);
            return;
        }
        audio.mix = grown;
        audio.mix_frames = frames;
    }
    audio_game_players_step(audio.mix, frames);
    if (frames) publish(audio.mix, frames);
}

int release_audio_service(void)
{
    if (audio.stopped[0]) return 0;
    pthread_mutex_lock(&pcm_lock);
    const bool is_paused = audio.paused;
    pthread_mutex_unlock(&pcm_lock);
    if (is_paused) return 1;
    if (!audio.started || !audio.control) return 1;
    /* Every service call advances audio by one simulation tick (sample_clock.h) regardless of whether output is
     * live SDL or silent; the ring resamples from the guest clock to the audio device clock. */
    /* A tick the slow render made the loop drop is still owed its frames (tick_debt.h), and a block the one slot queue
     * could not take rides the next, so the stream keeps the wall rate. */
    const uint64_t frames = S_TickDebtTake(&audio.debt, RATE, TICK_NUM, TICK_DEN);
    if (osSendMesg(&audio.queue, (OSMesg){.data32 = (uint32_t)frames}, OS_MESG_NOBLOCK) != 0)
        S_TickDebtUnsent(&audio.debt, frames);
    return 1;
}

void release_audio_owe_ns(uint64_t ns, uint32_t tick_num, uint32_t tick_den)
{
    S_TickDebtOweNs(&audio.debt, ns, tick_num, tick_den);
}

void release_audio_pause(int paused)
{
    const bool target = paused != 0;
    pthread_mutex_lock(&device_lock);
    pthread_mutex_lock(&pcm_lock);
    const bool changed = audio.paused != target;
    audio.paused = target;
    if (changed) S_ResetSoundBuffer(&audio.pcm);
    MixoutSdl *device = audio.device;
    pthread_mutex_unlock(&pcm_lock);
    if (changed && device) (void)mixout_sdl_pause(device, target);
    pthread_mutex_unlock(&device_lock);
}

int release_audio_paused(void)
{
    pthread_mutex_lock(&pcm_lock);
    const int is_paused = audio.paused ? 1 : 0;
    pthread_mutex_unlock(&pcm_lock);
    return is_paused;
}

/* Each resource is released once, where it is still held, and its handle is emptied: what a refused setup released is
 * not released again by the close. Caller holds device_lock. */
static void release_device_locked(void)
{
    if (!audio.device) return;
    mixout_sdl_close(audio.device);
    audio.device = NULL;
    reset_pcm();
}

static void release_synth(void)
{
    if (audio.handles) mixer_handles_destroy(audio.handles);
    audio.handles = NULL;
    if (audio.mixer) mixer_synth_destroy(audio.mixer);
    audio.mixer = NULL;
}

void release_audio_stop_output(void)
{
    pthread_mutex_lock(&device_lock);
    audio.output_stopped = true;
    release_device_locked();
    if (audio.sdl_audio_inited) {
        mixout_sdl_quit();
        audio.sdl_audio_inited = false;
    }
    pthread_mutex_unlock(&device_lock);
}

int release_audio_close(void)
{
    int ok = !audio.stopped[0];
    publisher_stop();
    pthread_mutex_lock(&device_lock);
    release_device_locked();
    if (audio.sdl_audio_inited) {
        mixout_sdl_quit();
        audio.sdl_audio_inited = false;
    }
    pthread_mutex_unlock(&device_lock);
    if (audio.started) audio_game_players_close();
    free(audio.mix);
    audio.mix = NULL;
    audio.mix_frames = 0;
#if __SIZEOF_POINTER__ > 4
    audio_game_heap_close(); /* the heap's objects outlive the players that name them, not the audio */
#endif
    release_synth();
    if (audio.bank) mixer_bank_free(audio.bank);
    pthread_mutex_lock(&device_lock);
    memset(&audio, 0, sizeof audio);
    pthread_mutex_unlock(&device_lock);
    return ok;
}

void release_audio_start_worker(int physical_voices, unsigned effect_type, const int32_t *params, int priority)
{
    if (!audio.bank) return;
    const char *why;
    {
        N64C_HOST_FPU_SCOPE();
        why = setup(physical_voices, effect_type, params);
        if (!why) audio_game_players_init(audio.mixer, audio.handles, RATE);
    }
    if (why) {
        static char warning[320];
        snprintf(warning, sizeof warning, "The audio mixer could not be initialized (%s). The game will continue silently.", why);
        release_synth(); /* what this call acquired, and the device that can no longer be played; the close frees the rest */
        pthread_mutex_lock(&device_lock);
        audio.synth_failed = true;
        audio.device_unavailable = false;
        release_device_locked();
        audio.warning = warning;
        pthread_mutex_unlock(&device_lock);
        fprintf(stderr, "release-audio: %s\n", warning);
        return;
    }
    audio.started = true;
    publisher_start();
    osCreateMesgQueue(&audio.queue, &audio.message, 1);
    Sys_TaskCreate(&audio.worker, 8, priority, &audio.queue, audio_worker_step, NULL);
    osStartThread(&audio.worker);
    pthread_mutex_lock(&device_lock);
    const char *mode = audio.device ? "SDL" : "silent";
    pthread_mutex_unlock(&device_lock);
    char rates[96];
    rates_text(rates, sizeof rates);
    fprintf(stderr, "release-audio: native stereo, %s (%s)\n", rates, mode);
}
