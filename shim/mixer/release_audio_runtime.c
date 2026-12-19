/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "release_audio_rig.h"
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
#include "mixer_scheduler.h"
#include "mixout_sdl.h"
#include "release_audio_bank.h"
#include "release_audio_bridge.h"
#include "../audio/sample_clock.h"
#include "../audio/snd_dma.h"
#include "../../code/sys/audio_dsp.h"
#include <stdatomic.h>


#ifdef RAGE_NO_SDK_AUDIO
#include "audio_game_players.h"
#include "audio_game_heap.h"
#else
#include "LIBAUDIO/libaudio.h"
#endif

/* Guest clock audio step: one guest VI (1/60 guest second) per service call. The shared PCM ring derives
 * its latency budget from the VI rate and resamples from the guest clock (1000/1001) to the audio device. */
enum {
    RATE = 22050,
    BLOCK = 512,
    PLAYERS = 16,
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
#ifdef RAGE_NO_SDK_AUDIO
    bool started;
    bool synth_failed;
    bool device_unavailable;
    const char *warning;
#else
    MixerScheduler *scheduler;
    ALSynth *synth;
#endif
    bool prepared;
    bool output_stopped;    /* the output went before the platform did: no device is opened again until the close */
    bool sdl_audio_inited;
    MixoutSdl *device;
    int capturing;          /* the rig takes the engine's output in place of a device (release_audio_rig.h) */
    bool paused;            /* lifecycle background pause: audio stream paused and ring flushed */
    OSThread worker;
    OSMesgQueue queue;
    OSMesg message;
    S_SampleClock clock;    /* frames owed per simulation tick, exact for any tick ratio */
#ifdef RAGE_NO_SDK_AUDIO
    float *mix;             /* one tick's stereo frames, grown to what a tick owes and never cut short */
    size_t mix_frames;
#endif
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

#ifndef RAGE_NO_SDK_AUDIO
/* One voice that cannot start: it stays silent and the rest of the game's sound goes on. */
static void drop_voice(const char *reason, const void *what)
{
    audio.dropped++;
    fprintf(stderr, "release-audio: voice dropped (%s, %p), %u dropped so far\n", reason, what, audio.dropped);
}
#endif

#ifndef RAGE_NO_SDK_AUDIO
extern ALGlobals g_audioSynthGlobals;
extern void __real_Audiomgr_InitializeAudioWorker(ALSynConfig *, s32, void *);
extern void __real_alSynNew(ALSynth *, ALSynConfig *);
extern void __real_alSynDelete(ALSynth *);
extern void __real_alSynAddPlayer(ALSynth *, ALPlayer *);
extern s32 __real_alSynAllocVoice(ALSynth *, ALVoice *, ALVoiceConfig *);
extern void __real_alSynStartVoice(ALSynth *, ALVoice *, ALWaveTable *);
extern void __real_alSynStartVoiceParams(ALSynth *, ALVoice *, ALWaveTable *, f32, s16, ALPan, u8, ALMicroTime);
extern void __real_alSynStopVoice(ALSynth *, ALVoice *);
extern void __real_alSynFreeVoice(ALSynth *, ALVoice *);
extern void __real_alSynSetVol(ALSynth *, ALVoice *, s16, ALMicroTime);
extern void __real_alSynSetPitch(ALSynth *, ALVoice *, f32);
extern void __real_alSynSetPan(ALSynth *, ALVoice *, ALPan);
extern void __real_alSynSetFXMix(ALSynth *, ALVoice *, u8);
extern void __real_alSynSetPriority(ALSynth *, ALVoice *, s16);

#endif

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

/* The mixer blocks published so far, to a device, a capture or the silent sink: what the boot log's audio= counts, for the
 * native mixer makes no audio tasks of its own. */
static atomic_uint blocks_mixed;

unsigned release_audio_blocks_mixed(void)
{
    return atomic_load(&blocks_mixed);
}

/* The deterministic WAV capture (--harness-audio-wav): the mixer's output as the device would get it, written per
 * simulation tick with no device in the way. */
static struct {
    char path[1024];
    AudioWav file;
    bool open;
} wav_capture;

bool release_audio_capture_wav(const char *path)
{
    if (!path || !path[0] || strlen(path) >= sizeof wav_capture.path) return false;
    snprintf(wav_capture.path, sizeof wav_capture.path, "%s", path);
    return true;
}

static bool wav_publish(const float *pcm, size_t frames)
{
    for (size_t at = 0; at < frames;) {
        float block[BLOCK * 2];
        const size_t count = frames - at < BLOCK ? frames - at : BLOCK;
        for (size_t i = 0; i < count * 2; ++i) {
            if (!isfinite(pcm[at * 2 + i])) return false;
            block[i] = Audio_SoftLimit(pcm[at * 2 + i]);
        }
        if (!AudioWav_Write(&wav_capture.file, block, count)) return false;
        at += count;
    }
    return true;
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
#ifdef RAGE_NO_SDK_AUDIO
    return audio.prepared && audio.bank && !audio.capturing && !audio.synth_failed && !audio.output_stopped;
#else
    return audio.prepared && audio.bank && !audio.capturing && !audio.output_stopped;
#endif
}

static void output_opened_locked(void)
{
    /* A replacement stream must inherit the current lifecycle state. */
    if (audio.paused) (void)mixout_sdl_pause(audio.device, true);
#ifdef RAGE_NO_SDK_AUDIO
    audio.warning = NULL;
    audio.device_unavailable = false;
#endif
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
    } else if (audio.capturing) {
        n = snprintf(out, cap, "  Device: capture sink | %d Hz | stereo (2ch) | routing=direct | status=capturing\n",
                     RATE);
    } else {
        const char *status =
#ifdef RAGE_NO_SDK_AUDIO
            audio.warning ? "muted/unavailable (fallback silent)" :
#endif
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
    const int wav = wav_capture.path[0] != '\0';
    const int capture = wav || release_audio_rig_wanted();
    pthread_mutex_lock(&device_lock);
    if (audio.bank) {
        audio.prepared = true;
        if (capture) {
            if (wav) {
                wav_capture.open = AudioWav_Open(&wav_capture.file, wav_capture.path, RATE, 2);
                if (!wav_capture.open) {
                    fprintf(stderr, "release-audio: cannot write the WAV capture %s\n", wav_capture.path);
                    _Exit(78);
                }
                fprintf(stderr, "release-audio: capturing the mixer to %s (%d Hz, 16-bit stereo), no device\n",
                        wav_capture.path, RATE);
            }
            audio.capturing = wav || release_audio_rig_open(RATE) > 0;
            if (audio.capturing) {
                pthread_mutex_unlock(&device_lock);
                return;
            }
        } else {
            reset_pcm();
            if (!audio.sdl_audio_inited) audio.sdl_audio_inited = mixout_sdl_init();
            const MixoutConfig config = output_config();
            if (audio.sdl_audio_inited && mixout_sdl_open(&config, &audio.device) == MIXOUT_OK) {
                output_opened_locked();
                pthread_mutex_unlock(&device_lock);
                return;
            }
#ifdef RAGE_NO_SDK_AUDIO
            audio.warning = "No audio playback device was found. The game will start muted and enable sound "
                            "automatically when a device is connected or chosen in Sound Options.";
            audio.device_unavailable = true;
            pthread_mutex_unlock(&device_lock);
            return;
#endif
        }
    }
#ifdef RAGE_NO_SDK_AUDIO
    if (capture) {
        pthread_mutex_unlock(&device_lock);
        fprintf(stderr, "release-audio: bank or capture sink unavailable\n");
        _Exit(78);
    }
    audio.warning = "The sound bank could not be loaded. The game will continue silently.";
    audio.device_unavailable = false;
    pthread_mutex_unlock(&device_lock);
#else
    pthread_mutex_unlock(&device_lock);
    fprintf(stderr, "release-audio: bank or sink unavailable, using legacy audio\n");
    release_audio_close();
#endif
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

#ifdef RAGE_NO_SDK_AUDIO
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
#endif

void release_audio_register_control(const void *base, int size)
{
#ifdef RAGE_NO_SDK_AUDIO
    if (!audio.started) return;
#else
    if (!audio.synth) return;
#endif
    if (!base || size <= 0 || (size_t)size != audio.extent) {
        stop("the control mapping is %d bytes, the bank's is %zu", size, audio.extent);
        return;
    }
    audio.control = (uintptr_t)base;
#ifdef RAGE_NO_SDK_AUDIO
    if (!audio_game_players_control(audio.bank, base, audio.extent)) stop("the sound bank has no decoded tree");
#endif
}

#ifndef RAGE_NO_SDK_AUDIO
static void render(void *context, float *out, size_t frames)
{
    N64C_HOST_FPU_SCOPE();
    mixer_synth_render(context, out, frames);
}

#endif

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
    release_audio_rig_mixer(audio.mixer);
    audio.handles = mixer_handles_create(audio.mixer, voices, STEAL_HANDOFF_FRAMES, STEAL_FADE_FRAMES);
    if (!audio.handles) return "no memory for the voice table";
    /* Enhanced: a sound that just took a voice (a menu whoosh over music) is not the next one taken. */
    mixer_handles_age_stolen_slots(audio.handles, true);
#ifndef RAGE_NO_SDK_AUDIO
    audio.scheduler = mixer_scheduler_create(RATE, PLAYERS, render, audio.mixer);
    if (!audio.scheduler) return "no memory for the player scheduler";
#endif
    return NULL;
}

static void publish(const float *pcm, size_t frames)
{
    atomic_fetch_add(&blocks_mixed, 1u);
    if (audio.capturing) {
        const bool written = wav_capture.open ? wav_publish(pcm, frames) : release_audio_rig_write(pcm, frames);
        if (!written) stop("the capture file cannot be written or the mixer produced a non-finite sample");
        return;
    }
    pthread_mutex_lock(&device_lock);
    if (audio.device) {
        pthread_mutex_lock(&pcm_lock);
        if (!audio.paused) S_QueuePcm(&audio.pcm, pcm, frames, RATE);
        pthread_mutex_unlock(&pcm_lock);
    }
    pthread_mutex_unlock(&device_lock);
}

static void audio_worker(void *context)
{
    (void)context;
    for (;;) {
        OSMesg message;
        osRecvMesg(&audio.queue, &message, OS_MESG_BLOCK);
        size_t frames = message.data32;
#ifdef RAGE_NO_SDK_AUDIO
        if (audio.stopped[0]) continue;
        if (frames > audio.mix_frames) {
            float *grown = realloc(audio.mix, frames * 2 * sizeof *grown);
            if (!grown) {
                stop("no memory for %zu audio frames", frames);
                continue;
            }
            audio.mix = grown;
            audio.mix_frames = frames;
        }
        audio_game_players_step(audio.mix, frames);
        if (frames) publish(audio.mix, frames);
#else
        while (frames && audio.synth && !audio.stopped[0]) {
            size_t count = frames > BLOCK ? BLOCK : frames;
            float pcm[BLOCK * 2];
            switch (mixer_scheduler_pull(audio.scheduler, pcm, count)) {
            case MIXER_SCHEDULE_OK:
                break;
            case MIXER_SCHEDULE_INVALID: /* the scheduler disabled the player that asked for a negative delay, the rest play */
                fprintf(stderr, "release-audio: a player returned a negative delay and was disabled\n");
                break;
            case MIXER_SCHEDULE_STALLED:
                stop("the players call each other with no time between");
                break;
            }
            if (audio.stopped[0]) break;
            publish(pcm, count);
            frames -= count;
        }
#endif
    }
}

int release_audio_service(void)
{
    if (audio.stopped[0]) return 0;
    pthread_mutex_lock(&pcm_lock);
    const bool is_paused = audio.paused;
    pthread_mutex_unlock(&pcm_lock);
    if (is_paused) return 1;
#ifdef RAGE_NO_SDK_AUDIO
    if (!audio.started || !audio.control) return 1;
#else
    if (!audio.synth || !audio.control) return 1;
#endif
    /* Every service call advances audio by one simulation tick (sample_clock.h) regardless of whether output is
     * live SDL, capture, or silent; the ring resamples from the guest clock to the audio device clock. */
    const unsigned frames = (unsigned)S_SampleClockStep(&audio.clock, RATE, TICK_NUM, TICK_DEN);
    if (osSendMesg(&audio.queue, (OSMesg){.data32 = frames}, OS_MESG_NOBLOCK) != 0 && audio.capturing) {
        stop("the capture worker missed a simulation step");
        return 0;
    }
    return 1;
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
#ifndef RAGE_NO_SDK_AUDIO
    if (audio.scheduler) mixer_scheduler_destroy(audio.scheduler);
    audio.scheduler = NULL;
#endif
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
    pthread_mutex_lock(&device_lock);
    release_device_locked();
    if (audio.sdl_audio_inited) {
        mixout_sdl_quit();
        audio.sdl_audio_inited = false;
    }
    pthread_mutex_unlock(&device_lock);
    if (wav_capture.open) {
        wav_capture.open = false;
        if (!AudioWav_Close(&wav_capture.file)) {
            fprintf(stderr, "release-audio: WAV capture close failed\n");
            ok = 0;
        }
    } else if (audio.capturing && !release_audio_rig_close()) {
        fprintf(stderr, "release-audio: capture close failed\n");
        ok = 0;
    }
#ifdef RAGE_NO_SDK_AUDIO
    if (audio.started) audio_game_players_close();
    free(audio.mix);
    audio.mix = NULL;
    audio.mix_frames = 0;
#if __SIZEOF_POINTER__ > 4
    audio_game_heap_close(); /* the heap's objects outlive the players that name them, not the audio */
#endif
#endif
    release_synth();
    if (audio.bank) mixer_bank_free(audio.bank);
    pthread_mutex_lock(&device_lock);
    memset(&audio, 0, sizeof audio);
    pthread_mutex_unlock(&device_lock);
    return ok;
}

#ifdef RAGE_NO_SDK_AUDIO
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
        if (audio.capturing) {
            fprintf(stderr, "release-audio: native synth setup failed: %s\n", why);
            _Exit(78);
        }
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
    osCreateMesgQueue(&audio.queue, &audio.message, 1);
    osCreateThread(&audio.worker, 8, audio_worker, NULL, NULL, priority);
    osStartThread(&audio.worker);
    pthread_mutex_lock(&device_lock);
    const char *mode = audio.capturing ? "capture" : audio.device ? "SDL" : "silent";
    pthread_mutex_unlock(&device_lock);
    char rates[96];
    rates_text(rates, sizeof rates);
    fprintf(stderr, "release-audio: native stereo, %s (%s)\n", rates, mode);
}
#else
void __wrap_Audiomgr_InitializeAudioWorker(ALSynConfig *config, s32 priority, void *timing)
{
    const char *why = audio.bank ? setup(config->maxPVoices, config->fxType, config->params) : NULL;
    if (audio.bank && !why) {
        audio.synth = &g_audioSynthGlobals.drvr;
        config->outputRate = RATE;
        alInit(&g_audioSynthGlobals, config);
        osCreateMesgQueue(&audio.queue, &audio.message, 1);
        osCreateThread(&audio.worker, 8, audio_worker, NULL, NULL, priority);
        osStartThread(&audio.worker);
        char rates[96];
        rates_text(rates, sizeof rates);
        fprintf(stderr, "release-audio: native stereo, %s (%s)\n", rates, audio.capturing ? "capture" : "SDL");
        return;
    }
    if (audio.bank) {
        fprintf(stderr, "release-audio: synth setup failed (%s), using legacy audio\n", why);
        N64C_HOST_FPU_SCOPE();
        release_audio_close();
    }
    __real_Audiomgr_InitializeAudioWorker(config, priority, timing);
}

