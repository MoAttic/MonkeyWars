/* SPDX-License-Identifier: GPL-3.0-or-later */
/* rw-iface: every big platform interface proven in isolation, with no ROM and no game code.
 *
 *   rw-iface video|audio|input|file|core|all [--data DIR] [--work DIR] [--update-golden]
 *
 * Each subcommand drives the real code/sys entry points (and the real renderer/mixer/input modules that sit
 * on them) with fixed inputs and asserts the result. A new platform shim is proven by running this binary first:
 * the first red subcommand names the interface that is broken. Exit status 0 means every requested interface held.
 *
 * Tolerances (the only inexact comparisons):
 *   video  per-pixel max channel difference against tests/iface/golden/video.ppm: at most 0.5 % of pixels may
 *          differ by more than 8/255 and the mean channel difference must be at most 0.5. Edges and gradients are
 *          allowed to move a little between rasterizers; a missing, shifted or mis-depth-tested primitive moves
 *          far more. Same driver and same GPU give a zero difference.
 *   audio  tap (what the mixer handed the device) must equal an offline S_Mix of the same tones bit for bit;
 *          the device capture (SDL disk driver, float stereo 48 kHz) must match it within 1e-6 per sample.
 *   input  axes within 1e-4 of the expected normalized value; buttons and mouse deltas exact.
 *   core   exact 30/60 Hz timer requests and callback intervals against an injected SDL clock;
 *          exact nanosecond clock forwarding and millisecond sleep requests, independent of host load.
 *   file   byte exact. */
#include "client/in_public.h"
#include "client/in_replay.h"
#include "sys/sys_local.h"
#include "core_clock.h"
#include "renderer/r_public.h"
#include "client/snd_public.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef IFACE_DATA_DIR
#define IFACE_DATA_DIR "."
#endif
static const char *data_dir = IFACE_DATA_DIR;
static const char *work_dir = "iface-work";
static bool update_golden;
static const char *current = "";

static void report_fail(const char *format, ...) {
    char text[512];
    va_list args;
    va_start(args, format);
    (void)vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    printf("iface %s: FAIL: %s\n", current, text);
}
#define REQUIRE(condition, ...)                                                                    \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            report_fail(__VA_ARGS__);                                                              \
            return false;                                                                          \
        }                                                                                          \
    } while (0)

/* Each subcommand gets its own user directories so runs never see each other's files or the real user profile. */
static void isolate(const char *name) {
    char path[SYS_PATH_SIZE], config[2 * SYS_PATH_SIZE], data[2 * SYS_PATH_SIZE];
    (void)snprintf(path, sizeof(path), "%s/%s", work_dir, name);
    (void)SDL_RemovePath(path);
    (void)SDL_CreateDirectory(path);
    (void)snprintf(config, sizeof(config), "%s/config", path);
    (void)snprintf(data, sizeof(data), "%s/data", path);
    (void)SDL_setenv_unsafe("XDG_CONFIG_HOME", config, 1);
    (void)SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "XDG_CONFIG_HOME", config, true);
    (void)SDL_setenv_unsafe("XDG_DATA_HOME", data, 1);
    (void)SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "XDG_DATA_HOME", data, true);
}
static void default_env(const char *name, const char *value) {
    (void)SDL_setenv_unsafe(name, value, 0);
    (void)SDL_SetEnvironmentVariable(SDL_GetEnvironment(), name, value, false);
}

