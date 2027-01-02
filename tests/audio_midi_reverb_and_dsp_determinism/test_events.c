/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Event layer, plugin and command ring determinism. The real plugin opens over a pack held
 * in memory. Only the playback device is a stand in: the test pulls the frames the SDL callback
 * would have pulled.
 */
#include <string.h>

#include "audio/s_events.h"
#include "audio/s_mixer.h"
#include "audio/s_out_sdl.h"
#include "audio/s_plugin.h"
#include "audio/s_thread.h"
#include "det.h"
#include "motech/audio.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"

static S_OutPullFn pull;
static void *pull_context;

int device_open(S_OutSdl **out, uint32_t rate, const S_OutSdlConfig *config, S_OutPullFn fn,
                void *context) __asm__("__wrap_S_OutSdlOpen");
void device_close(S_OutSdl *device) __asm__("__wrap_S_OutSdlClose");
const char *device_error(void) __asm__("__wrap_S_OutSdlError");
int device_native(const S_OutSdl *device) __asm__("__wrap_S_OutSdlNativeChannels");

int device_open(S_OutSdl **out, uint32_t rate, const S_OutSdlConfig *config, S_OutPullFn fn,
                void *context) {
    static int device;
    CHECK(rate == DET_RATE && config && !pull);
    *out = (S_OutSdl *)(void *)&device;
    pull = fn;
    pull_context = context;
    return MOTECH_OK;
}

void device_close(S_OutSdl *device) {
    (void)device;
    pull = nullptr;
    pull_context = nullptr;
}

const char *device_error(void) {
    return "";
}

int device_native(const S_OutSdl *device) {
    return device ? 2 : 0;
}

#define CUE(id, path, loop, start, end, reach, falloff)                                            \
    "{\"id\":" #id ",\"path\":\"" path "\",\"gain\":1,\"loop\":" loop ",\"loop_start\":" #start    \
    ",\"loop_end\":" #end ",\"cents\":0,\"swing_base\":0,\"swing_reach\":" #reach                  \
    ",\"falloff\":" #falloff ",\"release_us\":15000,\"priority\":0}"

static const char TABLE[] = "{\"cues\":[" CUE(10, "a.wav", "false", 0, 0, 200, 3) "," CUE(
    11, "b.wav", "true", 64, 512, 0,
    3) "," CUE(12, "c.wav", "false", 0, 0, 100,
               2) "," CUE(13, "d.wav", "true", 0, 1000, 300,
                          1) "],\"tracks\":["
                             "{\"id\":1,\"path\":\"m.mid\",\"gain\":0.8,\"loop\":true,\"fade_ms\":"
                             "20},"
                             "{\"id\":2,\"path\":\"n.mid\",\"gain\":0.6,\"loop\":true,\"fade_ms\":"
                             "10}]}";

/* Every file is rebuilt on each read. The bank file has its own buffer: it is still held while its
 * samples load. */
static int pack_read(const MoTechHost *host, const char *path, void **data, size_t *size) {
    static uint8_t file[8192], bank[DET_BANK_BYTES];
    static DetSound sound;
    static DetSmf smf;
    static int16_t wave[DET_BANK_FRAMES];
    (void)host;
    *data = file;
    if (strcmp(path, "data/audio/cues.json") == 0) {
        *size = sizeof TABLE - 1;
        memcpy(file, TABLE, *size);
    } else if (strcmp(path, "data/music/bank.bin") == 0) {
        det_bank_file(bank);
        *data = bank;
        *size = DET_BANK_BYTES;
    } else if (strncmp(path, "audio/sfx/0000000", 17) == 0) {
        det_bank_wave(wave, (uint32_t)(path[17] - '0'));
        *size = det_wav(file, wave, DET_BANK_FRAMES, DET_RATE);
    } else if (strcmp(path + 1, ".wav") == 0) {
        det_sound(&sound, (uint32_t)path[0], 1, DET_RATE);
        *size = det_wav(file, sound.samples, sound.pcm.frames, DET_RATE);
    } else if (strcmp(path + 1, ".mid") == 0) {
        det_smf_begin(&smf, 1);
        det_smf_track(&smf);
        det_smf_note(&smf, 0, 0, path[0] == 'm' ? 60 : 67, 100, 960);
        det_smf_end(&smf, 960);
        memcpy(file, smf.data, smf.size);
        *size = smf.size;
    } else {
        return MOTECH_ERR_NOT_FOUND;
    }
    return MOTECH_OK;
}