void __wrap_alSynNew(ALSynth *s, ALSynConfig *config)
{
    if (s != audio.synth) {
        __real_alSynNew(s, config);
        return;
    }
    memset(s, 0, sizeof *s);
    s->heap = config->heap;
    s->outputRate = RATE;
    s->numPVoices = config->maxPVoices;
}

void __wrap_alSynDelete(ALSynth *s)
{
    if (s != audio.synth) {
        __real_alSynDelete(s);
        return;
    }
    audio.control = 0;
    s->head = NULL;
    audio.synth = NULL;
}

static s32 player_call(void *context)
{
    ALPlayer *player = context;
    return player->handler(player);
}

void __wrap_alSynAddPlayer(ALSynth *s, ALPlayer *player)
{
    if (s != audio.synth) {
        __real_alSynAddPlayer(s, player);
        return;
    }
    if (!mixer_scheduler_add(audio.scheduler, player_call, player)) {
        stop("the player scheduler holds no more than %d players", PLAYERS);
        return;
    }
    player->samplesLeft = (s32)mixer_scheduler_now(audio.scheduler);
    player->next = s->head;
    s->head = player;
}

static MixerVoice *voice_for(ALVoice *voice)
{
    return mixer_handles_resolve(audio.handles, mixer_handles_lookup(audio.handles, voice));
}