/* ---- video ---------------------------------------------------------------------------------------------------- */
enum { VIDEO_SIZE = 128 };
typedef struct {
    unsigned width, height;
    uint8_t *rgb;
    void *owner;
} Image;
static bool read_ppm(const char *path, Image *image) {
    size_t size;
    uint8_t *bytes = Sys_LoadFile(path, 64u << 20, &size);
    if (!bytes)
        return false;
    /* Header "P6\nW H\n255\n": parsed by hand because scanf whitespace would swallow leading 0x0D/0x20 pixels. */
    unsigned w = 0, h = 0, header_ok = 0;
    size_t offset = 0;
    if (size > 3 && !memcmp(bytes, "P6\n", 3)) {
        offset = 3;
        while (offset < size && bytes[offset] >= '0' && bytes[offset] <= '9')
            w = w * 10 + bytes[offset++] - '0';
        header_ok = offset < size && bytes[offset] == ' ';
        ++offset;
        while (offset < size && bytes[offset] >= '0' && bytes[offset] <= '9')
            h = h * 10 + bytes[offset++] - '0';
        header_ok = header_ok && offset + 5 <= size && !memcmp(bytes + offset, "\n255\n", 5);
        offset += 5;
    }
    if (!header_ok || !w || !h || w > 16384 || h > 16384 || (size_t)w * h * 3 != size - offset) {
        Sys_Free(bytes);
        return false;
    }
    *image = (Image){.width = w, .height = h, .rgb = bytes + offset, .owner = bytes};
    return true;
}
typedef struct {
    double mean;
    unsigned worst, outliers;
    size_t pixels;
} Diff;
static void compare_images(const Image *a, const Image *b, Diff *diff) {
    *diff = (Diff){.pixels = (size_t)a->width * a->height};
    double total = 0;
    for (size_t i = 0; i < diff->pixels; ++i) {
        unsigned worst = 0;
        for (size_t c = 0; c < 3; ++c) {
            int d = abs((int)a->rgb[i * 3 + c] - (int)b->rgb[i * 3 + c]);
            total += d;
            if ((unsigned)d > worst)
                worst = (unsigned)d;
        }
        if (worst > diff->worst)
            diff->worst = worst;
        diff->outliers += worst > 8;
    }
    diff->mean = total / (double)(diff->pixels * 3);
}
static bool diff_ok(const Diff *diff) {
    return diff->mean <= 0.5 && diff->outliers * 1000u <= diff->pixels * 5u;
}
static void quad(R_Vertex *v, float x0, float y0, float x1, float y1, float z, const float color[4][4]) {
    const float xs[4] = {x0, x1, x1, x0}, ys[4] = {y0, y0, y1, y1}, us[4] = {0, 1, 1, 0}, vs[4] = {0, 0, 1, 1};
    for (int i = 0; i < 4; ++i)
        v[i] = (R_Vertex){.position = {xs[i], ys[i], z},
                          .color = {color[i][0], color[i][1], color[i][2], color[i][3]},
                          .uv = {us[i], vs[i]}};
}
static bool video_body(void) {
    static const float white[4][4] = {{1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 1}};
    static const float gradient[4][4] = {{1, 0, 0, 1}, {0, 1, 0, 1}, {0, 0, 1, 1}, {1, 1, 0, 1}};
    static const float glass[4][4] = {{0, .4f, 1, .5f}, {0, .4f, 1, .5f}, {0, .4f, 1, .5f}, {0, .4f, 1, .5f}};
    uint8_t checker[4 * 4 * 4];
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x) {
            const bool a = (x + y) & 1;
            const uint8_t px[4] = {a ? 230 : 40, a ? 200 : 60, a ? 40 : 120, 255};
            memcpy(checker + (y * 4 + x) * 4, px, 4);
        }
    const uint8_t cutout[2 * 2 * 4] = {255, 255, 255, 255, 0, 0, 0, 0, 0, 0, 0, 0, 255, 128, 0, 255};
    const R_Texture textures[] = {{.width = 4, .height = 4, .rgba8 = checker},
                                  {.width = 2, .height = 2, .rgba8 = cutout}};
    R_Vertex vertices[16];
    /* Near gradient quad first, far checker second: the far one must lose the depth test where they overlap. */
    quad(vertices + 0, -.5f, -.5f, .5f, .2f, .3f, gradient);
    quad(vertices + 4, -.9f, -.9f, .9f, .9f, .6f, white);
    quad(vertices + 8, .2f, -.8f, .8f, -.2f, .1f, white);
    quad(vertices + 12, -.8f, -.2f, .2f, .8f, .2f, glass);
    uint32_t indices[24];
    for (uint32_t q = 0; q < 4; ++q) {
        const uint32_t base = q * 4, quad_indices[6] = {0, 1, 2, 0, 2, 3};
        for (uint32_t i = 0; i < 6; ++i)
            indices[q * 6 + i] = base + quad_indices[i];
    }
    const R_Material materials[] = {
        {.texture_index = R_TEXTURE_NONE, .alpha_mode = R_ALPHA_OPAQUE},
        {.texture_index = 0, .wrap_u = R_WRAP_CLAMP, .wrap_v = R_WRAP_CLAMP, .filter = R_FILTER_NEAREST},
        {.texture_index = 1, .wrap_u = R_WRAP_CLAMP, .wrap_v = R_WRAP_CLAMP, .filter = R_FILTER_NEAREST,
         .alpha_mode = R_ALPHA_MASK, .alpha_cutoff = .5f},
        {.texture_index = R_TEXTURE_NONE, .alpha_mode = R_ALPHA_BLEND}};
    const R_Batch batches[] = {{.first_index = 0, .index_count = 6, .material_index = 0},
                               {.first_index = 6, .index_count = 6, .material_index = 1},
                               {.first_index = 12, .index_count = 6, .material_index = 2},
                               {.first_index = 18, .index_count = 6, .material_index = 3}};
    const R_Mesh mesh = {.vertices = vertices, .vertex_count = 16, .indices = indices, .index_count = 24,
                         .textures = textures, .texture_count = 2, .materials = materials,
                         .material_count = 4, .batches = batches, .batch_count = 4};
    REQUIRE(R_ValidateMesh(&mesh), "fixed scene rejected by R_ValidateMesh");
    REQUIRE(Sys_SetRenderResources(&mesh), "Sys_SetRenderResources");
    for (int frame = 0; frame < 2; ++frame) {
        R_CommandList commands;
        const float clear[4] = {.05f, .05f, .1f, 1};
        R_Begin(&commands, clear);
        REQUIRE(R_SubmitMesh(&commands, &mesh), "R_SubmitMesh frame %d", frame);
        REQUIRE(Sys_Render(&commands), "Sys_Render frame %d", frame);
    }
    char captured[SYS_PATH_SIZE], golden[SYS_PATH_SIZE];
    (void)snprintf(captured, sizeof(captured), "%s/video/frame.ppm", work_dir);
    (void)snprintf(golden, sizeof(golden), "%s/golden/video.ppm", data_dir);
    REQUIRE(Sys_CaptureFrame(captured), "Sys_CaptureFrame (readback)");
    Image frame = {0};
    REQUIRE(read_ppm(captured, &frame), "captured frame is not a valid P6 image");
    REQUIRE(frame.width == VIDEO_SIZE && frame.height == VIDEO_SIZE, "frame is %ux%u, want %dx%d",
            frame.width, frame.height, VIDEO_SIZE, VIDEO_SIZE);
    if (update_golden) {
        size_t size;
        void *bytes = Sys_LoadFile(captured, 64u << 20, &size);
        const bool ok = bytes && Sys_WriteFile(golden, bytes, size);
        Sys_Free(bytes);
        Sys_Free(frame.owner);
        REQUIRE(ok, "cannot write golden %s", golden);
        printf("iface video: golden written to %s\n", golden);
        return true;
    }
    Image expected = {0};
    if (!read_ppm(golden, &expected)) {
        Sys_Free(frame.owner);
        REQUIRE(false, "golden %s missing or invalid (--update-golden writes it)", golden);
    }
    Diff diff;
    if (expected.width != frame.width || expected.height != frame.height)
        diff = (Diff){.mean = 255, .worst = 255, .outliers = (unsigned)(frame.width * frame.height),
                      .pixels = (size_t)frame.width * frame.height};
    else
        compare_images(&frame, &expected, &diff);
    /* The comparator itself must be able to fail: a frame with one quadrant wiped is far outside tolerance. */
    Diff self;
    Image bad = frame;
    uint8_t *copy = SDL_malloc((size_t)frame.width * frame.height * 3);
    const bool copied = copy != NULL;
    if (copied) {
        memcpy(copy, frame.rgb, (size_t)frame.width * frame.height * 3);
        memset(copy, 0, (size_t)frame.width * frame.height * 3 / 4);
        bad.rgb = copy;
        compare_images(&bad, &frame, &self);
    }
    SDL_free(copy);
    const bool comparator_ok = copied && !diff_ok(&self);
    Sys_Free(frame.owner);
    Sys_Free(expected.owner);
    REQUIRE(comparator_ok, "frame comparator accepted a wiped quadrant");
    REQUIRE(diff_ok(&diff), "frame differs from golden: mean %.3f, worst %u/255, %u of %zu pixels over 8",
            diff.mean, diff.worst, diff.outliers, diff.pixels);
    printf("iface video: PASS %dx%d two frames, mean diff %.3f worst %u outliers %u/%zu (backend %s)\n",
           VIDEO_SIZE, VIDEO_SIZE, diff.mean, diff.worst, diff.outliers, diff.pixels,
           SDL_GetCurrentVideoDriver());
    return true;
}

