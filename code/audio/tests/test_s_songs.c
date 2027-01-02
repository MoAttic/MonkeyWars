/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the songs in the music transport: a song is rendered live with its share for the effect bus, a song
 * that ended or was faded to silence is over until it is played again, and no song is freed on the thread that mixes.
 */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "audio/s_mixer.h"
#include "audio/s_reverb.h"
#include "check.h"
#include "motech/cvar.h"
#include "motech/music.h"
#include "motech/status.h"
#include "test_bank.h"
#include "test_mixer.h"

constexpr uint32_t RATE = 22050;
constexpr size_t BLOCK = 512;
constexpr size_t SONG_FRAMES = 20000; /* the song and the release of its note */
constexpr float GAIN = 0.5f;          /* the limiter would bend a louder note */

/* Format 0, division 96, at 120 beats a minute: half the notes go to the effect bus, a quarter second of rest, then a C4 of
 * half a second. The rest keeps the first ramp of the transport off the note. */
static const uint8_t SONG[] = {
    'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96,
    'M', 'T', 'r', 'k', 0, 0, 0, 16,
    0x00, 0xb0, 91, 64,
    0x30, 0x90, 60, 100,
    0x60, 0x80, 60, 0,
    0x00, 0xff, 0x2f, 0x00,
};

static SDL_ThreadID game_thread;
static size_t freed;                /* songs freed on the game thread */
static _Atomic size_t freed_inside; /* songs freed on another one */

/* the two names --wrap=S_MidiFree links by */
void real_midi_free(S_MidiSong *song) __asm__("__real_S_MidiFree");
void counted_midi_free(S_MidiSong *song) __asm__("__wrap_S_MidiFree");

/**
 * Counts a freed song by the thread it was freed on, then frees it.
 *
 * @param song The song.
 */
void counted_midi_free(S_MidiSong *song)
{
    if (SDL_GetCurrentThreadID() == game_thread)
        freed++;
    else
        freed_inside++;
    real_midi_free(song);
}

/**
 * Parses the song and binds the bank.
 *
 * @param bank The bank.
 * @return The song.
 */
static S_MidiSong *song_of(const S_MidiBank *bank)
{
    S_MidiSong *song = nullptr;
    CHECK(S_MidiParse(SONG, sizeof SONG, &song) == MOTECH_OK);
    S_MidiSongSetBank(song, bank);
    return song;
}

/**
 * Mixes blocks.
 *
 * @param mixer The mixer.
 * @param frames The least frames to mix.
 * @return True when a sample sounded.
 */
static bool audible(S_Mixer *mixer, size_t frames)
{
    bool heard = false;
    for (size_t done = 0; done < frames; done += BLOCK) {
        int16_t out[2 * BLOCK];
        CHECK(S_MixerMix(mixer, out, BLOCK) == (int)BLOCK);
        for (size_t i = 0; i < 2 * BLOCK; i++)
            heard = heard || out[i] != 0;
    }
    return heard;
}

/**
 * The mixer plays what the MIDI player renders, sample for sample, and runs the share of the song for the effect bus through
 * the reverb of the music.
 *
 * @param volume The volume cvar, at 1.
 * @param bank The bank.
 */
static void check_live_render(const MoTechCvar *volume, const S_MidiBank *bank)
{
    static float mix[2 * SONG_FRAMES], send[SONG_FRAMES];
    static int16_t out[2 * SONG_FRAMES];
    S_MidiSong *song = song_of(bank);
    S_MidiPlayer *player = S_MidiPlayerCreate(RATE);
    MoTechEcho *echo = S_ReverbCreate(RATE);
    CHECK(player && echo && S_MidiPlayerStart(player, song, false) == MOTECH_OK);
    S_MidiRender(player, mix, send, SONG_FRAMES, GAIN);
    CHECK(!S_MidiPlayerActive(player));

    S_Mixer *m = test_mixer(RATE, volume, volume);
    CHECK(m != nullptr && S_MixerMusicPlay(m, song_of(bank), GAIN, false, 0) == MOTECH_OK);
    CHECK(S_MixerMix(m, out, SONG_FRAMES) == (int)SONG_FRAMES);
    for (size_t f = 0; f < SONG_FRAMES; f++)
        send[f] = (float)lroundf(send[f]);
    motech_echo_run(echo, send, send, SONG_FRAMES);
    double loudest = 0.0;
    for (size_t f = 0; f < SONG_FRAMES; f++) {
        const float wet = send[f];
        loudest = fmax(loudest, fabs((double)wet));
        for (size_t side = 0; side < 2; side++)
            CHECK(out[2 * f + side] == lroundf((float)lroundf(mix[2 * f + side]) + wet));
    }
    CHECK(loudest > 100.0);
    const size_t before = freed;
    CHECK(S_MixerMusicDrain(m) == MOTECH_OK && freed == before + 1);
    S_MixerDestroy(m);
    motech_echo_destroy(echo);
    S_MidiPlayerDestroy(player);
    S_MidiFree(song);
}

