/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The game sound calls over the real event layer and cue table, with the mixer replaced by a
 * recorder. Every gain, pan, pitch and lookup the mixer would get must be the same bits on every
 * fresh run. */
#include <math.h>

#include "PORT/GAME_AUDIO.H"
#include "audio/s_events.h"
#include "audio/s_plugin.h"
#include "digest.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"

enum { MIXER_VOICES = 4096, STEPS = 90 };

static bool voice_live[MIXER_VOICES];
static int voice_next;

static int start_voice(const char *path, float gain, float pan) {
    for (const char *c = path; *c != '\0'; ++c) {
        digest_u32((unsigned char)*c);
    }
    digest_f32(gain);
    digest_f32(pan);
    Test_Check(voice_next + 1 < MIXER_VOICES, "the recorder has a free voice");
    voice_live[++voice_next] = true;
    return voice_next;
}

int S_PlayCue(const char *wav_path, uint32_t audio_class, float gain, float pan, bool loop,
              const S_VoiceStart *start) {
    digest_u32(audio_class);
    digest_u32(loop);
    digest_u32(start->loop_start);
    digest_u32(start->loop_end);
    digest_f32(start->pitch);
    digest_u32(start->priority);
    digest_u32(start->release_us);
    return start_voice(wav_path, gain, pan);
}

int S_VoiceStop(int voice, uint32_t release_us) {
    digest_u32((uint32_t)voice);
    digest_u32(release_us);
    voice_live[voice] = false;
    return MOTECH_OK;
}

bool S_VoiceActive(int voice) {
    return voice > 0 && voice < MIXER_VOICES && voice_live[voice];
}

int S_VoiceGain(int voice, float gain) {
    digest_u32((uint32_t)voice);
    digest_f32(gain);
    return MOTECH_OK;
}

int S_VoicePan(int voice, float pan) {
    digest_u32((uint32_t)voice);
    digest_f32(pan);
    return MOTECH_OK;
}

int S_VoicePitch(int voice, float pitch) {
    digest_u32((uint32_t)voice);
    digest_f32(pitch);
    return MOTECH_OK;
}

int S_MusicPlay(const char *midi_path, float gain, bool loop, uint32_t fade_ms) {
    digest_u32((unsigned char)midi_path[0]);
    digest_f32(gain);
    digest_u32(loop);
    digest_u32(fade_ms);
    return MOTECH_OK;
}

int S_MusicFade(float gain, uint32_t milliseconds) {
    digest_f32(gain);
    digest_u32(milliseconds);
    return MOTECH_OK;
}

int S_EffectMix(float mix) {
    digest_f32(mix);
    return MOTECH_OK;
}

#define CUE(id, path, gain, loop, cents, base, reach, falloff)                                     \
    "{\"id\":" #id ",\"path\":\"" path "\",\"gain\":" #gain ",\"loop\":" #loop                     \
    ",\"loop_start\":3,\"loop_end\":977,\"cents\":" #cents ",\"swing_base\":" #base                \
    ",\"swing_reach\":" #reach ",\"falloff\":" #falloff ",\"release_us\":400000,\"priority\":0}"

/* clang-format off */
static char cue_text[] =
    "{\"cues\":["
    CUE(984, "e", 0.3, false, -7000, 0, 0, 4) ","
    CUE(37, "a", 1, false, 0, -200, 200, 0) ","
    CUE(60, "b", 0.7, true, 100, 0, 300, 1) ","
    CUE(419, "c", 0.55, false, -300, 50, -50, 2) ","
    CUE(777, "d", 0.9, false, 1200, 10, 900, 3)
    "],\"tracks\":["
    "{\"id\":9,\"path\":\"s\",\"gain\":0.8,\"loop\":true,\"fade_ms\":984},"
    "{\"id\":2,\"path\":\"t\",\"gain\":0.6,\"loop\":false,\"fade_ms\":37}]}";
/* clang-format on */

static const uint32_t cue_ids[] = {37, 60, 419, 777, 984};

static int read_table(const MoTechHost *host, const char *path, void **data, size_t *size) {
    (void)host;
    (void)path;
    *data = cue_text;
    *size = sizeof cue_text - 1;
    return MOTECH_OK;
}

static void keep_table(const MoTechHost *host, void *data) {
    (void)host;
    (void)data;
}

static void log_nothing(const MoTechHost *host, int level, const char *message) {
    (void)host;
    (void)message;
    digest_u32((uint32_t)level);
}

/* Finite coordinates from on top of the listener to far out of range. */
static float coordinate(int i) {
    static const float values[] = {0.0f,     -0.0f,     1.0f,     -1.0f,    0.0005f,  37.25f,
                                   -419.5f,  1337.0f,   -1999.0f, 3071.99f, -3072.0f, 4096.0f,
                                   10984.0f, -20000.0f, 1e6f,     -1e6f};
    return values[(unsigned)i % (sizeof values / sizeof values[0])];
}

