/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The video lifecycle of code/sys/sys_video.c: init and its failures, odd sizes, display changes,
 * events, draw and device refusals, backend swaps, shutdown and init again. */
#include "harness.h"
#include <math.h>

static bool start(int width, int height) {
    return Sys_VideoInit("edges", width, height, SYS_WINDOW_WINDOWED);
}

static bool draw_scene(size_t textures) {
    HarnessQuad quad;
    const R_Mesh mesh = harness_quad(&quad, textures);
    R_CommandList commands = {0};
    const bool ok = (!textures || Sys_SetRenderResources(&mesh)) &&
                    harness_scene(&commands, &mesh) && Sys_Render(&commands);
    R_Free(&commands);
    return ok;
}

static void init_failures(void) {
    char error[512];
    harness_fail.window_create = true;
    CHECK(!start(640, 480));
    Sys_GetLastError(error, sizeof error);
    CHECK(strstr(error, "video: create window: no window"));
    CHECK(!Sys_Window() && harness_seen.opens == 0);
    CHECK(!Sys_GpuNeed()); /* the window failed, and no device is to blame */
    Sys_VideoShutdown();

    harness_reset();
    harness_fail.open = true;
    CHECK(!start(640, 480));
    CHECK(!harness_logged("pipeline prewarm"));
    CHECK(!strcmp(Sys_GpuNeed(), HARNESS_NEED));
    CHECK(!draw_scene(0));
    Sys_GetLastError(error, sizeof error);
    CHECK(strstr(error, "render without GPU device"));
    CHECK(
        harness_loading(0.5f)); /* nothing to draw on, and nothing to stop a start */
    Sys_VideoShutdown();
    CHECK(!Sys_Window());
    CHECK(!strcmp(Sys_GpuNeed(), HARNESS_NEED)); /* read after the shutdown of a failed start */
    Sys_ForgetStartFailure();
    CHECK(!Sys_GpuNeed());

    /* The next init on the same process recovers. */
    harness_reset();
    CHECK(start(640, 480));
    CHECK(harness_seen.state_count == SYS_PIPELINE_STATES);
    CHECK(draw_scene(2));
    Sys_VideoShutdown();
    CHECK(harness_seen.live == 0);
}

static Sys_StartupResult task_fails(void *context) {
    ++*(unsigned *)context;
    return SYS_STARTUP_FAILED;
}
static Sys_StartupResult task_ends(void *context) {
    ++*(unsigned *)context;
    return SYS_STARTUP_ENDED;
}
static Sys_StartupResult task_passes(void *context) {
    ++*(unsigned *)context;
    return SYS_STARTUP_READY;
}

static void startup_task_and_dummy_driver(void) {
    unsigned runs = 0;
    harness_reset();
    Sys_VideoSetStartupTask(task_ends, &runs);
    CHECK(!start(640, 480));
    CHECK(runs == 1 && harness_seen.state_count == 0 && Sys_VideoStartupEnded());
    Sys_VideoSetStartupTask(nullptr, nullptr);
    CHECK(Sys_VideoStartupEnded()); /* clearing the task keeps the answer of the one that ran */
    Sys_VideoShutdown();
    Sys_VideoSetStartupTask(task_fails, &runs);
    CHECK(!Sys_VideoStartupEnded());
    CHECK(!start(640, 480));
    CHECK(runs == 2 && !Sys_VideoStartupEnded());
    Sys_VideoShutdown();
    CHECK(start(640, 480)); /* the task is consumed: it does not cancel the next start */
    CHECK(runs == 2);
    Sys_VideoShutdown();

    /* The dummy driver has a window and no GPU surface. */
    harness_reset();
    harness_fail.dummy_driver = true;
    Sys_VideoSetStartupTask(task_passes, &runs);
    CHECK(start(640, 480));
    CHECK(runs == 3 && harness_seen.state_count == 0);
    CHECK(!draw_scene(0));
    CHECK(!Sys_Present() && !Sys_ArmCapture() && !Sys_CapturePending());
    CHECK(!Sys_PrewarmPipelines());
    CHECK(harness_loading(0.5f));
    CHECK(!Sys_SetFramesInFlight(2));
    CHECK(!Sys_SetMsaa(4) && Sys_SetMsaa(1));
    char error[128];
    CHECK(Sys_VideoTargetNow(error, sizeof error));
    R_RenderStats stats;
    CHECK(!Sys_GetRenderStats(&stats) && !Sys_GetRenderStats(NULL));
    Sys_VideoShutdown();
}

