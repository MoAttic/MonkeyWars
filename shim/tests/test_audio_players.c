/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../mixer/audio_players.h"

#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { RATE = 1000, HEADER = 68 };

static void sequence(uint8_t *data, const uint8_t *track, size_t length)
{
    memset(data, 0, HEADER);
    data[3] = HEADER;
    data[67] = 100;
    memcpy(data + HEADER, track, length);
}

static void compact(void)
{
    const uint8_t track[] = {
        0, 0xc0, 2,
        0, 0xff, 0x2e, 0, 0xff,
        1, 0x90, 60, 127, 1,
        1, 62, 127, 1,
        0, 0xff, 0x2d, 1, 1, 0, 0, 0, 18,
        1, 0xfe, 0, 26, 2,
        0, 0xff, 0x2f
    };
    uint8_t data[HEADER + sizeof track];
    sequence(data, track, sizeof track);
    AudioCompact seq;
    AudioCompactEvent event;
    assert(audio_compact_open(&seq, data, sizeof data, false));
    assert(audio_compact_next(&seq, &event) == 1 && event.status == 0xc0 && event.a == 2);
    assert(audio_compact_next(&seq, &event) == 1 && event.a == 0x2e);
    for (unsigned i = 0; i < 2; i++) {
        assert(audio_compact_next(&seq, &event) == 1 && event.tick == 1 + 2 * i &&
               event.status == 0x90 && event.a == 60 && event.value == 1);
        assert(audio_compact_next(&seq, &event) == 1 && event.tick == 2 + 2 * i &&
               event.status == 0x90 && event.a == 62 && event.value == 1);
        assert(audio_compact_next(&seq, &event) == 1 && event.a == 0x2d);
    }
    assert(audio_compact_next(&seq, &event) == 1 && event.tick == 5 && event.status == 0xc0 && event.a == 2);
    assert(audio_compact_next(&seq, &event) == 1 && event.a == 0x2f);
    assert(audio_compact_next(&seq, &event) == 0);
    assert(audio_compact_open(&seq, data, sizeof data - 1, false));
    int status;
    do { status = audio_compact_next(&seq, &event); } while (status == 1);
    assert(status == -1);
    data[3] = 67;
    assert(!audio_compact_open(&seq, data, sizeof data, false));
}

/* The live game log named a 2992 byte sequence the player refused: "invalid compact sequence (2992 bytes)". A sequence of
 * that size opens and plays to its end whether the pager left its header in host order words (a typed pack) or in the
 * ROM's big endian words (an untyped one), and a header that fits neither order is still refused. */
static void sequence_2992(void)
{
    enum { SIZE = 2992, NOTES = 728 };
    static uint8_t data[SIZE];
    size_t at = HEADER;
    const uint8_t start[] = {0, 0xff, 0x51, 0x07, 0xa1, 0x20, 0, 0xc0, 2};
    memcpy(data + at, start, sizeof start);
    at += sizeof start;
    for (unsigned i = 0; i < NOTES; i++) {
        data[at++] = 1;
        data[at++] = 0xb0;
        data[at++] = 7;
        data[at++] = (uint8_t)(i & 127);
    }
    data[at++] = 0;
    data[at++] = 0xff;
    data[at++] = 0x2f;
    assert(at == SIZE);

    for (unsigned host = 0; host < 2; host++) {
        memset(data, 0, HEADER);
        if (host) {
            AudioReleaseSequenceHeader header = {.offset = {HEADER}, .division = 480};
            memcpy(data, &header, HEADER);
        } else {
            data[3] = HEADER;
            data[66] = 1;
            data[67] = 0xe0;
        }
        AudioCompact seq;
        AudioCompactEvent event;
        assert(audio_compact_open(&seq, data, SIZE, true));
        assert(seq.division == 480);
        unsigned events = 0;
        int status;
        while ((status = audio_compact_next(&seq, &event)) == 1) events++;
        assert(status == 0 && events == 1 + 1 + NOTES + 1);
        AudioMusic music = {0};
        assert(audio_music_open(&music, data, SIZE, true) && !music.failed);
    }
    AudioReleaseSequenceHeader bad = {.offset = {SIZE}, .division = 480};
    AudioCompact seq;
    memcpy(data, &bad, HEADER);
    assert(!audio_compact_open(&seq, data, SIZE, true));
    memset(data, 0, HEADER);
    assert(!audio_compact_open(&seq, data, SIZE, true));
}

/* An infinite loop that takes time repeats without end. One whose body takes no ticks is malformed at the end of its
 * second pass, where it would otherwise give its events at one tick forever. */
