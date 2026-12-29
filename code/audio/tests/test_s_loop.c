/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the song loop and of the seams of the music: every turn of a loop is the turn before it sample for
 * sample however long each track rests before its first note, and no wrap, silence, volume change, song change, stop or note
 * steal makes a step in the sound.
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio/s_midi.h"
#include "audio/s_mixer.h"
#include "check.h"
#include "motech/cvar.h"
#include "test_bank.h"
#include "test_mixer.h"

constexpr uint32_t RATE = 22050;
constexpr uint32_t START = 480;                /* ticks before the loop, half a second */
constexpr uint32_t SPAN = 1920;                /* ticks of one turn, two seconds */
constexpr size_t INTRO_FRAMES = RATE / 2;      /* 480 ticks at 120 beats a minute */
constexpr size_t TURN_FRAMES = (size_t)RATE * 2;
constexpr size_t TURNS = 4;
constexpr size_t SONG_FRAMES = INTRO_FRAMES + TURNS * TURN_FRAMES;
constexpr uint8_t LOW_KEY = 24; /* three octaves under the root key: a slow wave, so a step stands out from it */

/* A song file under construction, one track after another. */
typedef struct Smf {
    uint8_t bytes[4096];
    size_t size;
    size_t track; /* where the length of the open track stands */
    uint32_t tick;
} Smf;

static void put(Smf *f, const void *bytes, size_t size)
{
    CHECK(f->size + size <= sizeof f->bytes);
    memcpy(f->bytes + f->size, bytes, size);
    f->size += size;
}

static void put_be32(uint8_t *at, uint32_t v)
{
    for (size_t i = 0; i < 4; i++)
        at[i] = (uint8_t)(v >> (24u - 8u * i));
}

/** Starts a file of some tracks at 480 ticks a quarter note, which lasts half a second by default. */
static void smf_begin(Smf *f, uint8_t tracks)
{
    const uint8_t head[] = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 1, 0, tracks, 480 / 256, 480 % 256};
    *f = (Smf){0};
    put(f, head, sizeof head);
}

/** Writes the time of the next event. */
static void at_tick(Smf *f, uint32_t tick)
{
    CHECK(tick >= f->tick && tick - f->tick < 1u << 14u);
    const uint32_t delta = tick - f->tick;
    const uint8_t time[2] = {(uint8_t)(0x80u | (delta >> 7u)), (uint8_t)(delta & 0x7fu)};
    put(f, time, sizeof time);
    f->tick = tick;
}

static void track_begin(Smf *f)
{
    static const uint8_t head[8] = {'M', 'T', 'r', 'k'};
    put(f, head, sizeof head);
    f->track = f->size;
    f->tick = 0;
}

static void track_end(Smf *f, uint32_t tick)
{
    static const uint8_t end[3] = {0xff, 0x2f, 0};
    at_tick(f, tick);
    put(f, end, sizeof end);
    put_be32(f->bytes + f->track - 4, (uint32_t)(f->size - f->track));
}

static void note(Smf *f, uint8_t channel, uint8_t key, uint8_t velocity, uint32_t from, uint32_t to)
{
    const uint8_t on[3] = {(uint8_t)(0x90u | channel), key, velocity};
    const uint8_t off[3] = {(uint8_t)(0x80u | channel), key, 0};
    at_tick(f, from);
    put(f, on, sizeof on);
    at_tick(f, to);
    put(f, off, sizeof off);
}

/** Writes the mark the importer leaves where a loop begins. */
static void loop_begin(Smf *f, uint32_t tick)
{
    static const uint8_t mark[] = {0xff, 0x7f, 6, 'M', 'W', 'S', 'Q', 0x2e, 0};
    at_tick(f, tick);
    put(f, mark, sizeof mark);
}