static void odd_sizes(void) {
    static const int sizes[][2] = {{0, 0}, {-1, 480}, {1, 1}, {1337, 777}, {419, 1999}};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        harness_reset();
        CHECK(start(sizes[i][0], sizes[i][1]));
        uint32_t width = 0, height = 0;
        CHECK(Sys_VideoSize(&width, &height) && width >= 1 && height >= 1);
        CHECK(sizes[i][0] < 1 || width == (uint32_t)sizes[i][0]);
        CHECK(sizes[i][1] < 1 || height == (uint32_t)sizes[i][1]);
        CHECK(harness_seen.state_count == SYS_PIPELINE_STATES);
        CHECK(harness_seen.target_width == width && harness_seen.target_height == height);
        CHECK(fabsf(Sys_VideoAspect() - (float)width / (float)height) < 1e-6f);
        CHECK(draw_scene(1));
        Sys_VideoShutdown();
        CHECK(harness_seen.live == 0);
        CHECK(Sys_VideoAspect() == 0.0f);
    }
    /* A window past the device's largest target draws a smaller frame of its own shape. */
    harness_reset();
    CHECK(start(20000, 10984));
    CHECK(!harness_logged("pipeline prewarm did not finish"));
    CHECK(draw_scene(0));
    CHECK(harness_seen.target_width < 20000 && harness_seen.target_height < 10984);
    CHECK(fabsf((float)harness_seen.target_width / (float)harness_seen.target_height -
                20000.0f / 10984.0f) < 0.01f);
    CHECK(Sys_SetWindowSize(640, 480));
    CHECK(draw_scene(0));
    CHECK(harness_seen.target_width == 640 && harness_seen.target_height == 480);
    Sys_VideoShutdown();
}

/* A fixed ratio is the largest picture of that shape in the window, so nothing drawn into it is stretched. */
static void fixed_aspects(void) {
    static const struct {
        int choice;
        uint32_t width, height;
    } cuts[] = {{0, 1920, 1080}, {1, 1440, 1080}, {2, 1920, 1080}, {3, 1728, 1080}, {4, 1920, 823}};
    harness_reset();
    CHECK(start(1920, 1080));
    for (size_t i = 0; i < sizeof cuts / sizeof cuts[0]; ++i) {
        uint32_t width = 0, height = 0;
        CHECK(Sys_SetRenderAspect(cuts[i].choice) && draw_scene(0));
        CHECK(Sys_RenderTargetSize(&width, &height) && width == cuts[i].width && height == cuts[i].height);
        CHECK(harness_seen.target_width == width && harness_seen.target_height == height);
        CHECK(Sys_VideoSize(&width, &height) && width == 1920 && height == 1080);
    }
    CHECK(!Sys_SetRenderAspect(-1) && !Sys_SetRenderAspect(SYS_ASPECT_CHOICES));
    CHECK(Sys_SetRenderAspect(1) && Sys_SetWindowSize(480, 640) && draw_scene(0));
    CHECK(harness_seen.target_width == 480 && harness_seen.target_height == 360);
    Sys_VideoShutdown();
    harness_reset();
    CHECK(start(1920, 1080) && draw_scene(0) && harness_seen.target_width == 1920);
    Sys_VideoShutdown();
}

static void size_limits(void) {
    harness_reset();
    CHECK(start(640, 480));
    CHECK(!Sys_SetWindowSize(0, 0) && !Sys_SetWindowSize(0, 480) && !Sys_SetWindowSize(640, 0));
    CHECK(!Sys_SetWindowSize(UINT32_MAX, 480) && !Sys_SetWindowSize(640, (uint32_t)INT32_MAX + 1u));
    CHECK(Sys_SetWindowSize(419, 1999));
    uint32_t width = 0, height = 0;
    CHECK(Sys_RenderTargetSize(&width, &height) && width == 419 && height == 1999);
    CHECK(!Sys_RenderTargetSize(NULL, &height) && !Sys_VideoSize(&width, NULL));

    CHECK(!Sys_SetRenderSize(0, 480) && !Sys_SetRenderSize(480, 0));
    CHECK(!Sys_SetRenderSize(UINT32_MAX, UINT32_MAX));
    CHECK(Sys_SetRenderSize(20000, 10984));
    char error[128];
    CHECK(Sys_VideoTargetNow(
        error, sizeof error)); /* past the limit it takes a smaller target of its own shape */
    CHECK(Sys_SetRenderSize(1200, 700));
    harness_fail.target = true;
    CHECK(!Sys_VideoTargetNow(error, sizeof error));
    CHECK(strstr(error, "cannot make a 1200x700 render target"));
    /* A refused size is remembered: later frames neither ask the device again nor draw. */
    const unsigned targets = harness_seen.targets, draws = harness_seen.draws;
    for (int i = 0; i < 5; ++i)
        CHECK(!draw_scene(0));
    CHECK(harness_seen.targets == targets && harness_seen.draws == draws);
    harness_fail.target = false;
    CHECK(Sys_SetRenderSize(0, 0));
    CHECK(draw_scene(0));

    harness_fail.window_size = true;
    CHECK(!Sys_VideoTargetNow(error, sizeof error));
    CHECK(strstr(error, "the window has no size"));
    CHECK(!harness_loading(0.5f));
    Sys_VideoShutdown();
}

