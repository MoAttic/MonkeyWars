/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The plugin lifecycle: refused opens, double open and close, the closed plugin, live
 * reconfiguration with refusals and repeated cycles. Every path ends with no device, no pack buffer
 * and, under LeakSanitizer, no allocation. */
#include <string.h>

#include "audio/s_events.h"
#include "audio/s_plugin.h"
#include "check.h"
#include "edge_host.h"
#include "fake_out.h"
#include "motech/status.h"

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

static void check_closed(void) {
    const MoTechAudioApi *api = S_AudioApi();
    int16_t block[8] = {0};
    char error[128] = "";
    S_OutSdlConfig config = {.device = "auto"};
    const MoTechPlayDesc desc = {0};
    CHECK(api->play_pcm(api->self, &desc) == MOTECH_ERR_CONTRACT);
    CHECK(api->stop_voice(api->self, 1) == MOTECH_ERR_CONTRACT);
    CHECK(api->set_gain(api->self, 1, 1.0f) == MOTECH_ERR_CONTRACT);
    CHECK(api->mix_frames(api->self, block, 4) == MOTECH_ERR_CONTRACT);
    CHECK(api->play_pcm(nullptr, &desc) == MOTECH_ERR_CONTRACT);
    CHECK(api->mix_frames(nullptr, block, 4) == MOTECH_ERR_CONTRACT);
    CHECK(S_PlayFile("audio/a.wav", 1.0f, 0.0f, false) == MOTECH_ERR_CONTRACT);
    CHECK(S_PlayFileLoop("audio/a.wav", 1.0f, 0.0f, 0, 4) == MOTECH_ERR_CONTRACT);
    CHECK(S_VoiceStop(1) == MOTECH_ERR_CONTRACT);
    CHECK(S_VoiceGain(1, 1.0f) == MOTECH_ERR_CONTRACT);
    CHECK(S_VoicePan(1, 0.0f) == MOTECH_ERR_CONTRACT);
    CHECK(S_VoicePitch(1, 1.0f) == MOTECH_ERR_CONTRACT);
    CHECK(!S_VoiceActive(1));
    CHECK(S_EffectMix(0.5f) == MOTECH_ERR_CONTRACT);
    CHECK(S_MusicPlay("music/a.mid", 1.0f, false, 0) == MOTECH_ERR_CONTRACT);
    CHECK(S_MusicStop() == MOTECH_ERR_CONTRACT);
    CHECK(S_MusicFade(1.0f, 0) == MOTECH_ERR_CONTRACT);
    CHECK(S_CacheFlush() == MOTECH_ERR_CONTRACT);
    CHECK(!S_OutputGet(&config));
    CHECK(S_OutputReconfigure(&config, error, sizeof error) == MOTECH_ERR_CONTRACT);
    CHECK(strcmp(error, "the audio plugin is not open") == 0);
}

static void check_descriptor(void) {
    const MoTechPluginInfo info = S_Plugin();
    CHECK(info.kind == MOTECH_PLUGIN_AUDIO && info.api == S_AudioApi() &&
          info.api_size == sizeof(MoTechAudioApi));
    CHECK(strcmp(info.name, "monkeywars.audio") == 0);
    CHECK(motech_table_check(&info.table, sizeof info) == MOTECH_OK);
    CHECK(motech_audio_api_complete(S_AudioApi()));
}

/** A refused open leaves the plugin closed, with no device left. */
static void refused(const MoTechHost *host, int status) {
    CHECK(S_Open(host) == status);
    CHECK(fake_out.live == 0);
    check_closed();
}

static void check_refused_opens(void) {
    edge_reset();
    refused(nullptr, MOTECH_ERR_INVALID);
    for (int member = 0; member < 5; member++) {
        MoTechHost host = *edge_host();
        if (member == 0)
            host.log = nullptr;
        else if (member == 1)
            host.cvar_register = nullptr;
        else if (member == 2)
            host.cmd_register = nullptr;
        else if (member == 3)
            host.pack_read = nullptr;
        else
            host.pack_free = nullptr;
        refused(&host, MOTECH_ERR_CONTRACT);
    }
    static const char *const cvars[] = {MOTECH_CVAR_S_VOLUME, MOTECH_CVAR_S_MUSICVOLUME};
    for (size_t i = 0; i < 2; i++) {
        edge_reset();
        edge.no_cvar = cvars[i];
        refused(edge_host(), MOTECH_ERR_CONTRACT);
    }

    edge_reset();
    calloc_countdown = 1; /* the mixer */
    refused(edge_host(), MOTECH_ERR_NOMEM);
    CHECK(calloc_countdown == 0);

    edge_reset();
    fake_out = (FakeOut){.refuse = 1, .error = "no card"};
    refused(edge_host(), MOTECH_ERR_IO);
    CHECK(strcmp(edge.last_error, "audio: playback device failed: no card") == 0);

    static const char *const commands[] = {"music", "stopmusic", "playsound"};
    for (size_t i = 0; i < 3; i++) {
        edge_reset();
        edge.no_command = commands[i];
        refused(edge_host(), MOTECH_ERR_NOMEM);
    }
}