/**
 * A song without a loop ends by itself and starts again when it is played again. A fade to 0 ends a looping one, and no fade
 * brings a song back that is over.
 *
 * @param volume The volume cvar, at 1.
 * @param bank The bank.
 */
static void check_over(const MoTechCvar *volume, const S_MidiBank *bank)
{
    S_Mixer *m = test_mixer(RATE, volume, volume);
    CHECK(m != nullptr);
    for (int turn = 0; turn < 3; turn++) {
        CHECK(S_MixerMusicPlay(m, song_of(bank), GAIN, false, 0) == MOTECH_OK);
        const size_t ended = freed;
        CHECK(audible(m, SONG_FRAMES));
        CHECK(S_MixerMusicFade(m, 1.0f, 0) == MOTECH_ERR_NOT_FOUND && freed == ended + 1);
    }
    CHECK(S_MixerMusicPlay(m, song_of(bank), GAIN, true, 0) == MOTECH_OK);
    CHECK(audible(m, 2 * SONG_FRAMES) && S_MixerMusicFade(m, 1.0f, 0) == MOTECH_OK); /* a loop plays past its end */
    CHECK(S_MixerMusicFade(m, 0.0f, 100) == MOTECH_OK);
    CHECK(S_MixerMusicFade(m, 1.0f, 0) == MOTECH_ERR_NOT_FOUND);
    (void)audible(m, 2205);
    const size_t before = freed;
    CHECK(S_MixerMusicDrain(m) == MOTECH_OK && freed == before + 1);
    (void)audible(m, (size_t)10 * RATE); /* the echo dies away */
    CHECK(!audible(m, SONG_FRAMES));
    CHECK(S_MixerMusicPlay(m, song_of(bank), GAIN, true, 0) == MOTECH_OK && audible(m, SONG_FRAMES));
    S_MixerDestroy(m);
    CHECK(S_MixerMusicDrain(nullptr) == MOTECH_ERR_INVALID);
}

/**
 * The music gain takes a song out of the mix and back without ending or restarting it, as a pause does.
 *
 * @param volume The volume cvar, at 1.
 * @param bank The bank.
 */
static void check_muted(const MoTechCvar *volume, const S_MidiBank *bank)
{
    S_Mixer *m = test_mixer(RATE, volume, volume);
    CHECK(m != nullptr && S_MixerMusicPlay(m, song_of(bank), GAIN, true, 0) == MOTECH_OK);
    CHECK(audible(m, SONG_FRAMES));
    const size_t before = freed;
    CHECK(S_MixerMusicGain(m, 0.0f, 1000) == MOTECH_OK);
    CHECK(audible(m, RATE / 2)); /* half way down it still sounds */
    (void)audible(m, (size_t)10 * RATE); /* the ramp ends and the echo dies away */
    CHECK(!audible(m, SONG_FRAMES));
    CHECK(S_MixerMusicDrain(m) == MOTECH_OK && freed == before); /* the song is not over */
    CHECK(S_MixerMusicGain(m, 1.0f, 1000) == MOTECH_OK && audible(m, RATE));
    CHECK(S_MixerMusicFade(m, 1.0f, 0) == MOTECH_OK && freed == before); /* the same song plays on */
    CHECK(S_MixerMusicGain(m, 2.0f, 0) == MOTECH_ERR_INVALID && S_MixerMusicGain(nullptr, 1.0f, 0) == MOTECH_ERR_INVALID);
    S_MixerDestroy(m);
}

/** A mixer that a second thread pulls, as the device does. */
typedef struct Device {
    S_Mixer *mixer;
    _Atomic bool closed;
} Device;

/**
 * Mixes until the device closes.
 *
 * @param data The Device.
 * @return 0, or 1 after a mix that failed.
 */
static int pull(void *data)
{
    Device *device = data;
    int16_t out[2 * BLOCK];
    while (!device->closed) {
        if (S_MixerMix(device->mixer, out, BLOCK) != (int)BLOCK)
            return 1;
        SDL_Delay(0); /* yields, so one core serves both ends */
    }
    return 0;
}