typedef struct {
    unsigned added, removed, changed;
    uint32_t last;
} Audio;
static void on_audio(void *context, Sys_AudioDeviceEvent event, uint32_t device) {
    Audio *audio = context;
    audio->added += event == SYS_AUDIO_DEVICE_ADDED;
    audio->removed += event == SYS_AUDIO_DEVICE_REMOVED;
    audio->changed += event == SYS_AUDIO_DEVICE_CHANGED;
    audio->last = device;
}
static Sys_LifecycleEvent last_lifecycle;
static uint64_t last_epoch;
static void on_lifecycle(void *context, Sys_LifecycleEvent event, uint64_t epoch) {
    (void)context;
    last_lifecycle = event;
    last_epoch = epoch;
}
static void push(Uint32 type, int data1, int data2) {
    SDL_Event event = {0};
    event.type = type;
    event.window.data1 = data1;
    event.window.data2 = data2;
    CHECK(SDL_PushEvent(&event));
}
static void push_audio(Uint32 type, Uint32 which, bool recording) {
    SDL_Event event = {0};
    event.type = type;
    event.adevice.which = which;
    event.adevice.recording = recording;
    CHECK(SDL_PushEvent(&event));
}
static bool paused(void) {
    Sys_DisplayInfo info;
    CHECK(Sys_GetDisplayInfo(&info));
    return info.paused;
}

static void events(void) {
    Audio audio = {0};
    harness_reset();
    Sys_SetAudioDeviceHook(on_audio, &audio);
    Sys_SetLifecycleHook(on_lifecycle, NULL);
    CHECK(start(640, 480));
    push_audio(SDL_EVENT_AUDIO_DEVICE_REMOVED, 7, false);
    CHECK(audio.removed == 1 && audio.last == 7);
    push_audio(SDL_EVENT_AUDIO_DEVICE_ADDED, 8, false);
    push_audio(SDL_EVENT_AUDIO_DEVICE_FORMAT_CHANGED, 9, false);
    CHECK(audio.added == 1 && audio.changed == 1 && audio.last == 9);
    push_audio(SDL_EVENT_AUDIO_DEVICE_REMOVED, 10,
               true); /* a microphone is not the playback device */
    CHECK(audio.removed == 1 && audio.last == 9);
    Sys_SetAudioDeviceHook(NULL, NULL);
    push_audio(SDL_EVENT_AUDIO_DEVICE_REMOVED, 11, false);
    CHECK(audio.removed == 1);

    push(SDL_EVENT_WINDOW_MINIMIZED, 0, 0);
    CHECK(paused());
    push(SDL_EVENT_WINDOW_RESTORED, 0, 0);
    CHECK(!paused());
    push(SDL_EVENT_WINDOW_FOCUS_LOST, 0, 0);
    CHECK(paused());
    push(SDL_EVENT_WINDOW_FOCUS_GAINED, 0, 0);
    CHECK(!paused());
    const uint64_t epoch = Sys_LifecycleEpoch();
    push(SDL_EVENT_WILL_ENTER_BACKGROUND, 0, 0);
    CHECK(paused() && last_lifecycle == SYS_LIFECYCLE_SUSPEND && last_epoch == epoch + 1);
    push(SDL_EVENT_DID_ENTER_FOREGROUND, 0, 0);
    CHECK(!paused() && last_lifecycle == SYS_LIFECYCLE_RESUME && last_epoch == epoch + 2);

    /* A pixel size change moves the render target; an empty one is ignored. */
    push(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, 1337, 777);
    push(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, 0, 777);
    push(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, 1337, -1);
    CHECK(draw_scene(0));
    CHECK(harness_seen.target_width == 1337 && harness_seen.target_height == 777);

    Sys_SetAudioDeviceHook(on_audio, &audio);
    Sys_VideoShutdown();
    push_audio(SDL_EVENT_AUDIO_DEVICE_REMOVED, 12, false); /* the watch left with the window */
    CHECK(audio.removed == 1);
    Sys_SetAudioDeviceHook(NULL, NULL);
    Sys_SetLifecycleHook(NULL, NULL);
}

