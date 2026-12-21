/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_game_players.h"
#include "audio/s_out_sdl.h"
#include "audio/s_audio_runtime.h"
#include "../../code/audio/snd_dma.h"
#include "../../code/debug/dbg_switches.h"
#include "n64c_os.h"
#include "qcommon/com_threads.h"
#include "sys/sys_thread.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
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
static void shutdown_with_pump(void)
{
    pump_ready = 0;
    n64c_shutdown();
}

enum { RATE = 22050, BLOCK = 512, RAMP = RATE / S_RAMP_CUTOFF_HZ };
static const float tone[2] = {0.75f, -0.5f};
static const float silence[2];
static size_t rendered, last_rendered;
static bool varying;
static MixoutConfig output;
static struct MixoutSdl { int unused; } device;
static struct MixerBank { int unused; } bank;
static const int control;
static unsigned device_opens, device_closes, device_reopens, device_pauses, device_resumes, bank_loads, bank_frees; /* every acquire is matched by one release */
static unsigned audio_inits, audio_quits;
static bool fail_next_open, fail_next_reopen, device_paused;
static bool mock_explicit;
static uint32_t mock_owned_id;
static char output_device[MIXOUT_DEVICE_NAME];
static MixoutDeviceList mock_devices;

bool S_OutSdlInit(void)
{
    audio_inits++;
    return true;
}

void S_OutSdlQuit(void)
{
    audio_quits++;
}

bool S_OutSdlHasDevice(const char *name)
{
    if (!name || !name[0]) return false;
    for (int i = 0; i < mock_devices.count; ++i)
        if (!strcmp(mock_devices.name[i], name)) return true;
    return false;
}

bool S_OutSdlIsExplicit(const MixoutSdl *out)
{
    return out == &device && mock_explicit;
}

bool S_OutSdlOwnsDevice(const MixoutSdl *out, uint32_t device_id)
{
    return out == &device && device_id != 0 && device_id == mock_owned_id;
}

MixoutResult S_OutSdlOpen(const MixoutConfig *config, MixoutSdl **out)
{
    assert(config->layout == MIXOUT_STEREO && config->rate == RATE);
    if (fail_next_open) {
        fail_next_open = false;
        *out = NULL;
        return MIXOUT_DEVICE_ERROR;
    }
    output = *config;
    snprintf(output_device, sizeof output_device, "%s", config->device ? config->device : "");
    output.device = output_device;
    mock_explicit = config->device && config->device[0] && strcmp(config->device, "auto") != 0 &&
                    S_OutSdlHasDevice(config->device);
    mock_owned_id = 42;
    device_opens++;
    *out = &device;
    return MIXOUT_OK;
}

void S_OutSdlClose(MixoutSdl *out)
{
    assert(out == &device); /* only an open device is closed */
    device_closes++;
    device_paused = false;
    output = (MixoutConfig){0};
    output_device[0] = '\0';
    mock_explicit = false;
    mock_owned_id = 0;
}

bool S_OutSdlPause(MixoutSdl *out, bool paused)
{
    assert(out == &device);
    if (device_paused == paused) return true;
    device_paused = paused;
    if (paused) device_pauses++;
    else device_resumes++;
    return true;
}

MixoutResult S_OutSdlReopen(MixoutSdl **out, const MixoutConfig *config)
{
    if (!out || !config) return MIXOUT_INVALID;
    device_reopens++;
    if (fail_next_reopen) {
        fail_next_reopen = false;
        return MIXOUT_DEVICE_ERROR;
    }
    if (*out) {
        S_OutSdlClose(*out);
        *out = NULL;
    }
    return S_OutSdlOpen(config, out);
}

MixoutResult S_OutSdlDevices(MixoutDeviceList *list)
{
    if (!list) return MIXOUT_INVALID;
    *list = mock_devices;
    return MIXOUT_OK;
}

bool S_OutSdlInfo(const MixoutSdl *out, MixoutSdlInfo *info)
{
    if (!out || !info) return false;
    memset(info, 0, sizeof *info);
    snprintf(info->device_name, sizeof info->device_name, "%s", output_device[0] ? output_device : "mock");
    info->sample_rate = output.rate ? output.rate : 22050;
    info->channels = 2;
    info->layout = output.output;
    info->spatial = output.spatial;
    info->paused = device_paused;
    return true;
}

MixerBank *S_AudioLoadCart(const char *path, uint32_t section_table, size_t *extent)
{
    assert(!strcmp(path, "audio fixture") && section_table == 0x28BB00);
    *extent = sizeof control;
    bank_loads++;
    return &bank;
}

MixerBank *S_AudioLoadReader(ReleaseAudioRead read, void *context, size_t length,
                                     uint32_t section_table, size_t *extent)
{
    (void)read;
    (void)context;
    (void)length;
    return S_AudioLoadCart("audio fixture", section_table, extent);
}