/* ---- audio ---------------------------------------------------------------------------------------------------- */
enum { TAP_FRAMES = S_SAMPLE_RATE * 3 };
static float tap_samples[TAP_FRAMES * 2];
static SDL_AtomicInt tap_count;
static SDL_Semaphore *tap_ready;
static void tap_collect(void *context, const float *stereo, size_t frames) {
    (void)context;
    const int have = SDL_GetAtomicInt(&tap_count);
    if (have + (int)frames > TAP_FRAMES)
        return;
    memcpy(tap_samples + (size_t)have * 2, stereo, frames * 2 * sizeof(float));
    SDL_SetAtomicInt(&tap_count, have + (int)frames);
    if (have < S_SAMPLE_RATE / 2 && have + (int)frames >= S_SAMPLE_RATE / 2)
        SDL_SignalSemaphore(tap_ready);
}
static void mix_callback(void *context, float *stereo, size_t frames) {
    S_Mix(context, stereo, frames);
}
static bool start_tones(S_Mixer *mixer) {
    S_Init(mixer);
    return S_StartTone(mixer, 440, .5, .25) && S_StartTone(mixer, 660, .25, .10);
}
/* Worst per-sample error of a device capture against the offline mix, aligned on where the mixer's output starts:
 * the device may play silence before the stream's first data (its thread can run a period before the first
 * callback, more often on a loaded host), so the capture's leading all-zero frames beyond the mix's own are
 * skipped. *aligned_frames gets the capture's frame count from that point. */
static double capture_error(const float *device, size_t device_total, const float *expected, size_t frames,
                            size_t *aligned_frames) {
    size_t device_lead = 0, expected_lead = 0;
    while (device_lead < device_total && device[device_lead * 2] == 0 && device[device_lead * 2 + 1] == 0)
        ++device_lead;
    while (expected_lead < frames && expected[expected_lead * 2] == 0 && expected[expected_lead * 2 + 1] == 0)
        ++expected_lead;
    const size_t skip = device_lead > expected_lead ? device_lead - expected_lead : 0;
    const float *aligned = device + skip * 2;
    *aligned_frames = device_total - skip;
    const size_t compare = *aligned_frames < frames ? *aligned_frames : frames;
    double worst = 0;
    for (size_t i = 0; i < compare * 2; ++i)
        worst = fmax(worst, fabs((double)aligned[i] - (double)expected[i]));
    return worst;
}
/* The capture comparator itself: a capture led by one device period of silence (the w4c-4 gate record:
 * 1024 frames) matches; the same capture one frame late does not. */