static void infinite_loops(void)
{
    uint8_t timed[] = {
        0, 0xb0, 7, 100,
        1, 0xff, 0x2d, 0, 0, 0, 0, 0, 13, /* jump back 13 bytes, to the first delta */
    };
    uint8_t data[HEADER + sizeof timed];
    AudioCompact seq;
    AudioCompactEvent event;
    sequence(data, timed, sizeof timed);
    assert(audio_compact_open(&seq, data, sizeof data, false));
    for (unsigned pass = 0; pass < 300; pass++) {
        assert(audio_compact_next(&seq, &event) == 1 && event.status == 0xb0 && event.tick == pass);
        assert(audio_compact_next(&seq, &event) == 1 && event.a == 0x2d && event.tick == pass + 1);
    }
    timed[4] = 0; /* the loop now takes no ticks */
    sequence(data, timed, sizeof timed);
    assert(audio_compact_open(&seq, data, sizeof data, false));
    assert(audio_compact_next(&seq, &event) == 1 && event.status == 0xb0);
    assert(audio_compact_next(&seq, &event) == 1 && event.a == 0x2d);
    assert(audio_compact_next(&seq, &event) == 1 && event.status == 0xb0 && event.tick == 0);
    assert(audio_compact_next(&seq, &event) == -1);
}

/* Every event due at one service plays, however many: a song with more events at one tick than any fixed cap would
 * allow plays to its end and does not fail. */
static void many_events_at_one_tick(AudioPlayerClock *clock)
{
    enum { EVENTS = 5000 };
    static uint8_t track[4 + 3 * (EVENTS - 1) + 3];
    size_t at = 0;
    track[at++] = 0;
    track[at++] = 0xb0;
    track[at++] = 7;
    track[at++] = 100;
    for (unsigned i = 1; i < EVENTS; i++) { /* running status */
        track[at++] = 0;
        track[at++] = 7;
        track[at++] = (uint8_t)(i & 127);
    }
    track[at++] = 0;
    track[at++] = 0xff;
    track[at++] = 0x2f;
    assert(at == sizeof track);
    static uint8_t data[HEADER + sizeof track];
    sequence(data, track, sizeof track);
    AudioMusic music = {0};
    assert(audio_music_open(&music, data, sizeof data, false));
    audio_music_start(clock, &music);
    audio_music_service(clock, &music);
    assert(!music.failed && !music.playing && music.channels[0].volume == ((EVENTS - 1) & 127));
}

static int16_t sample[] = {16000, 8000};
static const MixerWave wave = {.pcm = sample, .count = 2, .loopEnd = 2, .loopCount = UINT32_MAX};

static void effects(AudioPlayerClock *clock)
{
    AudioVoice low = {0}, high = {0};
    AudioPatch patch = {.wave = &wave, .gain = 1, .pitch = 1,
                        .attack = 2000, .attack_gain = 1,
                        .decay = 2000, .decay_gain = 0.5f, .release = 2000};
    assert(audio_voice_start(clock, &high, patch, 1, 1, 127, 0, 10));
    assert(!audio_voice_start(clock, &low, patch, 1, 1, 0, 0, 9));
    float out[2];
    for (unsigned i = 0; i < 5; i++) {
        audio_voice_service(clock, &high);
        mixer_synth_render(clock->synth, out, 1);
        assert(out[0] == 0);
        assert(i == 0 ? out[1] == 0 : out[1] > 0);
        clock->now++;
    }
    assert(audio_voice_start(clock, &low, patch, 1, 1, 0, 0, 11));
    assert(!audio_voice_playing(clock, &high));
    audio_voice_release(clock, &low);
    for (unsigned i = 0; i < 2; i++) {
        mixer_synth_render(clock->synth, out, 1);
        clock->now++;
    }
    audio_voice_service(clock, &low);
    assert(!audio_voice_playing(clock, &low));
    audio_voice_clear(clock, &high);
}

static bool patch_for(const void *bank, unsigned program, unsigned channel,
                      unsigned key, unsigned velocity, AudioPatch *patch)
{
    if (program != 2 || channel || key != 60 || velocity != 127) return false;
    *patch = *(const AudioPatch *)bank;
    return true;
}