/** Writes a loop without end back to an event: its tick and how many events of that tick stand before it. */
static void loop_end(Smf *f, uint32_t tick, uint32_t target, uint8_t skip)
{
    uint8_t mark[] = {0xff, 0x7f, 12, 'M', 'W', 'S', 'Q', 0x2d, 255, 255, 0, 0, 0, 0, skip};
    put_be32(mark + 10, target);
    at_tick(f, tick);
    put(f, mark, sizeof mark);
}

static S_MidiSong *parse(const Smf *f, const S_MidiBank *bank)
{
    S_MidiSong *song = nullptr;
    CHECK(S_MidiParse(f->bytes, f->size, &song) == MOTECH_OK);
    S_MidiSongSetBank(song, bank);
    return song;
}

/** The largest change from one frame to the next of the left channel. */
static double steepest(const float *pcm, size_t from, size_t to)
{
    double most = 0.0;
    for (size_t i = from + 1; i < to; i++)
        most = fmax(most, fabs((double)pcm[2 * i] - (double)pcm[2 * (i - 1)]));
    return most;
}

static double loudest(const float *pcm, size_t from, size_t to)
{
    double most = 0.0;
    for (size_t i = from; i < to; i++)
        most = fmax(most, fabs((double)pcm[2 * i]));
    return most;
}

/** Checks that every later turn of the loop is the first one sample for sample. */
static void check_turns(const float *pcm)
{
    const float *first = pcm + 2 * INTRO_FRAMES;
    double most = 0.0;
    for (size_t i = 2 * TURN_FRAMES; i < 2 * TURNS * TURN_FRAMES; i++)
        most = fmax(most, fabs((double)first[i] - (double)first[i % (2 * TURN_FRAMES)]));
    CHECK(most == 0.0);
}

static void render(const S_MidiSong *song, float *pcm, size_t frames)
{
    static float send[SONG_FRAMES];
    CHECK(frames <= SONG_FRAMES);
    S_MidiPlayer *player = S_MidiPlayerCreate(RATE);
    CHECK(player != nullptr);
    memset(pcm, 0, 2 * frames * sizeof *pcm);
    CHECK(S_MidiPlayerStart(player, song, true) == MOTECH_OK);
    S_MidiRender(player, pcm, send, frames, 1.0f);
    CHECK(S_MidiPlayerActive(player));
    S_MidiPlayerDestroy(player);
}

/**
 * Three tracks loop over the same two seconds and rest for a different time before their first note. Each turn is the same
 * sound. A loop that dropped the rest brought each track back after a time of its own, and from the first turn on the parts
 * of a song played over each other.
 *
 * @param bank The bank.
 */
static void check_turns_repeat(const S_MidiBank *bank)
{
    static const uint32_t rests[3] = {0, 600, 1500};
    static float pcm[2 * SONG_FRAMES];
    Smf f;
    smf_begin(&f, 3);
    for (uint8_t t = 0; t < 3; t++) {
        track_begin(&f);
        loop_begin(&f, START);
        const uint32_t first = START + rests[t];
        note(&f, t, (uint8_t)(48 + 7 * t), 127, first, first + 200);
        loop_end(&f, START + SPAN, first, rests[t] == 0); /* the mark stands at the tick of a note with no rest */
        track_end(&f, START + SPAN);
    }
    S_MidiSong *song = parse(&f, bank);
    render(song, pcm, SONG_FRAMES);
    CHECK(loudest(pcm, 0, INTRO_FRAMES) == 0.0);
    CHECK(loudest(pcm, INTRO_FRAMES, INTRO_FRAMES + TURN_FRAMES) > 1000.0);
    check_turns(pcm);
    S_MidiFree(song);
}

/**
 * A track with a second mark after its loop plays to its last mark. The menu song of the cartridge has one track with a mark
 * three beats before its end, which cut its last notes and brought that track back three beats early on every turn.
 *
 * @param bank The bank.
 */
