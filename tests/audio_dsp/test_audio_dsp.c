/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The audio output helpers: the soft limiter keeps a loud multi voice mix off the digital ceiling and leaves a quiet one
 * untouched, the startup lines say what they must, the playback device matching is predictable, and the WAV tap writes
 * exactly the samples the mixer made. The whole program runs in well under 100 ms. */
#include "sys/audio_dsp.h"

#include <stdio.h>
#include <time.h>

static int failures;
#define CHECK(condition)                                                                                      \
    do {                                                                                                      \
        if (!(condition)) {                                                                                   \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                              \
            ++failures;                                                                                       \
        }                                                                                                     \
    } while (0)

enum { RATE = 48000, FRAMES = 4800 };
static const double TAU = 6.283185307179586;

/* Eight voices of gunfire and explosions summed at the game's volume 0.85: the peaks pass 2.0 and a plain clip flattens
 * them. Each voice has its own pitch and phase. */
static void loud_mix(float *mix, size_t frames) {
    for (size_t i = 0; i < frames; ++i) {
        double sum = 0.0;
        for (int voice = 0; voice < 8; ++voice)
            sum += 0.3 * sin(TAU * (110.0 + 37.0 * voice) * (double)i / RATE + 0.4 * voice);
        mix[i] = (float)(0.85 * sum);
    }
}

/* The longest run of samples sitting on the largest magnitude of the block, and how many sit there. */
static void flat_top(const int16_t *pcm, size_t count, int *run_out, int *at_peak_out) {
    int peak = 0;
    for (size_t i = 0; i < count; ++i)
        if (abs(pcm[i]) > peak)
            peak = abs(pcm[i]);
    int run = 0, longest = 0, at_peak = 0;
    for (size_t i = 0; i < count; ++i) {
        if (abs(pcm[i]) == peak) {
            ++at_peak;
            longest = ++run > longest ? run : longest;
        } else {
            run = 0;
        }
    }
    *run_out = longest;
    *at_peak_out = at_peak;
}

static void test_limiter_transparent(void) {
    /* Unity gain: every sample up to the knee comes back bit for bit, in both signs. */
    for (int i = -1000; i <= 1000; ++i) {
        const float x = (float)i * AUDIO_LIMIT_KNEE / 1000.0f;
        CHECK(Audio_SoftLimit(x) == x);
    }
    float quiet[FRAMES], copy[FRAMES];
    for (size_t i = 0; i < FRAMES; ++i)
        quiet[i] = copy[i] = (float)(0.5 * sin(TAU * 440.0 * (double)i / RATE));
    Audio_SoftLimitBlock(quiet, FRAMES);
    CHECK(memcmp(quiet, copy, sizeof quiet) == 0);
}

static void test_limiter_curve(void) {
    float previous = Audio_SoftLimit(AUDIO_LIMIT_KNEE);
    for (int i = 1; i <= 4000; ++i) {
        const float x = AUDIO_LIMIT_KNEE + (float)i * 0.001f;
        const float y = Audio_SoftLimit(x);
        CHECK(y > previous);                  /* rising: louder in is louder out, even far past the knee */
        CHECK(y < AUDIO_LIMIT_CEILING);       /* and never on or over the ceiling */
        CHECK(y < x);                         /* it only ever takes level away */
        CHECK(Audio_SoftLimit(-x) == -y);     /* the same on both halves of the wave */
        previous = y;
    }
    /* No corner at the knee: the slope just past it is still about 1. */
    const float step = 0.001f;
    const float slope = (Audio_SoftLimit(AUDIO_LIMIT_KNEE + step) - Audio_SoftLimit(AUDIO_LIMIT_KNEE)) / step;
    CHECK(slope > 0.97f && slope <= 1.0f);
    CHECK(Audio_SoftLimit(1.0e30f) <= AUDIO_LIMIT_CEILING);
    CHECK(Audio_SoftLimit(INFINITY) <= AUDIO_LIMIT_CEILING && Audio_SoftLimit(-INFINITY) >= -AUDIO_LIMIT_CEILING);
    CHECK(Audio_SoftLimit(NAN) == 0.0f);
}

