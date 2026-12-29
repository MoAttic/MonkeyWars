/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The sound cache: hits and misses, refused assets, the growing cache, preload, resampling, and flushes
 * while idle and while voices borrow their sounds.
 *
 * Two arguments, neither run by CTest, each reproduce a defect of s_plugin.c and fail while it
 * stands: repro-stale-stop     a table stop_voice, a flush and a mix read a freed sound (run under
 * AddressSanitizer) repro-restart-guard  a sound played again right after a flush may be refused as
 * a repeat of the freed one */
#include <stdio.h>
#include <string.h>

#include "audio/s_plugin.h"
#include "check.h"
#include "edge_host.h"
#include "motech/status.h"
#include "../test_text.h"

static const MoTechAudioApi *audio_api(void) {
    return S_Plugin().api;
}

constexpr size_t PAST_FIRST_ROOM = 300;

static int calloc_countdown; /* the calloc that fails, counted from 1, 0 for none */

/* the two names --wrap=calloc links by */
void *libc_calloc(size_t count, size_t size) __asm__("__real_calloc");
void *counted_calloc(size_t count, size_t size) __asm__("__wrap_calloc");

void *counted_calloc(size_t count, size_t size) {
    if (calloc_countdown > 0) {
        calloc_countdown--;
        if (calloc_countdown == 0)
            return nullptr;
    }
    return libc_calloc(count, size);
}

static int16_t block[256 * 2];

static void mix(size_t frames) {
    CHECK(audio_api()->mix_frames(audio_api()->self, block, frames) == (int)frames);
}

static void open_plugin(void) {
    edge_reset();
    edge_put_wav("audio/a.wav", 4000, 1000);
    CHECK(S_Open(edge_host()) == MOTECH_OK);
    edge_cvar(MOTECH_CVAR_S_VOLUME)->value = 1.0f;
    S_Frame(); /* hands it to the audio side */
}

static void close_plugin(void) {
    S_Close();
    CHECK(edge.outstanding == 0);
}

static void numbered(char *path, size_t capacity, size_t i) {
    Test_Text(path, capacity, "audio/n%zu.wav", i);
}

/** Caches `count` short sounds, each mixed to its end so no voice slot stays taken. */
static void fill(size_t count) {
    for (size_t i = 0; i < count; i++) {
        char path[32];
        numbered(path, sizeof path, i);
        edge_put_wav(path, 4, 1);
        CHECK(S_PlayFile(path, MOTECH_AUDIO_SFX, 1.0f, 0.0f, false) > 0);
        mix(16);
    }
}

