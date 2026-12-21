/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../../code/audio/s_out_sdl.h"
#include "test_check.h"

#include <string.h>

#ifdef TEST_MIXOUT_RESAMPLING
#include <SDL3/SDL.h>

static SDL_AudioStream *stream;
static SDL_AudioDeviceID last_device;
static int last_channels;

/* Use SDL's real stream and resampler without attaching a playback device. The stream keeps the channel count asked. */
SDL_AudioStream *SDLCALL __wrap_SDL_OpenAudioDeviceStream(SDL_AudioDeviceID id, const SDL_AudioSpec *src,
                                                       SDL_AudioStreamCallback callback, void *context)
{
    const SDL_AudioSpec dst = {.format = SDL_AUDIO_F32, .channels = src->channels, .freq = 48000};
    last_device = id;
    last_channels = src->channels;
    stream = SDL_CreateAudioStream(src, &dst);
    Test_Check(stream && SDL_SetAudioStreamGetCallback(stream, callback, context), "stream accepts pull callback");
    return stream;
}

bool SDLCALL __wrap_SDL_ResumeAudioStreamDevice(SDL_AudioStream *opened)
{
    return opened == stream;
}

bool SDLCALL __wrap_SDL_PauseAudioStreamDevice(SDL_AudioStream *opened)
{
    return opened == stream;
}

static void pull_tone(void *context, float *out, size_t frames)
{
    const float *tone = context;
    for (size_t i = 0; i < frames; ++i) {
        out[2 * i] = tone[0];
        out[2 * i + 1] = tone[1];
    }
}

static void test_resampling(void)
{
    float tone[2] = {0.75f, -0.5f};
    const MixoutConfig config = {.layout = MIXOUT_STEREO, .rate = 22050, .pull = pull_tone, .context = tone};
    MixoutSdl *device;
    Test_Check(S_OutSdlOpen(&config, &device) == MIXOUT_OK, "open resampling output");
    Test_Check(last_device == SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, "default playback device selected");
    float out[2048 * 2];
    for (int i = 0; i < 3; ++i) {
        Test_Check(SDL_GetAudioStreamData(stream, out, sizeof out) == (int)sizeof out,
                   "resampling fills the requested block");
        Test_Check(out[2048] > 0.7f && out[2049] < -0.45f, "resampling preserves stereo channel order");
    }
    S_OutSdlClose(device);
}

static void test_devices(void)
{
    float tone[2] = {0.75f, -0.5f};
    MixoutDeviceList list;
    Test_Check(S_OutSdlDevices(&list) == MIXOUT_OK, "the playback devices are listed");
    Test_Check(list.count >= 0 && list.count <= MIXOUT_DEVICES_MAX, "the list is within bounds");
    for (int i = 0; i < list.count; ++i) Test_Check(list.name[i][0] != '\0', "every listed device has a name");

    MixoutConfig config = {.layout = MIXOUT_STEREO, .rate = 22050, .pull = pull_tone, .context = tone};
    MixoutSdl *device;
    config.device = "No Such Speaker";
    Test_Check(S_OutSdlOpen(&config, &device) == MIXOUT_OK && last_device == SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
               "a device that is not plugged in falls back to the system default");
    S_OutSdlClose(device);
    config.device = "auto";
    Test_Check(S_OutSdlOpen(&config, &device) == MIXOUT_OK && last_device == SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
               "auto selects the system default");
    S_OutSdlClose(device);
    if (list.count > 0) {
        config.device = list.name[0];
        Test_Check(S_OutSdlHasDevice(list.name[0]), "a listed device is reported as present");
        Test_Check(!S_OutSdlHasDevice("No Such Speaker") && !S_OutSdlHasDevice("auto"),
                   "missing devices and auto are not reported as explicit listed devices");
        Test_Check(S_OutSdlOpen(&config, &device) == MIXOUT_OK && last_device != SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
                   "a listed device is opened by its own id");
        Test_Check(S_OutSdlIsExplicit(device) && S_OutSdlOwnsDevice(device, last_device),
                   "explicitly opened device reports explicit ownership of its physical id");
        S_OutSdlClose(device);
    }
    config.device = "auto";
    Test_Check(S_OutSdlOpen(&config, &device) == MIXOUT_OK && !S_OutSdlIsExplicit(device),
               "default output is not marked as an explicit named device");
    Test_Check(!S_OutSdlOwnsDevice(device, 99999), "default output does not claim unrelated physical device ids");
    S_OutSdlClose(device);
    Test_Check(SDL_WasInit(SDL_INIT_AUDIO) != 0, "closing a stream keeps SDL_INIT_AUDIO alive for hotplug events");
}