static void pack_free(const MoTechHost *host, void *data) {
    (void)host;
    (void)data;
}

static void no_log(const MoTechHost *host, int level, const char *message) {
    (void)host;
    (void)level;
    (void)message;
}

static const MoTechCvar *cvar_register(const MoTechHost *host, const char *name, const char *def,
                                       uint32_t flags) {
    static MoTechCvar volume, music;
    (void)host;
    (void)def;
    (void)flags;
    volume = det_cvar(0.8f);
    music = det_cvar(0.5f);
    return strcmp(name, MOTECH_CVAR_S_VOLUME) == 0 ? &volume : &music;
}

static int cmd_register(const MoTechHost *host, const char *name, MoTechCmdFn fn, void *user,
                        const char *help) {
    (void)host;
    (void)name;
    (void)fn;
    (void)user;
    (void)help;
    return MOTECH_OK;
}

static const MoTechHost HOST = {.log = no_log,
                                .cvar_register = cvar_register,
                                .cmd_register = cmd_register,
                                .pack_read = pack_read,
                                .pack_free = pack_free};

/** Pulls frames as the device callback does and returns the peak. */
static int hear(uint64_t *hash, size_t frames, size_t block) {
    static float mix[1024 * 2], music[1024 * 2];
    static int16_t out[1024 * 2];
    CHECK(pull && block > 0 && block <= 1024);
    int peak = 0;
    while (frames > 0) {
        const size_t n = frames < block ? frames : block;
        det_dirty(out, n);
        CHECK(pull(pull_context, &(S_Buses){.game = mix, .music = music}, n) == (int)n);
        S_BusAdd(mix, music, n);
        CHECK(motech_audio_to_pcm16(mix, out, 2 * n) == (int)(2 * n));
        const int loudest = det_fold(hash, out, n);
        peak = loudest > peak ? loudest : peak;
        frames -= n;
    }
    return peak;
}

typedef struct Session {
    float listener_x;
    int rounds;
} Session;

/** Bursts of starts, moves and stops, with what every call answered folded into the digest beside
 * the sound. */
static void play_session(const Session *session, uint64_t *hash) {
    const float ear[3] = {session->listener_x, 0, 0};
    const float forward[3] = {0, 0, 1};
    S_ListenerSet(0, ear, forward);
    uint32_t last = 0;
    for (int round = 0; round < session->rounds; round++) {
        uint32_t held = 0;
        for (uint32_t i = 0; i < 12; i++) {
            const S_EventSource source = {.position = {(float)(i * 200) - 1100.0f, 0, 300},
                                          .gain = 0.8f,
                                          .pitch = 1.0f + 0.05f * (float)i,
                                          .player = S_EVENT_NEAREST,
                                          .spatial = (i & 1u) != 0};
            uint32_t voice = 0;
            const int rc = S_EventPlay(10 + (i + (uint32_t)round) % 4, &source, &voice);
            det_digest(hash, &rc, sizeof rc);
            det_digest(hash, &voice, sizeof voice);
            CHECK(rc == MOTECH_OK || rc == MOTECH_ERR_FULL);
            if (rc == MOTECH_OK) {
                /* a repeat inside the restart guard takes a handle and no voice */
                CHECK(voice > last);
                last = voice;
                held = S_EventState(voice) ? voice : held;
            }
        }
        CHECK(S_MusicTrack(1u + (uint32_t)round % 2u, 1.0f, false) == MOTECH_OK);
        (void)hear(hash, 368, 128);
        const S_EventSource moved = {
            .position = {500, 0, -200}, .gain = 0.5f, .pitch = 0.75f, .spatial = true};
        const int set = S_EventSet(held, &moved);
        det_digest(hash, &set, sizeof set);
        const int stop = S_EventStop(held);
        det_digest(hash, &stop, sizeof stop);
        /* a stopped handle is dead at once, while its release is still heard */
        CHECK(S_EventStop(held) == MOTECH_ERR_NOT_FOUND);
        CHECK(S_EventSet(held, &moved) == MOTECH_ERR_NOT_FOUND);
        (void)hear(hash, 700, 256);
    }
    /* with a loud loop in every voice a fainter one is turned away */
    const S_EventSource loud = {.gain = 1.0f, .pitch = 1.0f};
    const S_EventSource faint = {.gain = 0.01f, .pitch = 1.0f};
    for (size_t i = 0; i < COM_SEAT_MAX * S_VOICES_PER_SEAT; i++)
        CHECK(S_EventPlay(11, &loud, nullptr) == MOTECH_OK);
    uint32_t none = 37;
    CHECK(S_EventPlay(11, &faint, &none) == MOTECH_OK && none == 0);
    CHECK(S_MusicEnd() == MOTECH_OK);
    (void)hear(hash, 700, 256);
}