static bool capture_comparator_ok(const float *expected, size_t frames) {
    enum { PERIOD = 1024 };
    float *capture = SDL_calloc(PERIOD + frames + 1, 2 * sizeof(float));
    if (!capture)
        return false;
    memcpy(capture + PERIOD * 2, expected, frames * 2 * sizeof(float));
    size_t aligned = 0;
    const bool lead_ok = capture_error(capture, PERIOD + frames, expected, frames, &aligned) == 0 && aligned == frames;
    memmove(capture + (PERIOD + 1) * 2, capture + PERIOD * 2, frames * 2 * sizeof(float));
    capture[PERIOD * 2] = expected[2]; /* a nonzero first frame: the late capture cannot realign on silence */
    capture[PERIOD * 2 + 1] = expected[3];
    const bool late_fails = capture_error(capture, PERIOD + frames + 1, expected, frames, &aligned) > 1e-6;
    SDL_free(capture);
    return lead_ok && late_fails;
}
static bool audio_body(void) {
    char capture[SYS_PATH_SIZE];
    (void)snprintf(capture, sizeof(capture), "%s/audio/device.raw", work_dir);
    (void)SDL_SetHint(SDL_HINT_AUDIO_DISK_OUTPUT_FILE, capture);
    S_Mixer mixer;
    REQUIRE(start_tones(&mixer), "S_StartTone");
    REQUIRE(!Sys_AudioOpen(NULL, NULL), "Sys_AudioOpen accepted a NULL mixer");
    tap_ready = SDL_CreateSemaphore(0);
    REQUIRE(tap_ready != NULL, "audio completion semaphore");
    SDL_SetAtomicInt(&tap_count, 0);
    Sys_AudioSetTap(tap_collect, NULL);
    REQUIRE(Sys_AudioOpen(mix_callback, &mixer), "Sys_AudioOpen (%s): %s", SDL_GetCurrentAudioDriver(),
            SDL_GetError());
    REQUIRE(!Sys_AudioOpen(mix_callback, &mixer), "Sys_AudioOpen accepted a second open");
    Sys_AudioLock();
    Sys_AudioUnlock();
    SDL_WaitSemaphore(tap_ready);
    Sys_AudioClose();
    Sys_AudioSetTap(NULL, NULL);
    SDL_DestroySemaphore(tap_ready);
    tap_ready = NULL;
    const int frames = SDL_GetAtomicInt(&tap_count);
    REQUIRE(frames >= S_SAMPLE_RATE / 2, "device signalled completion with only %d frames (%s driver)", frames,
            SDL_GetCurrentAudioDriver());
    S_Mixer reference;
    REQUIRE(start_tones(&reference), "S_StartTone reference");
    float *expected = SDL_malloc((size_t)frames * 2 * sizeof(float));
    REQUIRE(expected != NULL, "allocation");
    S_Mix(&reference, expected, (size_t)frames);
    float peak = 0;
    for (int i = 0; i < frames * 2; ++i)
        peak = fmaxf(peak, fabsf(tap_samples[i]));
    const bool tap_exact = memcmp(expected, tap_samples, (size_t)frames * 2 * sizeof(float)) == 0;
    if (!tap_exact) {
        int first = 0;
        while (first < frames * 2 && expected[first] == tap_samples[first])
            ++first;
        SDL_free(expected);
        REQUIRE(false, "mixer output differs from offline mix at sample %d of %d (peak %.3f, want 0.75)", first,
                frames * 2, peak);
    }
    if (!capture_comparator_ok(expected, (size_t)frames)) {
        SDL_free(expected);
        REQUIRE(false, "capture comparator: a silence-led capture failed or a one-frame-late capture passed");
    }
    bool device_ok = true;
    size_t device_bytes = 0;
    float *device = Sys_LoadFile(capture, 64u << 20, &device_bytes);
    const char *driver = "tap-only";
    if (device) {
        driver = "disk";
        size_t device_frames = 0;
        const double worst =
            capture_error(device, device_bytes / (2 * sizeof(float)), expected, (size_t)frames, &device_frames);
        device_ok = device_frames >= (size_t)S_SAMPLE_RATE / 4 && worst <= 1e-6;
        if (!device_ok) {
            const size_t got = device_frames;
            Sys_Free(device);
            SDL_free(expected);
            REQUIRE(false, "device capture: %zu frames (want >= %d), worst sample error %.3g (want <= 1e-6)", got,
                    S_SAMPLE_RATE / 4, worst);
        }
        printf("iface audio: device capture %zu frames, worst error %.3g\n", device_frames, worst);
        Sys_Free(device);
    }
    SDL_free(expected);
    printf("iface audio: PASS %d frames bit-exact through the device callback (%s capture), peak %.3f\n", frames,
           driver, peak);
    return true;
}

/* ---- input ---------------------------------------------------------------------------------------------------- */
typedef struct {
    unsigned frame;
    char buttons[8];
    int raw[SYS_PAD_AXES];
    float mouse_x, mouse_y, wheel;
    float axes[SYS_PAD_AXES];
} StreamLine;
/* The virtual pad exposes only the six buttons the port reads. SDL numbers a virtual gamepad's buttons in its fixed
 * mapping order (south, right shoulder, dpad up, down, left, right), so the stream's order maps through this table. */