static void display_changes(void) {
    char error[512];
    harness_reset();
    Sys_DisplayRequest request = {.mode = SYS_WINDOW_WINDOWED, .width = 800, .height = 600};
    CHECK(!Sys_ApplyDisplay(&request, error, sizeof error));
    CHECK(strstr(error, "no window"));
    CHECK(!Sys_SetFullscreen(true) && !Sys_SetMonitor(0));
    CHECK(start(640, 480));
    CHECK(!Sys_ApplyDisplay(NULL, error, sizeof error));
    const int no_mode = 7; /* copied as bytes: a value no mode names */
    memcpy(&request.mode, &no_mode, sizeof request.mode);
    CHECK(!Sys_ApplyDisplay(&request, error, sizeof error));
    CHECK(strstr(error, "no such window mode"));
    request.mode = SYS_WINDOW_WINDOWED;
    CHECK(Sys_SetRenderSize(400, 300)); /* a display change gives the fixed size up */
    CHECK(Sys_ApplyDisplay(&request, error, sizeof error));
    CHECK(!error[0] && harness_seen.target_width == 800 && harness_seen.target_height == 600);

    /* Each refusal puts the window size and the target back. */
    uint32_t width = 0, height = 0;
    harness_fail.fullscreen = true;
    request = (Sys_DisplayRequest){.mode = SYS_WINDOW_BORDERLESS, .width = 1024, .height = 768};
    CHECK(!Sys_ApplyDisplay(&request, error, sizeof error));
    CHECK(strstr(error, "apply display window: no fullscreen"));
    CHECK(Sys_VideoSize(&width, &height) && width == 800 && height == 600);
    CHECK(!Sys_SetFullscreen(true));
    harness_fail.fullscreen = false;

    harness_fail.closest_mode = true;
    request.mode = SYS_WINDOW_FULLSCREEN;
    CHECK(!Sys_ApplyDisplay(&request, error, sizeof error));
    CHECK(Sys_VideoSize(&width, &height) && width == 800 && height == 600);
    harness_fail.closest_mode = false;

    request = (Sys_DisplayRequest){.mode = SYS_WINDOW_WINDOWED, .width = 1000, .height = 500};
    harness_fail.target = true;
    CHECK(!Sys_ApplyDisplay(&request, error, sizeof error));
    CHECK(strstr(error, "fake target") && Sys_VideoSize(&width, &height) && width == 800 && height == 600);
    harness_fail.target = false;
    CHECK(draw_scene(0));
    CHECK(harness_seen.target_width == 800 && harness_seen.target_height == 600);

    request = (Sys_DisplayRequest){.mode = SYS_WINDOW_BORDERLESS};
    CHECK(Sys_ApplyDisplay(&request, error, sizeof error));
    Sys_DisplayInfo info;
    CHECK(Sys_GetDisplayInfo(&info) && info.fullscreen && info.mode == SYS_WINDOW_BORDERLESS);
    CHECK(info.max_texture == 16384 && info.vsync_available && info.vrr_available);
    CHECK(Sys_SetFullscreen(false) && !Sys_GetDisplayInfo(NULL));

    CHECK(Sys_SetMonitor(0));
    CHECK(!Sys_SetMonitor(UINT32_MAX) && !Sys_SetMonitor(info.monitor_count));
    harness_fail.window_move = true;
    CHECK(!Sys_SetMonitor(0));
    harness_fail.window_move = false;
    size_t count = 0;
    Sys_MonitorInfo monitor;
    char renderer[64], adapter[64];
    CHECK(Sys_GetTopology(&monitor, 1, &count, renderer, sizeof renderer, adapter, sizeof adapter));
    CHECK(count == info.monitor_count && !strcmp(renderer, "Fake 1.0") &&
          !strcmp(adapter, "Fake Adapter"));
    CHECK(Sys_GetTopology(NULL, 0, &count, NULL, 0, NULL, 0));
    CHECK(!Sys_GetTopology(&monitor, 1, NULL, NULL, 0, NULL, 0));
    harness_fail.displays = true;
    CHECK(!Sys_GetTopology(&monitor, 1, &count, NULL, 0, NULL, 0));
    Sys_GetLastError(error, sizeof error);
    CHECK(strstr(error, "list displays"));
    Sys_VideoShutdown();

    /* A start whose fullscreen is refused goes on in the window it made. */
    harness_reset();
    harness_fail.fullscreen = true;
    CHECK(Sys_VideoInit("edges", 640, 480, SYS_WINDOW_BORDERLESS));
    CHECK(draw_scene(0));
    harness_fail.fullscreen = false;
    Sys_VideoShutdown();
}

