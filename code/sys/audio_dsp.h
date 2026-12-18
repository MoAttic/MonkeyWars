/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The audio output helpers every playback path shares, header only and free of SDL so a unit test runs them in
 * microseconds: the soft limiter that keeps a loud mix off the digital ceiling, the 16-bit PCM WAV writer behind the
 * deterministic captures, the startup telemetry lines and the playback device matching. */
#ifndef AUDIO_DSP_H
#define AUDIO_DSP_H

#include <ctype.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- the soft limiter ---- */

/* Below the knee a sample passes unchanged (unity gain, bit exact). Above it the sample bends toward the ceiling along
 * knee + (ceiling - knee) * u / (1 + u), u being the distance past the knee in knee widths: the slope is 1 at the knee
 * (no corner), the curve rises forever and reaches the ceiling only at infinity, so the peaks of a loud mix stay
 * rounded and distinct instead of lying flat on one value. The ceiling is just under full scale, which leaves the device's
 * own conversion and resampler room. The limiter has no memory, so it adds no latency, pumping or state. */
#define AUDIO_LIMIT_KNEE 0.75f
#define AUDIO_LIMIT_CEILING 0.98f

static inline float Audio_SoftLimit(float x) {
    if (x != x)
        return 0.0f;
    const float magnitude = fabsf(x);
    if (magnitude <= AUDIO_LIMIT_KNEE)
        return x;
    const float width = AUDIO_LIMIT_CEILING - AUDIO_LIMIT_KNEE;
    const float u = (magnitude > 1.0e6f ? 1.0e6f : magnitude - AUDIO_LIMIT_KNEE) / width;
    const float limited = AUDIO_LIMIT_KNEE + width * (u / (1.0f + u));
    return x < 0.0f ? -limited : limited;
}

static inline void Audio_SoftLimitBlock(float *samples, size_t count) {
    for (size_t i = 0; i < count; ++i)
        samples[i] = Audio_SoftLimit(samples[i]);
}

/* ---- the 16-bit PCM WAV writer ---- */

typedef struct {
    FILE *file;
    uint64_t data_bytes;
    int rate;
    int channels;
    bool failed;
} AudioWav;

static inline void Audio_WavPut32(unsigned char *at, uint32_t value) {
    at[0] = (unsigned char)(value & 0xffu);
    at[1] = (unsigned char)((value >> 8) & 0xffu);
    at[2] = (unsigned char)((value >> 16) & 0xffu);
    at[3] = (unsigned char)((value >> 24) & 0xffu);
}
static inline void Audio_WavPut16(unsigned char *at, uint16_t value) {
    at[0] = (unsigned char)(value & 0xffu);
    at[1] = (unsigned char)((value >> 8) & 0xffu);
}

/* The 44 byte canonical header for data_bytes of PCM. */
static inline void Audio_WavHeader(unsigned char header[44], int rate, int channels, uint32_t data_bytes) {
    memcpy(header, "RIFF", 4);
    Audio_WavPut32(header + 4, 36u + data_bytes);
    memcpy(header + 8, "WAVEfmt ", 8);
    Audio_WavPut32(header + 16, 16u);
    Audio_WavPut16(header + 20, 1u); /* integer PCM */
    Audio_WavPut16(header + 22, (uint16_t)channels);
    Audio_WavPut32(header + 24, (uint32_t)rate);
    Audio_WavPut32(header + 28, (uint32_t)rate * (uint32_t)channels * 2u);
    Audio_WavPut16(header + 32, (uint16_t)(channels * 2));
    Audio_WavPut16(header + 34, 16u);
    memcpy(header + 36, "data", 4);
    Audio_WavPut32(header + 40, data_bytes);
}