static void headless(AudioPlayerClock *clock, const char *path)
{
    const uint8_t track[] = {
        0, 0xc0, 2,
        0, 0xff, 0x51, 0x01, 0x86, 0xa0, /* 100,000 us per quarter, 1 ms per tick */
        0, 0xb0, 10, 0,
        2, 0x90, 60, 127, 7,
        2, 0xb0, 10, 127,
        1, 0xe0, 127, 127,
        0, 0xb0, 91, 127, /* fully wet, with no reverb configured */
        1, 0xb0, 91, 0,
        0, 0xb0, 7, 0,
        1, 0xb0, 7, 127,
        0, 0xff, 0x51, 0x00, 0xc3, 0x50, /* 0.5 ms per tick after tick 7 */
        2, 0xff, 0x2f
    };
    uint8_t data[HEADER + sizeof track];
    sequence(data, track, sizeof track);
    AudioPatch patch = {.wave = &wave, .gain = 1, .pitch = 1, .pan = 64,
                        .attack_gain = 1, .decay = -1, .bend_cents = 1200};
    AudioMusic music = {.select = patch_for, .bank = &patch};
    assert(audio_music_open(&music, data, sizeof data, false));
    audio_music_start(clock, &music);
    FILE *file = fopen(path, "wb");
    assert(file);
    for (unsigned i = 0; i < 12; i++) {
        float out[2];
        audio_music_service(clock, &music);
        mixer_synth_render(clock->synth, out, 1);
        assert(out[0] >= 0 && out[1] >= 0);
        assert(music.tempo == (i < 7 ? 100000u : 50000u));
        if (i < 2 || i == 5 || i == 6 || i >= 8) assert(out[0] == 0 && out[1] == 0);
        else if (i < 4) assert(out[0] > 0 && out[1] == 0);
        else assert(out[0] == 0 && out[1] > 0);
        for (unsigned ch = 0; ch < 2; ch++) {
            uint16_t value = (int16_t)(out[ch] * 32767);
            uint8_t bytes[] = {value, value >> 8};
            assert(fwrite(bytes, 1, sizeof bytes, file) == sizeof bytes);
        }
        clock->now++;
    }
    assert(fclose(file) == 0 && !music.playing && !music.failed);
}

static void stop_and_restart(AudioPlayerClock *clock)
{
    const uint8_t track[] = {0, 0xc0, 2, 0, 0x90, 60, 127, 100, 100, 0xff, 0x2f};
    uint8_t data[HEADER + sizeof track];
    sequence(data, track, sizeof track);
    AudioPatch patch = {.wave = &wave, .gain = 1, .pitch = 1, .pan = 64,
                        .attack_gain = 1, .decay = -1, .release = 2000};
    AudioMusic music = {.select = patch_for, .bank = &patch};
    float full[2], pcm[2];

    assert(audio_music_open(&music, data, sizeof data, false));
    audio_music_start(clock, &music);
    audio_music_service(clock, &music);
    mixer_synth_render(clock->synth, full, 1);
    assert(full[0] > 0 && full[1] > 0);
    clock->now++;

    music.volume = 0.5f;
    audio_music_controls(clock, &music);
    mixer_synth_render(clock->synth, pcm, 1);
    /* The second source sample is half the first, and the half-volume control yields quarter gain. */
    assert(pcm[0] > full[0] * 0.124f && pcm[0] < full[0] * 0.126f);
    clock->now++;

    audio_music_stop(clock, &music);
    assert(!music.playing);
    for (unsigned i = 0; i < 3; i++) {
        audio_music_service(clock, &music);
        mixer_synth_render(clock->synth, pcm, 1);
        assert(i < 2 ? pcm[0] > 0 : pcm[0] == 0 && pcm[1] == 0);
        clock->now++;
    }

    assert(audio_music_open(&music, data, sizeof data, false));
    audio_music_start(clock, &music);
    audio_music_service(clock, &music);
    mixer_synth_render(clock->synth, pcm, 1);
    assert(pcm[0] == full[0] && pcm[1] == full[1]);
    audio_music_stop(clock, &music);
    for (unsigned i = 0; i < AUDIO_MUSIC_NOTES; i++)
        audio_voice_clear(clock, &music.notes[i].voice);
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    compact();
    sequence_2992();
    infinite_loops();
    MixerSynth *synth = mixer_synth_create(1, 0, 0);
    assert(synth);
    MixerHandles *handles = mixer_handles_create(synth, 1, 0, 0);
    assert(handles);
    AudioPlayerClock clock = {.synth = synth, .handles = handles, .rate = RATE};
    effects(&clock);
    headless(&clock, argv[1]);
    stop_and_restart(&clock);
    many_events_at_one_tick(&clock);
    mixer_handles_destroy(handles);
    mixer_synth_destroy(synth);
    return 0;
}