static void device_refusals(void) {
    harness_reset();
    CHECK(start(640, 480));
    unsigned char *rgb = NULL;
    uint32_t width = 0, height = 0;

    R_CommandList broken = {.pass_count = 1};
    unsigned draws = harness_seen.draws;
    CHECK(!Sys_Render(&broken) && !Sys_Render(NULL));
    CHECK(harness_logged("invalid render command list"));
    HarnessQuad quad;
    R_Mesh mesh = harness_quad(&quad, 2);
    R_CommandList commands;
    CHECK(harness_scene(&commands, &mesh));
    CHECK(Sys_UpdateRenderResources(&(R_Mesh){0}, 0) == false);
    CHECK(!Sys_Render(&commands)); /* textures that were never loaded */
    CHECK(harness_logged("texture resources were not loaded") && harness_seen.draws == draws);

    CHECK(!Sys_UpdateRenderResources(&mesh, 1)); /* nothing held to keep */
    CHECK(!Sys_UpdateRenderResources(&mesh, 3));
    CHECK(harness_logged("kept textures are not in the current set"));
    harness_fail.upload = true;
    CHECK(!Sys_SetRenderResources(&mesh));
    CHECK(!Sys_Render(&commands));
    harness_fail.upload = false;
    CHECK(Sys_SetRenderResources(&mesh) && Sys_UpdateRenderResources(&mesh, 2));

    /* A new render target holds no frame until one is drawn. */
    char refusal[128];
    CHECK(Sys_SetRenderSize(320, 240) && Sys_VideoTargetNow(refusal, sizeof refusal));
    CHECK(!Sys_Present() && !Sys_CaptureFrameToMemory(&rgb, &width, &height));
    harness_fail.draw = true;
    CHECK(!Sys_Render(&commands) && !Sys_Present());
    CHECK(!strcmp(Sys_VideoStage(), "idle"));
    harness_fail.draw = false;
    CHECK(Sys_Render(&commands));
    harness_fail.present = true;
    CHECK(!Sys_Render(&commands) && !Sys_Present());
    harness_fail.present = false;

    CHECK(!Sys_CaptureFrameToMemory(NULL, &width, &height));
    CHECK(Sys_CaptureFrameToMemory(&rgb, &width, &height) && width == 2 && height == 2);
    Sys_FreeCapture(rgb);
    CHECK(!Sys_CaptureFrame(NULL) && !Sys_CaptureFrame(""));
    CHECK(!Sys_CaptureFrame("no-such-directory/frame.ppm"));
    harness_fail.read_pixels = true;
    CHECK(!Sys_CaptureFrame("never-written.ppm"));
    harness_fail.read_pixels = false;
    CHECK(!Sys_ReadArmedCapture(NULL, &width, &height));
    CHECK(Sys_ArmCapture() && !Sys_CapturePending());

    CHECK(!Sys_SetMsaa(0) && !Sys_SetMsaa(3) && !Sys_SetMsaa(8) && !Sys_SetMsaa(UINT32_MAX));
    CHECK(Sys_GetMsaa() == 1 && Sys_SetMsaa(4));
    CHECK(Sys_Render(&commands) && harness_seen.target_msaa == 4);
    CHECK(!Sys_SetFramesInFlight(0) && !Sys_SetFramesInFlight(4) && Sys_SetFramesInFlight(3));
    const int no_mode = 99; /* copied as bytes: a value no mode names */
    Sys_PresentMode unknown;
    memcpy(&unknown, &no_mode, sizeof unknown);
    CHECK(!Sys_SetPresentMode(SYS_PRESENT_MAILBOX) && !Sys_SetPresentMode(unknown));
    CHECK(Sys_GetPresentMode() == SYS_PRESENT_VSYNC);
    CHECK(Sys_SetPresentMode(SYS_PRESENT_IMMEDIATE) && Sys_Present());
    CHECK(harness_seen.mode == SYS_PRESENT_IMMEDIATE);
    R_RenderStats stats;
    CHECK(Sys_GetRenderStats(&stats) && stats.pass_count == commands.pass_count);
    R_Free(&commands);

    const uint8_t pixel[4] = {1, 2, 3, 4};
    CHECK(!Sys_VideoPresentRgba(NULL, 1, 1) && !Sys_VideoPresentRgba(pixel, 0, 1));
    CHECK(!Sys_VideoPresentRgba(pixel, 1, 0));
    harness_fail.upload = true;
    CHECK(!Sys_VideoPresentRgba(pixel, 1, 1));
    harness_fail.upload = false;
    CHECK(Sys_VideoPresentRgba(pixel, 1, 1));
    Sys_VideoShutdown();
    CHECK(harness_seen.live == 0);
    CHECK(Sys_GetMsaa() == 1 && Sys_GetPresentMode() == SYS_PRESENT_VSYNC);
}