static void check_hits_and_refusals(void) {
    open_plugin();
    CHECK(S_CacheFlush() == MOTECH_OK); /* an empty cache */
    size_t reads = edge.reads;
    CHECK(S_PlayFile("audio/a.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true) > 0 && edge.reads == reads + 1);
    CHECK(S_PlayFile("audio/a.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true) > 0 && edge.reads == reads + 1);
    CHECK(S_PlayCue("audio/a.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true, &(S_VoiceStart){.loop_start = 0, .loop_end = 100, .pitch = 1.0f}) > 0 && edge.reads == reads + 1);

    /* a refused asset is not cached: every try reads again */
    static const char *const bad = "audio/bad.wav";
    edge_put(bad, "RIFF\4\0\0\0JUNK", 12);
    for (int i = 0; i < 2; i++) {
        reads = edge.reads;
        CHECK(S_PlayFile(bad, MOTECH_AUDIO_SFX, 1.0f, 0.0f, false) == MOTECH_ERR_FORMAT && edge.reads == reads + 1);
        CHECK(S_PlayFile("audio/none.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, false) == MOTECH_ERR_NOT_FOUND &&
              edge.reads == reads + 2);
    }
    edge_put(bad, "", 0);
    CHECK(S_PlayFile(bad, MOTECH_AUDIO_SFX, 1.0f, 0.0f, false) == MOTECH_ERR_FORMAT);
    edge_put_wav(bad, 0, 0);
    CHECK(S_PlayFile(bad, MOTECH_AUDIO_SFX, 1.0f, 0.0f, false) == MOTECH_ERR_FORMAT);
    edge_put_wav(bad, 8, 5); /* the file is mended and now loads */
    CHECK(S_PlayFile(bad, MOTECH_AUDIO_SFX, 1.0f, 0.0f, false) > 0);

    edge_put_wav("audio/nomem.wav", 8, 5);
    calloc_countdown = 1; /* the cache entry */
    CHECK(S_PlayFile("audio/nomem.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, false) == MOTECH_ERR_NOMEM);
    CHECK(calloc_countdown == 0 && edge.outstanding == 0);
    CHECK(S_PlayFile("audio/nomem.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, false) > 0);

    /* 127 bytes is the longest cached path */
    char path[140];
    memset(path, 'p', sizeof path);
    path[128] = '\0';
    edge_put_wav(path, 8, 5);
    reads = edge.reads;
    CHECK(S_PlayFile(path, MOTECH_AUDIO_SFX, 1.0f, 0.0f, false) == MOTECH_ERR_INVALID && edge.reads == reads);
    path[127] = '\0';
    edge_put_wav(path, 8, 5);
    CHECK(S_PlayFile(path, MOTECH_AUDIO_SFX, 1.0f, 0.0f, false) > 0 && edge.reads == reads + 1);
    close_plugin();
}

static void check_growing_cache(void) {
    open_plugin();
    fill(PAST_FIRST_ROOM);
    size_t reads = edge.reads;
    CHECK(S_PlayFile("audio/a.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, false) > 0 && edge.reads == reads + 1);
    CHECK(S_PlayFile("audio/n0.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true) > 0 && edge.reads == reads + 1);
    CHECK(S_CacheFlush() == MOTECH_OK);
    CHECK(S_PlayFile("audio/n0.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true) > 0 && edge.reads == reads + 2);
    close_plugin();
}

static void check_preload_and_resample(void) {
    open_plugin();
    edge_put_wav("audio/high.wav", 4410, 1000);
    edge_set_wav_rate("audio/high.wav", 44100);
    size_t reads = edge.reads;
    CHECK(S_CacheLoad("audio/high.wav") == MOTECH_OK && edge.reads == reads + 1);
    CHECK(S_CacheLoad("audio/none.wav") == MOTECH_ERR_NOT_FOUND);
    CHECK(S_CacheLoad("") == MOTECH_ERR_INVALID);
    reads = edge.reads;
    /* the loop points count frames of the file, which the cache holds at half that rate */
    CHECK(S_PlayCue("audio/high.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true,
                    &(S_VoiceStart){.loop_end = 4411, .pitch = 1.0f}) == MOTECH_ERR_INVALID);
    CHECK(S_PlayCue("audio/high.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true,
                    &(S_VoiceStart){.loop_end = 4410, .pitch = 1.0f}) > 0 && edge.reads == reads);
    mix(64);
    CHECK(block[126] == 1000);
    close_plugin();
    CHECK(S_CacheLoad("audio/high.wav") == MOTECH_ERR_CONTRACT);
    CHECK(S_MusicLoad(nullptr) == MOTECH_ERR_CONTRACT);
}

static void check_flush_while_playing(void) {
    open_plugin();
    const int loop = S_PlayFile("audio/a.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true);
    CHECK(loop > 0);
    CHECK(S_CacheFlush() ==
          MOTECH_OK); /* before the first mix: the play command still borrows the sound */
    mix(64);
    CHECK(block[126] == 1000);

    /* the file changes: the old voice keeps its sound, a new one reads the new sound */
    edge_put_wav("audio/a.wav", 4000, 3000);
    size_t reads = edge.reads;
    mix(64);
    CHECK(block[126] == 1000 && edge.reads == reads);
    const int fresh = S_PlayFile("audio/a.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true);
    CHECK(fresh > 0 && edge.reads == reads + 1);
    mix(64);
    CHECK(block[126] == 4000);
    CHECK(S_CacheFlush() == MOTECH_OK); /* two generations retired */
    mix(64);
    CHECK(block[126] == 4000);

    CHECK(S_VoiceStop(loop, 0) == MOTECH_OK && S_VoiceStop(fresh, 0) == MOTECH_OK);
    CHECK(S_CacheFlush() == MOTECH_OK); /* while the releases are queued */
    mix(256);
    mix(256);
    CHECK(!S_VoiceActive(loop) && !S_VoiceActive(fresh));
    CHECK(S_CacheFlush() == MOTECH_OK); /* idle: the retired sounds are freed */
    CHECK(S_CacheFlush() == MOTECH_OK);
    close_plugin();
}

static void check_flushes_under_a_voice(void) {
    open_plugin();
    const int loop = S_PlayFile("audio/a.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true);
    CHECK(loop > 0);
    mix(16);
    fill(PAST_FIRST_ROOM);
    for (int i = 0; i < 3; i++) {
        CHECK(S_CacheFlush() == MOTECH_OK);
        CHECK(S_PlayFile("audio/a.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true) > 0);
    }
    mix(64);
    CHECK(S_VoiceActive(loop));
    close_plugin(); /* frees the cached and the retired sounds while voices play */
}

/** A stopped voice has no slot but reads its sound until its fade is over, so a flush keeps the sound that long. */
static void check_flush_after_a_stop(void) {
    open_plugin();
    for (int heard = 0; heard < 2; heard++) {
        const int voice = S_PlayFile("audio/a.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true);
        CHECK(voice > 0);
        if (heard)
            mix(16);
        CHECK(audio_api()->stop_voice(audio_api()->self, voice) == MOTECH_OK && !S_VoiceActive(voice));
        CHECK(S_CacheFlush() == MOTECH_OK); /* with the stop queued */
        mix(16);
        CHECK((block[30] != 0) == (heard != 0));
        CHECK(S_CacheFlush() == MOTECH_OK); /* inside the fade */
        mix(256);
        CHECK(block[510] == 0 && S_CacheFlush() == MOTECH_OK);
    }
    close_plugin();
}

static int repro_restart_guard(void) {
    open_plugin();
    edge_put_wav("audio/blip.wav", 16, 9000);
    CHECK(S_PlayFile("audio/blip.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, false) > 0);
    mix(64);
    CHECK(S_CacheFlush() == MOTECH_OK);
    CHECK(S_PlayFile("audio/blip.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, false) > 0);
    mix(64);
    const bool heard = block[0] != 0;
    (void)printf("the sound played after the flush was %s\n", heard ? "heard" : "refused");
    close_plugin();
    edge_free();
    return heard ? 0 : 1;
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "repro-restart-guard") == 0)
        return repro_restart_guard();
    check_hits_and_refusals();
    check_growing_cache();
    check_preload_and_resample();
    check_flush_while_playing();
    check_flush_after_a_stop();
    check_flushes_under_a_voice();
    edge_free();
    return 0;
}