static void test_layouts(void)
{
    float tone[2] = {0.75f, -0.5f};
    MixoutConfig config = {.layout = MIXOUT_STEREO, .rate = 22050, .pull = pull_tone, .context = tone};
    MixoutSdl *device;
    float out[2048 * MIXOUT_CHANNELS_MAX];

    config.output = MIXOUT_5_1;
    Test_Check(S_OutSdlOpen(&config, &device) == MIXOUT_OK && last_channels == 6, "a 5.1 device opens six channels");
    Test_Check(S_OutSdlOutputLayout(device) == MIXOUT_5_1 && !S_OutSdlBinaural(device), "the device reports its layout");
    Test_Check(SDL_GetAudioStreamData(stream, out, 2048 * 6 * (int)sizeof(float)) == 2048 * 6 * (int)sizeof(float),
               "the 5.1 stream fills");
    const float *frame = out + 6 * 1024;
    Test_Check(frame[0] > 0.7f && frame[1] < -0.45f, "direct 5.1 plays stereo on front left and right");
    Test_Check(frame[2] == 0.0f && frame[3] == 0.0f && frame[4] == 0.0f && frame[5] == 0.0f,
               "direct 5.1 leaves the other speakers silent");
    S_OutSdlClose(device);

    config.spatial = MIXOUT_SPATIAL_SURROUND;
    Test_Check(S_OutSdlOpen(&config, &device) == MIXOUT_OK, "surround opens on 5.1");
    Test_Check(SDL_GetAudioStreamData(stream, out, 2048 * 6 * (int)sizeof(float)) == 2048 * 6 * (int)sizeof(float),
               "the surround stream fills");
    frame = out + 6 * 1024;
    Test_Check(frame[4] != 0.0f || frame[5] != 0.0f, "surround spreads stereo to the rear speakers");
    for (int c = 0; c < 6; ++c) Test_Check(frame[c] <= 1.0f && frame[c] >= -1.0f, "every speaker stays within full scale");
    S_OutSdlClose(device);

    config.output = MIXOUT_7_1;
    config.spatial = MIXOUT_SPATIAL_OFF;
    Test_Check(S_OutSdlOpen(&config, &device) == MIXOUT_OK && last_channels == 8, "a 7.1 device opens eight channels");
    S_OutSdlClose(device);

    config.output = MIXOUT_MONO;
    Test_Check(S_OutSdlOpen(&config, &device) == MIXOUT_OK && last_channels == 1, "a mono device opens one channel");
    Test_Check(SDL_GetAudioStreamData(stream, out, 2048 * (int)sizeof(float)) == 2048 * (int)sizeof(float), "the mono stream fills");
    Test_Check(out[1024] > 0.1f && out[1024] < 0.2f, "mono is the average of left and right (0.125)");
    S_OutSdlClose(device);

    config.output = MIXOUT_7_1;
    config.spatial = MIXOUT_SPATIAL_HRTF;
    Test_Check(S_OutSdlOpen(&config, &device) == MIXOUT_OK && last_channels == 2, "binaural output is two channels whatever the layout asked");
    Test_Check(S_OutSdlBinaural(device) && S_OutSdlOutputLayout(device) == MIXOUT_STEREO, "the device reports binaural stereo");
    S_OutSdlClose(device);

    config.output = MIXOUT_AUTO;
    config.spatial = MIXOUT_SPATIAL_OFF;
    Test_Check(S_OutSdlOpen(&config, &device) == MIXOUT_OK, "an auto layout follows the device");
    S_OutSdlClose(device);
}