static void check_last_mark_ends(const S_MidiBank *bank)
{
    static float pcm[2 * SONG_FRAMES];
    Smf f;
    smf_begin(&f, 1);
    track_begin(&f);
    loop_begin(&f, START);
    note(&f, 0, 60, 127, START + 5, START + 200);
    loop_end(&f, START + SPAN - 480, START + 5, 0);
    note(&f, 0, 67, 127, START + SPAN - 400, START + SPAN - 200);
    loop_end(&f, START + SPAN, START + 5, 0);
    track_end(&f, START + SPAN);
    S_MidiSong *song = parse(&f, bank);
    render(song, pcm, SONG_FRAMES);
    const size_t late = INTRO_FRAMES + TURN_FRAMES * 3 / 4;
    CHECK(loudest(pcm, late, INTRO_FRAMES + TURN_FRAMES) > 1000.0);
    check_turns(pcm);
    S_MidiFree(song);

    /* a loop without end over no time at all is still refused */
    smf_begin(&f, 1);
    track_begin(&f);
    loop_begin(&f, START);
    loop_begin(&f, START);
    loop_end(&f, START, START, 1);
    track_end(&f, START + SPAN);
    CHECK(S_MidiParse(f.bytes, f.size, &song) == MOTECH_ERR_FORMAT);
}

/**
 * A note that finds every voice taken takes one over, and the note it cuts short glides away. The quiet note that arrives is
 * all but silent, so the difference to a run without it is the cut note alone.
 *
 * @param bank The bank.
 */
static void check_steal(const S_MidiBank *bank)
{
    constexpr size_t FRAMES = RATE / 2; /* the note is stolen after a quarter of a second, and nothing else happens */
    static float with[2 * FRAMES], without[2 * FRAMES], apart[2 * FRAMES];
    double cut = 0.0, step = 0.0;
    for (uint32_t late = 0; late < 8; late++) { /* one of eight moments finds the cut note far from zero */
        for (int pass = 0; pass < 2; pass++) {
            Smf f;
            smf_begin(&f, (uint8_t)(S_MIDI_VOICES / 16 + 1));
            for (uint8_t t = 0; t < S_MIDI_VOICES / 16; t++) {
                track_begin(&f);
                for (uint8_t i = 0; i < 16; i++) { /* channel 10 has its own set, so eight channels hold eight keys each */
                    const uint8_t on[3] = {(uint8_t)(0x90u | (t * 2u + i / 8u)), (uint8_t)(LOW_KEY + i % 8), 127};
                    at_tick(&f, 0);
                    put(&f, on, sizeof on);
                }
                track_end(&f, SPAN);
            }
            track_begin(&f);
            if (pass == 0)
                note(&f, 8, LOW_KEY, 1, 240 + late, SPAN);
            track_end(&f, SPAN);
            S_MidiSong *song = parse(&f, bank);
            render(song, pass == 0 ? with : without, FRAMES);
            S_MidiFree(song);
        }
        for (size_t i = 0; i < 2 * FRAMES; i++)
            apart[i] = without[i] - with[i];
        cut = fmax(cut, loudest(apart, 0, FRAMES));
        step = fmax(step, steepest(apart, 0, FRAMES));
    }
    CHECK(cut > 5000.0);
    CHECK(step < 1000.0);
}

/* What the seam test asks of the mixer while one low note sounds. */
typedef enum Seam { SEAM_NONE, SEAM_SILENCE, SEAM_VOLUME, SEAM_REPLACE, SEAM_STOP, SEAM_COUNT } Seam;

/**
 * A fade to silence and a new start, a volume change, a song change with no fade and a stop make no step, and none of them
 * clips. The gain once went to its new value from one frame to the next, a pop on every change.
 *
 * @param cvars The registry of the volumes.
 * @param volume The master volume cvar, at 1.
 * @param music The music volume cvar.
 * @param bank The bank.
 */