void S_BankFree(MixerBank *loaded)
{
    assert(loaded == &bank); /* only a held bank is freed */
    bank_frees++;
}

void S_GamePlayersInit(MixerSynth *synth, MixerHandles *handles, unsigned rate)
{
    assert(synth && handles && rate == RATE);
}

bool S_GamePlayersControl(const MixerBank *loaded, const void *base, size_t size)
{
    assert(loaded == &bank && base == &control && size == sizeof control);
    return true;
}

static void pcm_frame(size_t frame, float *out)
{
    out[0] = varying ? (float)(frame % 4 + 1) / 8 : tone[0];
    out[1] = varying ? -(float)(frame % 8 + 1) / 16 : tone[1];
}

void S_GamePlayersStep(float *pcm, size_t frames)
{
    last_rendered = frames;
    for (size_t i = 0; i < frames; ++i) pcm_frame(rendered + i, pcm + 2 * i);
    rendered += frames;
}

void S_GamePlayersClose(void) {}
bool S_GamePlayersBlocked(void) { return false; }
void S_GameHeapClose(void) {}

static void start_effect(unsigned type, const int32_t *effect)
{
    const N64cConfig config = {0};
    n64c_init(&config);
    S_AudioPrepare("audio fixture", 0x28BB00);
    S_AudioStartWorker(1, type, effect, 10);
}

static void start(void)
{
    int32_t effect[2 + 6 * 8] = {6, 4800};
    /* Each section needs an output delay greater than its input delay. */
    for (size_t i = 0; i < 6; ++i) effect[2 + i * 8 + 1] = 1;
    start_effect(6, effect);
    assert(!S_AudioWarning());
    S_AudioRegisterControl(&control, sizeof control);
    run_idle_with_pump();
    rendered = last_rendered = 0;
}

static void service(size_t frames)
{
    assert(S_AudioService());
    run_idle_with_pump();
    assert(last_rendered == frames);
}

static void expect_released(void)
{
    assert(device_opens == device_closes && bank_loads == bank_frees);
}

static void finish(void)
{
    shutdown_with_pump();
    assert(S_AudioClose());
    expect_released();
}

static void expect_constant(const float *samples, size_t count, const float frame[2])
{
    for (size_t i = 0; i < count; ++i) assert(!memcmp(samples + 2 * i, frame, sizeof tone));
}

static void expect_ramp(const float *samples, size_t count, const float from[2], const float to[2], size_t offset)
{
    for (size_t ch = 0; ch < 2; ++ch) {
        const float delta = (to[ch] - from[ch]) / RAMP;
        float previous = from[ch] + offset * delta;
        for (size_t i = 0; i < count; ++i) {
            const float sample = samples[2 * i + ch];
            assert(fabsf((sample - previous) - delta) < 0.000001f);
            previous = sample;
        }
    }
}

static void service_guest_vi(void)
{
    assert(S_AudioService());
    run_idle_with_pump();
    assert(last_rendered == 367 || last_rendered == 368);
}

static void prime_guest_vis(void)
{
    size_t queued = 0;
    for (unsigned i = 0; i < S_TARGET_VIS; ++i) {
        service_guest_vi();
        queued += last_rendered;
    }
    assert(queued >= S_TargetFrames(RATE));
}

static void test_playback(void)
{
    float pcm[(BLOCK + 17) * 2];
    start();
    output.pull(output.context, pcm, 8);
    expect_constant(pcm, 8, silence);

    /* Four guest VIs (367, 368, 367, 368 = 1470 frames) prime the derived 4-VI target budget. */
    service(367);
    service(368);
    service(367);
    service(368);
    output.pull(output.context, pcm, BLOCK);
    expect_ramp(pcm, RAMP, silence, tone, 0);
    expect_constant(pcm + RAMP * 2, BLOCK - RAMP, tone);
    service(367);

    /* A loading stall leaves the callback running while the mixer stops: drains remaining audio, then fades cleanly. The
     * device running dry is counted, and the count is what the boot log reports. */
    const unsigned long long underruns_before = S_AudioUnderruns();
    size_t drained = 0;
    bool saw_silence = false;
    while (drained < 4096) {
        output.pull(output.context, pcm, BLOCK);
        drained += BLOCK;
        bool all_zero = true;
        for (size_t i = 0; i < BLOCK * 2; ++i) {
            assert(isfinite(pcm[i]) && pcm[i] >= -1.0f && pcm[i] <= 1.0f);
            if (pcm[i] != 0.0f) all_zero = false;
        }
        if (all_zero) {
            saw_silence = true;
            break;
        }
    }
    assert(saw_silence);
    assert(S_AudioUnderruns() > underruns_before);
    output.pull(output.context, pcm, BLOCK);
    expect_constant(pcm, BLOCK, silence);

    /* Resume from stall: three guest VIs prime again and ramp smoothly from silence. */
    prime_guest_vis();
    output.pull(output.context, pcm, 13);
    expect_ramp(pcm, 13, silence, tone, 0);
    output.pull(output.context, pcm, BLOCK);
    expect_ramp(pcm, RAMP - 13, silence, tone, 13);
    expect_constant(pcm + (RAMP - 13) * 2, BLOCK - (RAMP - 13), tone);

    /* Steady-state guest VI stepping (60 Hz paced at 59.94 Hz): 300 VIs with continuous pulls stay clean. */
    for (unsigned v = 0; v < 300; ++v) {
        service_guest_vi();
        output.pull(output.context, pcm, 368);
        expect_constant(pcm, 368, tone);
    }
    finish();

    start();
    output.pull(output.context, pcm, BLOCK);
    expect_constant(pcm, BLOCK, silence);
    finish();
}