static void test_reopen(void)
{
    float tone[2] = {0.75f, -0.5f};
    MixoutConfig config = {.layout = MIXOUT_STEREO, .rate = 22050, .pull = pull_tone, .context = tone};
    MixoutSdl *device;
    Test_Check(S_OutSdlOpen(&config, &device) == MIXOUT_OK && last_channels == 2, "open stereo");
    config.output = MIXOUT_7_1;
    Test_Check(S_OutSdlReopen(&device, &config) == MIXOUT_OK && device && last_channels == 8, "a layout change reopens the stream");
    Test_Check(S_OutSdlOutputLayout(device) == MIXOUT_7_1, "the reopened device runs 7.1");
    MixoutConfig refused = config;
    refused.layout = MIXOUT_POSITIONAL;
    Test_Check(S_OutSdlReopen(&device, &refused) == MIXOUT_UNSUPPORTED && device, "a refused change keeps the sound going");
    Test_Check(last_channels == 8 && S_OutSdlOutputLayout(device) == MIXOUT_7_1, "the refused change reopened the previous layout");
    config.output = MIXOUT_STEREO;
    config.device = "No Such Speaker";
    Test_Check(S_OutSdlReopen(&device, &config) == MIXOUT_OK && last_device == SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
               "a reopen onto an unplugged device uses the default");
    Test_Check(S_OutSdlPause(device, true), "pause open mixout stream");
    Test_Check(S_OutSdlPause(device, true), "pause is idempotent");
    Test_Check(S_OutSdlReopen(&device, &config) == MIXOUT_OK && device, "reopen preserves paused stream");
    Test_Check(S_OutSdlPause(device, false), "resume open mixout stream");
    Test_Check(S_OutSdlPause(device, false), "resume is idempotent");
    Test_Check(!S_OutSdlPause(NULL, true), "pause rejects NULL device");
    S_OutSdlClose(device);
    MixoutSdl *none = NULL;
    Test_Check(S_OutSdlReopen(&none, &config) == MIXOUT_OK && none, "reopening nothing opens");
    S_OutSdlClose(none);
}
#endif

static void test_mapping(void)
{
    MixoutMapping mapping;
    Test_Check(S_OutMapping(MIXOUT_STEREO, &mapping) == MIXOUT_OK, "stereo supported");
    Test_Check(mapping.count == 2, "stereo channel count");
    Test_Check(mapping.order[0] == MIXOUT_FRONT_LEFT && mapping.order[1] == MIXOUT_FRONT_RIGHT, "left then right");

    Test_Check(S_OutMapping(MIXOUT_MONO, &mapping) == MIXOUT_OK && mapping.count == 1 &&
                   mapping.order[0] == MIXOUT_FRONT_CENTER, "mono is one center channel");

    Test_Check(S_OutMapping(MIXOUT_5_1, &mapping) == MIXOUT_OK && mapping.count == 6, "5.1 has six channels");
    const MixoutChannel five[] = {MIXOUT_FRONT_LEFT, MIXOUT_FRONT_RIGHT, MIXOUT_FRONT_CENTER, MIXOUT_LFE,
                                  MIXOUT_REAR_LEFT, MIXOUT_REAR_RIGHT};
    for (size_t i = 0; i < 6; ++i) Test_Check(mapping.order[i] == five[i], "5.1 order is FL FR FC LFE RL RR");

    Test_Check(S_OutMapping(MIXOUT_7_1, &mapping) == MIXOUT_OK && mapping.count == 8, "7.1 has eight channels");
    const MixoutChannel seven[] = {MIXOUT_FRONT_LEFT, MIXOUT_FRONT_RIGHT, MIXOUT_FRONT_CENTER, MIXOUT_LFE,
                                   MIXOUT_REAR_LEFT, MIXOUT_REAR_RIGHT, MIXOUT_SIDE_LEFT, MIXOUT_SIDE_RIGHT};
    for (size_t i = 0; i < 8; ++i) Test_Check(mapping.order[i] == seven[i], "7.1 order is FL FR FC LFE RL RR SL SR");

    const MixoutLayout refused[] = {MIXOUT_POSITIONAL, MIXOUT_AUTO};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i) {
        mapping.count = 2;
        Test_Check(S_OutMapping(refused[i], &mapping) == MIXOUT_UNSUPPORTED, "a layout with no speaker map is refused");
        Test_Check(mapping.count == 0, "no stale channel count");
    }
    Test_Check(S_OutMapping(MIXOUT_STEREO, NULL) == MIXOUT_INVALID, "missing mapping destination");
}

