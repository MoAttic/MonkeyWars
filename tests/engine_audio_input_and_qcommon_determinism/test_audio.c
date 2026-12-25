/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Bit identical audio output over repeated fresh mixers and players: the 16 bit PCM of voices and
 * music, the effect send, the parsed songs and cue tables and the event maths. */
#include "audio/tests/test_mixer.h"
#include "det.h"

#include "audio/s_cues.h"
#include "audio/s_events.h"
#include "audio/s_midi.h"
#include "audio/s_mixer.h"
#include "test_bank.h"

/* Format 0, division 96: tempo, a program change, two notes that overlap, a drum and the end of
 * track. */
static const uint8_t song_file[] = {
    'M',  'T', 'h',  'd',  0,    0,   0,    6,    0,    0,    0,    1,    0,    96,   'M',
    'T',  'r', 'k',  0,    0,    0,   38,   0x00, 0xff, 0x51, 0x03, 0x07, 0xa1, 0x20, 0x00,
    0xc0, 1,   0x00, 0x90, 60,   100, 0x08, 0x90, 67,   90,   0x00, 0x99, 60,   100,  0x30,
    0x80, 60,  0,    0x10, 0x80, 67,  0,    0x00, 0x89, 60,   0,    0x00, 0xff, 0x2f, 0x00};

enum { RATE = 8000, SECOND = 8000, SOUND = 997 };

static int16_t sound[SOUND];

static void sound_fill(void) {
    uint32_t state = 31u;
    for (size_t i = 0; i < SOUND; ++i)
        sound[i] = (int16_t)((int)(det_next(&state) % 32768u) - 16384);
}

/* One second of output taken in the chunks a tick rate asks for. */
static void mix_scenario(Det *det, int poison, uint32_t index) {
    const uint32_t hz = det_rates[index];
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(cvars != nullptr, "the cvar registry starts");
    const MoTechCvar *volume = motech_cvar_register(cvars, MOTECH_CVAR_S_VOLUME,
                                                    S_MIXER_DEFAULT_VOLUME, MOTECH_CVAR_ARCHIVE);
    const MoTechCvar *music = motech_cvar_register(
        cvars, MOTECH_CVAR_S_MUSICVOLUME, S_MIXER_DEFAULT_MUSIC_VOLUME, MOTECH_CVAR_ARCHIVE);
    S_Mixer *mixer = test_mixer(RATE, volume, music);
    Test_Check(volume && music && mixer, "the mixer starts");
    S_MidiBank *bank = bank_make();
    S_MidiSong *song = nullptr;
    Test_Check(S_MidiParse(song_file, sizeof song_file, &song) == MOTECH_OK, "the song parses");
    S_MidiSongSetBank(song, bank);
    Test_Check(S_MixerMusicPlay(mixer, song, 1.0f, true, 0) == MOTECH_OK, "the song starts");
    const MoTechPcm pcm = {.samples = sound, .frames = SOUND, .channels = 1, .sample_rate = 11025};
    MoTechPlayDesc desc = {.pcm = &pcm, .gain = 0.75f, .pan = -0.5f};
    const int voice = S_MixerPlay(mixer, &desc);
    det_u64(det, (uint64_t)voice);
    det_u64(det, (uint64_t)S_MixerSetPitch(mixer, voice, 1.37f));
    desc.loop = true;
    det_u64(det, (uint64_t)S_MixerPlayLoop(mixer, &desc, 100, SOUND));
    det_u64(det, (uint64_t)S_MixerSetEffect(mixer, 0.25f));
    static int16_t out[2 * SECOND];
    memset(out, poison, sizeof out);
    const size_t chunk = SECOND / hz;
    for (size_t done = 0; done < SECOND;) {
        const size_t frames = SECOND - done < chunk ? SECOND - done : chunk;
        Test_Check(S_MixerMix(mixer, out + 2 * done, frames) == (int)frames, "the mixer mixes");
        done += frames;
    }
    DET(det, out);
    size_t audible = 0;
    for (size_t i = 0; i < sizeof out / sizeof *out; ++i)
        audible += out[i] != 0;
    Test_Check(audible > SECOND / 2, "the mix is not silent");
    det_u64(det, S_MixerActiveVoices(mixer));
    det_u64(det, S_MixerMusicActive(mixer));
    S_MixerDestroy(mixer);
    S_MidiBankFree(bank);
    motech_cvar_registry_destroy(cvars);
}