/* The effect block is read as libultra's alFxNew reads it: any section count is played, no effect is a valid setup, and a
 * block the native effect cannot play is refused with the reason in the player's warning. */
static void test_effects(void)
{
    int32_t one[2 + 8] = {1, 64, 0, 9, 8192, -8192, 4096, 0, 0, 16384};
    start_effect(6, one);
    assert(!S_AudioWarning());
    finish();

    start_effect(0, NULL);
    assert(!S_AudioWarning());
    finish();

    int32_t chorus[2 + 8] = {1, 64, 0, 9, 8192, 0, 4096, 380, 500, 0};
    start_effect(6, chorus);
    assert(S_AudioWarning() && strstr(S_AudioWarning(), "section 0 is a chorus"));
    shutdown_with_pump();
    assert(device_opens == device_closes); /* the refused setup holds no device */
    assert(S_AudioClose() && !S_AudioWarning());
    expect_released();

    start_effect(3, NULL);
    assert(S_AudioWarning() && strstr(S_AudioWarning(), "effect type 3"));
    shutdown_with_pump();
    assert(device_opens == device_closes); /* the refused setup holds no device */
    assert(S_AudioClose() && !S_AudioWarning());
    expect_released();

    int32_t empty[2] = {0, 64};
    start_effect(6, empty);
    assert(S_AudioWarning() && strstr(S_AudioWarning(), "0 sections"));
    shutdown_with_pump();
    assert(device_opens == device_closes); /* the refused setup holds no device */
    assert(S_AudioClose() && !S_AudioWarning());
    expect_released();
}

/* A mapping that does not match the bank cannot be played: the run stops by that reason, not by a silent flag. */
static void test_stop(void)
{
    start();
    assert(S_AudioService());
    S_AudioRegisterControl(&control, sizeof control + 1);
    assert(!S_AudioService());
    shutdown_with_pump();
    assert(!S_AudioClose());
    expect_released();
}

/* Output device, speaker layout and spatial mode persist before open, reopen live after open, and keep prior state on refusal. */
static void test_output_control(void)
{
    mock_devices = (MixoutDeviceList){.count = 2};
    snprintf(mock_devices.name[0], sizeof mock_devices.name[0], "Studio Speakers");
    snprintf(mock_devices.name[1], sizeof mock_devices.name[1], "USB Headset");
    char names[4][MIXOUT_DEVICE_NAME];
    assert(S_AudioDevices(names, 4) == 2 && !strcmp(names[0], "Studio Speakers") &&
           !strcmp(names[1], "USB Headset"));

    assert(S_AudioOutput("USB Headset", "5.1", "surround"));
    const unsigned reopens_before = device_reopens;
    start();
    assert(device_reopens == reopens_before);
    char status[256];
    const size_t status_len = S_AudioFormatStatus(status, sizeof status);
    assert(status_len > 0 && status_len == strlen(status));
    assert(strstr(status, "USB Headset") && strstr(status, "routing=surround"));
    assert(!strcmp(output_device, "USB Headset") && output.output == MIXOUT_5_1 &&
           output.spatial == MIXOUT_SPATIAL_SURROUND);

    assert(S_AudioOutput("Studio Speakers", "7.1", "hrtf"));
    assert(device_reopens == reopens_before + 1);
    assert(!strcmp(output_device, "Studio Speakers") && output.output == MIXOUT_7_1 &&
           output.spatial == MIXOUT_SPATIAL_HRTF);

    fail_next_reopen = true;
    assert(!S_AudioOutput("Broken Output", "mono", "off"));
    assert(!strcmp(output_device, "Studio Speakers") && output.output == MIXOUT_7_1 &&
           output.spatial == MIXOUT_SPATIAL_HRTF);

    assert(S_AudioOutput("auto", "stereo", "off"));
    finish();
    assert(audio_inits == audio_quits);
    mock_devices = (MixoutDeviceList){0};
}