static void test_limiter_no_flat_top(void) {
    float mix[FRAMES], limited[FRAMES];
    int16_t hard[FRAMES], soft[FRAMES];
    loud_mix(mix, FRAMES);
    float loudest = 0.0f;
    for (size_t i = 0; i < FRAMES; ++i) {
        loudest = fabsf(mix[i]) > loudest ? fabsf(mix[i]) : loudest;
        limited[i] = Audio_SoftLimit(mix[i]);
        hard[i] = Audio_ToS16(mix[i]);   /* what the device does with no limiter: clip at full scale */
        soft[i] = Audio_ToS16(limited[i]);
    }
    CHECK(loudest > 1.5f); /* the test mix really is over full scale */
    int hard_run, hard_peak, soft_run, soft_peak;
    flat_top(hard, FRAMES, &hard_run, &hard_peak);
    flat_top(soft, FRAMES, &soft_run, &soft_peak);
    CHECK(hard_peak >= 20 && hard_run >= 4);   /* proof the mix flat-tops without the limiter */
    CHECK(soft_peak <= 4 && soft_run <= 2);    /* and its peaks stay round with it */
    int worst = 0;
    for (size_t i = 0; i < FRAMES; ++i)
        worst = abs(soft[i]) > worst ? abs(soft[i]) : worst;
    CHECK(worst < 32767 && (float)worst <= AUDIO_LIMIT_CEILING * 32767.0f + 1.0f);
}

static void test_telemetry(void) {
    AudioOpenInfo info = {0};
    snprintf(info.driver, sizeof info.driver, "pipewire");
    snprintf(info.device, sizeof info.device, "Built-in Audio");
    snprintf(info.stream_format, sizeof info.stream_format, "f32");
    snprintf(info.device_format, sizeof info.device_format, "s16");
    info.stream_rate = 48000;
    info.stream_channels = 2;
    info.device_rate = 44100;
    info.device_channels = 2;
    char line[512];
    const size_t length = Audio_FormatOpen(line, sizeof line, &info);
    CHECK(length == strlen(line));
    CHECK(strstr(line, "driver=pipewire") && strstr(line, "device=\"Built-in Audio\""));
    CHECK(strstr(line, "stream=48000 Hz 2 ch f32") && strstr(line, "hardware=44100 Hz 2 ch s16"));
    CHECK(!strstr(line, "requested"));
    snprintf(info.requested, sizeof info.requested, "usb");
    (void)Audio_FormatOpen(line, sizeof line, &info);
    CHECK(strstr(line, "requested=\"usb\""));
    char tiny[16];
    CHECK(Audio_FormatOpen(tiny, sizeof tiny, &info) == strlen(tiny) && strlen(tiny) == sizeof tiny - 1);

    CHECK(Audio_FormatFallback(line, sizeof line, true, 1500, NULL) == strlen(line));
    CHECK(strstr(line, "timed out after 1500 ms") && strstr(line, "silent pump thread"));
    (void)Audio_FormatFallback(line, sizeof line, false, 1500, "No such device");
    CHECK(strstr(line, "No such device") && strstr(line, "silent pump thread") && !strstr(line, "timed out"));

    /* The rates the release audio log named wrongly: a 22050 Hz mixer on a 44100 Hz device says both. */
    (void)Audio_FormatRates(line, sizeof line, 22050, 44100);
    CHECK(strstr(line, "mixer 22050 Hz") && strstr(line, "device 44100 Hz") && strstr(line, "resampled"));
    (void)Audio_FormatRates(line, sizeof line, 48000, 48000);
    CHECK(strstr(line, "device 48000 Hz") && !strstr(line, "resampled"));
    (void)Audio_FormatRates(line, sizeof line, 22050, 0);
    CHECK(strstr(line, "unknown"));
}

