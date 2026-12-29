/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "edge_host.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "motech/cvar.h"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../test_text.h"
#include "test_bank.h"
#pragma GCC diagnostic pop

constexpr size_t ASSETS = 320;
constexpr size_t CVARS = 4;

typedef struct Asset {
    char path[160];
    uint8_t *data;
    size_t size;
} Asset;

EdgeHost edge;
static Asset assets[ASSETS];
static MoTechCvar cvars[CVARS];
static size_t cvar_count;
static MoTechCvarRegistry *registry;
static MoTechConsole *console;

static Asset *find(const char *path) {
    for (size_t i = 0; i < ASSETS; i++)
        if (assets[i].data && strcmp(assets[i].path, path) == 0)
            return &assets[i];
    return nullptr;
}

void edge_drop(const char *path) {
    Asset *a = find(path);
    if (a) {
        free(a->data);
        *a = (Asset){0};
    }
}

void edge_put(const char *path, const void *data, size_t size) {
    edge_drop(path);
    for (size_t i = 0; i < ASSETS; i++) {
        if (assets[i].data)
            continue;
        CHECK(strlen(path) < sizeof assets[i].path);
        Test_Text(assets[i].path, sizeof assets[i].path, "%s", path);
        assets[i].data = malloc(size ? size : 1);
        CHECK(assets[i].data);
        memcpy(assets[i].data, data, size);
        assets[i].size = size;
        return;
    }
    CHECK(!"the fake pack is full");
}

static void put16(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8u);
}