static const int pad_buttons[6] = {2, 3, 4, 5, 0, 1};
static bool poll_until_connected(Sys_Input *input, bool wanted) {
    for (int i = 0; i < 200; ++i) {
        if (!Sys_PollInput(input))
            return false;
        if (input->pads[0].connected == wanted)
            return true;
        Sys_Sleep(5);
    }
    return false;
}
static bool input_stream(SDL_Joystick *joystick) {
    char path[SYS_PATH_SIZE];
    (void)snprintf(path, sizeof(path), "%s/input.stream", data_dir);
    size_t size;
    char *text = Sys_LoadFile(path, 1u << 20, &size);
    REQUIRE(text != NULL, "cannot read %s", path);
    char *line = text;
    unsigned frames = 0;
    Sys_Input input;
    while (line < text + size) {
        char *end = strchr(line, '\n');
        if (!end)
            end = text + size;
        *end = '\0';
        char *cursor = line;
        line = end + 1;
        while (*cursor == ' ')
            ++cursor;
        if (!*cursor || *cursor == '#')
            continue;
        StreamLine s = {0};
        if (sscanf(cursor, "%u %7s %d %d %d %d %d %d %f %f %f %f %f %f %f %f %f", &s.frame, s.buttons, &s.raw[0],
                   &s.raw[1], &s.raw[2], &s.raw[3], &s.raw[4], &s.raw[5], &s.mouse_x, &s.mouse_y, &s.wheel,
                   &s.axes[0], &s.axes[1], &s.axes[2], &s.axes[3], &s.axes[4], &s.axes[5]) != 17 ||
            strlen(s.buttons) != 6) {
            Sys_Free(text);
            REQUIRE(false, "bad input.stream line: %s", cursor);
        }
        for (int b = 0; b < 6; ++b)
            SDL_SetJoystickVirtualButton(joystick, pad_buttons[b], s.buttons[b] == '1');
        for (int a = 0; a < SYS_PAD_AXES; ++a)
            SDL_SetJoystickVirtualAxis(joystick, a, (Sint16)s.raw[a]);
        if (s.mouse_x != 0 || s.mouse_y != 0) {
            SDL_Event motion = {.motion = {.type = SDL_EVENT_MOUSE_MOTION, .xrel = s.mouse_x, .yrel = s.mouse_y}};
            SDL_PushEvent(&motion);
        }
        if (s.wheel != 0) {
            SDL_Event wheel = {.wheel = {.type = SDL_EVENT_MOUSE_WHEEL, .y = s.wheel}};
            SDL_PushEvent(&wheel);
        }
        const bool polled = Sys_PollInput(&input);
        bool ok = polled && input.pads[0].connected && !input.quit && input.mouse_x == s.mouse_x &&
                  input.mouse_y == s.mouse_y && input.wheel == s.wheel;
        for (int b = 0; ok && b < 6; ++b)
            ok = input.pads[0].buttons[b] == (s.buttons[b] == '1');
        for (int a = 0; ok && a < SYS_PAD_AXES; ++a)
            ok = fabsf(input.pads[0].axes[a] - s.axes[a]) <= 1e-4f;
        if (!ok) {
            char got[160];
            (void)snprintf(got, sizeof(got), "pad%d buttons=%d%d%d%d%d%d axes=%.4f,%.4f,%.4f,%.4f,%.4f,%.4f mouse=%g,%g wheel=%g",
                           input.pads[0].connected, input.pads[0].buttons[0], input.pads[0].buttons[1],
                           input.pads[0].buttons[2], input.pads[0].buttons[3], input.pads[0].buttons[4],
                           input.pads[0].buttons[5], input.pads[0].axes[0], input.pads[0].axes[1],
                           input.pads[0].axes[2], input.pads[0].axes[3], input.pads[0].axes[4],
                           input.pads[0].axes[5], input.mouse_x, input.mouse_y, input.wheel);
            const unsigned frame = s.frame;
            Sys_Free(text);
            REQUIRE(false, "frame %u: game-facing state wrong: %s", frame, got);
        }
        ++frames;
    }
    Sys_Free(text);
    REQUIRE(frames >= 8, "input.stream has only %u frames", frames);
    printf("iface input: %u stream frames matched (buttons, axes, deadzone, mouse, wheel)\n", frames);
    return true;
}
/* Keyboard and mouse buttons reach the game only through the replay path (SDL keyboard state needs a focused
 * window), so the key bindings are proven here: recorded ticks in, held/pressed/look out. */
static bool input_replay(void) {
    static const char replay_text[] = "# tick forward strafe dx dy jump fire\n"
                                      "0 1 0 0 0 0 0\n"
                                      "2 1 -1 5 -3 1 0\n"
                                      "3 0 -1 0 0 1 1\n"
                                      "5 -1 1 0 0 0 0\n";
    static const struct {
        unsigned held[IN_ACTIONS];
        unsigned pressed[IN_ACTIONS];
        float look_x, look_y;
    } expect[6] = {
        {{1, 0, 0, 0, 0, 0}, {1, 0, 0, 0, 0, 0}, 0, 0}, {{1, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}, 0, 0},
        {{1, 0, 1, 0, 1, 0}, {0, 0, 1, 0, 1, 0}, 5, -3}, {{0, 0, 1, 0, 1, 1}, {0, 0, 0, 0, 0, 1}, 0, 0},
        {{0, 0, 1, 0, 1, 1}, {0, 0, 0, 0, 0, 0}, 0, 0}, {{0, 1, 0, 1, 0, 0}, {0, 1, 0, 1, 0, 0}, 0, 0}};
    In_Replay replay;
    REQUIRE(In_ReplayParse(&replay, replay_text), "replay parse");
    In_State state;
    In_Init(&state);
    for (uint64_t tick = 0; tick < 6; ++tick) {
        Sys_Input input;
        In_ReplayInput(&replay, tick, &input);
        In_Update(&state, &input);
        for (int a = 0; a < IN_ACTIONS; ++a)
            REQUIRE(state.held[0][a] == expect[tick].held[a] && state.pressed[0][a] == expect[tick].pressed[a],
                    "replay tick %llu action %d: held %d pressed %d", (unsigned long long)tick, a,
                    state.held[0][a], state.pressed[0][a]);
        REQUIRE(state.look_x == expect[tick].look_x && state.look_y == expect[tick].look_y,
                "replay tick %llu look %g,%g", (unsigned long long)tick, state.look_x, state.look_y);
        In_EndTick(&state);
    }
    printf("iface input: 6 replay ticks matched (bindings, held/pressed, look)\n");
    return true;
}
static bool input_body(void) {
    Sys_Input input;
    REQUIRE(Sys_PollInput(&input) && !input.pads[0].connected, "a pad is connected before the test attached one");
    const SDL_VirtualJoystickDesc desc = {.version = sizeof(SDL_VirtualJoystickDesc),
                                          .type = SDL_JOYSTICK_TYPE_GAMEPAD,
                                          .naxes = SDL_GAMEPAD_AXIS_COUNT,
                                          .nbuttons = 6,
                                          .button_mask = (1u << SDL_GAMEPAD_BUTTON_SOUTH) |
                                                         (1u << SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) |
                                                         (1u << SDL_GAMEPAD_BUTTON_DPAD_UP) |
                                                         (1u << SDL_GAMEPAD_BUTTON_DPAD_DOWN) |
                                                         (1u << SDL_GAMEPAD_BUTTON_DPAD_LEFT) |
                                                         (1u << SDL_GAMEPAD_BUTTON_DPAD_RIGHT),
                                          .axis_mask = (1u << SDL_GAMEPAD_AXIS_COUNT) - 1,
                                          .name = "rw-iface virtual pad"};
    const SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
    REQUIRE(id != 0, "SDL_AttachVirtualJoystick: %s", SDL_GetError());
    SDL_Joystick *joystick = SDL_OpenJoystick(id);
    REQUIRE(joystick != NULL, "SDL_OpenJoystick: %s", SDL_GetError());
    Sys_ControllerDevices devices;
    bool ok = poll_until_connected(&input, true);
    if (!ok)
        report_fail("controller never appeared in Sys_PollInput");
    ok = ok && Sys_DiscoverControllers(&devices) && devices.connected[0] && !devices.accessory_present[0];
    if (ok && !devices.connected[0])
        report_fail("Sys_DiscoverControllers lost the pad");
    ok = ok && input_stream(joystick);
    if (ok) {
        SDL_Event quit = {.type = SDL_EVENT_QUIT};
        SDL_PushEvent(&quit);
        ok = Sys_PollInput(&input) && input.quit && Sys_PollInput(&input) && !input.quit;
        if (!ok)
            report_fail("quit event not reported exactly once");
    }
    if (ok) {
        SDL_CloseJoystick(joystick);
        joystick = NULL;
        SDL_DetachVirtualJoystick(id);
        ok = poll_until_connected(&input, false);
        if (!ok)
            report_fail("unplugged pad still reported connected");
    }
    if (joystick)
        SDL_CloseJoystick(joystick);
    if (!ok || !input_replay())
        return false;
    printf("iface input: PASS\n");
    return true;
}