static uint64_t session_fresh(const void *arg) {
    CHECK(S_Open(&HOST) == MOTECH_OK);
    uint64_t hash = DET_SEED;
    play_session(arg, &hash);
    S_Close();
    CHECK(!pull);
    return hash;
}

static void check_sessions(void) {
    const Session base = {.listener_x = 0, .rounds = 8}, moved = {.listener_x = 400, .rounds = 8};
    const uint64_t first = det_poisoned(session_fresh, &base);
    CHECK(det_poisoned(session_fresh, &moved) != first);
    /* shutdown and reinit: after another session, the next life draws the same pitches and hands
     * out the same handles */
    CHECK(session_fresh(&base) == first);
}

static void check_ring(void) {
    S_CommandRing ring;
    CHECK(S_CommandRingInit(&ring, 5) == MOTECH_OK);
    uint32_t pushed = 0, popped = 0;
    for (int burst = 0; burst < 50; burst++) {
        S_Command command = {.kind = pushed};
        while (S_CommandRingPush(&ring, &command) == MOTECH_OK)
            command.kind = ++pushed;
        for (int i = 0; i < 1 + burst % 8; i++) {
            CHECK(S_CommandRingPop(&ring, &command) == MOTECH_OK && command.kind == popped);
            popped++;
        }
    }
    S_Command command;
    while (S_CommandRingPop(&ring, &command) == MOTECH_OK) {
        CHECK(command.kind == popped);
        popped++;
    }
    CHECK(popped == pushed);
    S_CommandRingFree(&ring);
}

/** A burst past the ring is refused whole: no slot and no id is lost to it. */
static void check_full_ring(void) {
    CHECK(S_Open(&HOST) == MOTECH_OK);
    const int voice = S_PlayFile("a.wav", MOTECH_AUDIO_SFX, 0.5f, 0.0f, true);
    CHECK(voice == 1);
    for (size_t i = 1; i < COM_SEAT_MAX * S_VOICES_PER_SEAT * S_MIXER_RING_PER_VOICE; i++)
        CHECK(S_VoiceGain(voice, (float)(i % 100) / 100.0f) == MOTECH_OK);
    CHECK(S_VoiceGain(voice, 1.0f) == MOTECH_ERR_FULL);
    CHECK(S_PlayFile("b.wav", MOTECH_AUDIO_SFX, 0.5f, 0.0f, true) == MOTECH_ERR_FULL);
    CHECK(S_VoiceStop(voice, 0) == MOTECH_ERR_FULL);
    CHECK(S_VoiceActive(voice) && !S_VoiceActive(2));
    uint64_t hash = DET_SEED;
    CHECK(hear(&hash, 256, 256) > 0);
    CHECK(S_PlayFile("b.wav", MOTECH_AUDIO_SFX, 0.5f, 0.0f, true) == 2);
    S_Close();
}

int det_test_events(void) {
    check_ring();
    check_full_ring();
    check_sessions();
    return 0;
}