static void test_device_match(void) {
    const char *names[] = {"Built-in Audio Analog Stereo", "USB Headset", "HDMI Output", "HDMI Output 2"};
    CHECK(Audio_MatchDevice(names, 4, "USB Headset") == 1);
    CHECK(Audio_MatchDevice(names, 4, "usb headset") == 1);
    CHECK(Audio_MatchDevice(names, 4, "headset") == 1);
    CHECK(Audio_MatchDevice(names, 4, "HDMI Output") == 2); /* the exact name beats the longer one that holds it */
    CHECK(Audio_MatchDevice(names, 4, "hdmi") == -1);       /* two names hold it: no choice, the default plays */
    CHECK(Audio_MatchDevice(names, 4, "bluetooth") == -1);
    CHECK(Audio_MatchDevice(names, 4, "auto") == -1 && Audio_MatchDevice(names, 4, "AUTO") == -1);
    CHECK(Audio_MatchDevice(names, 4, "") == -1 && Audio_MatchDevice(names, 4, NULL) == -1);
    CHECK(Audio_MatchDevice(NULL, 0, "usb") == -1);
}

static uint32_t get32(const unsigned char *at) {
    return (uint32_t)at[0] | (uint32_t)at[1] << 8 | (uint32_t)at[2] << 16 | (uint32_t)at[3] << 24;
}
static uint16_t get16(const unsigned char *at) {
    return (uint16_t)(at[0] | at[1] << 8);
}

static void test_wav_tap(const char *directory) {
    /* The tap has the shape of Sys_AudioTap: Sys_AudioSetTap(AudioWav_Tap, &wav). */
    void (*tap)(void *, const float *, size_t) = AudioWav_Tap;
    char path[1024];
    snprintf(path, sizeof path, "%s/tap.wav", directory);
    AudioWav wav;
    CHECK(AudioWav_Open(&wav, path, RATE, 2));
    float mix[FRAMES * 2];
    loud_mix(mix, FRAMES);
    for (size_t i = FRAMES; i-- > 0;)
        mix[i * 2] = mix[i * 2 + 1] = Audio_SoftLimit(mix[i]);
    mix[0] = 7.0f;   /* clamped, never wrapped */
    mix[1] = -7.0f;
    tap(&wav, mix, FRAMES / 2);                      /* two blocks, as the mixer hands them over */
    tap(&wav, mix + FRAMES, FRAMES - FRAMES / 2);
    CHECK(AudioWav_Close(&wav));

    FILE *file = fopen(path, "rb");
    CHECK(file != NULL);
    if (!file)
        return;
    static unsigned char bytes[44 + FRAMES * 4 + 16];
    const size_t got = fread(bytes, 1, sizeof bytes, file);
    fclose(file);
    CHECK(got == 44 + (size_t)FRAMES * 4);
    CHECK(!memcmp(bytes, "RIFF", 4) && !memcmp(bytes + 8, "WAVEfmt ", 8) && !memcmp(bytes + 36, "data", 4));
    CHECK(get32(bytes + 4) == 36u + FRAMES * 4u && get32(bytes + 40) == FRAMES * 4u);
    CHECK(get16(bytes + 20) == 1 && get16(bytes + 22) == 2 && get32(bytes + 24) == RATE);
    CHECK(get32(bytes + 28) == RATE * 4u && get16(bytes + 32) == 4 && get16(bytes + 34) == 16);
    int mismatches = 0;
    for (size_t i = 0; i < (size_t)FRAMES * 2; ++i)
        mismatches += (int16_t)get16(bytes + 44 + i * 2) != Audio_ToS16(mix[i]);
    CHECK(mismatches == 0);
    CHECK((int16_t)get16(bytes + 44) == 32767 && (int16_t)get16(bytes + 46) == -32767);
    remove(path);

    CHECK(!AudioWav_Open(&wav, "", RATE, 2) && !AudioWav_Open(&wav, path, 0, 2) && !AudioWav_Open(&wav, path, RATE, 0));
    CHECK(Audio_ToS16(NAN) == 0 && Audio_ToS16(0.5f) == 16384);
}

int main(int argc, char **argv) {
    const clock_t begin = clock();
    test_limiter_transparent();
    test_limiter_curve();
    test_limiter_no_flat_top();
    test_telemetry();
    test_device_match();
    test_wav_tap(argc > 1 ? argv[1] : ".");
    const double milliseconds = 1000.0 * (double)(clock() - begin) / CLOCKS_PER_SEC;
    CHECK(milliseconds < 100.0);
    if (failures) {
        fprintf(stderr, "audio_dsp: %d checks failed\n", failures);
        return EXIT_FAILURE;
    }
    printf("audio_dsp: ok in %.1f ms\n", milliseconds);
    return EXIT_SUCCESS;
}