/* ---- file / save ---------------------------------------------------------------------------------------------- */
static void fill(uint8_t *bytes, size_t size, uint32_t seed) {
    uint32_t x = seed ? seed : 1;
    for (size_t i = 0; i < size; ++i) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        bytes[i] = (uint8_t)(x >> 8);
    }
    /* Bytes that text-mode I/O or C strings would mangle must survive. */
    if (size >= 8)
        memcpy(bytes, "\0\r\n\x1a\xff\0\n\r", 8);
}
static bool round_trip(const char *name, const uint8_t *bytes, size_t size) {
    const char *directory = Sys_UserPath(SYS_PATH_DATA);
    char path[SYS_PATH_SIZE];
    (void)snprintf(path, sizeof(path), "%s/%s", directory, name);
    REQUIRE(Sys_WriteFile(path, bytes, size), "write %s", name);
    uint8_t *loaded;
    size_t loaded_size;
    loaded = Sys_LoadFile(path, size, &loaded_size);
    REQUIRE(loaded && loaded_size == size && memcmp(loaded, bytes, size) == 0, "load %s differs", name);
    Sys_Free(loaded);
    uint8_t *buffer = SDL_malloc(size);
    REQUIRE(buffer != NULL, "allocation");
    size_t read = 0;
    const bool read_ok = Sys_ReadFile(path, buffer, size, &read) && read == size && memcmp(buffer, bytes, size) == 0;
    const bool small_rejected = !Sys_ReadFile(path, buffer, size - 1, &read) && read == 0;
    SDL_free(buffer);
    REQUIRE(read_ok, "read %s differs", name);
    REQUIRE(small_rejected, "read %s into a too small buffer was accepted", name);
    REQUIRE(Sys_LoadFile(path, size - 1, &loaded_size) == NULL && loaded_size == 0,
            "load %s over its maximum was accepted", name);
    return true;
}
static bool file_body(void) {
    const char *config = Sys_UserPath(SYS_PATH_CONFIG), *data = Sys_UserPath(SYS_PATH_DATA);
    REQUIRE(config && data && strcmp(config, data) != 0, "user paths missing or identical");
    SDL_PathInfo info;
    REQUIRE(SDL_GetPathInfo(config, &info) && info.type == SDL_PATHTYPE_DIRECTORY, "config dir %s does not exist", config);
    REQUIRE(SDL_GetPathInfo(data, &info) && info.type == SDL_PATHTYPE_DIRECTORY, "data dir %s does not exist", data);
    REQUIRE(strstr(config, "rw-iface") && strstr(data, "rw-iface"), "paths do not carry the application id");
#if defined(__linux__)
    REQUIRE(!strncmp(config, work_dir, strlen(work_dir)) &&
                !strncmp(data, work_dir, strlen(work_dir)),
            "user paths escaped the work directory: %s, %s", config, data);
#endif
    REQUIRE(Sys_UserPath((Sys_PathKind)7) == NULL, "out of range path kind returned a path");
    static uint8_t eeprom[2048], pak[0x8000], config_text[512];
    fill(eeprom, sizeof(eeprom), 0x2545F491);
    fill(pak, sizeof(pak), 0x9E3779B9);
    int length = snprintf((char *)config_text, sizeof(config_text), "mouse_sensitivity 2.5\nfullscreen 0\nplayer1 \"caf\xc3\xa9\"\n");
    REQUIRE(length > 0, "config text");
    char name[SYS_PATH_SIZE];
    (void)snprintf(name, sizeof(name), "%s/config.cfg", config);
    REQUIRE(Sys_WriteFile(name, config_text, (size_t)length), "write config");
    uint8_t *loaded = NULL;
    size_t size = 0;
    loaded = Sys_LoadFile(name, 4096, &size);
    REQUIRE(loaded && size == (size_t)length && memcmp(loaded, config_text, size) == 0, "config round trip");
    Sys_Free(loaded);
    REQUIRE(round_trip("save.eep", eeprom, sizeof(eeprom)), "eeprom");
    REQUIRE(round_trip("pak1.mpk", pak, sizeof(pak)), "pak");
    REQUIRE(round_trip("s\xc3\xa0ve-\xc3\xbc.eep", eeprom, 512), "non-ASCII file name");
    /* Overwriting with a shorter image must not leave a tail of the old one. */
    REQUIRE(round_trip("save.eep", eeprom, 512), "shrinking overwrite");
    loaded = Sys_LoadFile(name, 4096, &size);
    REQUIRE(loaded != NULL, "reload config");
    Sys_Free(loaded);
    uint8_t tiny;
    size_t missing = 99;
    char absent[SYS_PATH_SIZE];
    (void)snprintf(absent, sizeof(absent), "%s/absent.sav", data);
    REQUIRE(!Sys_ReadFile(absent, &tiny, 1, &missing) && missing == 0, "missing file read succeeded");
    REQUIRE(Sys_LoadFile(absent, 1, &missing) == NULL, "missing file load succeeded");
    REQUIRE(!Sys_WriteFile("/nonexistent-dir-rw-iface/x", &tiny, 1), "write into a missing directory succeeded");
    return true;
}
static bool file_persist(void) {
    /* A save written in one platform lifetime is readable in the next (reopen after Sys_Shutdown). */
    const char *data = Sys_UserPath(SYS_PATH_DATA);
    char path[SYS_PATH_SIZE];
    (void)snprintf(path, sizeof(path), "%s/pak1.mpk", data);
    static uint8_t pak[0x8000];
    fill(pak, sizeof(pak), 0x9E3779B9);
    size_t size;
    uint8_t *loaded = Sys_LoadFile(path, sizeof(pak), &size);
    REQUIRE(loaded && size == sizeof(pak) && memcmp(loaded, pak, size) == 0, "pak did not survive a platform restart");
    Sys_Free(loaded);
    printf("iface file: PASS config, EEPROM (2048 B), Controller Pak (32768 B), UTF-8 name, overwrite shrink, restart\n");
    return true;
}