s32 __wrap_alSynAllocVoice(ALSynth *s, ALVoice *v, ALVoiceConfig *config)
{
    if (s != audio.synth) return __real_alSynAllocVoice(s, v, config);
    MixerVoiceKey displaced;
    MixerVoiceKey key = mixer_handles_alloc(audio.handles, v, config->priority, &displaced);
    if (displaced.owner) ((ALVoice *)displaced.owner)->pvoice = NULL;
    v->priority = config->priority;
    v->fxBus = config->fxBus;
    v->unityPitch = config->unityPitch;
    v->table = NULL;
    v->pvoice = (struct PVoice_s *)mixer_handles_resolve(audio.handles, key);
    return key.generation != 0;
}

void __wrap_alSynFreeVoice(ALSynth *s, ALVoice *v)
{
    if (s != audio.synth) {
        __real_alSynFreeVoice(s, v);
        return;
    }
    mixer_handles_free(audio.handles, mixer_handles_lookup(audio.handles, v));
    v->pvoice = NULL;
}

static void start(ALVoice *v, ALWaveTable *table, f32 pitch, s16 volume, ALPan pan, u8 fx, ALMicroTime ramp)
{
    MixerVoice *voice = voice_for(v);
    if (!voice) return;
    const MixerWave *wave = release_audio_wave(audio.bank, audio.control, audio.extent, (uintptr_t)table);
    ReleaseAudioVoiceParams params;
    if (!wave) {
        drop_voice("unknown wave", table);
        return;
    }
    if (release_audio_voice_params(&params, v->unityPitch ? 1.0f : pitch, RATE, RATE, volume, pan, fx, ramp)
        && mixer_voice_start(voice, wave, params.pitch, params.gain, params.pan, params.wet,
                             (size_t)params.ramp_frames)) {
        mixer_voice_set_mix(voice, params.dry, params.wet);
        v->table = table;
    } else {
        drop_voice("invalid start parameters", table);
    }
}