static void check_seams(MoTechCvarRegistry *cvars, const MoTechCvar *volume, const MoTechCvar *music,
                        const S_MidiBank *bank)
{
    constexpr size_t LEAD = 4096;
    constexpr size_t REST = 4096;
    constexpr float LEVEL = 0.5f; /* the limiter would hide a step of a louder note */
    Smf f;
    smf_begin(&f, 1);
    track_begin(&f);
    note(&f, 0, LOW_KEY, 127, 0, SPAN);
    track_end(&f, SPAN);
    int plain = 0;
    for (Seam seam = SEAM_NONE; seam < SEAM_COUNT; seam++) {
        int most = 0;
        for (size_t late = 0; late < 256; late += 32) { /* eight moments of the 256 frame wave */
            static int16_t out[2 * (LEAD + 2 * REST + 256)];
            CHECK(motech_cvar_set(cvars, MOTECH_CVAR_S_MUSICVOLUME, "1") == MOTECH_OK);
            S_Mixer *m = test_mixer(RATE, volume, music);
            CHECK(m != nullptr && S_MixerMusicPlay(m, parse(&f, bank), LEVEL, true, 0) == MOTECH_OK);
            const size_t lead = LEAD + late;
            CHECK(S_MixerMix(m, out, lead) == (int)lead);
            if (seam == SEAM_SILENCE)
                CHECK(S_MixerMusicFade(m, 0.0f, 0) == MOTECH_OK);
            if (seam == SEAM_VOLUME)
                CHECK(motech_cvar_set(cvars, MOTECH_CVAR_S_MUSICVOLUME, "0") == MOTECH_OK);
            S_MixerReadVolumes(m);
            if (seam == SEAM_REPLACE)
                CHECK(S_MixerMusicPlay(m, parse(&f, bank), LEVEL, true, 0) == MOTECH_OK);
            if (seam == SEAM_STOP)
                CHECK(S_MixerMusicStop(m) == MOTECH_OK);
            CHECK(S_MixerMix(m, out + 2 * lead, REST) == (int)REST);
            const bool silent = seam == SEAM_SILENCE || seam == SEAM_VOLUME || seam == SEAM_STOP;
            for (size_t i = lead + 256; silent && i < lead + REST; i++)
                CHECK(out[2 * i] == 0 && out[2 * i + 1] == 0);
            if (seam == SEAM_SILENCE)
                CHECK(S_MixerMusicPlay(m, parse(&f, bank), LEVEL, true, 0) == MOTECH_OK);
            if (seam == SEAM_VOLUME)
                CHECK(motech_cvar_set(cvars, MOTECH_CVAR_S_MUSICVOLUME, "1") == MOTECH_OK);
            S_MixerReadVolumes(m);
            CHECK(S_MixerMix(m, out + 2 * (lead + REST), REST) == (int)REST);
            for (size_t i = 1; i < lead + 2 * REST; i++) {
                const int step = abs(out[2 * i] - out[2 * (i - 1)]);
                most = step > most ? step : most;
                CHECK(abs(out[2 * i]) < 20000); /* the limiter never touches it */
            }
            S_MixerDestroy(m);
        }
        if (seam == SEAM_NONE)
            plain = most;
        if (most > 2 * plain)
            (void)fprintf(stderr, "seam %d: a step of %d, the wave alone has %d\n", (int)seam, most, plain);
        CHECK(plain > 0 && most <= 2 * plain);
    }
}

/**
 * Runs the loop and seam checks.
 *
 * @return 0 when every check passes.
 */
int main(void)
{
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    CHECK(cvars != nullptr);
    const MoTechCvar *volume = motech_cvar_register(cvars, MOTECH_CVAR_S_VOLUME, "1", MOTECH_CVAR_ARCHIVE);
    const MoTechCvar *music = motech_cvar_register(cvars, MOTECH_CVAR_S_MUSICVOLUME, "1", MOTECH_CVAR_ARCHIVE);
    CHECK(volume && music);
    S_MidiBank *bank = bank_make();
    check_turns_repeat(bank);
    check_last_mark_ends(bank);
    check_steal(bank);
    check_seams(cvars, volume, music, bank);
    S_MidiBankFree(bank);
    motech_cvar_registry_destroy(cvars);
    return 0;
}