/**
 * Songs that are replaced, stopped and faded out while another thread mixes come back to the thread that started them, and
 * each is freed once, there and nowhere else. The volume moves on that thread meanwhile.
 *
 * @param cvars The registry of the volume.
 * @param volume The volume cvar, at 1.
 * @param bank The bank.
 */
static void check_freed_on_the_game_thread(MoTechCvarRegistry *cvars, const MoTechCvar *volume, const S_MidiBank *bank)
{
    constexpr size_t PLAYS = 300;
    Device device = {.mixer = test_mixer(RATE, volume, volume)};
    CHECK(device.mixer != nullptr);
    freed = 0;
    SDL_Thread *thread = SDL_CreateThread(pull, "device", &device);
    CHECK(thread != nullptr);
    for (size_t i = 0; i < PLAYS; i++) {
        CHECK(motech_cvar_set(cvars, MOTECH_CVAR_S_VOLUME, i % 2 ? "1" : "0.5") == MOTECH_OK);
        S_MixerReadVolumes(device.mixer);
        S_MidiSong *song = song_of(bank);
        int rc = MOTECH_ERR_FULL;
        while ((rc = S_MixerMusicPlay(device.mixer, song, GAIN, i % 2 == 0, (uint32_t)(i % 3))) == MOTECH_ERR_FULL)
            SDL_Delay(0); /* every place is taken until the device mixes */
        CHECK(rc == MOTECH_OK);
        if (i % 5 == 4)
            CHECK(S_MixerMusicStop(device.mixer) == MOTECH_OK);
        CHECK(S_MixerMusicDrain(device.mixer) == MOTECH_OK);
    }
    CHECK(S_MixerMusicStop(device.mixer) == MOTECH_OK);
    while (freed < PLAYS) { /* the time limit of the test ends a song that never comes back */
        CHECK(S_MixerMusicDrain(device.mixer) == MOTECH_OK);
        SDL_Delay(0);
    }
    device.closed = true;
    int failed = 1;
    SDL_WaitThread(thread, &failed);
    CHECK(failed == 0 && freed == PLAYS && freed_inside == 0);
    S_MixerDestroy(device.mixer);
    CHECK(freed == PLAYS);
}

/**
 * The mixer takes as many songs as the transport and its drain hold, refuses the next one, which stays with its caller, and
 * takes one again once it mixed, as S_MixerMusicRoom tells before each. A mixer that goes frees every song it still has.
 *
 * @param volume The volume cvar, at 1.
 * @param bank The bank.
 */
static void check_most_songs(const MoTechCvar *volume, const S_MidiBank *bank)
{
    S_Mixer *m = test_mixer(RATE, volume, volume);
    CHECK(m != nullptr);
    freed = 0;
    for (size_t i = 0; i < MOTECH_MUSIC_DRAIN_SONGS; i++)
        CHECK(S_MixerMusicRoom(m) && S_MixerMusicPlay(m, song_of(bank), GAIN, true, 0) == MOTECH_OK);
    S_MidiSong *song = song_of(bank);
    CHECK(!S_MixerMusicRoom(m) && !S_MixerMusicRoom(nullptr));
    CHECK(S_MixerMusicPlay(m, song, GAIN, true, 0) == MOTECH_ERR_FULL && freed == 0);
    (void)audible(m, BLOCK); /* the last song plays, the others were never heard */
    CHECK(S_MixerMusicRoom(m));
    CHECK(S_MixerMusicPlay(m, song, GAIN, true, 0) == MOTECH_OK && freed == MOTECH_MUSIC_DRAIN_SONGS - 1);
    S_MixerDestroy(m);
    CHECK(freed == MOTECH_MUSIC_DRAIN_SONGS + 1);
}

/**
 * Runs the song checks.
 *
 * @return 0 when every check passes.
 */
int main(void)
{
    game_thread = SDL_GetCurrentThreadID();
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    CHECK(cvars != nullptr);
    const MoTechCvar *volume = motech_cvar_register(cvars, MOTECH_CVAR_S_VOLUME, "1", MOTECH_CVAR_ARCHIVE);
    CHECK(volume != nullptr);
    S_MidiBank *bank = bank_make();
    check_live_render(volume, bank);
    check_over(volume, bank);
    check_muted(volume, bank);
    check_freed_on_the_game_thread(cvars, volume, bank);
    check_most_songs(volume, bank);
    S_MidiBankFree(bank);
    motech_cvar_registry_destroy(cvars);
    return 0;
}