/* ---- core / time ---------------------------------------------------------------------------------------------- */
typedef struct {
    SDL_Mutex *mutex;
    int counter;
} Shared;
static int worker(void *data) {
    Shared *shared = data;
    for (int i = 0; i < 10000; ++i) {
        SDL_LockMutex(shared->mutex);
        ++shared->counter;
        SDL_UnlockMutex(shared->mutex);
    }
    void *block = Sys_Alloc(4096);
    const bool zero = block && ((unsigned char *)block)[4095] == 0;
    Sys_Free(block);
    return zero ? 0 : 1;
}
static bool pacing(uint32_t hertz) {
    Sys_Config config = {.application_id = "rw-iface", .window_title = "rw-iface", .width = 64, .height = 64,
                         .headless = true};
    REQUIRE(Sys_Init(&config), "Sys_Init headless for %u Hz", hertz);
    Sys_Input input;
    REQUIRE(Sys_StartTicks(hertz), "tick source %u Hz did not start", hertz);
    const uint32_t ticks = hertz * 6 / 10;
    const uint64_t nominal = UINT64_C(1000000000) / hertz;
    REQUIRE(Iface_ClockInterval() == nominal, "%u Hz: timer interval %llu ns, want %llu ns", hertz,
            (unsigned long long)Iface_ClockInterval(), (unsigned long long)nominal);
    /* Reproduce the failing 18-tick 730.9 ms observation as scheduler lateness.
     * Even an arbitrary late delivery must preserve the requested cadence. */
    const uint64_t late = UINT64_C(730900000);
    for (uint32_t i = 0; i < ticks; ++i) {
        Iface_ClockSet(late * (i + 1));
        REQUIRE(Iface_ClockTick(), "%u Hz: callback must signal exactly one tick", hertz);
        REQUIRE(Sys_WaitTick(&input), "Sys_WaitTick failed at %u Hz", hertz);
        REQUIRE(Iface_ClockInterval() == nominal, "%u Hz: callback changed cadence", hertz);
    }
    Sys_Shutdown();
    REQUIRE(!Iface_ClockTick(), "timer survived shutdown");
    printf("iface core: %u Hz ok: %u injected late ticks, exact %llu ns interval\n", hertz, ticks,
           (unsigned long long)nominal);
    return true;
}
static bool core_body(void) {
    const uint64_t samples[] = {0, 1, 999999, 1000000, UINT64_C(730900000), UINT64_C(100000000000)};
    for (size_t i = 0; i < sizeof(samples) / sizeof(samples[0]); ++i) {
        Iface_ClockSet(samples[i]);
        REQUIRE(Sys_Nanoseconds() == samples[i], "Sys_Nanoseconds changed injected clock value");
    }
    const uint32_t sleeps[] = {0, 1, 20, 250};
    for (size_t i = 0; i < sizeof(sleeps) / sizeof(sleeps[0]); ++i) {
        Sys_Sleep(sleeps[i]);
        REQUIRE(Iface_ClockSleep() == sleeps[i], "Sys_Sleep changed millisecond request");
    }
    void *zeroed = Sys_Alloc(1u << 20);
    bool zero = zeroed != NULL;
    for (size_t i = 0; zero && i < (1u << 20); ++i)
        zero = ((unsigned char *)zeroed)[i] == 0;
    Sys_Free(zeroed);
    Sys_Free(NULL);
    REQUIRE(zero, "Sys_Alloc did not return zeroed memory");
    Shared shared = {.mutex = SDL_CreateMutex()};
    REQUIRE(shared.mutex != NULL, "SDL_CreateMutex");
    SDL_Thread *threads[4];
    for (int i = 0; i < 4; ++i)
        threads[i] = SDL_CreateThread(worker, "rw-iface", &shared);
    int failed = 0;
    for (int i = 0; i < 4; ++i) {
        int status = 1;
        if (threads[i])
            SDL_WaitThread(threads[i], &status);
        failed += status;
    }
    SDL_DestroyMutex(shared.mutex);
    REQUIRE(failed == 0 && shared.counter == 40000, "threads: %d failed, counter %d (want 40000)", failed,
            shared.counter);
    Sys_Assert(true, "true", __FILE__, __LINE__);
    Sys_Log("rw-iface log line");
    Sys_Config bad[] = {{"a/b", "t", 64, 64, true, false}, {"ok", "", 64, 64, true, false},
                        {"ok", "t", 0, 64, true, false}, {"", "t", 64, 64, true, false},
                        {"..", "t", 64, 64, true, false}};
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i)
        REQUIRE(!Sys_Init(&bad[i]), "Sys_Init accepted invalid config %zu", i);
    REQUIRE(!Sys_Init(NULL), "Sys_Init accepted NULL");
    REQUIRE(!Sys_StartTicks(30), "tick source started before Sys_Init");
    return pacing(30) && pacing(60) &&
           (printf("iface core: PASS injected clock, sleep requests, 4 threads x mutex, alloc, bad config\n"),
            true);
}

