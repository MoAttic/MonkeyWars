/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The plugin lifecycle: refused opens, double open and close, the closed plugin and repeated
 * cycles, and the output backend with its live changes and their refusals. Every path ends with no device, no pack buffer
 * and, under LeakSanitizer, no allocation. */
#include <string.h>

#include "audio/s_events.h"
#include "audio/s_output.h"
#include "audio/s_plugin.h"
#include "check.h"
#include "edge_host.h"
#include "fake_out.h"
#include "motech/status.h"

static const MoTechAudioApi *audio_api(void) {
    return S_Plugin().api;
}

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
    const MoTechAudioApi *api = audio_api();
    int16_t block[8] = {0};
    const MoTechPlayDesc desc = {0};
    CHECK(api->play_pcm(api->self, &desc) == MOTECH_ERR_CONTRACT);
    CHECK(api->stop_voice(api->self, 1) == MOTECH_ERR_CONTRACT);
    CHECK(api->set_gain(api->self, 1, 1.0f) == MOTECH_ERR_CONTRACT);
    CHECK(api->mix_frames(api->self, block, 4) == MOTECH_ERR_CONTRACT);
    CHECK(api->play_pcm(nullptr, &desc) == MOTECH_ERR_CONTRACT);
    CHECK(api->mix_frames(nullptr, block, 4) == MOTECH_ERR_CONTRACT);
    CHECK(api->set_gameplay_hold(api->self, true) == MOTECH_ERR_CONTRACT);
    CHECK(S_PlayFile("audio/a.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, false) == MOTECH_ERR_CONTRACT);
    CHECK(S_PlayCue("audio/a.wav", MOTECH_AUDIO_SFX, 1.0f, 0.0f, true, &(S_VoiceStart){.loop_start = 0, .loop_end = 4, .pitch = 1.0f}) == MOTECH_ERR_CONTRACT);
    CHECK(S_VoiceStop(1, 0) == MOTECH_ERR_CONTRACT);
    CHECK(S_VoiceGain(1, 1.0f) == MOTECH_ERR_CONTRACT);
    CHECK(S_VoicePan(1, 0.0f) == MOTECH_ERR_CONTRACT);
    CHECK(S_VoicePitch(1, 1.0f) == MOTECH_ERR_CONTRACT);
    CHECK(!S_VoiceActive(1));
    CHECK(S_EffectMix(0.5f) == MOTECH_ERR_CONTRACT);
    CHECK(S_MusicPlay("music/a.mid", 1.0f, false, 0) == MOTECH_ERR_CONTRACT);
    CHECK(S_MusicStop() == MOTECH_ERR_CONTRACT);
    CHECK(S_MusicFade(1.0f, 0) == MOTECH_ERR_CONTRACT);
    CHECK(S_CacheFlush() == MOTECH_ERR_CONTRACT);
    CHECK(!S_Options());
}

static void check_descriptor(void) {
    const MoTechPluginInfo info = S_Plugin();
    CHECK(info.kind == MOTECH_PLUGIN_AUDIO && info.api != nullptr &&
          info.api_size == sizeof(MoTechAudioApi));
    CHECK(strcmp(info.name, "monkeywars.audio") == 0);
    CHECK(motech_table_check(&info.table, sizeof info) == MOTECH_OK);
    CHECK(motech_audio_api_complete(audio_api()));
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
    static const char *const cvars[] = {MOTECH_CVAR_S_VOLUME, MOTECH_CVAR_S_SFXVOLUME,
                                        MOTECH_CVAR_S_MUSICVOLUME, MOTECH_CVAR_S_VOICEVOLUME};
    for (size_t i = 0; i < sizeof cvars / sizeof cvars[0]; i++) {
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
        CHECK(fake_out.channels == 0 && !fake_out.spatial && fake_out.frames == 4096);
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

static int silence(void *self, const S_Buses *out, size_t frames) {
    (void)self;
    memset(out->game, 0, frames * 2 * sizeof *out->game);
    memset(out->music, 0, frames * 2 * sizeof *out->music);
    return (int)frames;
}

/** Tells whether the backend reports a config and the device was opened with it. */
static bool in_force(const S_Output *output, const MoTechAudioOutputConfig *want, int channels,
                     int frames) {
    const MoTechAudioOutputConfig now = S_OutputConfig(output);
    return strcmp(now.device, want->device) == 0 && now.speakers == want->speakers &&
           now.spatial == want->spatial && now.latency == want->latency &&
           strcmp(fake_out.device, want->device) == 0 && fake_out.channels == channels &&
           fake_out.spatial == want->spatial && fake_out.frames == frames;
}

/** The mixer takes one mixing thread, so a host driven mix stops the device before it mixes. */
static void check_host_clock(void) {
    edge_reset();
    fake_out = (FakeOut){0};
    CHECK(S_Open(edge_host()) == MOTECH_OK);
    CHECK(!fake_out.stopped);
    const MoTechAudioApi *api = audio_api();
    int16_t block[8] = {0};
    fake_out.refuse_stop = true;
    CHECK(api->mix_frames(api->self, block, 4) == MOTECH_ERR_IO);
    fake_out.refuse_stop = false;
    CHECK(api->mix_frames(api->self, block, 4) == 4);
    CHECK(fake_out.stopped && fake_out.live == 1);
    CHECK(api->mix_frames(api->self, block, 4) == 4);
    S_Close();

    /* every stream the backend opens afterwards stays stopped, also the one a refused apply brings
     * back */
    fake_out = (FakeOut){0};
    S_Output *output = nullptr;
    int context = 0;
    CHECK(S_OutputHostClock(nullptr) == MOTECH_ERR_INVALID);
    CHECK(S_OutputOpen(&output, 22050, silence, &context) == MOTECH_OK);
    const MoTechAudioOutputApi *out = S_OutputApi(output);
    CHECK(S_OutputHostClock(output) == MOTECH_OK && fake_out.stopped);
    const MoTechAudioOutputConfig safe = {"auto", MOTECH_SPEAKERS_AUTO, false,
                                          MOTECH_AUDIO_LATENCY_SAFE};
    CHECK(out->apply(out->self, &safe) == MOTECH_OK && fake_out.opens == 2 && fake_out.stopped);
    fake_out.refuse = 1;
    const MoTechAudioOutputConfig low = {"auto", MOTECH_SPEAKERS_AUTO, false,
                                         MOTECH_AUDIO_LATENCY_LOW};
    CHECK(out->apply(out->self, &low) == MOTECH_ERR_IO && fake_out.live == 1 && fake_out.stopped);
    S_OutputClose(output);
}

static void check_output(void) {
    fake_out = (FakeOut){0};
    S_Output *output = nullptr;
    int context = 0;
    CHECK(S_OutputOpen(nullptr, 22050, silence, &context) == MOTECH_ERR_INVALID);
    CHECK(!S_OutputApi(nullptr));
    S_OutputClose(nullptr);
    calloc_countdown = 1;
    CHECK(S_OutputOpen(&output, 22050, silence, &context) == MOTECH_ERR_NOMEM && !output);
    CHECK(fake_out.opens == 0);

    CHECK(S_OutputOpen(&output, 22050, silence, &context) == MOTECH_OK && output);
    CHECK(fake_out.pull == silence && fake_out.context == &context);
    const MoTechAudioOutputApi *api = S_OutputApi(output);
    const MoTechAudioOutputConfig first = {"auto", MOTECH_SPEAKERS_AUTO, false,
                                           MOTECH_AUDIO_LATENCY_BALANCED};
    CHECK(in_force(output, &first, 0, 4096));

    char name[140];
    memset(name, 'n', sizeof name);
    name[S_OUT_DEVICE_NAME] = '\0';
    const MoTechAudioOutputConfig bad[] = {
        {nullptr, MOTECH_SPEAKERS_AUTO, false, MOTECH_AUDIO_LATENCY_BALANCED},
        {name, MOTECH_SPEAKERS_AUTO, false, MOTECH_AUDIO_LATENCY_BALANCED},
        {"auto", MOTECH_SPEAKERS_COUNT, false, MOTECH_AUDIO_LATENCY_BALANCED},
        {"auto", UINT32_MAX, false, MOTECH_AUDIO_LATENCY_BALANCED},
        {"auto", MOTECH_SPEAKERS_AUTO, false, MOTECH_AUDIO_LATENCY_COUNT}};
    CHECK(api->apply(api->self, nullptr) == MOTECH_ERR_INVALID);
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        CHECK(api->apply(api->self, &bad[i]) == MOTECH_ERR_INVALID);
    CHECK(fake_out.opens == 1);

    /* what is in force is not opened again */
    CHECK(api->apply(api->self, &first) == MOTECH_OK && fake_out.opens == 1);

    /* each member alone reopens, and the longest name fits */
    name[S_OUT_DEVICE_NAME - 1] = '\0';
    static const int channels[] = {6, 6, 6, 6, 8, 2};
    static const int frames[] = {4096, 4096, 4096, 1024, 6144, 1024};
    const MoTechAudioOutputConfig wanted[] = {
        {"auto", MOTECH_SPEAKERS_SURROUND51, false, MOTECH_AUDIO_LATENCY_BALANCED},
        {"auto", MOTECH_SPEAKERS_SURROUND51, true, MOTECH_AUDIO_LATENCY_BALANCED},
        {name, MOTECH_SPEAKERS_SURROUND51, true, MOTECH_AUDIO_LATENCY_BALANCED},
        {name, MOTECH_SPEAKERS_SURROUND51, true, MOTECH_AUDIO_LATENCY_LOW},
        {name, MOTECH_SPEAKERS_SURROUND71, true, MOTECH_AUDIO_LATENCY_SAFE},
        {"phones", MOTECH_SPEAKERS_HEADPHONES, true, MOTECH_AUDIO_LATENCY_LOW}};
    constexpr size_t CHANGES = sizeof wanted / sizeof wanted[0];
    for (size_t i = 0; i < CHANGES; i++) {
        CHECK(api->apply(api->self, &wanted[i]) == MOTECH_OK);
        CHECK(in_force(output, &wanted[i], channels[i], frames[i]));
        CHECK(fake_out.opens == 2 + i && fake_out.closes == 1 + i && fake_out.live == 1 &&
              fake_out.rate == 22050);
    }
    const MoTechAudioOutputConfig *const phones = &wanted[CHANGES - 1];

    /* a refused open brings the previous output back, and a mute stays on it */
    CHECK(api->set_muted(api->self, true) == MOTECH_OK && fake_out.gain == 0.0f);
    fake_out.refuse = 1;
    fake_out.error = "busy";
    const MoTechAudioOutputConfig other = {"speakers", MOTECH_SPEAKERS_SURROUND71, false,
                                           MOTECH_AUDIO_LATENCY_SAFE};
    CHECK(api->apply(api->self, &other) == MOTECH_ERR_IO);
    CHECK(in_force(output, phones, 2, 1024) && fake_out.live == 1);
    CHECK(fake_out.gain == 0.0f);

    /* when the previous output does not come back either there is no stream, until one opens */
    fake_out.refuse = 2;
    CHECK(api->apply(api->self, &other) == MOTECH_ERR_IO);
    CHECK(fake_out.live == 0);
    CHECK(api->set_muted(api->self, false) == MOTECH_ERR_INVALID);
    CHECK(api->apply(api->self, phones) == MOTECH_OK);
    CHECK(in_force(output, phones, 2, 1024) && fake_out.live == 1 && fake_out.gain == 0.0f);
    CHECK(api->set_muted(api->self, false) == MOTECH_OK && fake_out.gain == 1.0f);

    /* the layouts follow the channels of the device in force */
    static const int native[] = {1, 2, 6, 8};
    for (size_t i = 0; i < sizeof native / sizeof native[0]; i++) {
        fake_out.native = native[i];
        CHECK(api->apply(api->self, i % 2 ? phones : &first) == MOTECH_OK);
        CHECK(api->speaker_layouts(api->self) == S_OutputLayouts(native[i]));
    }
    S_OutputClose(output);
    CHECK(fake_out.live == 0);
}

int main(void) {
    check_closed();
    S_Close();
    S_Close();
    check_descriptor();
    check_refused_opens();
    check_open_close();
    check_output();
    check_host_clock();
    edge_free();
    return 0;
}