/* Muted launch keeps audio initialized, recovers on Sound Options selection or hotplug add, and resets stale PCM. */
static void test_muted_recovery_and_hotplug(void)
{
    float pcm[BLOCK * 2];
    const N64cConfig config = {0};

    /* 1. Launch with open failure -> muted -> Sound Options selection opens device and clears warning. */
    fail_next_open = true;
    n64c_init(&config);
    S_AudioPrepare("audio fixture", 0x28BB00);
    S_AudioStartWorker(1, 0, NULL, 10);
    S_AudioRegisterControl(&control, sizeof control);
    run_idle_with_pump();
    assert(S_AudioWarning() != NULL && S_AudioWarningRecoverable());
    assert(audio_inits > audio_quits); /* SDL audio subsystem stays alive while muted */

    mock_devices = (MixoutDeviceList){.count = 1};
    snprintf(mock_devices.name[0], sizeof mock_devices.name[0], "USB Headset");
    assert(S_AudioOutput("USB Headset", "stereo", "off"));
    assert(!S_AudioWarning() && !S_AudioWarningRecoverable());
    assert(!strcmp(output_device, "USB Headset"));
    prime_guest_vis();
    output.pull(output.context, pcm, BLOCK);
    expect_ramp(pcm, RAMP, silence, tone, 0);

    /* 2. Active device removed -> falls back cleanly with zero stale PCM, then reconnect restores preferred device. */
    mock_devices.count = 0;
    S_AudioPause(1);
    assert(S_AudioHotplugRemoved(42));
    assert(device_paused);
    S_AudioPause(0);
    assert(!mock_explicit);
    output.pull(output.context, pcm, 8);
    expect_constant(pcm, 8, silence); /* stale PCM flushed on switch */

    mock_devices.count = 1;
    snprintf(mock_devices.name[0], sizeof mock_devices.name[0], "USB Headset");
    assert(S_AudioHotplugAdded(99));
    assert(mock_explicit);

    assert(S_AudioOutput("auto", "stereo", "off"));
    finish();
    assert(audio_inits == audio_quits);
    mock_devices = (MixoutDeviceList){0};
}

static void test_lifecycle_pause(void)
{
    float pcm[BLOCK * 2];
    device_pauses = device_resumes = 0;
    start();
    varying = false;
    prime_guest_vis();
    output.pull(output.context, pcm, BLOCK);
    expect_constant(pcm + RAMP * 2, BLOCK - RAMP, tone);

    for (unsigned cycle = 1; cycle <= 3; ++cycle) {
        S_AudioPause(1);
        assert(S_AudioPaused() == 1 && device_paused && device_pauses == cycle);
        char status[256];
        assert(S_AudioFormatStatus(status, sizeof status) > 0);
        assert(strstr(status, "status=muted/paused"));
        /* Idempotent duplicate pause does not double-pause the device. */
        S_AudioPause(1);
        assert(device_pauses == cycle);
        /* Servicing while paused does not advance the audio worker. */
        const size_t before_rendered = rendered;
        assert(S_AudioService());
        run_idle_with_pump();
        assert(rendered == before_rendered);
        /* Any callback pull during pause outputs clean silence. */
        output.pull(output.context, pcm, BLOCK);
        expect_constant(pcm, BLOCK, silence);

        S_AudioPause(0);
        assert(S_AudioPaused() == 0 && !device_paused && device_resumes == cycle);
        /* Buffer was flushed so resume ramps smoothly from silence once primed by guest VIs. */
        prime_guest_vis();
        output.pull(output.context, pcm, BLOCK);
        expect_ramp(pcm, RAMP, silence, tone, 0);
        expect_constant(pcm + RAMP * 2, BLOCK - RAMP, tone);
    }
    finish();
}

/* s_threaded 1: the blocks reach the ring through the OS audio thread, a period later, as the same frames in order. */
static void test_threaded_publish(void)
{
    const Com_ThreadingSettings threaded = {0, false, true};
    assert(Com_ThreadsStart(&threaded));
    float pcm[BLOCK * 2];
    start();
    service(367);
    service(368);
    service(367);
    service(368);
    /* The thread queues what it gathered every 4 ms: wait well past a period. */
    const uint64_t until = Sys_ThreadClock() + 50000000u;
    while (Sys_ThreadClock() < until) {
    }
    output.pull(output.context, pcm, BLOCK);
    expect_ramp(pcm, RAMP, silence, tone, 0);
    expect_constant(pcm + RAMP * 2, BLOCK - RAMP, tone);
    finish();
    Com_ThreadsShutdown();
}

int main(int argc, char **argv)
{
    assert(argc == 1);
    (void)argv;
    test_threaded_publish();
    test_effects();
    test_stop();
    test_output_control();
    test_muted_recovery_and_hotplug();
    test_playback();
    test_lifecycle_pause();
    return 0;
}
