/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One scripted second of sound, music and live changes, run fresh on heaps poisoned with 0xA5 and
 * with 0x5A and pulled at the cadences 37, 60, 144 and 984 Hz. Every call lands on its own frame,
 * so all eight runs give the same bytes. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "audio/s_events.h"
#include "audio/s_plugin.h"
#include "check.h"
#include "edge_host.h"
#include "motech/status.h"

static const MoTechAudioApi *audio_api(void) {
    return S_Plugin().api;
}

constexpr size_t RATE = 22050;
constexpr size_t BLOCK = 1024;

static uint8_t poison;
static size_t poisoned;

/* the two names --wrap=malloc links by */
void *libc_malloc(size_t size) __asm__("__real_malloc");
void *poisoning_malloc(size_t size) __asm__("__wrap_malloc");

void *poisoning_malloc(size_t size) {
    void *p = libc_malloc(size);
    if (p) {
        memset(p, poison, size);
        poisoned++;
    }
    return p;
}

static uint64_t digest;

static void hash(const void *data, size_t size) {
    const uint8_t *b = data;
    for (size_t i = 0; i < size; i++)
        digest = (digest ^ b[i]) * 1099511628211u;
}

static void note(int value) {
    hash(&value, sizeof value);
}

typedef struct Script {
    int loop, shot;
} Script;

static const size_t at[] = {0, 2000, 4000, 6000, 8000, 9000, 11000, 12000, 14000, 16000};
constexpr size_t STEPS = sizeof at / sizeof at[0];

static void step(Script *s, size_t index) {
    note(S_VoiceActive(s->loop));
    note(S_VoiceActive(s->shot));
    switch (index) {
    case 0:
        s->loop = S_PlayCue("audio/a.wav", MOTECH_AUDIO_SFX, 0.7f, -0.25f, true, &(S_VoiceStart){.loop_start = 100, .loop_end = 900, .pitch = 1.0f});
        CHECK(s->loop > 0);
        CHECK(S_MusicPlay("music/a.mid", 0.8f, true, 0) == MOTECH_OK);
        break;
    case 1:
        CHECK(S_VoiceGain(s->loop, 0.4f) == MOTECH_OK);
        CHECK(S_VoicePan(s->loop, 0.6f) == MOTECH_OK);
        CHECK(S_VoicePitch(s->loop, 1.37f) == MOTECH_OK);
        break;
    case 2:
        s->shot = S_PlayFile("audio/b.wav", MOTECH_AUDIO_SFX, 1.0f, 0.3f, false);
        CHECK(s->shot > 0);
        CHECK(S_MusicPlay("music/b.mid", 1.0f, true, 50) == MOTECH_OK);
        break;
    case 3:
        CHECK(S_EffectMix(0.5f) == MOTECH_OK);
        CHECK(S_MusicFade(0.3f, 100) == MOTECH_OK);
        break;
    case 4:
        CHECK(S_VoiceStop(s->loop, 0) == MOTECH_OK);
        break;
    case 5:
        CHECK(S_CacheFlush() == MOTECH_OK);
        break;
    case 6:
        s->shot = S_PlayFile("audio/b.wav", MOTECH_AUDIO_SFX, 0.9f, -0.8f, false);
        CHECK(s->shot > 0);
        break;
    case 7:
        s->loop = S_PlayFile("audio/a.wav", MOTECH_AUDIO_SFX, 0.5f, 0.0f, true);
        CHECK(s->loop > 0);
        break;
    case 8:
        CHECK(S_EffectMix(0.125f) == MOTECH_OK);
        CHECK(S_VoicePan(s->loop, -0.5f) == MOTECH_OK);
        break;
    default:
        CHECK(S_MusicStop() == MOTECH_OK);
        break;
    }
    note(s->loop);
    note(s->shot);
}

static uint64_t run(unsigned hz, uint8_t fill) {
    poison = fill;
    digest = 14695981039346656037u;
    edge_reset();
    edge_put_wav("audio/a.wav", 1000, 9000);
    edge_put_wav("audio/b.wav", 700, -12000);
    edge_put_music();
    CHECK(S_Open(edge_host()) == MOTECH_OK);

    Script script = {0};
    size_t next = 0;
    size_t tick = 1;
    size_t sounding = 0;
    int16_t out[BLOCK * 2];
    for (size_t frame = 0; frame < RATE;) {
        while (next < STEPS && at[next] == frame)
            step(&script, next++);
        while (tick * RATE / hz <= frame)
            tick++;
        size_t end = tick * RATE / hz;
        end = end > RATE ? RATE : end;
        if (next < STEPS && at[next] < end)
            end = at[next];
        const size_t frames = end - frame;
        CHECK(frames > 0 && frames <= BLOCK);
        memset(out, fill, sizeof out);
        CHECK(audio_api()->mix_frames(audio_api()->self, out, frames) == (int)frames);
        hash(out, frames * 2 * sizeof out[0]);
        for (size_t i = 0; i < frames * 2; i++)
            sounding += out[i] != 0;
        frame = end;
    }
    CHECK(next == STEPS && sounding > RATE);
    S_Close();
    CHECK(edge.outstanding == 0);
    return digest;
}

int main(void) {
    static const unsigned cadences[] = {37, 60, 144, 984};
    uint64_t first = 0;
    for (size_t i = 0; i < sizeof cadences / sizeof cadences[0]; i++) {
        const uint64_t a = run(cadences[i], 0xa5);
        const uint64_t b = run(cadences[i], 0x5a);
        first = i ? first : a;
        if (a != first || b != first)
            (void)fprintf(stderr, "%u Hz: %016llx on 0xa5, %016llx on 0x5a, first run %016llx\n",
                          cadences[i], (unsigned long long)a, (unsigned long long)b,
                          (unsigned long long)first);
        CHECK(a == first && b == first);
    }
    CHECK(poisoned > 0);
    edge_free();
    return 0;
}