static void midi_scenario(Det *det, int poison, uint32_t index) {
    const uint32_t hz = det_rates[index];
    S_MidiBank *bank = bank_make();
    S_MidiSong *song = nullptr;
    Test_Check(S_MidiParse(song_file, sizeof song_file, &song) == MOTECH_OK, "the song parses");
    S_MidiSongSetBank(song, bank);
    det_u64(det, S_MidiEventCount(song));
    det_u64(det, S_MidiLengthTicks(song));
    S_MidiPlayer *player = S_MidiPlayerCreate(RATE);
    Test_Check(player && S_MidiPlayerStart(player, song, false) == MOTECH_OK, "the player starts");
    static float mix[2 * SECOND], send[SECOND];
    memset(mix, 0, sizeof mix);
    memset(send, 0, sizeof send);
    const size_t chunk = SECOND / hz;
    for (size_t done = 0; done < SECOND;) {
        const size_t frames = SECOND - done < chunk ? SECOND - done : chunk;
        S_MidiRender(player, mix + 2 * done, send + done, frames, 1.0f);
        done += frames;
        det_u64(det, S_MidiPlayerActive(player));
    }
    DET(det, mix);
    DET(det, send);
    (void)poison;
    S_MidiPlayerDestroy(player);
    S_MidiFree(song);
    S_MidiBankFree(bank);
}

#define ROW                                                                                        \
    "\"loop_start\":32,\"loop_end\":640,\"cents\":-700,\"swing_base\":-50,\"swing_reach\":50,"     \
    "\"falloff\":"

static void cue_scenario(Det *det, int poison, uint32_t index) {
    static const char json[] =
        "{\"cues\":[{\"id\":9,\"path\":\"audio/sfx/b.wav\",\"gain\":0.5,\"loop\":true," ROW "2},"
        "{\"id\":3,\"path\":\"audio/sfx/a.wav\",\"gain\":1,\"loop\":false," ROW "0}],"
        "\"tracks\":[{\"id\":2,\"path\":\"audio/music/"
        "t.mid\",\"gain\":0.75,\"loop\":true,\"fade_ms\":2500}]}";
    S_CueTable table;
    memset(&table, poison, sizeof table);
    char why[160];
    Test_Check(S_CuesParse(json, sizeof json - 1, &table, why, sizeof why) == MOTECH_OK,
               "the cue table parses");
    for (size_t i = 0; i < table.cue_count + table.track_count; ++i) {
        const S_Cue *cue =
            i < table.cue_count ? &table.cues[i] : &table.tracks[i - table.cue_count];
        DET(det, cue->id);
        det_bytes(det, cue->path, strlen(cue->path) + 1);
        DET(det, cue->gain);
        det_u64(det, cue->loop);
        DET(det, cue->fade_ms);
    }
    const uint32_t hz = det_rates[index];
    const S_Cue *cue = S_CuesCue(&table, 9);
    Test_Check(cue != nullptr, "the cue is found");
    MoTechRng rng;
    motech_rng_seed(&rng, index, 1);
    uint32_t state = 37u;
    const float listener[3] = {0.0f, 0.0f, 0.0f}, forward[3] = {0.6f, 0.0f, 0.8f};
    for (uint32_t tick = 0; tick < hz; ++tick) {
        const float x = det_unit(&state), y = det_unit(&state), z = det_unit(&state);
        const float position[3] = {x * 4000.0f, y * 400.0f, z * 4000.0f};
        const float pan = S_EventPan(listener, forward, position);
        float gain = 0.0f, balance = 0.0f;
        S_EventBalance(pan, &gain, &balance);
        const float cents = S_EventCents(cue, &rng);
        DET(det, pan);
        DET(det, gain);
        DET(det, balance);
        DET(det, cents);
        for (int kind = 0; kind < S_FALLOFF_COUNT; ++kind) {
            const float falloff = S_EventFalloff(x * 3100.0f + 3100.0f, (S_CueFalloff)kind);
            DET(det, falloff);
        }
    }
    S_CuesFree(&table);
}

int main(void) {
    sound_fill();
    const uint64_t pcm = det_repeat("mixer PCM", mix_scenario, 0);
    for (uint32_t i = 1; i < DET_RATES; ++i)
        Test_Check(det_repeat("mixer PCM", mix_scenario, i) == pcm,
                   "the chunk size of a tick rate changes no sample");
    (void)det_repeat("MIDI render", midi_scenario, 0);
    for (uint32_t i = 1; i < DET_RATES; ++i)
        (void)det_repeat("MIDI render", midi_scenario, i);
    det_sweep("cues and events", cue_scenario, DET_RATES);
    puts("audio determinism passed");
    return 0;
}
