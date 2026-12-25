/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the numbered music tracks over the open plugin: asking again for the track that plays loads and
 * starts nothing, and only a different or ended track starts a song.
 */
#include <SDL3/SDL_stdinc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio/s_events.h"
#include "audio/s_plugin.h"
#include "check.h"
#include "motech/cvar.h"
#include "motech/status.h"
#include "test_bank.h"

/* Format 0, division 96, a held C4 for two seconds then the end of track. */
static const uint8_t SONG[] = {
    'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96,
    'M', 'T', 'r', 'k', 0, 0, 0, 20,
    0x00, 0xff, 0x51, 0x03, 0x07, 0xa1, 0x20,
    0x00, 0x90, 60, 100,
    0x81, 0x40, 0x80, 60, 0,
    0x00, 0xff, 0x2f, 0x00,
};

static const char TABLE[] =
    "{\"cues\":[],\"tracks\":["
    "{\"id\":52,\"path\":\"audio/music/0052.mid\",\"gain\":1,\"loop\":true,\"fade_ms\":100},"
    "{\"id\":56,\"path\":\"audio/music/0056.mid\",\"gain\":1,\"loop\":false,\"fade_ms\":100}]}";

static constexpr size_t WAV_HEAD = 44;

static MoTechCvarRegistry *cvars;
static int menu_songs;    /* reads of the menu song, one for each start */
static int results_songs; /* reads of the results song */

static void quiet_log(const MoTechHost *host, int level, const char *message)
{
    (void)host;
    (void)level;
    (void)message;
}

static const MoTechCvar *take_cvar(const MoTechHost *host, const char *name, const char *def, uint32_t flags)
{
    (void)host;
    return motech_cvar_register(cvars, name, def, flags);
}

static int take_command(const MoTechHost *host, const char *name, MoTechCmdFn fn, void *user, const char *help)
{
    (void)host;
    (void)name;
    (void)fn;
    (void)user;
    (void)help;
    return MOTECH_OK;
}

/**
 * Builds the WAV of one bank sample.
 *
 * @param id The sample id.
 * @param data Receives the file.
 * @param size Receives its length.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int wav_of(uint32_t id, void **data, size_t *size)
{
    int16_t *pcm = nullptr;
    size_t frames = 0;
    uint32_t rate = 0;
    const int rc = bank_load(nullptr, id, &pcm, &frames, &rate);
    if (rc != MOTECH_OK)
        return rc;
    const size_t bytes = frames * sizeof *pcm;
    uint8_t *wav = calloc(1, WAV_HEAD + bytes);
    CHECK(wav != nullptr);
    static const uint8_t riff[4] = {'R', 'I', 'F', 'F'};
    static const uint8_t wave_fmt[8] = {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '};
    static const uint8_t data_tag[4] = {'d', 'a', 't', 'a'};
    memcpy(wav, riff, sizeof riff);
    bank_put32(wav + 4, (uint32_t)(WAV_HEAD - 8 + bytes));
    memcpy(wav + 8, wave_fmt, sizeof wave_fmt);
    bank_put32(wav + 16, 16);
    wav[20] = 1; /* PCM */
    wav[22] = 1; /* mono */
    bank_put32(wav + 24, rate);
    bank_put32(wav + 28, rate * 2);
    wav[32] = 2;
    wav[34] = 16;
    memcpy(wav + 36, data_tag, sizeof data_tag);
    bank_put32(wav + 40, (uint32_t)bytes);
    for (size_t i = 0; i < frames; i++) {
        wav[WAV_HEAD + 2 * i] = (uint8_t)(uint16_t)pcm[i];
        wav[WAV_HEAD + 2 * i + 1] = (uint8_t)((uint16_t)pcm[i] >> 8u);
    }
    free(pcm);
    *data = wav;
    *size = WAV_HEAD + bytes;
    return MOTECH_OK;
}

static int copy_of(const void *from, size_t bytes, void **data, size_t *size)
{
    *data = malloc(bytes);
    CHECK(*data != nullptr);
    memcpy(*data, from, bytes);
    *size = bytes;
    return MOTECH_OK;
}

static int read_pack(const MoTechHost *host, const char *path, void **data, size_t *size)
{
    (void)host;
    if (strcmp(path, "data/audio/cues.json") == 0)
        return copy_of(TABLE, sizeof TABLE - 1, data, size);
    if (strcmp(path, "data/music/bank.bin") == 0) {
        uint8_t bank[TEST_BANK_FILE_BYTES];
        bank_file(bank);
        return copy_of(bank, sizeof bank, data, size);
    }
    const bool menu = strcmp(path, "audio/music/0052.mid") == 0;
    if (menu || strcmp(path, "audio/music/0056.mid") == 0) {
        menu_songs += menu;
        results_songs += !menu;
        return copy_of(SONG, sizeof SONG, data, size);
    }
    static const char samples[] = "audio/sfx/";
    if (strncmp(path, samples, sizeof samples - 1) != 0)
        return MOTECH_ERR_NOT_FOUND;
    char *end = nullptr;
    const unsigned long id = strtoul(path + sizeof samples - 1, &end, 16);
    return strcmp(end, ".wav") == 0 ? wav_of((uint32_t)id, data, size) : MOTECH_ERR_NOT_FOUND;
}

static void free_pack(const MoTechHost *host, void *data)
{
    (void)host;
    free(data);
}

int main(void)
{
    static const MoTechHost host = {.log = quiet_log,
                                    .cvar_register = take_cvar,
                                    .cmd_register = take_command,
                                    .pack_read = read_pack,
                                    .pack_free = free_pack};
    (void)SDL_setenv_unsafe("SDL_AUDIODRIVER", "dummy", 1);
    cvars = motech_cvar_registry_create();
    CHECK(cvars != nullptr);
    CHECK(S_Open(&host) == MOTECH_OK);

    CHECK(S_MusicTrack(52, 1.0f, true) == MOTECH_OK);
    CHECK(menu_songs == 1);
    /* the title, the menu, the options and the pause exit all ask for the menu track */
    for (int i = 0; i < 4; i++)
        CHECK(S_MusicTrack(52, 1.0f, i % 2 == 0) == MOTECH_OK);
    CHECK(S_MusicTrack(52, 0.5f, true) == MOTECH_OK);
    CHECK(menu_songs == 1 && results_songs == 0);

    CHECK(S_MusicTrack(56, 1.0f, false) == MOTECH_OK);
    CHECK(S_MusicTrack(56, 1.0f, false) == MOTECH_OK);
    CHECK(menu_songs == 1 && results_songs == 1);
    CHECK(S_MusicTrack(52, 1.0f, true) == MOTECH_OK);
    CHECK(menu_songs == 2);

    /* an ended track starts afresh, once */
    CHECK(S_MusicEnd() == MOTECH_OK);
    CHECK(S_MusicTrack(52, 1.0f, true) == MOTECH_OK);
    CHECK(S_MusicTrack(52, 1.0f, true) == MOTECH_OK);
    CHECK(menu_songs == 3);

    S_Close();
    motech_cvar_registry_destroy(cvars);
    return 0;
}