static inline bool AudioWav_Open(AudioWav *wav, const char *path, int rate, int channels) {
    if (!wav || !path || !path[0] || rate <= 0 || channels <= 0 || channels > 8)
        return false;
    *wav = (AudioWav){.rate = rate, .channels = channels};
    wav->file = fopen(path, "wb");
    if (!wav->file)
        return false;
    unsigned char header[44];
    Audio_WavHeader(header, rate, channels, 0);
    if (fwrite(header, 1, sizeof header, wav->file) != sizeof header) {
        fclose(wav->file);
        wav->file = NULL;
        return false;
    }
    return true;
}

/* One float sample as the WAV stores it: clamped to full scale and rounded. */
static inline int16_t Audio_ToS16(float sample) {
    if (sample != sample)
        return 0;
    if (sample > 1.0f)
        sample = 1.0f;
    if (sample < -1.0f)
        sample = -1.0f;
    return (int16_t)lrintf(sample * 32767.0f);
}

/* Appends frames of interleaved float samples. A write that fails, or one that would pass the 4 GiB a WAV can hold,
 * marks the file failed and every later write answers false. */
static inline bool AudioWav_Write(AudioWav *wav, const float *samples, size_t frames) {
    if (!wav || !wav->file || wav->failed)
        return false;
    const size_t count = frames * (size_t)wav->channels;
    if (wav->data_bytes + (uint64_t)count * 2u > 0xffffff00u) {
        wav->failed = true;
        return false;
    }
    for (size_t at = 0; at < count;) {
        unsigned char block[2048];
        size_t chunk = count - at < sizeof block / 2 ? count - at : sizeof block / 2;
        for (size_t i = 0; i < chunk; ++i)
            Audio_WavPut16(block + i * 2, (uint16_t)Audio_ToS16(samples[at + i]));
        if (fwrite(block, 1, chunk * 2, wav->file) != chunk * 2) {
            wav->failed = true;
            return false;
        }
        at += chunk;
    }
    wav->data_bytes += (uint64_t)count * 2u;
    return true;
}

/* Patches the sizes into the header and closes. True when the whole file is good. */
static inline bool AudioWav_Close(AudioWav *wav) {
    if (!wav || !wav->file)
        return false;
    bool ok = !wav->failed;
    unsigned char header[44];
    Audio_WavHeader(header, wav->rate, wav->channels, (uint32_t)wav->data_bytes);
    if (ok)
        ok = fseek(wav->file, 0, SEEK_SET) == 0 && fwrite(header, 1, sizeof header, wav->file) == sizeof header;
    if (fclose(wav->file) != 0)
        ok = false;
    wav->file = NULL;
    return ok;
}

/* The shape of Sys_AudioTap (sys_local.h): Sys_AudioSetTap(AudioWav_Tap, &wav) copies exactly what the mixer made, after
 * the limiter and before any device, to a stereo WAV. */
static inline void AudioWav_Tap(void *context, const float *stereo, size_t frames) {
    (void)AudioWav_Write((AudioWav *)context, stereo, frames);
}

/* ---- startup telemetry ---- */

typedef struct {
    char driver[48];
    char device[160];
    char requested[160]; /* the playback device asked for, empty for the system default */
    int stream_rate;     /* what the game's stream was opened with */
    int stream_channels;
    int device_rate;     /* what the sound server's device runs, 0 when unknown */
    int device_channels;
    char stream_format[24];
    char device_format[24];
} AudioOpenInfo;

static inline void Audio_Copy(char *to, size_t capacity, const char *from) {
    if (!capacity)
        return;
    snprintf(to, capacity, "%s", from ? from : "");
}

/* "audio: driver=pipewire device="X" stream=48000 Hz 2 ch f32 device=44100 Hz 2 ch f32 requested="Y"". Returns the length. */
static inline size_t Audio_FormatOpen(char *out, size_t capacity, const AudioOpenInfo *info) {
    if (!out || !capacity || !info)
        return 0;
    char tail[200] = "";
    if (info->requested[0])
        snprintf(tail, sizeof tail, " requested=\"%s\"", info->requested);
    char hardware[96] = "unknown";
    if (info->device_rate > 0)
        snprintf(hardware, sizeof hardware, "%d Hz %d ch %s", info->device_rate, info->device_channels,
                 info->device_format[0] ? info->device_format : "?");
    const int n = snprintf(out, capacity, "audio: driver=%s device=\"%s\" stream=%d Hz %d ch %s hardware=%s%s",
                           info->driver[0] ? info->driver : "none", info->device[0] ? info->device : "default",
                           info->stream_rate, info->stream_channels,
                           info->stream_format[0] ? info->stream_format : "?", hardware, tail);
    return n < 0 ? 0 : ((size_t)n < capacity ? (size_t)n : capacity - 1);
}