static void check_table(void) {
    S_CueTable table;

    Test_Check(S_CuesParse(cue_text, sizeof cue_text - 1, &table, NULL, 0) == MOTECH_OK,
               "the cue table parses");
    for (uint32_t id = 0; id < 2048; ++id) {
        const S_Cue *cue = S_CuesCue(&table, id);
        const S_Cue *track = S_CuesTrack(&table, id);

        digest_u32(S_CuesAbsent(id));
        if (cue != NULL) {
            digest_u32(cue->id);
            digest_f32(cue->gain);
        }
        if (track != NULL) {
            digest_u32(track->id);
            digest_u32(track->fade_ms);
        }
    }
    Test_Check(S_CuesCue(&table, UINT32_MAX) == NULL, "the largest id is unknown");
    Test_Check(S_CuesCue(&table, 419) != NULL && S_CuesTrack(&table, 2) != NULL,
               "listed ids are found");
    S_CuesFree(&table);
}

static void check_maths(int i) {
    const float angle = coordinate(i + 3);
    const MoTechSpatialListener ears = {
        .position = {coordinate(i / 3), coordinate(i / 5), coordinate(i / 7)},
        .forward = {sinf(angle), 0.0f, cosf(angle)},
        .up = {0.0f, 1.0f, 0.0f}};
    const float position[3] = {coordinate(i), coordinate(i + 1), coordinate(i * 5 + 2)};

    for (unsigned kind = 0; kind < S_FALLOFF_COUNT; ++kind) {
        float gain = 0.0f;
        float pan = 0.0f;
        Test_Check(S_EventPlace(&ears, 1, position, 1.0f, (S_CueFalloff)kind, &gain, &pan) ==
                       MOTECH_OK,
                   "a sound of finite coordinates is placed");
        Test_Check(pan >= -1.0f && pan <= 1.0f, "a pan of finite coordinates stays in range");
        digest_f32(gain);
        digest_f32(pan);
    }
}

static void place_listeners(int step, int rate) {
    for (int player = 0; player < 4; ++player) {
        const float angle = (float)(step + player * rate) / (float)rate;
        const float position[3] = {(float)(player * 977 - 1337), (float)player * 19.0f,
                                   (float)(step % rate) * 4.0f};
        const float forward[3] = {sinf(angle), 0.0f, cosf(angle)};

        S_ListenerSet(player, position, forward);
    }
}

static void play_step(int step, unsigned char poison, uint32_t *last) {
    const uint32_t cue = cue_ids[(unsigned)step % (sizeof cue_ids / sizeof cue_ids[0])];
    const CVector3 at = {coordinate(step), coordinate(step / 2), coordinate(step * 7 + 3)};
    uint32_t voice = G_SoundAtGain(cue, at, step % 5, (float)(step % 9) / 8.0f);
    S_EventSource source;

    digest_u32(voice);
    digest_u32(G_SoundAt(cue, at, step % 3));
    digest_u32(G_SoundFlat(cue));
    /* The padding of the source holds the poison, the fields hold the sound. */
    memset(&source, poison, sizeof source);
    source.position[0] = at.z;
    source.position[1] = at.x;
    source.position[2] = at.y;
    source.gain = 0.75f;
    source.pitch = 1.0f + (float)(step % 4) * 0.125f;
    source.player = step % 5 - 1;
    source.spatial = step % 6 != 0;
    source.ui = false;
    digest_u32((uint32_t)S_EventPlay(cue, &source, &voice));
    if (*last != 0) {
        digest_u32((uint32_t)S_EventSet(*last, &source));
        digest_u32(G_SoundVoicePlays(*last, cue));
    }
    *last = voice;
    digest_u32(G_SoundPlaying(cue));
    /* Voices end by themselves, so their slots are taken again. */
    for (int i = 1 + step % 3; i <= voice_next; i += 3) {
        voice_live[i] = false;
    }
    if (step % 11 == 10) {
        G_SoundStopOwner(step % 5);
    }
    if (step % 29 == 28) {
        G_SoundStopExcept(1);
    }
}

static void scenario(unsigned char poison) {
    static const MoTechHost host = {
        .log = log_nothing, .pack_read = read_table, .pack_free = keep_table};
    static const int rates[] = {1, 37, 60, 984};

    memset(voice_live, 0, sizeof voice_live);
    voice_next = 0;
    check_table();
    for (int i = 0; i < 1984; ++i) {
        check_maths(i);
    }
    Test_Check(S_EventsAttach(&host, COM_SEAT_MAX) == MOTECH_OK, "the event layer attaches");
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        uint32_t last = 0;

        for (int step = 0; step < STEPS; ++step) {
            place_listeners(step, rates[r]);
            play_step(step, poison, &last);
            G_EffectMix((float)(step - 5) / (float)rates[r]);
        }
        const uint32_t track = r % 2 == 0 ? 9 : 2;
        G_MusicPlay(track);
        digest_u32(track);
    }
    G_SoundStopAll();
    G_MusicPlay(0);
    digest_u32((uint32_t)voice_next);
    Test_Check(voice_next > 200, "the cues reached the mixer");
    S_EventsDetach();
}

int main(void) {
    digest_runs("sound_determinism", scenario);
    return 0;
}