static void backend_swaps(void) {
    char error[512];
    harness_reset();
    CHECK(!Sys_VideoSwapBackend("vulkan", "auto", error, sizeof error));
    CHECK(strstr(error, "no GPU device is open"));
    CHECK(start(640, 480));
    CHECK(!Sys_VideoSwapBackend(NULL, "auto", error, sizeof error));
    CHECK(!Sys_VideoSwapBackend("vulkan", "auto", error, 0));
    CHECK(Sys_VideoSwapBackend("auto", "auto", error, sizeof error));
    char long_name[200];
    memset(long_name, 'v', sizeof long_name);
    long_name[sizeof long_name - 1] = '\0';
    CHECK(!Sys_VideoSwapBackend(long_name, "auto", error, sizeof error));
    CHECK(strstr(error, "too long"));
    harness_fail.select_new = true;
    CHECK(!Sys_VideoSwapBackend("vulkan", "auto", error, sizeof error));
    CHECK(strstr(error, "cannot choose vulkan"));
    harness_fail.select_new = false;

    CHECK(!Sys_VideoSwapBackend("software", "auto", error, sizeof error));
    CHECK(strstr(error, "does not report a software rasterizer"));
    CHECK(!Sys_VideoSwapBackend("vulkan", "Other", error, sizeof error));
    CHECK(strstr(error, "is Fake Adapter, not Other"));
    CHECK(draw_scene(1)); /* the old device came back */

    harness_fail.open_after = (int)harness_seen.opens + 1;
    harness_fail.open_silent = true;
    CHECK(!Sys_VideoSwapBackend("vulkan", "auto", error, sizeof error));
    CHECK(strstr(error, "the vulkan device did not open") && strstr(error, "did not open again"));
    CHECK(!draw_scene(0));
    CHECK(!Sys_VideoSwapBackend("opengl", "auto", error, sizeof error));
    CHECK(strstr(error, "no GPU device is open"));
    Sys_VideoShutdown();

    harness_reset();
    CHECK(start(640, 480));
    CHECK(Sys_VideoSwapBackend("vulkan", "fake", error, sizeof error));
    CHECK(draw_scene(1));
    Sys_VideoShutdown();
    CHECK(harness_seen.live == 0);
}

static void shutdown_and_init_again(void) {
    Sys_VideoShutdown(); /* with nothing open */
    CHECK(Sys_VideoBindThread());
    Sys_VideoUnbindThread();
    for (int i = 0; i < 8; ++i) {
        harness_reset();
        CHECK(start(320, 240));
        CHECK(Sys_SetRenderSize(640, 480) && Sys_SetMsaa(2) && draw_scene(2));
        Sys_VideoShutdown();
        Sys_VideoShutdown();
        CHECK(harness_seen.live == 0 && !Sys_Window());
        CHECK(Sys_GetMsaa() == 1);
    }
}

int main(void) {
    harness_begin();
    init_failures();
    startup_task_and_dummy_driver();
    odd_sizes();
    fixed_aspects();
    size_limits();
    events();
    display_changes();
    device_refusals();
    backend_swaps();
    shutdown_and_init_again();
    harness_end();
    return EXIT_SUCCESS;
}