void __wrap_alSynStartVoice(ALSynth *s, ALVoice *v, ALWaveTable *table)
{
    if (s != audio.synth) __real_alSynStartVoice(s, v, table);
    else start(v, table, 1.0f, 0, 64, 0, 0);
}

void __wrap_alSynStartVoiceParams(ALSynth *s, ALVoice *v, ALWaveTable *table, f32 pitch, s16 volume,
                                  ALPan pan, u8 fx, ALMicroTime ramp)
{
    if (s != audio.synth) __real_alSynStartVoiceParams(s, v, table, pitch, volume, pan, fx, ramp);
    else start(v, table, pitch, volume, pan, fx, ramp);
}

void __wrap_alSynStopVoice(ALSynth *s, ALVoice *v)
{
    if (s != audio.synth) __real_alSynStopVoice(s, v);
    else {
        MixerVoice *voice = voice_for(v);
        if (voice) mixer_voice_stop(voice);
    }
}

void __wrap_alSynSetVol(ALSynth *s, ALVoice *v, s16 vol, ALMicroTime ramp)
{
    if (s != audio.synth) {
        __real_alSynSetVol(s, v, vol, ramp);
        return;
    }
    MixerVoice *voice = voice_for(v);
    ReleaseAudioVoiceParams p;
    if (voice && release_audio_voice_params(&p, 1.0f, RATE, RATE, vol, 0, 0, ramp))
        mixer_voice_set_volume(voice, p.gain, (size_t)p.ramp_frames);
}