static void check_open_close(void) {
    edge_reset();
    fake_out = (FakeOut){0};
    for (int cycle = 0; cycle < 8; cycle++) {
        if (cycle)
            edge_reset();
        CHECK(S_Open(edge_host()) == MOTECH_OK);
        CHECK(fake_out.live == 1 && fake_out.rate == 22050 && strcmp(fake_out.device, "auto") == 0);
        CHECK(fake_out.channels == 0 && fake_out.spatial == S_OUT_SPATIAL_OFF);
        CHECK(S_Open(edge_host()) == MOTECH_ERR_EXISTS);
        CHECK(fake_out.live == 1);
        S_Close();
        S_Close();
        CHECK(fake_out.live == 0);
        check_closed();
    }
    CHECK(fake_out.opens == 8 && fake_out.closes == 8);

    /* the commands stay on the console after a close, so a second open on the same console is
     * refused whole */
    edge_reset();
    CHECK(S_Open(edge_host()) == MOTECH_OK);
    S_Close();
    refused(edge_host(), MOTECH_ERR_EXISTS);
}

static void check_reconfigure(void) {
    edge_reset();
    fake_out = (FakeOut){0};
    CHECK(S_Open(edge_host()) == MOTECH_OK);
    char error[256] = "";
    S_OutSdlConfig now = {0};
    CHECK(S_OutputGet(&now) && strcmp(now.device, "auto") == 0 && now.channels == 0 &&
          now.spatial == 0);

    CHECK(S_OutputReconfigure(nullptr, error, sizeof error) == MOTECH_ERR_INVALID);
    CHECK(strcmp(error, "the audio output request is not valid") == 0);
    const S_OutSdlConfig nameless = {0};
    CHECK(S_OutputReconfigure(&nameless, error, sizeof error) == MOTECH_ERR_INVALID);
    char name[140];
    memset(name, 'n', sizeof name);
    name[128] = '\0';
    const S_OutSdlConfig long_name = {.device = name};
    CHECK(S_OutputReconfigure(&long_name, error, sizeof error) == MOTECH_ERR_INVALID);
    CHECK(S_OutputReconfigure(nullptr, nullptr, 0) == MOTECH_ERR_INVALID);
    CHECK(fake_out.opens == 1);

    /* what is in force is not opened again */
    const S_OutSdlConfig same = {.device = "auto"};
    CHECK(S_OutputReconfigure(&same, error, sizeof error) == MOTECH_OK && fake_out.opens == 1);

    /* each member alone reopens, and the longest name fits */
    name[127] = '\0';
    const S_OutSdlConfig wanted[] = {
        {.device = "auto", .channels = 6},
        {.device = "auto", .channels = 6, .spatial = S_OUT_SPATIAL_SURROUND},
        {.device = name, .channels = 6, .spatial = S_OUT_SPATIAL_SURROUND},
        {.device = "phones", .channels = 2, .spatial = S_OUT_SPATIAL_HRTF}};
    for (size_t i = 0; i < sizeof wanted / sizeof wanted[0]; i++) {
        CHECK(S_OutputReconfigure(&wanted[i], error, sizeof error) == MOTECH_OK);
        CHECK(S_OutputGet(&now) && strcmp(now.device, wanted[i].device) == 0);
        CHECK(now.channels == wanted[i].channels && now.spatial == wanted[i].spatial);
        CHECK(fake_out.opens == 2 + i && fake_out.closes == 1 + i && fake_out.live == 1 &&
              fake_out.rate == 22050);
    }

    /* a refused open brings the previous output back */
    fake_out.refuse = 1;
    fake_out.error = "busy";
    const S_OutSdlConfig other = {.device = "speakers", .channels = 8};
    CHECK(S_OutputReconfigure(&other, error, sizeof error) == MOTECH_ERR_IO);
    CHECK(strcmp(error, "busy") == 0);
    CHECK(strcmp(fake_out.device, "phones") == 0 && fake_out.channels == 2 &&
          fake_out.spatial == S_OUT_SPATIAL_HRTF);
    CHECK(S_OutputGet(&now) && strcmp(now.device, "phones") == 0 && now.channels == 2 &&
          fake_out.live == 1);

    fake_out.refuse = 1;
    fake_out.error = nullptr;
    CHECK(S_OutputReconfigure(&other, error, sizeof error) == MOTECH_ERR_IO);
    CHECK(strcmp(error, "the device did not open") == 0);

    /* when the previous output does not come back either, the plugin has no device and says so */
    fake_out.refuse = 2;
    fake_out.error = "gone";
    CHECK(S_OutputReconfigure(&other, error, sizeof error) == MOTECH_ERR_IO);
    CHECK(strcmp(error, "gone, and the previous output did not open again: gone") == 0);
    CHECK(!S_OutputGet(&now) && fake_out.live == 0);
    CHECK(S_OutputReconfigure(&same, error, sizeof error) == MOTECH_ERR_CONTRACT);
    int16_t block[64];
    CHECK(S_AudioApi()->mix_frames(S_AudioApi()->self, block, 32) == 32);
    CHECK(S_CacheFlush() == MOTECH_OK);
    S_Close();

    /* a new open starts from the default output again */
    edge_reset();
    CHECK(S_Open(edge_host()) == MOTECH_OK);
    CHECK(S_OutputGet(&now) && strcmp(now.device, "auto") == 0 && now.channels == 0 &&
          now.spatial == 0);
    S_Close();
    CHECK(fake_out.live == 0);
}

int main(void) {
    check_closed();
    S_Close();
    S_Close();
    check_descriptor();
    check_refused_opens();
    check_open_close();
    check_reconfigure();
    edge_free();
    return 0;
}