static void test_names(void)
{
    Test_Check(S_OutLayoutParse("mono") == MIXOUT_MONO && S_OutLayoutParse("Stereo") == MIXOUT_STEREO &&
                   S_OutLayoutParse("5.1") == MIXOUT_5_1 && S_OutLayoutParse("7.1") == MIXOUT_7_1,
               "speaker layout names parse");
    Test_Check(S_OutLayoutParse("auto") == MIXOUT_AUTO && S_OutLayoutParse(NULL) == MIXOUT_AUTO &&
                   S_OutLayoutParse("quadraphonic") == MIXOUT_AUTO, "auto, none and unknown text read as auto");
    Test_Check(!strcmp(S_OutLayoutName(MIXOUT_5_1), "5.1") && !strcmp(S_OutLayoutName(MIXOUT_AUTO), "auto") &&
                   !strcmp(S_OutLayoutName(MIXOUT_MONO), "mono"), "layout names round trip");
    Test_Check(S_OutLayoutForChannels(1) == MIXOUT_MONO && S_OutLayoutForChannels(2) == MIXOUT_STEREO &&
                   S_OutLayoutForChannels(6) == MIXOUT_5_1 && S_OutLayoutForChannels(7) == MIXOUT_5_1 &&
                   S_OutLayoutForChannels(8) == MIXOUT_7_1 && S_OutLayoutForChannels(12) == MIXOUT_7_1 &&
                   S_OutLayoutForChannels(0) == MIXOUT_STEREO,
               "a device's channel count picks the layout");
    Test_Check(S_OutSpatialParse("hrtf") == MIXOUT_SPATIAL_HRTF && S_OutSpatialParse("SURROUND") == MIXOUT_SPATIAL_SURROUND &&
                   S_OutSpatialParse("off") == MIXOUT_SPATIAL_OFF && S_OutSpatialParse("nonsense") == MIXOUT_SPATIAL_OFF &&
                   S_OutSpatialParse(NULL) == MIXOUT_SPATIAL_OFF, "spatial names parse and unknown reads as off");
    Test_Check(!strcmp(S_OutSpatialName(MIXOUT_SPATIAL_HRTF), "hrtf") && !strcmp(S_OutSpatialName(MIXOUT_SPATIAL_SURROUND), "surround") &&
                   !strcmp(S_OutSpatialName(MIXOUT_SPATIAL_OFF), "off"), "spatial names round trip");
}

static void test_device_pick(void)
{
    const char *const names[] = {"Speakers (Realtek)", "USB Headset", "HDMI Output"};
    Test_Check(S_OutPickDevice(names, 3, "USB Headset") == 1, "a plugged in device is found by name");
    Test_Check(S_OutPickDevice(names, 3, "HDMI Output") == 2, "the last device is found");
    Test_Check(S_OutPickDevice(names, 3, "usb headset") == -1, "device names match exactly");
    Test_Check(S_OutPickDevice(names, 3, "Bluetooth Buds") == -1, "an unplugged device falls back to the default");
    Test_Check(S_OutPickDevice(names, 3, "auto") == -1 && S_OutPickDevice(names, 3, "AUTO") == -1, "auto selects the default");
    Test_Check(S_OutPickDevice(names, 3, "") == -1 && S_OutPickDevice(names, 3, NULL) == -1, "no name selects the default");
    Test_Check(S_OutPickDevice(NULL, 0, "USB Headset") == -1 && S_OutPickDevice(names, 0, "USB Headset") == -1,
               "no devices at all selects the default");
}

int main(void)
{
    test_mapping();
    test_names();
    test_device_pick();
#ifdef TEST_MIXOUT_RESAMPLING
    Test_Check(S_OutSdlInit(), "initialize SDL audio subsystem");
    test_resampling();
    test_devices();
    test_layouts();
    test_reopen();
    S_OutSdlQuit();
#endif
    puts("S_OutLayout ok");
    return 0;
}
