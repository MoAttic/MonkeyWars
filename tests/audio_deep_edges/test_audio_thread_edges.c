/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Edge tests of the command ring and the audio plugin: null, zero and extreme sizes, index wrap, a consumer
 * thread, the closed plugin, hostile hosts and arguments, and repeated open and close on the SDL dummy device.
 */
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "audio/s_plugin.h"
#include "audio/s_thread.h"
#include "audio/tests/check.h"
#include "audio/tests/test_bank.h"
#include "motech/status.h"

constexpr uint32_t PASSED = 2000;

/**
 * Checks the sizes a ring takes and every call on a null or released ring.
 */
static void ring_sizes(void)
{
    static const size_t asked[] = {0, 1, 2, 3, 1024, 1025};
    static const size_t given[] = {2, 2, 2, 4, 1024, 2048};
    S_CommandRing ring = {0};
    S_Command c = {.kind = 1};
    for (size_t i = 0; i < sizeof asked / sizeof asked[0]; i++) {
        CHECK(S_CommandRingInit(&ring, asked[i]) == MOTECH_OK);
        CHECK(S_CommandRingCapacity(&ring) == given[i] && S_CommandRingCount(&ring) == 0);
        S_CommandRingFree(&ring);
    }
    /* a size whose bytes overflow is refused and leaves the ring as it was */
    CHECK(S_CommandRingInit(&ring, 2) == MOTECH_OK);
    CHECK(S_CommandRingPush(&ring, &c) == MOTECH_OK);
    CHECK(S_CommandRingInit(&ring, SIZE_MAX) == MOTECH_ERR_INVALID);
    CHECK(S_CommandRingInit(&ring, SIZE_MAX / 2) == MOTECH_ERR_INVALID);
    CHECK(S_CommandRingCapacity(&ring) == 2 && S_CommandRingCount(&ring) == 1);
    CHECK(S_CommandRingPush(&ring, nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_CommandRingPop(&ring, nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_CommandRingCount(&ring) == 1);
    S_CommandRingFree(&ring);
    S_CommandRingFree(&ring);
    S_CommandRingFree(nullptr);
    CHECK(S_CommandRingCapacity(&ring) == 0 && S_CommandRingCount(&ring) == 0);
    CHECK(S_CommandRingPush(&ring, &c) == MOTECH_ERR_INVALID);
    CHECK(S_CommandRingPop(&ring, &c) == MOTECH_ERR_INVALID);
    CHECK(S_CommandRingCapacity(nullptr) == 0 && S_CommandRingCount(nullptr) == 0);
    CHECK(S_CommandRingPush(nullptr, &c) == MOTECH_ERR_INVALID);
    CHECK(S_CommandRingPop(nullptr, &c) == MOTECH_ERR_INVALID);
    for (int i = 0; i < 100; i++) {
        CHECK(S_CommandRingInit(&ring, 4) == MOTECH_OK);
        CHECK(S_CommandRingPush(&ring, &c) == MOTECH_OK);
        S_CommandRingFree(&ring);
    }
}

/**
 * Checks payload bounds, and order and counts while the indices wrap past the largest size.
 */
static void ring_records(void)
{
    S_CommandRing ring;
    CHECK(S_CommandRingInit(&ring, 4) == MOTECH_OK);
    S_Command c = {.kind = UINT32_MAX, .size = (uint32_t)S_COMMAND_PAYLOAD};
    for (size_t i = 0; i < S_COMMAND_PAYLOAD; i++)
        c.payload[i] = (unsigned char)(255 - i);
    S_Command out = {0};
    CHECK(S_CommandRingPush(&ring, &c) == MOTECH_OK);
    CHECK(S_CommandRingPop(&ring, &out) == MOTECH_OK);
    CHECK(out.kind == c.kind && out.size == c.size && memcmp(out.payload, c.payload, sizeof c.payload) == 0);
    c.size = UINT32_MAX;
    CHECK(S_CommandRingPush(&ring, &c) == MOTECH_ERR_INVALID);
    CHECK(S_CommandRingCount(&ring) == 0);
    c.size = 0;

    atomic_store(&ring.head, SIZE_MAX - 1);
    atomic_store(&ring.tail, SIZE_MAX - 1);
    for (uint32_t i = 0; i < 4; i++) {
        c.kind = i;
        CHECK(S_CommandRingPush(&ring, &c) == MOTECH_OK);
    }
    CHECK(S_CommandRingCount(&ring) == 4);
    CHECK(S_CommandRingPush(&ring, &c) == MOTECH_ERR_FULL);
    for (uint32_t i = 0; i < 4; i++)
        CHECK(S_CommandRingPop(&ring, &out) == MOTECH_OK && out.kind == i);
    CHECK(S_CommandRingPop(&ring, &out) == MOTECH_ERR_NOT_FOUND);
    S_CommandRingFree(&ring);
}

/**
 * Pops PASSED records and checks their order.
 *
 * @param data The ring.
 * @return 0 when each record came in order and whole.
 */
static int consume(void *data)
{
    S_CommandRing *ring = data;
    bool bad = false;
    for (uint32_t i = 0; i < PASSED;) {
        S_Command out;
        if (S_CommandRingPop(ring, &out) != MOTECH_OK) {
            SDL_Delay(0); /* yields, so one core serves both ends */
            continue;
        }
        bad = bad || out.kind != i || out.size != 1 || out.payload[0] != (unsigned char)i;
        i++;
    }
    return bad ? 1 : 0;
}

/**
 * Checks that a small ring hands every record from one thread to another.
 */
static void ring_threads(void)
{
    S_CommandRing ring;
    CHECK(S_CommandRingInit(&ring, 8) == MOTECH_OK);
    SDL_Thread *consumer = SDL_CreateThread(consume, "consumer", &ring);
    CHECK(consumer != nullptr);
    for (uint32_t i = 0; i < PASSED;) {
        const S_Command c = {.kind = i, .size = 1, .payload = {(unsigned char)i}};
        if (S_CommandRingPush(&ring, &c) == MOTECH_OK)
            i++;
        else
            SDL_Delay(0);
    }
    int bad = 1;
    SDL_WaitThread(consumer, &bad);
    CHECK(bad == 0 && S_CommandRingCount(&ring) == 0);
    S_CommandRingFree(&ring);
}

/**
 * Checks what every plugin call answers while the plugin is closed.
 */
static void closed_plugin(void)
{
    for (int i = 0; i < 3; i++)
        S_Close();
    CHECK(S_PlayFile("audio/a.wav", 1.0f, 0.0f, false) == MOTECH_ERR_CONTRACT);
    CHECK(S_PlayFile(nullptr, NAN, NAN, true) == MOTECH_ERR_CONTRACT);
    CHECK(S_PlayFileLoop(nullptr, 1.0f, 0.0f, UINT32_MAX, 0) == MOTECH_ERR_CONTRACT);
    CHECK(S_VoiceStop(0) == MOTECH_ERR_CONTRACT);
    CHECK(S_VoiceGain(-1, INFINITY) == MOTECH_ERR_CONTRACT);
    CHECK(S_VoicePan(1, NAN) == MOTECH_ERR_CONTRACT);
    CHECK(S_VoicePitch(1, 0.0f) == MOTECH_ERR_CONTRACT);
    CHECK(!S_VoiceActive(1));
    CHECK(S_MusicPlay(nullptr, 1.0f, true, UINT32_MAX) == MOTECH_ERR_CONTRACT);
    CHECK(S_MusicStop() == MOTECH_ERR_CONTRACT && S_MusicStop() == MOTECH_ERR_CONTRACT);
    CHECK(S_CacheFlush() == MOTECH_ERR_CONTRACT);
    S_OutSdlConfig config;
    CHECK(!S_OutputGet(&config));
    char error[64] = "";
    CHECK(S_OutputReconfigure(nullptr, error, sizeof error) == MOTECH_ERR_CONTRACT && error[0]);
    CHECK(S_OutputReconfigure(nullptr, nullptr, 0) == MOTECH_ERR_CONTRACT);

    const MoTechPluginInfo info = S_Plugin();
    CHECK(info.kind == MOTECH_PLUGIN_AUDIO && info.api == S_AudioApi() && info.api_size == sizeof(MoTechAudioApi));
    const MoTechAudioApi *api = S_AudioApi();
    int16_t out[2] = {0};
    CHECK(api->mix_frames(api->self, out, 1) == MOTECH_ERR_CONTRACT);
    CHECK(api->mix_frames(nullptr, nullptr, SIZE_MAX) == MOTECH_ERR_CONTRACT);
    CHECK(api->play_pcm(api->self, nullptr) == MOTECH_ERR_CONTRACT);
    CHECK(api->stop_voice(api->self, 1) == MOTECH_ERR_CONTRACT);
    CHECK(api->set_gain(nullptr, 1, 1.0f) == MOTECH_ERR_CONTRACT);
}

static MoTechCvarRegistry *cvars; /* the registry of the fake host */
static int command_status;        /* what cmd_register answers */

/**
 * Drops a log line.
 *
 * @param host The host.
 * @param level The severity.
 * @param message The line.
 */
static void host_log(const MoTechHost *host, int level, const char *message)
{
    (void)host;
    (void)level;
    (void)message;
}

/**
 * Registers a cvar in the test registry.
 *
 * @param host The host.
 * @param name The name.
 * @param def The default.
 * @param flags The flags.
 * @return The cvar.
 */
static const MoTechCvar *host_cvar(const MoTechHost *host, const char *name, const char *def, uint32_t flags)
{
    (void)host;
    return motech_cvar_register(cvars, name, def, flags);
}

/**
 * Refuses every cvar.
 *
 * @param host The host.
 * @param name The name.
 * @param def The default.
 * @param flags The flags.
 * @return Null.
 */
static const MoTechCvar *host_no_cvar(const MoTechHost *host, const char *name, const char *def, uint32_t flags)
{
    (void)host;
    (void)name;
    (void)def;
    (void)flags;
    return nullptr;
}

/**
 * Takes or refuses a command.
 *
 * @param host The host.
 * @param name The name.
 * @param fn The handler.
 * @param user The context.
 * @param help The help line.
 * @return command_status.
 */
static int host_command(const MoTechHost *host, const char *name, MoTechCmdFn fn, void *user, const char *help)
{
    (void)host;
    (void)name;
    (void)fn;
    (void)user;
    (void)help;
    return command_status;
}

/**
 * Serves the music bank, its samples, a song, short sounds under audio/n and a damaged file.
 *
 * @param host The host.
 * @param path The pack path.
 * @param data Receives a copy.
 * @param size Receives its length.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND.
 */
static int host_read(const MoTechHost *host, const char *path, void **data, size_t *size)
{
    static const uint8_t song[] = {'M', 'T', 'h', 'd', 0, 0,  0,    6,    0,  0,   0,    1,    0,    96, 'M',  'T',  'r',
                                   'k', 0,   0,   0,   12, 0x00, 0x90, 60, 100, 0x60, 0x80, 60, 0,  0x00, 0xff, 0x2f, 0};
    static const uint8_t head[44] = {'R', 'I', 'F', 'F', 0, 0, 0, 0,    'W',  'A', 'V', 'E',  'f',  'm', 't', ' ',
                                     16,  0,   0,   0,   1, 0, 1, 0,    0x22, 0x56, 0,  0,    0x44, 0xac, 0, 0,
                                     2,   0,   16,  0,   'd', 'a', 't', 'a'};
    (void)host;
    uint8_t bank[TEST_BANK_FILE_BYTES];
    bank_file(bank);
    const uint8_t *source = nullptr;
    size_t length = 0;
    const bool sample = strncmp(path, "audio/sfx/", 10) == 0;
    if (strcmp(path, "data/music/bank.bin") == 0) {
        source = bank;
        length = sizeof bank;
    } else if (strcmp(path, "music/a.mid") == 0) {
        source = song;
        length = sizeof song;
    } else if (strcmp(path, "audio/bad.wav") == 0) {
        source = song;
        length = 3;
    } else if (sample || strncmp(path, "audio/n", 7) == 0) {
        length = sizeof head + 2 * (sample ? TEST_BANK_SAMPLE_FRAMES : 8);
    } else {
        return MOTECH_ERR_NOT_FOUND;
    }
    uint8_t *copy = calloc(1, length);
    CHECK(copy != nullptr);
    if (source) {
        memcpy(copy, source, length);
    } else {
        memcpy(copy, head, sizeof head);
        bank_put32(copy + 40, (uint32_t)(length - sizeof head));
        bank_put32(copy + 4, (uint32_t)(length - 8));
    }
    *data = copy;
    *size = length;
    return MOTECH_OK;
}

/**
 * Frees what host_read served.
 *
 * @param host The host.
 * @param data The copy.
 */
static void host_free(const MoTechHost *host, void *data)
{
    (void)host;
    free(data);
}

static const MoTechHost good_host = {.log = host_log,
                                     .cvar_register = host_cvar,
                                     .cmd_register = host_command,
                                     .pack_read = host_read,
                                     .pack_free = host_free};

/**
 * Checks that a host with a missing or refusing service leaves the plugin closed.
 */
static void hostile_hosts(void)
{
    CHECK(S_Open(nullptr) == MOTECH_ERR_INVALID);
    MoTechHost host[5] = {good_host, good_host, good_host, good_host, good_host};
    host[0].log = nullptr;
    host[1].cvar_register = nullptr;
    host[2].cmd_register = nullptr;
    host[3].pack_read = nullptr;
    host[4].pack_free = nullptr;
    for (size_t i = 0; i < sizeof host / sizeof host[0]; i++)
        CHECK(S_Open(&host[i]) == MOTECH_ERR_CONTRACT);
    static MoTechHost refusing;
    refusing = good_host;
    refusing.cvar_register = host_no_cvar;
    CHECK(S_Open(&refusing) == MOTECH_ERR_CONTRACT);
    command_status = MOTECH_ERR_FULL;
    CHECK(S_Open(&good_host) == MOTECH_ERR_FULL);
    command_status = MOTECH_OK;
    CHECK(S_VoiceStop(1) == MOTECH_ERR_CONTRACT);
}

/**
 * Checks hostile arguments on an open plugin.
 */
static void hostile_arguments(void)
{
    CHECK(S_Open(&good_host) == MOTECH_ERR_EXISTS);
    CHECK(S_PlayFile(nullptr, 1.0f, 0.0f, false) == MOTECH_ERR_INVALID);
    CHECK(S_PlayFile("", 1.0f, 0.0f, false) == MOTECH_ERR_INVALID);
    CHECK(S_PlayFile("audio/missing.wav", 1.0f, 0.0f, false) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_PlayFile("audio/bad.wav", 1.0f, 0.0f, false) < 0);
    char path[200];
    memset(path, 'a', sizeof path - 1);
    path[sizeof path - 1] = '\0';
    CHECK(S_PlayFile(path, 1.0f, 0.0f, false) == MOTECH_ERR_INVALID);
    CHECK(S_PlayFile("audio/n", NAN, 0.0f, false) == MOTECH_ERR_INVALID);
    CHECK(S_PlayFile("audio/n", 1.0f, INFINITY, false) == MOTECH_ERR_INVALID);
    CHECK(S_PlayFileLoop("audio/n", 1.0f, 0.0f, 4, 4) == MOTECH_ERR_INVALID);
    CHECK(S_PlayFileLoop("audio/n", 1.0f, 0.0f, 0, 9) == MOTECH_ERR_INVALID);
    CHECK(S_PlayFileLoop("", 1.0f, 0.0f, 0, 1) == MOTECH_ERR_INVALID);

    const int voice = S_PlayFileLoop("audio/n", FLT_MAX, -FLT_MAX, 0, 8);
    CHECK(voice > 0 && S_VoiceActive(voice));
    CHECK(S_VoiceGain(voice, NAN) == MOTECH_ERR_INVALID);
    CHECK(S_VoicePan(voice, -INFINITY) == MOTECH_ERR_INVALID);
    CHECK(S_VoicePitch(voice, 0.0f) == MOTECH_ERR_INVALID);
    CHECK(S_VoicePitch(voice, -1.0f) == MOTECH_ERR_INVALID);
    CHECK(S_VoicePitch(voice, NAN) == MOTECH_ERR_INVALID);
    CHECK(S_VoicePitch(voice, FLT_MAX) == MOTECH_OK);
    CHECK(S_VoicePitch(voice, FLT_TRUE_MIN) == MOTECH_OK);
    CHECK(S_VoiceGain(voice, -5.0f) == MOTECH_OK);
    CHECK(S_VoiceStop(voice) == MOTECH_OK);
    static const int stale[] = {0, -1, 1000000};
    for (size_t i = 0; i < sizeof stale / sizeof stale[0]; i++) {
        CHECK(!S_VoiceActive(stale[i]));
        CHECK(S_VoiceStop(stale[i]) == MOTECH_ERR_NOT_FOUND);
    }

    CHECK(S_MusicPlay(nullptr, 1.0f, false, 0) == MOTECH_ERR_INVALID);
    CHECK(S_MusicPlay("", 1.0f, false, 0) == MOTECH_ERR_INVALID);
    CHECK(S_MusicPlay("music/missing.mid", 1.0f, false, 0) == MOTECH_ERR_NOT_FOUND);
    CHECK(S_MusicPlay("audio/bad.wav", 1.0f, false, 0) == MOTECH_ERR_FORMAT);
    CHECK(S_MusicPlay("music/a.mid", NAN, false, 0) == MOTECH_ERR_INVALID);
    for (int i = 0; i < 20; i++) {
        CHECK(S_MusicPlay("music/a.mid", 1.0f, i % 2 == 0, i % 3 ? UINT32_MAX : 0) == MOTECH_OK);
        CHECK(S_MusicStop() == MOTECH_OK);
        CHECK(S_MusicStop() == MOTECH_OK);
    }

    S_OutSdlConfig now;
    CHECK(S_OutputGet(&now) && strcmp(now.device, "auto") == 0);
    char error[320] = "";
    CHECK(S_OutputReconfigure(&now, error, sizeof error) == MOTECH_OK);
    CHECK(S_OutputReconfigure(nullptr, error, sizeof error) == MOTECH_ERR_INVALID && error[0]);
    S_OutSdlConfig bad = {.device = nullptr, .channels = 0, .spatial = S_OUT_SPATIAL_OFF};
    CHECK(S_OutputReconfigure(&bad, error, sizeof error) == MOTECH_ERR_INVALID);
    bad.device = path;
    CHECK(S_OutputReconfigure(&bad, error, sizeof error) == MOTECH_ERR_INVALID);
    bad.device = "No Such Device";
    CHECK(S_OutputReconfigure(&bad, error, sizeof error) == MOTECH_ERR_IO && error[0]);
    CHECK(S_OutputGet(&now) && strcmp(now.device, "auto") == 0 && now.channels == 0);
}

/**
 * Checks the two limits of the sound cache: its slots, and the flushed sounds a playing voice may still read.
 */
static void cache_limits(void)
{
    CHECK(S_PlayFileLoop("audio/n-held", 0.5f, 0.0f, 0, 8) > 0);
    char path[32];
    for (int i = 1; i < 256; i++) {
        (void)snprintf(path, sizeof path, "audio/n%d", i);
        const int rc = S_PlayFile(path, 0.0f, 0.0f, false);
        CHECK(rc > 0 || rc == MOTECH_ERR_FULL);
    }
    CHECK(S_PlayFile("audio/n-over", 0.0f, 0.0f, false) == MOTECH_ERR_FULL);
    CHECK(S_CacheFlush() == MOTECH_OK);
    const int after = S_PlayFile("audio/n-over", 0.0f, 0.0f, false);
    CHECK(after > 0 || after == MOTECH_ERR_FULL);
    CHECK(S_CacheFlush() == MOTECH_ERR_FULL);
}

/**
 * Runs the ring and plugin edge checks.
 *
 * @return 0 when every check passes.
 */
int main(void)
{
    ring_sizes();
    ring_records();
    ring_threads();
    closed_plugin();
    S_MidiBankFree(bank_make()); /* the bank the fake host serves loads */

    (void)SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
    /* a close waits for the device thread, which sleeps one buffer at a time */
    (void)SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "64");
    cvars = motech_cvar_registry_create();
    CHECK(cvars != nullptr);
    hostile_hosts();
    CHECK(S_Open(&good_host) == MOTECH_OK);
    hostile_arguments();
    cache_limits();
    S_Close();
    S_Close();
    for (int i = 0; i < 2; i++) {
        CHECK(S_Open(&good_host) == MOTECH_OK);
        CHECK(S_CacheFlush() == MOTECH_OK && S_CacheFlush() == MOTECH_OK);
        S_Close();
        CHECK(!S_VoiceActive(1) && S_CacheFlush() == MOTECH_ERR_CONTRACT);
    }
    motech_cvar_registry_destroy(cvars);
    SDL_Quit();
    return 0;
}