/* ---- driver --------------------------------------------------------------------------------------------------- */
typedef struct {
    const char *name;
    bool (*body)(void);
    bool windowed;
} Interface;
static bool run(const Interface *face) {
    current = face->name;
    isolate(face->name);
    char directory[SYS_PATH_SIZE];
    (void)snprintf(directory, sizeof(directory), "%s/%s", work_dir, face->name);
    (void)SDL_CreateDirectory(directory);
    if (!strcmp(face->name, "core"))
        return face->body(); /* manages its own platform lifetimes */
    Sys_Config config = {.application_id = "rw-iface", .window_title = "rw-iface", .width = VIDEO_SIZE,
                         .height = VIDEO_SIZE, .headless = !face->windowed};
    if (!Sys_Init(&config)) {
        report_fail("Sys_Init failed: %s", SDL_GetError());
        return false;
    }
    bool ok = face->body();
    Sys_Shutdown();
    if (ok && !strcmp(face->name, "file")) {
        /* second lifetime, same directories */
        ok = Sys_Init(&config) && file_persist();
        if (ok)
            Sys_Shutdown();
        else
            report_fail("Sys_Init failed on restart");
    }
    return ok;
}
int main(int argc, char **argv) {
    static const Interface interfaces[] = {{"core", core_body, false}, {"file", file_body, false},
                                           {"input", input_body, true}, {"audio", audio_body, true},
                                           {"video", video_body, true}};
    const char *selected = argc > 1 ? argv[1] : "all";
    for (int i = 2; i < argc; ++i) {
        if (!strcmp(argv[i], "--update-golden"))
            update_golden = true;
        else if (!strcmp(argv[i], "--data") && i + 1 < argc)
            data_dir = argv[++i];
        else if (!strcmp(argv[i], "--work") && i + 1 < argc)
            work_dir = argv[++i];
        else {
            fprintf(stderr, "usage: rw-iface video|audio|input|file|core|all [--data DIR] [--work DIR] [--update-golden]\n");
            return 2;
        }
    }
    /* Deterministic, device-free backends on every platform; a caller's own SDL_*DRIVER choice wins. */
    if (!(work_dir[0] == '/' || (work_dir[0] && work_dir[1] == ':'))) { /* XDG_* must be absolute */
        char *cwd = SDL_GetCurrentDirectory();
        static char absolute[SYS_PATH_SIZE];
        (void)snprintf(absolute, sizeof(absolute), "%s%s", cwd ? cwd : "", work_dir);
        SDL_free(cwd);
        work_dir = absolute;
    }
    default_env("SDL_VIDEODRIVER", !strcmp(selected, "video") || !strcmp(selected, "all")
                                       ? "offscreen" : "dummy");
    default_env("SDL_AUDIODRIVER", "disk");
#if defined(__linux__)
    /* The device-free video proof uses Mesa lavapipe, never a host GPU driver. */
    default_env("VK_LOADER_DRIVERS_SELECT", "*lvp*");
#endif
    (void)SDL_SetHint(SDL_HINT_SHUTDOWN_DBUS_ON_QUIT, "1");
    (void)SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    (void)SDL_SetHint("SDL_JOYSTICK_HIDAPI", "0");
    (void)SDL_SetHint("SDL_JOYSTICK_RAWINPUT", "0");
    (void)SDL_CreateDirectory(work_dir);
    int ran = 0, failed = 0;
    for (size_t i = 0; i < sizeof(interfaces) / sizeof(interfaces[0]); ++i) {
        if (strcmp(selected, "all") && strcmp(selected, interfaces[i].name))
            continue;
        ++ran;
        if (!run(&interfaces[i]))
            ++failed;
    }
    if (!ran) {
        fprintf(stderr, "unknown interface %s\n", selected);
        return 2;
    }
    printf("rw-iface: %d interface(s), %d failed\n", ran, failed);
    return failed ? 1 : 0;
}