/* The line for an open that did not produce a device: a timeout names its limit, a failure its reason. */
static inline size_t Audio_FormatFallback(char *out, size_t capacity, bool timed_out, int wait_ms, const char *reason) {
    if (!out || !capacity)
        return 0;
    int n;
    if (timed_out)
        n = snprintf(out, capacity,
                     "audio: open_device timed out after %d ms, no playback device, running the silent pump thread",
                     wait_ms);
    else
        n = snprintf(out, capacity, "audio: no playback device (%s), running the silent pump thread",
                     reason && reason[0] ? reason : "open failed");
    return n < 0 ? 0 : ((size_t)n < capacity ? (size_t)n : capacity - 1);
}

/* Rates the way the log must say them: the rate the mixer makes, then the rate the device runs. */
static inline size_t Audio_FormatRates(char *out, size_t capacity, int mixer_rate, int device_rate) {
    if (!out || !capacity)
        return 0;
    int n;
    if (device_rate > 0 && device_rate != mixer_rate)
        n = snprintf(out, capacity, "mixer %d Hz, device %d Hz (resampled)", mixer_rate, device_rate);
    else if (device_rate > 0)
        n = snprintf(out, capacity, "mixer %d Hz, device %d Hz", mixer_rate, device_rate);
    else
        n = snprintf(out, capacity, "mixer %d Hz, device rate unknown", mixer_rate);
    return n < 0 ? 0 : ((size_t)n < capacity ? (size_t)n : capacity - 1);
}

/* ---- playback device selection ---- */

static inline bool Audio_SameText(const char *a, const char *b) {
    for (; *a && *b; ++a, ++b)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return false;
    return !*a && !*b;
}
static inline bool Audio_HasText(const char *haystack, const char *needle) {
    const size_t length = strlen(needle);
    for (; *haystack; ++haystack) {
        size_t i = 0;
        while (i < length && haystack[i] && tolower((unsigned char)haystack[i]) == tolower((unsigned char)needle[i]))
            ++i;
        if (i == length)
            return true;
    }
    return false;
}

/* The playback device a typed request names among the listed names, for a request a person wrote (the environment):
 * the exact name, else the same name in any case, else the one name that holds the request in any case. Two names that
 * both hold it are no choice. -1 is the system default (no request, "auto", or no match). */
static inline int Audio_MatchDevice(const char *const *names, int count, const char *wanted) {
    if (!names || count <= 0 || !wanted || !wanted[0] || Audio_SameText(wanted, "auto"))
        return -1;
    for (int i = 0; i < count; ++i)
        if (names[i] && !strcmp(names[i], wanted))
            return i;
    for (int i = 0; i < count; ++i)
        if (names[i] && Audio_SameText(names[i], wanted))
            return i;
    int found = -1;
    for (int i = 0; i < count; ++i) {
        if (!names[i] || !Audio_HasText(names[i], wanted))
            continue;
        if (found >= 0)
            return -1;
        found = i;
    }
    return found;
}

/* The environment's playback device request (MONKEYWARS_AUDIO_DEVICE), or NULL. It wins over the saved s_device because
 * a launch asked for it. */
static inline const char *Audio_EnvDevice(void) {
    const char *name = getenv("MONKEYWARS_AUDIO_DEVICE");
    return name && name[0] && !Audio_SameText(name, "auto") ? name : NULL;
}

#endif /* AUDIO_DSP_H */