void __wrap_alSynSetPitch(ALSynth *s, ALVoice *v, f32 pitch)
{
    if (s != audio.synth) __real_alSynSetPitch(s, v, pitch);
    else if (!v->unityPitch) {
        MixerVoice *voice = voice_for(v);
        if (voice) mixer_voice_set_pitch(voice, pitch);
    }
}

void __wrap_alSynSetPan(ALSynth *s, ALVoice *v, ALPan pan)
{
    if (s != audio.synth) __real_alSynSetPan(s, v, pan);
    else {
        MixerVoice *voice = voice_for(v);
        if (voice) mixer_voice_set_pan(voice, pan);
    }
}

void __wrap_alSynSetFXMix(ALSynth *s, ALVoice *v, u8 fx)
{
    if (s != audio.synth) {
        __real_alSynSetFXMix(s, v, fx);
        return;
    }
    MixerVoice *voice = voice_for(v);
    ReleaseAudioVoiceParams p;
    if (voice && release_audio_voice_params(&p, 1.0f, RATE, RATE, 0, 0, fx, 0))
        mixer_voice_set_mix(voice, p.dry, p.wet);
}

void __wrap_alSynSetPriority(ALSynth *s, ALVoice *v, s16 priority)
{
    if (s != audio.synth) {
        __real_alSynSetPriority(s, v, priority);
        return;
    }
    v->priority = priority;
    mixer_handles_set_priority(audio.handles, mixer_handles_lookup(audio.handles, v), priority);
}

#endif