void edge_put_wav(const char *path, size_t frames, int16_t value) {
    const size_t size = 44 + 2 * frames;
    uint8_t *wav = calloc(1, size);
    CHECK(wav);
    static const uint8_t riff[4] = {'R', 'I', 'F', 'F'};
    static const uint8_t wave_fmt[8] = {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '};
    static const uint8_t data_tag[4] = {'d', 'a', 't', 'a'};
    memcpy(wav, riff, sizeof riff);
    bank_put32(wav + 4, (uint32_t)(size - 8));
    memcpy(wav + 8, wave_fmt, sizeof wave_fmt);
    bank_put32(wav + 16, 16);
    put16(wav + 20, 1);
    put16(wav + 22, 1);
    bank_put32(wav + 24, TEST_BANK_RATE);
    bank_put32(wav + 28, TEST_BANK_RATE * 2);
    put16(wav + 32, 2);
    put16(wav + 34, 16);
    memcpy(wav + 36, data_tag, sizeof data_tag);
    bank_put32(wav + 40, (uint32_t)(2 * frames));
    for (size_t i = 0; i < frames; i++)
        put16(wav + 44 + 2 * i, (uint16_t)value);
    edge_put(path, wav, size);
    free(wav);
}

void edge_put_music(void) {
    /* format 0, division 96, one held note of two seconds then the end of the track */
    static const uint8_t song[] = {
        'M',  'T',  'h',  'd', 0,   0,    0,    6,    0,    0,    0,    1,    0,    96,
        'M',  'T',  'r',  'k', 0,   0,    0,    20,   0x00, 0xff, 0x51, 0x03, 0x07, 0xa1,
        0x20, 0x00, 0x90, 60,  100, 0x83, 0x00, 0x80, 60,   0,    0x00, 0xff, 0x2f, 0x00,
    };
    uint8_t bank[TEST_BANK_FILE_BYTES];
    bank_file(bank);
    edge_put("data/music/bank.bin", bank, sizeof bank);
    for (int16_t id = 7; id <= 9; id++) {
        char path[64];
        Test_Text(path, sizeof path, "audio/sfx/%08x.wav", (unsigned)id);
        edge_put_wav(path, TEST_BANK_SAMPLE_FRAMES, (int16_t)(1000 * id));
    }
    edge_put("music/a.mid", song, sizeof song);
    edge_put("music/b.mid", song, sizeof song);
}

void edge_put_tracks(void) {
    static const char table[] =
        "{\"cues\":[],\"tracks\":["
        "{\"id\":1,\"path\":\"music/a.mid\",\"gain\":1,\"loop\":true,\"fade_ms\":20},"
        "{\"id\":2,\"path\":\"music/b.mid\",\"gain\":1,\"loop\":false,\"fade_ms\":20}]}";
    edge_put("data/audio/cues.json", table, sizeof table - 1);
}

static void host_log(const MoTechHost *host, int level, const char *message) {
    (void)host;
    if (level == MOTECH_LOG_ERROR) {
        edge.errors++;
        Test_Text(edge.last_error, sizeof edge.last_error, "%s", message);
    }
}

MoTechCvar *edge_cvar(const char *name) {
    for (size_t i = 0; i < cvar_count; i++)
        if (strcmp(cvars[i].name, name) == 0)
            return &cvars[i];
    return nullptr;
}

static const MoTechCvar *host_cvar(const MoTechHost *host, const char *name, const char *def,
                                   uint32_t flags) {
    (void)host;
    if (edge.no_cvar && strcmp(edge.no_cvar, name) == 0)
        return nullptr;
    MoTechCvar *cvar = edge_cvar(name);
    if (cvar)
        return cvar;
    CHECK(cvar_count < CVARS);
    cvar = &cvars[cvar_count++];
    *cvar = (MoTechCvar){
        .name = name, .string = def, .reset = def, .value = strtof(def, nullptr), .flags = flags};
    return cvar;
}

static int host_command(const MoTechHost *host, const char *name, MoTechCmdFn fn, void *user,
                        const char *help) {
    (void)host;
    if (edge.no_command && strcmp(edge.no_command, name) == 0)
        return MOTECH_ERR_NOMEM;
    return motech_console_register(console, name, fn, user, help);
}

static int host_read(const MoTechHost *host, const char *path, void **data, size_t *size) {
    (void)host;
    edge.reads++;
    const Asset *a = find(path);
    if (!a)
        return MOTECH_ERR_NOT_FOUND;
    void *copy = malloc(a->size ? a->size : 1);
    CHECK(copy);
    memcpy(copy, a->data, a->size);
    edge.outstanding++;
    *data = copy;
    *size = a->size;
    return MOTECH_OK;
}

static void host_free(const MoTechHost *host, void *data) {
    (void)host;
    CHECK(edge.outstanding > 0);
    edge.outstanding--;
    free(data);
}

static void printed(void *user, const char *text) {
    (void)user;
    edge.prints++;
    Test_Text(edge.printed, sizeof edge.printed, "%s", text);
}

const MoTechHost *edge_host(void) {
    static const MoTechHost host = {.log = host_log,
                                    .cvar_register = host_cvar,
                                    .cmd_register = host_command,
                                    .pack_read = host_read,
                                    .pack_free = host_free};
    return &host;
}

MoTechConsole *edge_console(void) {
    return console;
}

void edge_free(void) {
    for (size_t i = 0; i < ASSETS; i++) {
        free(assets[i].data);
        assets[i] = (Asset){0};
    }
    motech_console_destroy(console);
    motech_cvar_registry_destroy(registry);
    console = nullptr;
    registry = nullptr;
}

void edge_reset(void) {
    edge_free();
    edge = (EdgeHost){0};
    cvar_count = 0;
    registry = motech_cvar_registry_create();
    CHECK(registry);
    console = motech_console_create(registry);
    CHECK(console);
    motech_console_set_output(console, printed, nullptr);
}

void edge_set_wav_rate(const char *path, uint32_t rate) {
    const MoTechHost *host = edge_host();
    void *data = nullptr;
    size_t size = 0;
    CHECK(host->pack_read(host, path, &data, &size) == MOTECH_OK && size >= 44);
    bank_put32((uint8_t *)data + 24, rate);
    bank_put32((uint8_t *)data + 28, rate * 2);
    edge_put(path, data, size);
    host->pack_free(host, data);
}
